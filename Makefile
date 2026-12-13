# Cat War - Makefile (MinGW-w64 + raylib)
CC      := gcc
# -MMD -MP：自動產生 .d 依賴檔，修改 .h 可正確觸發相依 .c 重新編譯
CFLAGS  := -Ilib/raylib/include -Wall -Wextra -std=c99 -MMD -MP
LDFLAGS := -Llib/raylib/lib -lraylib -lopengl32 -lgdi32 -lwinmm -lm

SRC    := $(wildcard src/*.c)
OBJ    := $(SRC:.c=.o)
DEPS   := $(OBJ:.o=.d)
TARGET := catwar.exe

all: $(TARGET)

$(TARGET): $(OBJ)
	$(CC) -o $@ $^ $(LDFLAGS)

%.o: %.c
	$(CC) $(CFLAGS) -c $< -o $@

# 標頭檔依賴追蹤：.h 變動時自動重新編譯相依的 .c
-include $(DEPS)

# clean：Windows 用 del，其他環境用 rm
ifeq ($(OS),Windows_NT)
CLEAN := -del /Q src\*.o src\*.d $(TARGET) 2>NUL
else
CLEAN := -rm -f src/*.o src/*.d $(TARGET)
endif

clean:
	$(CLEAN)

.PHONY: all clean
