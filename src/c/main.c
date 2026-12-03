// Workbench for Pebble: lists your Helios streams and starts or stops them.
//
// The watch only asks; Workbench on the phone does the work. It receives these AppMessages over
// PebbleKit Android and calls the stream's board on the same network, or the cloud, with its own
// sign-in. PROTOCOL.md describes the messages; their keys are numbered in package.json so the
// Android side can use the same numbers.

#include <pebble.h>

#define MAX_STREAMS 16
#define ID_LENGTH 48
#define LABEL_LENGTH 48
#define STATUS_LENGTH 96

// COMMAND values, watch to phone.
enum { COMMAND_LIST = 1, COMMAND_START = 2, COMMAND_STOP = 3 };

// STATE values, phone to watch.
enum { STATE_STOPPED = 0, STATE_STARTING = 1, STATE_LIVE = 2, STATE_TROUBLE = 3, STATE_UNKNOWN = 4 };

typedef struct {
  char device_id[ID_LENGTH];
  char stream_id[ID_LENGTH];
  char label[LABEL_LENGTH];
  uint8_t state;
  bool wanted_live;
  // A start or stop was sent and the phone hasn't sent the stream back yet.
  bool pending;
} Stream;

static Window *s_main_window;
static MenuLayer *s_menu;
static Window *s_confirm_window;
static TextLayer *s_confirm_text;

static Stream s_streams[MAX_STREAMS];
static int s_count;
// Shown instead of the list while set: loading, signed out, unreachable.
static char s_status[STATUS_LENGTH] = "Asking Workbench…";
static int s_confirming = -1;
static char s_confirm_message[LABEL_LENGTH + 32];

static void set_status(const char *text) {
  strncpy(s_status, text, sizeof(s_status) - 1);
  s_status[sizeof(s_status) - 1] = '\0';
  if (s_menu) menu_layer_reload_data(s_menu);
}

static void copy(char *to, size_t size, const Tuple *tuple) {
  if (!tuple || tuple->type != TUPLE_CSTRING) return;
  strncpy(to, tuple->value->cstring, size - 1);
  to[size - 1] = '\0';
}

static uint32_t uint_of(const Tuple *tuple) {
  if (!tuple) return 0;
  switch (tuple->length) {
    case 1: return tuple->value->uint8;
    case 2: return tuple->value->uint16;
    default: return tuple->value->uint32;
  }
}

// --- Messages ------------------------------------------------------------------------------

/** Sends COMMAND, with the stream it's about if [stream] isn't NULL. */
static void send_command(uint8_t command, const Stream *stream) {
  if (!connection_service_peek_pebble_app_connection()) {
    set_status("Your phone isn't connected.");
    return;
  }
  DictionaryIterator *iter;
  if (app_message_outbox_begin(&iter) != APP_MSG_OK) {
    set_status("Busy. Try again.");
    return;
  }
  dict_write_uint8(iter, MESSAGE_KEY_COMMAND, command);
  if (stream) {
    dict_write_cstring(iter, MESSAGE_KEY_DEVICE_ID, stream->device_id);
    dict_write_cstring(iter, MESSAGE_KEY_STREAM_ID, stream->stream_id);
  }
  app_message_outbox_send();
}

static void refresh(void) {
  set_status("Asking Workbench…");
  send_command(COMMAND_LIST, NULL);
}

/** One stream of the list, or a STATUS message that replaces it. */
static void inbox_received(DictionaryIterator *iter, void *context) {
  Tuple *status = dict_find(iter, MESSAGE_KEY_STATUS);
  if (status) {
    s_count = 0;
    set_status(status->value->cstring);
    return;
  }
  Tuple *count = dict_find(iter, MESSAGE_KEY_COUNT);
  if (!count) return;
  int total = (int)uint_of(count);
  if (total > MAX_STREAMS) total = MAX_STREAMS;
  if (total == 0) {
    s_count = 0;
    set_status("No streams set up.");
    return;
  }
  int index = (int)uint_of(dict_find(iter, MESSAGE_KEY_INDEX));
  if (index < 0 || index >= total) return;
  Stream *stream = &s_streams[index];
  copy(stream->device_id, sizeof(stream->device_id), dict_find(iter, MESSAGE_KEY_DEVICE_ID));
  copy(stream->stream_id, sizeof(stream->stream_id), dict_find(iter, MESSAGE_KEY_STREAM_ID));
  copy(stream->label, sizeof(stream->label), dict_find(iter, MESSAGE_KEY_LABEL));
  stream->state = (uint8_t)uint_of(dict_find(iter, MESSAGE_KEY_STATE));
  stream->wanted_live = uint_of(dict_find(iter, MESSAGE_KEY_WANTED_LIVE)) != 0;
  stream->pending = false;
  s_count = total;
  s_status[0] = '\0';
  if (s_menu) menu_layer_reload_data(s_menu);
}

static void outbox_failed(DictionaryIterator *iter, AppMessageResult reason, void *context) {
  set_status("Couldn't reach Workbench on your phone.");
}

static void connection_changed(bool connected) {
  if (connected) {
    refresh();
  } else {
    set_status("Your phone isn't connected.");
  }
}

// --- Stop confirmation ------------------------------------------------------------------------

static void confirm_select(ClickRecognizerRef recognizer, void *context) {
  if (s_confirming >= 0 && s_confirming < s_count) {
    s_streams[s_confirming].pending = true;
    send_command(COMMAND_STOP, &s_streams[s_confirming]);
  }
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
  const char *label = (s_confirming >= 0) ? s_streams[s_confirming].label : "";
  snprintf(s_confirm_message, sizeof(s_confirm_message),
           "Stop %s?\n\nViewers lose it.\nSelect: stop\nBack: cancel", label);
  text_layer_set_text(s_confirm_text, s_confirm_message);
}

static void confirm_unload(Window *window) {
  text_layer_destroy(s_confirm_text);
  s_confirm_text = NULL;
}

// --- Stream list ------------------------------------------------------------------------------

static const char *state_text(const Stream *stream) {
  if (stream->pending) return stream->wanted_live ? "Stopping…" : "Starting…";
  switch (stream->state) {
    case STATE_STOPPED: return "Stopped";
    case STATE_STARTING: return "Starting";
    case STATE_LIVE: return "Live";
    case STATE_TROUBLE: return "Trouble";
    default: return "Not reported";
  }
}

static uint16_t num_rows(MenuLayer *menu, uint16_t section, void *context) {
  return s_status[0] ? 1 : s_count;
}

static void draw_row(GContext *ctx, const Layer *cell, MenuIndex *index, void *context) {
  if (s_status[0]) {
    GRect bounds = layer_get_bounds(cell);
    graphics_context_set_text_color(ctx, menu_cell_layer_is_highlighted(cell) ? GColorWhite : GColorBlack);
    graphics_draw_text(ctx, s_status, fonts_get_system_font(FONT_KEY_GOTHIC_18),
                       grect_inset(bounds, GEdgeInsets(2, 6)), GTextOverflowModeWordWrap,
                       GTextAlignmentLeft, NULL);
    return;
  }
  const Stream *stream = &s_streams[index->row];
  menu_cell_basic_draw(ctx, cell, stream->label, state_text(stream), NULL);
}

static int16_t row_height(MenuLayer *menu, MenuIndex *index, void *context) {
  // A message gets room for a few lines.
  return s_status[0] ? 88 : 44;
}

static void select_row(MenuLayer *menu, MenuIndex *index, void *context) {
  if (s_status[0]) {
    refresh();
    return;
  }
  Stream *stream = &s_streams[index->row];
  if (stream->pending) return;
  if (stream->wanted_live) {
    s_confirming = index->row;
    window_stack_push(s_confirm_window, true);
  } else {
    stream->pending = true;
    send_command(COMMAND_START, stream);
    menu_layer_reload_data(s_menu);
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
