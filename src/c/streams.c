#include "streams.h"

#include <stdio.h>
#include <string.h>

static void copy_text(char *to, size_t size, const char *from) {
  strncpy(to, from, size - 1);
  to[size - 1] = '\0';
}

static void copy_tuple(char *to, size_t size, const Tuple *tuple) {
  if (tuple && tuple->type == TUPLE_CSTRING) copy_text(to, size, tuple->value->cstring);
}

static uint32_t uint_of(const Tuple *tuple) {
  if (!tuple) return 0;
  switch (tuple->length) {
    case 1: return tuple->value->uint8;
    case 2: return tuple->value->uint16;
    default: return tuple->value->uint32;
  }
}

void streams_init(StreamList *list) {
  memset(list, 0, sizeof(*list));
  streams_set_status(list, "Asking Workbench…");
}

void streams_set_status(StreamList *list, const char *text) {
  copy_text(list->status, sizeof(list->status), text);
}

bool streams_receive(StreamList *list, DictionaryIterator *iter) {
  Tuple *status = dict_find(iter, MESSAGE_KEY_STATUS);
  if (status && status->type == TUPLE_CSTRING) {
    list->count = 0;
    streams_set_status(list, status->value->cstring);
    return true;
  }
  Tuple *count = dict_find(iter, MESSAGE_KEY_COUNT);
  if (!count) return false;
  int total = (int)uint_of(count);
  if (total > MAX_STREAMS) total = MAX_STREAMS;
  if (total == 0) {
    list->count = 0;
    streams_set_status(list, "No streams set up.");
    return true;
  }
  int index = (int)uint_of(dict_find(iter, MESSAGE_KEY_INDEX));
  // Beyond the 16 the watch keeps: dropped.
  if (index >= total) return false;
  Stream *stream = &list->streams[index];
  copy_tuple(stream->device_id, sizeof(stream->device_id), dict_find(iter, MESSAGE_KEY_DEVICE_ID));
  copy_tuple(stream->stream_id, sizeof(stream->stream_id), dict_find(iter, MESSAGE_KEY_STREAM_ID));
  copy_tuple(stream->label, sizeof(stream->label), dict_find(iter, MESSAGE_KEY_LABEL));
  stream->state = (uint8_t)uint_of(dict_find(iter, MESSAGE_KEY_STATE));
  stream->wanted_live = uint_of(dict_find(iter, MESSAGE_KEY_WANTED_LIVE)) != 0;
  stream->pending = false;
  list->count = total;
  list->status[0] = '\0';
  return true;
}

int streams_rows(const StreamList *list) {
  return list->status[0] ? 1 : list->count;
}

const char *streams_state_text(const Stream *stream) {
  if (stream->pending) return stream->wanted_live ? "Stopping…" : "Starting…";
  switch (stream->state) {
    case STATE_STOPPED: return "Stopped";
    case STATE_STARTING: return "Starting";
    case STATE_LIVE: return "Live";
    case STATE_TROUBLE: return "Trouble";
    default: return "Not reported";
  }
}

SelectAction streams_select(StreamList *list, int row) {
  if (list->status[0]) return SELECT_REFRESH;
  if (row < 0 || row >= list->count) return SELECT_NOTHING;
  Stream *stream = &list->streams[row];
  if (stream->pending) return SELECT_NOTHING;
  if (stream->wanted_live) return SELECT_CONFIRM_STOP;
  stream->pending = true;
  return SELECT_START;
}

Stream *streams_stopping(StreamList *list, int row) {
  if (list->status[0] || row < 0 || row >= list->count) return NULL;
  list->streams[row].pending = true;
  return &list->streams[row];
}

void streams_write_command(DictionaryIterator *iter, uint8_t command, const Stream *stream) {
  dict_write_uint8(iter, MESSAGE_KEY_COMMAND, command);
  if (stream) {
    dict_write_cstring(iter, MESSAGE_KEY_DEVICE_ID, stream->device_id);
    dict_write_cstring(iter, MESSAGE_KEY_STREAM_ID, stream->stream_id);
  }
}

void streams_confirm_text(char *out, size_t size, const Stream *stream) {
  snprintf(out, size, "Stop %s?\n\nViewers lose it.\nSelect: stop\nBack: cancel",
           stream ? stream->label : "");
}
