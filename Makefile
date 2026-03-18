CC ?= gcc
CFLAGS ?= -Wall -Wextra -Werror -std=c99
CPPFLAGS ?= -Iinclude
DEPFLAGS ?= -MMD -MP
LDFLAGS ?=

SRC = src/pieces.c src/board.c src/moves.c src/game.c src/main.c

BUILD_DIR = build
OBJ = $(patsubst src/%.c,$(BUILD_DIR)/%.o,$(SRC))
DEP = $(OBJ:.o=.d)

ifeq ($(OS),Windows_NT)
EXEEXT = .exe
RUN_EXE = $1
MKDIR_CMD = powershell -NoProfile -Command "New-Item -ItemType Directory -Force -Path '$@' | Out-Null"
RMDIR_CMD = powershell -NoProfile -Command "if (Test-Path '$(BUILD_DIR)') { Remove-Item -Recurse -Force '$(BUILD_DIR)' }"
else
EXEEXT =
RUN_EXE = ./$1
MKDIR_CMD = mkdir -p $@
RMDIR_CMD = rm -rf $(BUILD_DIR)
endif

TARGET = $(BUILD_DIR)/chess$(EXEEXT)

ASAN_BUILD_DIR = $(BUILD_DIR)/asan
ASAN_OBJ = $(patsubst src/%.c,$(ASAN_BUILD_DIR)/%.o,$(SRC))
ASAN_DEP = $(ASAN_OBJ:.o=.d)
ASAN_TARGET = $(BUILD_DIR)/chess_asan$(EXEEXT)
ASAN_CFLAGS = $(CFLAGS) -fsanitize=address,undefined -g
ASAN_LDFLAGS = $(LDFLAGS) -fsanitize=address,undefined

.PHONY: all asan clean

all: $(TARGET)

asan: $(ASAN_TARGET)

$(BUILD_DIR) $(ASAN_BUILD_DIR):
	$(MKDIR_CMD)

$(TARGET): $(OBJ) | $(BUILD_DIR)
	$(CC) $(CFLAGS) $(LDFLAGS) $(OBJ) -o $@

$(BUILD_DIR)/%.o: src/%.c | $(BUILD_DIR)
	$(CC) $(CPPFLAGS) $(DEPFLAGS) $(CFLAGS) -c $< -o $@

$(ASAN_TARGET): $(ASAN_OBJ) | $(BUILD_DIR)
	$(CC) $(ASAN_CFLAGS) $(ASAN_LDFLAGS) $(ASAN_OBJ) -o $@

$(ASAN_BUILD_DIR)/%.o: src/%.c | $(ASAN_BUILD_DIR)
	$(CC) $(CPPFLAGS) $(DEPFLAGS) $(ASAN_CFLAGS) -c $< -o $@

clean:
	$(RMDIR_CMD)

-include $(DEP) $(ASAN_DEP)
