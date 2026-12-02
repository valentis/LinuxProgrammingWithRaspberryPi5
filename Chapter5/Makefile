.SUFFIXES : .c .o

OBJECTS = condition_variable.o \
	  fifo_client.o \
	  fifo_server.o \
	  fork.o \
	  handleSignal.o \
	  joystick.o \
	  limit.o \
	  loop.o \
	  msg_client.o \
	  msg_server.o \
	  pipe.o \
	  popen.o \
	  posix_msg_client.o \
	  posix_msg_server.o \
	  posix_sem.o \
	  sem.o \
	  shm.o \
	  spawn.o \
	  system.o \
	  thread.o \
	  thread_attr.o \
	  thread_mutex.o \
	  vfork.o

SRCS = $(OBJECTS:.o=.c)

CC = gcc
CFLAGS = -g -Wall
LDFLAGS = -pthread -lrt
TARGET = $(OBJECTS:.o=)

all : $(TARGET)

$(TARGET) : % : %.c
	$(CC) $(CFLAGS) -o $@ $< $(LDFLAGS)

clean :
	$(RM) $(OBJECTS) $(TARGET) core
