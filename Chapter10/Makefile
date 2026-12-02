QMAKE = qmake
QMAKE_FLAGS = "QMAKE_CXXFLAGS+=-Wall"

SUBDIRS = button \
          calculator \
          checkbox \
          combobox \
          customwidget \
          dial \
          helloworld \
          layout \
          lcdnumber \
          lineedit \
          messagebox \
          paint \
          pong \
          progressbar \
          radiobutton \
          slider \
          spinbox \
          textbrowser \
          timer \
          timerevent \
          v4l2qt

.PHONY: all clean $(SUBDIRS)

all: $(SUBDIRS)

$(SUBDIRS):
	cd $@ && $(QMAKE) -makefile $(QMAKE_FLAGS) && $(MAKE)

clean:
	@for dir in $(SUBDIRS); do \
		if [ -f $$dir/Makefile ]; then \
			$(MAKE) -C $$dir distclean; \
		fi; \
	done
