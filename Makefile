# Cat War - Makefile (MinGW-w64 + raylib)
CC      := gcc
CFLAGS  := -Ilib/raylib/include -Wall -Wextra -std=c99
LDFLAGS := -Llib/raylib/lib -lraylib -lopengl32 -lgdi32 -lwinmm -lm

SRC    := $(wildcard src/*.c)
OBJ    := $(SRC:.c=.o)
TARGET := catwar.exe

all: $(TARGET)

$(TARGET): $(OBJ)
	$(CC) -o $@ $^ $(LDFLAGS)

%.o: %.c
	$(CC) $(CFLAGS) -c $< -o $@

clean:
	-rm -f src/*.o $(TARGET)

.PHONY: all clean