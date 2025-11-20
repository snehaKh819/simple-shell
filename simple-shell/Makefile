CC = gcc
CFLAGS = -std=gnu11 -Wall -Wextra -g
TARGET = bin/shell
SOURCES = src/main.c src/parser.c src/builtins.c src/exec.c src/jobs.c src/signals.c
LIBS = -lreadline

all: $(TARGET)

$(TARGET): $(SOURCES)
	mkdir -p bin
	$(CC) $(CFLAGS) -o $(TARGET) $(SOURCES) $(LIBS)

clean:
	rm -rf bin

.PHONY: all clean