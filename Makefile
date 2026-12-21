SDK ?= ../opus-sdk/plugin-kit
FLAGS = -std=c11 -Wall -Wextra -Werror -Icore -Ibuild -I$(SDK)/sdk -I$(HXC)
SOURCES = core/tracker.c core/editor.c core/screen.c plugin/probe.c plugin/storage.c desktop/test.c desktop/display.c desktop/flash.c
TOOL = python3 $(SDK)/plugin_tool.py

.PHONY: test sanitize probe example

test: build/grid.h
	$(CC) $(FLAGS) -O2 $(SOURCES) -o build/test
	./build/test

sanitize: build/grid.h
	$(CC) $(FLAGS) -g -O1 -fsanitize=address,undefined -fno-sanitize-recover=all $(SOURCES) -o build/sanitize
	./build/sanitize

.PHONY: preview
preview: | build
	$(CC) $(FLAGS) core/tracker.c desktop/preview.c -o build/preview
	./build/preview

build:
	mkdir -p $@

example: | build
	$(TOOL) build $(SDK)/examples/opus.bitcrush --out build/bitcrush.opmod
	$(TOOL) show build/bitcrush.opmod

build/grid.h: plugin/grid.svg | build
	$(file >$@,static const char svg[] = "$(strip $(file <$<))";)

probe: build/grid.h
	$(TOOL) svg plugin/grid.svg
	mkdir -p build/icy.tracker
	cp plugin/manifest.txt plugin/*.[ch] core/*.[ch] build/grid.h build/icy.tracker/
	install -m644 $(HXC)/hxcmod.h $(HXC)/hxcmod.inc build/icy.tracker/
	$(TOOL) build build/icy.tracker --out build/tracker.opmod
	$(TOOL) show build/tracker.opmod
