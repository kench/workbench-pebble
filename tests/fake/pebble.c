#include "pebble.h"

#include <assert.h>
#include <string.h>

static Tuple *add(DictionaryIterator *iter, uint32_t key, TupleType type, uint16_t length) {
  assert(iter->count < MAX_FAKE_TUPLES);
  assert(sizeof(Tuple) + length <= MAX_FAKE_TUPLE_BYTES);
  Tuple *tuple = (Tuple *)iter->tuples[iter->count++];
  tuple->key = key;
  tuple->type = type;
  tuple->length = length;
  return tuple;
}

void fake_dict_clear(DictionaryIterator *iter) {
  memset(iter, 0, sizeof(*iter));
}

void fake_dict_add_uint(DictionaryIterator *iter, uint32_t key, uint32_t value, uint16_t length) {
  Tuple *tuple = add(iter, key, TUPLE_UINT, length);
  switch (length) {
    case 1: tuple->value->uint8 = (uint8_t)value; break;
    case 2: tuple->value->uint16 = (uint16_t)value; break;
    default: tuple->value->uint32 = value; break;
  }
}

void fake_dict_add_cstring(DictionaryIterator *iter, uint32_t key, const char *cstring) {
  uint16_t length = (uint16_t)(strlen(cstring) + 1);
  Tuple *tuple = add(iter, key, TUPLE_CSTRING, length);
  memcpy(tuple->value->cstring, cstring, length);
}

Tuple *dict_find(const DictionaryIterator *iter, const uint32_t key) {
  for (int i = 0; i < iter->count; i++) {
    Tuple *tuple = (Tuple *)iter->tuples[i];
    if (tuple->key == key) return tuple;
  }
  return NULL;
}

DictionaryResult dict_write_uint8(DictionaryIterator *iter, const uint32_t key, const uint8_t value) {
  fake_dict_add_uint(iter, key, value, 1);
  return DICT_OK;
}

DictionaryResult dict_write_cstring(DictionaryIterator *iter, const uint32_t key, const char *cstring) {
  fake_dict_add_cstring(iter, key, cstring);
  return DICT_OK;
}
