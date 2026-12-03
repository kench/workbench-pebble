// Workbench for Pebble: lists your Helios streams and starts or stops them.
//
// The watch only asks; Workbench on the phone does the work. It receives these AppMessages over
// PebbleKit Android and calls the stream's board on the same network, or the cloud, with its own
// sign-in. PROTOCOL.md describes the messages; streams.c keeps the list they make. This file is
// only the windows around it, which the emulator smoke test covers (tools/smoke-test.sh).

#include <pebble.h>

#include "streams.h"

static Window *s_main_window;
static MenuLayer *s_menu;
static Window *s_confirm_window;
static TextLayer *s_confirm_text;

static StreamList s_list;
static int s_confirming = -1;
static char s_confirm_message[LABEL_LENGTH + 64];

static void redraw(void) {
  if (s_menu) menu_layer_reload_data(s_menu);
}

static void show_status(const char *text) {
  streams_set_status(&s_list, text);
  redraw();
}

// --- Messages ------------------------------------------------------------------------------

static void send_command(uint8_t command, const Stream *stream) {
  if (!connection_service_peek_pebble_app_connection()) {
    show_status("Your phone isn't connected.");
    return;
  }
  DictionaryIterator *iter;
  if (app_message_outbox_begin(&iter) != APP_MSG_OK) {
    show_status("Busy. Try again.");
    return;
  }
  streams_write_command(iter, command, stream);
  app_message_outbox_send();
}

static void refresh(void) {
  show_status("Asking Workbench…");
  send_command(COMMAND_LIST, NULL);
}

static void inbox_received(DictionaryIterator *iter, void *context) {
  if (streams_receive(&s_list, iter)) redraw();
}

static void outbox_failed(DictionaryIterator *iter, AppMessageResult reason, void *context) {
  show_status("Couldn't reach Workbench on your phone.");
}

static void connection_changed(bool connected) {
  if (connected) {
    refresh();
  } else {
    show_status("Your phone isn't connected.");
  }
}

// --- Stop confirmation ------------------------------------------------------------------------

static void confirm_select(ClickRecognizerRef recognizer, void *context) {
  Stream *stream = streams_stopping(&s_list, s_confirming);
  if (stream) send_command(COMMAND_STOP, stream);
  s_confirming = -1;
  window_stack_pop(true);
}

static void confirm_click_config(void *context) {
  window_single_click_subscribe(BUTTON_ID_SELECT, confirm_select);
}

static void confirm_load(Window *window) {
  Layer *root = window_get_root_layer(window);
  GRect bounds = layer_get_bounds(root);
  s_confirm_text = text_layer_create(grect_inset(bounds, GEdgeInsets(bounds.size.h / 5, 8, 0)));
  text_layer_set_font(s_confirm_text, fonts_get_system_font(FONT_KEY_GOTHIC_24_BOLD));
  text_layer_set_text_alignment(s_confirm_text, GTextAlignmentCenter);
  layer_add_child(root, text_layer_get_layer(s_confirm_text));
}

static void confirm_appear(Window *window) {
  const Stream *stream =
    (s_confirming >= 0 && s_confirming < s_list.count) ? &s_list.streams[s_confirming] : NULL;
  streams_confirm_text(s_confirm_message, sizeof(s_confirm_message), stream);
  text_layer_set_text(s_confirm_text, s_confirm_message);
}

static void confirm_unload(Window *window) {
  text_layer_destroy(s_confirm_text);
  s_confirm_text = NULL;
}

// --- Stream list ------------------------------------------------------------------------------

static uint16_t num_rows(MenuLayer *menu, uint16_t section, void *context) {
  return (uint16_t)streams_rows(&s_list);
}

static void draw_row(GContext *ctx, const Layer *cell, MenuIndex *index, void *context) {
  if (s_list.status[0]) {
    GRect bounds = layer_get_bounds(cell);
    graphics_context_set_text_color(
      ctx, menu_cell_layer_is_highlighted(cell) ? GColorWhite : GColorBlack);
    graphics_draw_text(ctx, s_list.status, fonts_get_system_font(FONT_KEY_GOTHIC_18),
                       grect_inset(bounds, GEdgeInsets(2, 6)), GTextOverflowModeWordWrap,
                       GTextAlignmentLeft, NULL);
    return;
  }
  const Stream *stream = &s_list.streams[index->row];
  menu_cell_basic_draw(ctx, cell, stream->label, streams_state_text(stream), NULL);
}

static int16_t row_height(MenuLayer *menu, MenuIndex *index, void *context) {
  // A message gets room for a few lines.
  return s_list.status[0] ? 88 : 44;
}

static void select_row(MenuLayer *menu, MenuIndex *index, void *context) {
  switch (streams_select(&s_list, index->row)) {
    case SELECT_REFRESH:
      refresh();
      break;
    case SELECT_START:
      send_command(COMMAND_START, &s_list.streams[index->row]);
      redraw();
      break;
    case SELECT_CONFIRM_STOP:
      s_confirming = index->row;
      window_stack_push(s_confirm_window, true);
      break;
    case SELECT_NOTHING:
      break;
  }
}

/** A long press on Select asks for the list again. */
static void long_select_row(MenuLayer *menu, MenuIndex *index, void *context) {
  refresh();
}

static void main_load(Window *window) {
  Layer *root = window_get_root_layer(window);
  s_menu = menu_layer_create(layer_get_bounds(root));
  menu_layer_set_callbacks(s_menu, NULL, (MenuLayerCallbacks){
    .get_num_rows = num_rows,
    .draw_row = draw_row,
    .get_cell_height = row_height,
    .select_click = select_row,
    .select_long_click = long_select_row,
  });
#ifdef PBL_COLOR
  menu_layer_set_highlight_colors(s_menu, GColorOrange, GColorWhite);
#endif
  menu_layer_set_click_config_onto_window(s_menu, window);
  layer_add_child(root, menu_layer_get_layer(s_menu));
}

static void main_unload(Window *window) {
  menu_layer_destroy(s_menu);
  s_menu = NULL;
}

// --- App --------------------------------------------------------------------------------------

static void init(void) {
  streams_init(&s_list);
  s_main_window = window_create();
  window_set_window_handlers(s_main_window, (WindowHandlers){
    .load = main_load,
    .unload = main_unload,
  });
  s_confirm_window = window_create();
  window_set_click_config_provider(s_confirm_window, confirm_click_config);
  window_set_window_handlers(s_confirm_window, (WindowHandlers){
    .load = confirm_load,
    .appear = confirm_appear,
    .unload = confirm_unload,
  });
  window_stack_push(s_main_window, true);

  // Callbacks before opening, as AppMessage requires.
  app_message_register_inbox_received(inbox_received);
  app_message_register_outbox_failed(outbox_failed);
  app_message_open(256, 128);
  connection_service_subscribe((ConnectionHandlers){
    .pebble_app_connection_handler = connection_changed,
  });
  refresh();
}

static void deinit(void) {
  connection_service_unsubscribe();
  window_destroy(s_confirm_window);
  window_destroy(s_main_window);
}

int main(void) {
  init();
  app_event_loop();
  deinit();
}
