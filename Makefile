# Cat War - Makefile (MinGW-w64 + raylib)
CC      := gcc
CFLAGS  := -Ilib/raylib/include -Wall -Wextra -std=c99 -MMD -MP
LDFLAGS := -Llib/raylib/lib -lraylib -lopengl32 -lgdi32 -lwinmm -lm

SRC    := $(wildcard src/*.c)
OBJ    := $(SRC:.c=.o)
DEP    := $(OBJ:.o=.d)
TARGET := catwar.exe

all: $(TARGET)

$(TARGET): $(OBJ)
	$(CC) -o $@ $^ $(LDFLAGS)

%.o: %.c
	$(CC) $(CFLAGS) -c $< -o $@

# 標頭檔依賴追蹤：改了 .h 會自動重編相依的 .c
-include $(DEP)

# clean：Windows 用 del，其他環境用 rm
ifeq ($(OS),Windows_NT)
CLEAN := -del /Q src\\*.o src\\*.d $(TARGET) 2>NUL
else
CLEAN := -rm -f src/*.o src/*.d $(TARGET)
endif

clean:
	$(CLEAN)

.PHONY: all clean