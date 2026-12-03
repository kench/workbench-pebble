# Unit tests and coverage for the watch app's logic, on the computer (no SDK needed).
#
#   make test       build and run the tests
#   make coverage   the same with gcov, failing below 90% of streams.c's lines
#
# The watch app itself builds with `pebble build`.

TEST_DIR := build-test
CFLAGS := -std=c11 -Wall -Wextra -Werror -g -O0 -Itests/fake --coverage
SOURCES := src/c/streams.c tests/fake/pebble.c tests/test_streams.c $(TEST_DIR)/message_keys.c
MIN_COVERAGE := 90

.PHONY: test coverage clean

$(TEST_DIR)/message_keys.c: package.json tools/message-keys.py
	mkdir -p $(TEST_DIR)
	python3 tools/message-keys.py package.json > $@

$(TEST_DIR)/test_streams: $(SOURCES) src/c/streams.h tests/fake/pebble.h
	$(CC) $(CFLAGS) -o $@ $(SOURCES)

test: $(TEST_DIR)/test_streams
	find $(TEST_DIR) -name '*.gcda' -delete
	./$(TEST_DIR)/test_streams

# main.c is left out: it's the windows and menu, which need the watch and are covered by the
# emulator smoke test (tools/smoke-test.sh). The fake and the tests aren't app code.
coverage: test
	uvx gcovr --root . --filter src/c/streams.c --object-directory $(TEST_DIR) \
	  --txt --fail-under-line $(MIN_COVERAGE)

clean:
	rm -rf $(TEST_DIR)
