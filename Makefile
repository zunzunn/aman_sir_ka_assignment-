CC := gcc
CFLAGS := -std=c11 -Wall -Wextra -Werror -Iinclude

TARGET := music_player
TEST_TARGET := test_playlist
TUI_TARGET := ring
TUI_TEST_TARGET := test_ui

ifeq ($(OS),Windows_NT)
TERM_SRC := src/term_win.c
else
TERM_SRC := src/term_posix.c
endif

TUI_SRC := src/playlist.c src/tui_main.c src/ui.c src/ui_view.c src/frame.c src/theme.c $(TERM_SRC)
TUI_DEPS := include/playlist.h include/term.h include/frame.h include/theme.h include/ui.h

.PHONY: all run test tui run-tui test-ui asan-tui clean

all: $(TARGET)

$(TARGET): src/playlist.c src/main.c include/playlist.h
	$(CC) $(CFLAGS) src/playlist.c src/main.c -o $(TARGET)

$(TEST_TARGET): src/playlist.c tests/test_playlist.c include/playlist.h
	$(CC) $(CFLAGS) src/playlist.c tests/test_playlist.c -o $(TEST_TARGET)

$(TUI_TARGET): $(TUI_SRC) $(TUI_DEPS)
	$(CC) $(CFLAGS) $(TUI_SRC) -o $(TUI_TARGET)

$(TUI_TEST_TARGET): src/playlist.c src/ui.c src/ui_view.c src/frame.c src/theme.c tests/test_ui.c $(TUI_DEPS)
	$(CC) $(CFLAGS) src/playlist.c src/ui.c src/ui_view.c src/frame.c src/theme.c tests/test_ui.c -o $(TUI_TEST_TARGET)

run: $(TARGET)
	./$(TARGET)

test: $(TEST_TARGET)
	./$(TEST_TARGET)

tui: $(TUI_TARGET)

run-tui: $(TUI_TARGET)
	./$(TUI_TARGET) --sample

test-ui: $(TUI_TEST_TARGET)
	./$(TUI_TEST_TARGET)

asan-tui: $(TUI_SRC) $(TUI_DEPS)
	$(CC) $(CFLAGS) -fsanitize=address,undefined -g $(TUI_SRC) -o $(TUI_TARGET)

clean:
	rm -f $(TARGET) $(TEST_TARGET) $(TUI_TARGET) ring.exe $(TUI_TEST_TARGET) test_ui.exe music_player.exe test_playlist.exe
