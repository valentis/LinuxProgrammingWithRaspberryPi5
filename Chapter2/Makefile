# makefile
.SUFFIXES : .c .o

SRCS = main.c print.c input.c
OBJECTS = $(SRCS:.c=.o)

CFLAGS = -g -ggdb -Wall
TARGET = test
SUBDIRS = foo bar

all: $(TARGET) subdirs

$(TARGET) : $(OBJECTS)
	$(CC) -o $@ $(OBJECTS)

$(OBJECTS): %.o: %.c common.h

subdirs:
	@for dir in $(SUBDIRS); do \
		$(MAKE) -C $$dir; \
	done

clean:
	$(RM) $(OBJECTS) $(TARGET) core
	@for dir in $(SUBDIRS); do \
		$(MAKE) -C $$dir clean; \
	done

.PHONY: all subdirs clean
