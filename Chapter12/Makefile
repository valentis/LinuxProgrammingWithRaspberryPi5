CC = gcc
CFLAGS = -g -Wall

# 최상위 사용자 공간 C 소스 및 타겟
SRCS = gpio.c \
       helloworld.c \
       turnled.c

TARGETS = $(SRCS:.c=)

# 커널 모듈 서브 디렉터리 목록 (hello_modoule 철자 반영)
SUBDIRS = hello_modoule \
          gpio_module \
          gpiofunction_module \
          gpiotimer_module \
          gpioirq_module \
          gpiosignal_module

.PHONY: all clean $(SUBDIRS)

all: $(TARGETS) $(SUBDIRS)

# 최상위 사용자 공간 프로그램 빌드
$(TARGETS): %: %.c
	$(CC) $(CFLAGS) -o $@ $<

# 각 커널 모듈 서브 디렉터리 빌드
$(SUBDIRS):
	$(MAKE) -C $@

clean:
	$(RM) $(TARGETS) *.o core
	@for dir in $(SUBDIRS); do \
		$(MAKE) -C $$dir clean; \
	done
