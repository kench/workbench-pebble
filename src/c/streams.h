// The stream list and the messages that change it (PROTOCOL.md), without any UI, so it can be
// unit tested on the computer against a stand-in pebble.h (tests/fake/pebble.h).

#pragma once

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

typedef struct {
  Stream streams[MAX_STREAMS];
  int count;
  // Shown instead of the list while not empty: loading, signed out, unreachable.
  char status[STATUS_LENGTH];
} StreamList;

/** What a press of Select on a row asks for. */
typedef enum {
  SELECT_NOTHING,
  // The row is a status message: ask for the list again.
  SELECT_REFRESH,
  // Send a start for the stream; it's marked pending.
  SELECT_START,
  // Ask before stopping the live stream.
  SELECT_CONFIRM_STOP,
} SelectAction;

/** An empty list, waiting for Workbench. */
void streams_init(StreamList *list);

/** Shows [text] instead of the list, until the next stream arrives. */
void streams_set_status(StreamList *list, const char *text);

/**
 * Applies one message from Workbench: a STATUS, or one stream of the list (INDEX of COUNT).
 * Returns whether the list changed, so the screen needs redrawing.
 */
bool streams_receive(StreamList *list, DictionaryIterator *iter);

/** The rows to show: the status message alone, or every stream. */
int streams_rows(const StreamList *list);

/** What a stream's row says under its label. */
const char *streams_state_text(const Stream *stream);

/** What Select on [row] does. A start marks the stream pending. */
SelectAction streams_select(StreamList *list, int row);

/** Marks [row]'s stream as stopping, once the stop is confirmed. Returns it, or NULL. */
Stream *streams_stopping(StreamList *list, int row);

/** Writes a COMMAND, with the stream it's about if [stream] isn't NULL. */
void streams_write_command(DictionaryIterator *iter, uint8_t command, const Stream *stream);

/** The stop confirmation's text for [stream], into [out]. */
void streams_confirm_text(char *out, size_t size, const Stream *stream);
