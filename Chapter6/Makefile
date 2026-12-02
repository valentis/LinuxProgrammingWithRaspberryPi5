.PHONY: all clean

CC = gcc
CFLAGS = -g -Wall
LDFLAGS = -pthread

SRCS = $(wildcard *.c)
TARGETS = $(SRCS:.c=)

all: $(TARGETS)

$(TARGETS): %: %.c
	$(CC) $(CFLAGS) -o $@ $< $(LDFLAGS)

clean:
	$(RM) $(TARGETS) *.o core
