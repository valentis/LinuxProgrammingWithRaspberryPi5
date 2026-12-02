DARKNET_INC_DIR = /home/pi/darknet/include
DARKNET_LIB_DIR = /home/pi/darknet/build

CXX = g++
CXXFLAGS = -g -Wall `pkg-config --cflags opencv4` -I$(DARKNET_INC_DIR)
LDFLAGS = `pkg-config --libs opencv4` -L$(DARKNET_LIB_DIR) -ldarknet -Wl,-rpath,$(DARKNET_LIB_DIR)

QMAKE = qmake
QMAKE_FLAGS = "QMAKE_CXXFLAGS+=-Wall"

SRCS = hellodarknet.cpp
TARGETS = $(SRCS:.cpp=)

SUBDIRS = HatCamera \
          YoloQtApp

.PHONY: all clean $(SUBDIRS)

all: $(TARGETS) $(SUBDIRS)

# 최상위 OpenCV/Darknet 예제 빌드
$(TARGETS): %: %.cpp
	$(CXX) $(CXXFLAGS) -o $@ $< $(LDFLAGS)

# Qt 서브 프로젝트 빌드
$(SUBDIRS):
	cd $@ && $(QMAKE) -makefile $(QMAKE_FLAGS) && $(MAKE)

clean:
	$(RM) $(TARGETS) *.o core
	@for dir in $(SUBDIRS); do \
		if [ -f $$dir/Makefile ]; then \
			$(MAKE) -C $$dir distclean; \
		fi; \
	done
