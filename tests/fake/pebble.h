// A stand-in for the SDK's pebble.h, for unit tests on the computer: just what streams.c uses.
// Tuple has the SDK's layout; DictionaryIterator is a test dictionary instead of the real buffer.

#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define MAX_FAKE_TUPLES 16
#define MAX_FAKE_TUPLE_BYTES 256

typedef enum {
  DICT_OK = 0,
  DICT_NOT_ENOUGH_STORAGE = 1 << 1,
} DictionaryResult;

typedef enum {
  TUPLE_BYTE_ARRAY = 0,
  TUPLE_CSTRING = 1,
  TUPLE_UINT = 2,
  TUPLE_INT = 3,
} TupleType;

typedef struct __attribute__((__packed__)) {
  uint32_t key;
  TupleType type : 8;
  uint16_t length;
  union {
    uint8_t data[0];
    char cstring[0];
    uint8_t uint8;
    uint16_t uint16;
    uint32_t uint32;
    int8_t int8;
    int16_t int16;
    int32_t int32;
  } value[];
} Tuple;

typedef struct DictionaryIterator {
  uint8_t tuples[MAX_FAKE_TUPLES][MAX_FAKE_TUPLE_BYTES];
  int count;
} DictionaryIterator;

Tuple *dict_find(const DictionaryIterator *iter, const uint32_t key);
DictionaryResult dict_write_uint8(DictionaryIterator *iter, const uint32_t key, const uint8_t value);
DictionaryResult dict_write_cstring(DictionaryIterator *iter, const uint32_t key, const char *cstring);

// Test helpers.
void fake_dict_clear(DictionaryIterator *iter);
void fake_dict_add_uint(DictionaryIterator *iter, uint32_t key, uint32_t value, uint16_t length);
void fake_dict_add_cstring(DictionaryIterator *iter, uint32_t key, const char *cstring);

// Generated from package.json's messageKeys (tools/message-keys.py).
extern uint32_t MESSAGE_KEY_COMMAND;
extern uint32_t MESSAGE_KEY_DEVICE_ID;
extern uint32_t MESSAGE_KEY_STREAM_ID;
extern uint32_t MESSAGE_KEY_INDEX;
extern uint32_t MESSAGE_KEY_COUNT;
extern uint32_t MESSAGE_KEY_LABEL;
extern uint32_t MESSAGE_KEY_STATE;
extern uint32_t MESSAGE_KEY_WANTED_LIVE;
extern uint32_t MESSAGE_KEY_STATUS;
