.PHONY: all clean qt

CC = gcc
CFLAGS = -g -Wall
LDFLAGS = -lasound -lm
QMAKE = qmake

# 단독 실행 파일로 빌드할 단일 소스 목록
SINGLE_SRCS = alsapcm.c \
              fbdraw.c \
              fbdraw_mmap.c \
              fbinfo.c \
              ledmatrix.c \
              v4l2_framebuffer.c \
              v4l2_info.c \
              wavPlayer.c \
              wavRecorder.c

SINGLE_TARGETS = $(SINGLE_SRCS:.c=)

# bmpHeader.c를 함께 링크해야 하는 다중 소스 타겟
BMP_TARGETS = bmpCapture bmpViewer

ALL_TARGETS = $(SINGLE_TARGETS) $(BMP_TARGETS)

all: $(ALL_TARGETS) qt

# 단일 소스 빌드 규칙
$(SINGLE_TARGETS): %: %.c
	$(CC) $(CFLAGS) -o $@ $< $(LDFLAGS)

# bmpHeader.c 의존성 포함 빌드 규칙
bmpCapture: bmpCapture.c bmpHeader.c bmpHeader.h
	$(CC) $(CFLAGS) -o $@ bmpCapture.c bmpHeader.c $(LDFLAGS)

bmpViewer: bmpViewer.c bmpHeader.c bmpHeader.h
	$(CC) $(CFLAGS) -o $@ bmpViewer.c bmpHeader.c $(LDFLAGS)

# QtImageViewer 서브 프로젝트 빌드
qt:
	cd QtImageViewer && $(QMAKE) -makefile && $(MAKE)

clean:
	$(RM) $(ALL_TARGETS) *.o core
	@if [ -f QtImageViewer/Makefile ]; then \
		$(MAKE) -C QtImageViewer distclean; \
	fi
