// Unit tests for streams.c, on the computer, against tests/fake/pebble.h. Run with `make test`.

#include <stdio.h>
#include <string.h>

#include "../src/c/streams.h"

static int s_failures;
static int s_checks;

#define CHECK(condition)                                                    \
  do {                                                                      \
    s_checks++;                                                             \
    if (!(condition)) {                                                     \
      s_failures++;                                                         \
      fprintf(stderr, "%s:%d: %s failed\n", __FILE__, __LINE__, #condition); \
    }                                                                       \
  } while (0)

#define CHECK_TEXT(actual, expected) CHECK(strcmp((actual), (expected)) == 0)

static DictionaryIterator s_dict;

/** One stream of the list, as Workbench sends it. */
static bool receive_stream(StreamList *list, int index, int count, const char *device,
                           const char *stream, const char *label, int state, bool wanted_live) {
  fake_dict_clear(&s_dict);
  fake_dict_add_uint(&s_dict, MESSAGE_KEY_INDEX, (uint32_t)index, 1);
  fake_dict_add_uint(&s_dict, MESSAGE_KEY_COUNT, (uint32_t)count, 1);
  fake_dict_add_cstring(&s_dict, MESSAGE_KEY_DEVICE_ID, device);
  fake_dict_add_cstring(&s_dict, MESSAGE_KEY_STREAM_ID, stream);
  fake_dict_add_cstring(&s_dict, MESSAGE_KEY_LABEL, label);
  fake_dict_add_uint(&s_dict, MESSAGE_KEY_STATE, (uint32_t)state, 1);
  fake_dict_add_uint(&s_dict, MESSAGE_KEY_WANTED_LIVE, wanted_live ? 1 : 0, 1);
  return streams_receive(list, &s_dict);
}

static bool receive_status(StreamList *list, const char *text) {
  fake_dict_clear(&s_dict);
  fake_dict_add_cstring(&s_dict, MESSAGE_KEY_STATUS, text);
  return streams_receive(list, &s_dict);
}

/** A list of two: pocket's main, live, and its backup, stopped. */
static void two_streams(StreamList *list) {
  streams_init(list);
  receive_stream(list, 0, 2, "d-pocket", "main", "pocket · main", STATE_LIVE, true);
  receive_stream(list, 1, 2, "d-pocket", "backup", "pocket · backup", STATE_STOPPED, false);
}

static void test_starts_asking(void) {
  StreamList list;
  streams_init(&list);

  CHECK_TEXT(list.status, "Asking Workbench…");
  CHECK(list.count == 0);
  CHECK(streams_rows(&list) == 1);
}

static void test_receives_the_list_one_stream_at_a_time(void) {
  StreamList list;
  streams_init(&list);

  CHECK(receive_stream(&list, 1, 2, "d-pocket", "backup", "pocket · backup", STATE_STOPPED, false));
  CHECK(receive_stream(&list, 0, 2, "d-pocket", "main", "pocket · main", STATE_LIVE, true));

  CHECK_TEXT(list.status, "");
  CHECK(streams_rows(&list) == 2);
  CHECK_TEXT(list.streams[0].device_id, "d-pocket");
  CHECK_TEXT(list.streams[0].stream_id, "main");
  CHECK_TEXT(list.streams[0].label, "pocket · main");
  CHECK(list.streams[0].state == STATE_LIVE);
  CHECK(list.streams[0].wanted_live);
  CHECK_TEXT(list.streams[1].stream_id, "backup");
  CHECK(!list.streams[1].wanted_live);
}

static void test_reads_integers_of_any_width(void) {
  StreamList list;
  streams_init(&list);
  // PebbleKit Android may send integers as 2 or 4 bytes.
  fake_dict_clear(&s_dict);
  fake_dict_add_uint(&s_dict, MESSAGE_KEY_INDEX, 0, 4);
  fake_dict_add_uint(&s_dict, MESSAGE_KEY_COUNT, 1, 2);
  fake_dict_add_cstring(&s_dict, MESSAGE_KEY_LABEL, "pocket · main");
  fake_dict_add_uint(&s_dict, MESSAGE_KEY_STATE, STATE_TROUBLE, 4);
  fake_dict_add_uint(&s_dict, MESSAGE_KEY_WANTED_LIVE, 1, 2);

  CHECK(streams_receive(&list, &s_dict));
  CHECK(list.count == 1);
  CHECK(list.streams[0].state == STATE_TROUBLE);
  CHECK(list.streams[0].wanted_live);
  // Missing strings stay empty.
  CHECK_TEXT(list.streams[0].device_id, "");
}

static void test_keeps_sixteen_streams_at_most(void) {
  StreamList list;
  streams_init(&list);

  CHECK(receive_stream(&list, 15, 20, "d", "s15", "fifteen", STATE_LIVE, true));
  CHECK(!receive_stream(&list, 16, 20, "d", "s16", "sixteen", STATE_LIVE, true));
  CHECK(list.count == MAX_STREAMS);
}

static void test_cuts_long_text(void) {
  StreamList list;
  streams_init(&list);
  char label[200];
  memset(label, 'x', sizeof(label) - 1);
  label[sizeof(label) - 1] = '\0';

  receive_stream(&list, 0, 1, "d", "s", label, STATE_LIVE, true);

  CHECK(strlen(list.streams[0].label) == LABEL_LENGTH - 1);
}

static void test_no_streams_says_so(void) {
  StreamList list;
  two_streams(&list);
  fake_dict_clear(&s_dict);
  fake_dict_add_uint(&s_dict, MESSAGE_KEY_COUNT, 0, 1);

  CHECK(streams_receive(&list, &s_dict));
  CHECK_TEXT(list.status, "No streams set up.");
  CHECK(list.count == 0);
  CHECK(streams_rows(&list) == 1);
}

static void test_a_status_replaces_the_list_until_the_next(void) {
  StreamList list;
  two_streams(&list);

  CHECK(receive_status(&list, "Sign in to Workbench on your phone."));
  CHECK_TEXT(list.status, "Sign in to Workbench on your phone.");
  CHECK(streams_rows(&list) == 1);

  receive_stream(&list, 0, 1, "d-pocket", "main", "pocket · main", STATE_LIVE, true);
  CHECK_TEXT(list.status, "");
  CHECK(streams_rows(&list) == 1);
}

static void test_ignores_other_messages(void) {
  StreamList list;
  two_streams(&list);
  fake_dict_clear(&s_dict);
  // A STATUS that isn't text, and no COUNT: nothing to apply.
  fake_dict_add_uint(&s_dict, MESSAGE_KEY_STATUS, 1, 1);

  CHECK(!streams_receive(&list, &s_dict));
  CHECK(list.count == 2);
}

static void test_state_texts(void) {
  Stream stream = {0};
  const struct {
    int state;
    const char *text;
  } cases[] = {
    {STATE_STOPPED, "Stopped"},   {STATE_STARTING, "Starting"},     {STATE_LIVE, "Live"},
    {STATE_TROUBLE, "Trouble"},   {STATE_UNKNOWN, "Not reported"},  {99, "Not reported"},
  };
  for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); i++) {
    stream.state = (uint8_t)cases[i].state;
    CHECK_TEXT(streams_state_text(&stream), cases[i].text);
  }

  stream.pending = true;
  stream.wanted_live = false;
  CHECK_TEXT(streams_state_text(&stream), "Starting…");
  stream.wanted_live = true;
  CHECK_TEXT(streams_state_text(&stream), "Stopping…");
}

static void test_select_starts_a_stopped_stream_once(void) {
  StreamList list;
  two_streams(&list);

  CHECK(streams_select(&list, 1) == SELECT_START);
  CHECK(list.streams[1].pending);
  CHECK(streams_select(&list, 1) == SELECT_NOTHING);

  // The stream coming back clears it.
  receive_stream(&list, 1, 2, "d-pocket", "backup", "pocket · backup", STATE_STARTING, true);
  CHECK(!list.streams[1].pending);
}

static void test_select_asks_before_stopping(void) {
  StreamList list;
  two_streams(&list);

  CHECK(streams_select(&list, 0) == SELECT_CONFIRM_STOP);
  CHECK(!list.streams[0].pending);

  Stream *stopping = streams_stopping(&list, 0);
  CHECK(stopping == &list.streams[0]);
  CHECK(list.streams[0].pending);
  CHECK_TEXT(streams_state_text(stopping), "Stopping…");
}

static void test_select_on_a_status_refreshes(void) {
  StreamList list;
  streams_init(&list);

  CHECK(streams_select(&list, 0) == SELECT_REFRESH);
  CHECK(streams_stopping(&list, 0) == NULL);
}

static void test_select_outside_the_list_does_nothing(void) {
  StreamList list;
  two_streams(&list);

  CHECK(streams_select(&list, 2) == SELECT_NOTHING);
  CHECK(streams_select(&list, -1) == SELECT_NOTHING);
  CHECK(streams_stopping(&list, 2) == NULL);
  CHECK(streams_stopping(&list, -1) == NULL);
}

static void test_commands(void) {
  StreamList list;
  two_streams(&list);

  fake_dict_clear(&s_dict);
  streams_write_command(&s_dict, COMMAND_LIST, NULL);
  CHECK(s_dict.count == 1);
  CHECK(dict_find(&s_dict, MESSAGE_KEY_COMMAND)->value->uint8 == COMMAND_LIST);

  fake_dict_clear(&s_dict);
  streams_write_command(&s_dict, COMMAND_STOP, &list.streams[0]);
  CHECK(s_dict.count == 3);
  CHECK(dict_find(&s_dict, MESSAGE_KEY_COMMAND)->value->uint8 == COMMAND_STOP);
  CHECK_TEXT(dict_find(&s_dict, MESSAGE_KEY_DEVICE_ID)->value->cstring, "d-pocket");
  CHECK_TEXT(dict_find(&s_dict, MESSAGE_KEY_STREAM_ID)->value->cstring, "main");
}

static void test_confirm_text(void) {
  StreamList list;
  two_streams(&list);
  char text[LABEL_LENGTH + 64];

  streams_confirm_text(text, sizeof(text), &list.streams[0]);
  CHECK_TEXT(text, "Stop pocket · main?\n\nViewers lose it.\nSelect: stop\nBack: cancel");
  streams_confirm_text(text, sizeof(text), NULL);
  CHECK_TEXT(text, "Stop ?\n\nViewers lose it.\nSelect: stop\nBack: cancel");
}

int main(void) {
  test_starts_asking();
  test_receives_the_list_one_stream_at_a_time();
  test_reads_integers_of_any_width();
  test_keeps_sixteen_streams_at_most();
  test_cuts_long_text();
  test_no_streams_says_so();
  test_a_status_replaces_the_list_until_the_next();
  test_ignores_other_messages();
  test_state_texts();
  test_select_starts_a_stopped_stream_once();
  test_select_asks_before_stopping();
  test_select_on_a_status_refreshes();
  test_select_outside_the_list_does_nothing();
  test_commands();
  test_confirm_text();
  printf("%d checks, %d failed\n", s_checks, s_failures);
  return s_failures == 0 ? 0 : 1;
}
