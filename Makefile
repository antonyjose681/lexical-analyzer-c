CC      ?= gcc
CFLAGS  ?= -std=c11 -Wall -Wextra -Wpedantic -Werror -O2
CPPFLAGS = -Iinclude
LDFLAGS ?=

BUILD_DIR = build
TARGET    = $(BUILD_DIR)/lexer
TEST_BIN  = $(BUILD_DIR)/test_lexer
ASAN_BIN  = $(BUILD_DIR)/test_lexer_asan
ASAN_CLI  = $(BUILD_DIR)/lexer_asan

CORE_SRC  = src/lexical.c
CLI_SRC   = src/main.c
TEST_SRC  = tests/test_lexer.c

.PHONY: all debug test sanitize run clean

all: $(TARGET)

$(BUILD_DIR):
	mkdir -p $(BUILD_DIR)

$(TARGET): $(CORE_SRC) $(CLI_SRC) include/lexical.h | $(BUILD_DIR)
	$(CC) $(CPPFLAGS) $(CFLAGS) $(CORE_SRC) $(CLI_SRC) -o $@ $(LDFLAGS)

debug: CFLAGS = -std=c11 -Wall -Wextra -Wpedantic -Werror -g -O0
debug: clean $(TARGET)

$(TEST_BIN): $(CORE_SRC) $(TEST_SRC) include/lexical.h | $(BUILD_DIR)
	$(CC) $(CPPFLAGS) $(CFLAGS) $(CORE_SRC) $(TEST_SRC) -o $@ $(LDFLAGS)

test: $(TEST_BIN)
	./$(TEST_BIN)

sanitize: | $(BUILD_DIR)
	$(CC) $(CPPFLAGS) -std=c11 -Wall -Wextra -Wpedantic -Werror -g -O1 -fsanitize=address,undefined $(CORE_SRC) $(TEST_SRC) -o $(ASAN_BIN)
	./$(ASAN_BIN)
	$(CC) $(CPPFLAGS) -std=c11 -Wall -Wextra -Wpedantic -Werror -g -O1 -fsanitize=address,undefined $(CORE_SRC) $(CLI_SRC) -o $(ASAN_CLI)
	./$(ASAN_CLI) --summary examples/tables.c > /dev/null
	./$(ASAN_CLI) --format json examples/sample_valid.c > /dev/null

run: $(TARGET)
	./$(TARGET) --summary examples/tables.c

clean:
	rm -rf $(BUILD_DIR)
