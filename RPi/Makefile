CC = gcc
CXX = g++


CFLAGS = -g -Wall -I/usr/include/libdrm `pkg-config --cflags opencv4`
CXXFLAGS = -g -Wall -I/usr/include/libdrm `pkg-config --cflags opencv4`

C_LDFLAGS = -lwiringPi -lasound -ldrm -lgbm -lEGL -lGLESv2 -lGL -lpthread -lm
CXX_LDFLAGS = `pkg-config --libs opencv4`

QMAKE = qmake
QMAKE_FLAGS = "QMAKE_CXXFLAGS+=-Wall"

C_SRCS = rpi4.c \
         rpi5.c \
         rpi6.c \
         rpi7.c \
         rpi9.c

C_TARGETS = $(C_SRCS:.c=)
SUBDIRS = withPi

.PHONY: all clean $(SUBDIRS)

all: $(C_TARGETS) $(SUBDIRS)

# 보조 모듈 오브젝트 빌드
opencv_facedetect.o: opencv_facedetect.cpp
	$(CXX) $(CXXFLAGS) -c $< -o $@

# rpi7: bmpCapture.c와 함께 빌드
rpi7: rpi7.c bmpCapture.c bmpHeader.h
	$(CC) $(CFLAGS) -o $@ rpi7.c bmpCapture.c $(C_LDFLAGS)

# rpi9: C++ OpenCV 모듈(opencv_facedetect.o)과 함께 g++로 링크
rpi9.o: rpi9.c
	$(CC) $(CFLAGS) -c $< -o $@

# 최종 링크만 C++ 표준 라이브러리 및 OpenCV 포함을 위해 g++ 사용
rpi9: rpi9.o opencv_facedetect.o
	$(CXX) $(CXXFLAGS) -o $@ rpi9.o opencv_facedetect.o $(C_LDFLAGS) $(CXX_LDFLAGS)

# 나머지 단일 C 예제 빌드
$(filter-out rpi7 rpi9,$(C_TARGETS)): %: %.c
	$(CC) $(CFLAGS) -o $@ $< $(C_LDFLAGS)

# withPi Qt 프로젝트 빌드
$(SUBDIRS):
	cd $@ && $(QMAKE) -makefile $(QMAKE_FLAGS) && $(MAKE)

clean:
	$(RM) $(C_TARGETS) *.o core
	@for dir in $(SUBDIRS); do \
		if [ -f $$dir/Makefile ]; then \
			$(MAKE) -C $$dir distclean; \
		fi; \
	done
