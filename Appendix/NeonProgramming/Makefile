# makefile
.SUFFIXES : .c .o

OBJECTS = bmpHeader.o \
          bmpViewer.o \
          calculation.o \
          colorsepia.o \
          helloneon.o \
          neonconvert.o \
          v4l2_framebuffer_neon.o \
          v4l2_framebuffer_filter.o 

SRCS = $(OBJECTS:.o=.c)

CC = gcc
CFLAGS = -O2 -march=armv8-a -mtune=cortex-a72 
LDFLAGS = 
TARGET = $(OBJECTS:.o=)

all: calculation colorsepia helloneon neonconvert \
     v4l2_framebuffer_neon v4l2_framebuffer_filter 

SRCS = $(OBJECTS:.o=.c)

colorconvert : $(TARGET:=.c) bmpHeader.c
	$(CC) -o $@ $@.c bmpHeader.c

neonconvert : $(TARGET:=.c) bmpHeader.c
	$(CC) -o $@ $@.c bmpHeader.c $(CFLAGS)

colorsepia : $(TARGET:=.c) bmpHeader.c
	$(CC) -o $@ $@.c bmpHeader.c

neonsepia : $(TARGET:=.c) bmpHeader.c
	$(CC) -o $@ $@.c bmpHeader.c $(CFLAGS)

clean :
	$(RM) $(OBJECTS) $(TARGET) core

.PHONY: $(TOPTARGETS) $(SUBDIRS) $(CLEANDIRS)
