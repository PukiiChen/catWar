# Cat War - Makefile (MinGW-w64 + raylib)
CC      := gcc
# -MMD -MP：自動產生標頭檔依賴（.d），修改 .h 會正確觸發重新編譯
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

# 標頭檔依賴：修改 .h 會自動重建#include 的 .o
-include $(DEPS)

# clean：Windows 環境使用 del（前綴 - 忽略錯誤）
clean:
	-del /Q src\*.o src\*.d $(TARGET) 2>nul

.PHONY: all clean