SDK ?= ../opus-sdk/plugin-kit
FLAGS = -std=c11 -Wall -Wextra -Werror -Icore -I$(SDK)/sdk -I$(HXC)
SOURCES = core/tracker.c plugin/probe.c desktop/test.c
TOOL = python3 $(SDK)/plugin_tool.py

.PHONY: test sanitize probe example

test: | build
	$(CC) $(FLAGS) -O2 $(SOURCES) -o build/test
	./build/test

sanitize: | build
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

probe: | build
	mkdir -p build/icy.tracker
	cp plugin/manifest.txt plugin/probe.c core/tracker.[ch] build/icy.tracker/
	install -m644 $(HXC)/hxcmod.h $(HXC)/hxcmod.inc build/icy.tracker/
	$(TOOL) build build/icy.tracker --out build/tracker.opmod
	$(TOOL) show build/tracker.opmod
