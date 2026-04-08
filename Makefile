CC = gcc

# Automatically determine the correct ncurses include paths
CFLAGS = -Wall -Wextra -g $(shell ncursesw6-config --cflags)

# Link ncurses (UI), pthread (Multithreading), and ws2_32 (Windows Sockets)
LIBS = $(shell ncursesw6-config --libs) -lpthread -lws2_32

SRCS = main.c \
       server.c \
       client.c \
       network_protocol.c \
       utils/game_base.c \
       utils/ui_helpers.c \
       games/snake_game.c \
       games/pacman_game.c \
       games/typing_game.c

TARGET = multiplayer_games.exe

all: $(TARGET)

$(TARGET): $(SRCS)
	$(CC) $(CFLAGS) $(SRCS) -o $(TARGET) $(LIBS)

clean:
	rm -f $(TARGET)