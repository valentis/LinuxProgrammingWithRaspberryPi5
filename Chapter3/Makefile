# makefile
CC = gcc
CFLAGS = -Wall -g
LDFLAGS = -lwiringPi

SRCS = gpioled.c \
       wiringled.c \
       pwmled.c \
       wiringswitch.c \
       wiringmusic.c \
       wiringlight.c \
       wiringmotor.c \
       wiringfnd.c \
       pressure.c \
       temperature.c \
       accelerometer.c

TARGETS = $(SRCS:.c=)

.PHONY: all clean

all: $(TARGETS)

# gpioled는 wiringPi 라이브러리 없이 단독 컴파일
gpioled: gpioled.c
	$(CC) $(CFLAGS) -o $@ $<

# 나머지 모든 .c 파일은 wiringPi 라이브러리를 링크하여 실행 파일로 컴파일
%: %.c
	$(CC) $(CFLAGS) -o $@ $< $(LDFLAGS)

clean:
	$(RM) *.o $(TARGETS) core
