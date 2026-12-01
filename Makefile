CC = gcc
CFLAGS = -std=c11 -Wall -Wextra -Wpedantic -O2

# gcc on Windows (MinGW/MSYS2) names the output scheduler_engine.exe.
ifeq ($(OS),Windows_NT)
    EXE = .exe
endif
TARGET = scheduler_engine$(EXE)

.PHONY: all clean

all: $(TARGET)

$(TARGET): engine.c
	$(CC) $(CFLAGS) engine.c -o $(TARGET)

clean:
	rm -f $(TARGET)