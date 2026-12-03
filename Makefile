CC := gcc
CFLAGS := -std=c11 -Wall -Wextra -Werror -Iinclude

TARGET := music_player
TEST_TARGET := test_playlist

.PHONY: all run test clean

all: $(TARGET)

$(TARGET): src/playlist.c src/main.c include/playlist.h
	$(CC) $(CFLAGS) src/playlist.c src/main.c -o $(TARGET)

$(TEST_TARGET): src/playlist.c tests/test_playlist.c include/playlist.h
	$(CC) $(CFLAGS) src/playlist.c tests/test_playlist.c -o $(TEST_TARGET)

run: $(TARGET)
	./$(TARGET)

test: $(TEST_TARGET)
	./$(TEST_TARGET)

clean:
	rm -f $(TARGET) $(TEST_TARGET)
