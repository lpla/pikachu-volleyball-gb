GBDK_HOME ?= $(HOME)/.cache/gbdk-2020/4.5.0/gbdk
REF ?= $(HOME)/pikachu-volleyball
SAMEBOY ?= $(HOME)/SameBoy
LCC := $(GBDK_HOME)/bin/lcc
CFLAGS := -Isrc -Ibuild -Wf--opt-code-speed
PARTS := main video physics atlas sound predict objects link sky vectors front lighting
OBJS := $(addprefix build/,$(addsuffix .o,$(PARTS)))
.PHONY: all clean check reference assets capture
all: build/PikaVolley.gb

build:
	mkdir -p build
build/flight.bin: tools/flight.mjs | build
	node $<
# Default build is offline and uses the frozen cartridge resources.
# Use "make assets" to regenerate them from the supplied upstream atlas/audio.
assets: | build
	node tools/art.mjs "$(REF)"
	node tools/audio.mjs "$(REF)"
	cp build/fades.inc build/opening.h build/opening.inc build/opening.bin build/art.h build/art.inc build/audio.h build/audio.bin native/
build/fades.inc build/opening.h build/opening.inc build/opening.bin build/art.h build/art.inc build/audio.h build/audio.bin: build/%: native/% | build
	cp "$<" "$@"
build/lighting.o: build/fades.inc
build/front.o: build/opening.h build/opening.inc src/front.h
build/main.o: src/front.h
build/atlas.o build/video.o: build/art.h build/art.inc
build/video.o build/main.o build/sky.o build/front.o: src/sky.h
build/physics.o build/host build/host-fast: src/player.inc
build/sound.o: build/audio.h
build/%.o: src/%.s | build
	$(LCC) -c -o $@ $<
build/main.o build/video.o: src/video.h
build/main.o build/video.o build/physics.o build/sound.o build/front.o: src/physics.h
build/main.o build/sound.o build/front.o: src/sound.h
build/main.o build/link.o build/front.o: src/link.h
build/%.o: src/%.c | build
	$(LCC) $(CFLAGS) -c -o $@ $<
build/base.gb: $(OBJS)
	$(LCC) -Wm-yc -Wm-yn"PIKAVOLLEY" -Wl-yt0x19 -Wl-yo128 -Wl-m -Wl-j -o $@ $(OBJS)
build/shots.bin: build/flight.bin
	@test -s $@ || node tools/flight.mjs
build/PikaVolley.gb: build/shots.bin build/base.gb build/flight.bin build/audio.bin build/opening.bin tools/pack.mjs
	node tools/pack.mjs
build/host build/host-fast: tests/host.c tests/record.h src/physics.c src/physics.h | build
	$(CC) -std=c11 -O3 -Wall -Wextra -Isrc $(if $(findstring fast,$@),-DSIM_TABLES) -o $@ tests/host.c src/physics.c
reference: build/host build/host-fast build/flight.bin build/shots.bin
	node tests/oracle.mjs "$(REF)"
clean:
	rm -rf build

build/sameboy: tests/sameboy.c tests/record.h src/physics.h | build
	$(CC) -std=gnu11 -O3 -Wall -Wextra -Isrc -I"$(SAMEBOY)/build/include" -o $@ tests/sameboy.c "$(SAMEBOY)/build/lib/libsameboy.a" -lm
build/cable: tests/cable.c tests/record.h src/physics.h | build
	$(CC) -std=gnu11 -O3 -Wall -Wextra -Isrc -I"$(SAMEBOY)/build/include" -o $@ tests/cable.c "$(SAMEBOY)/build/lib/libsameboy.a" -lm
check: all build/host build/host-fast build/sameboy build/cable
	node tests/check.mjs "$(REF)" "$(SAMEBOY)" $(TEST_FLAGS)
capture: all build/host build/host-fast build/sameboy build/cable
	node tests/check.mjs "$(REF)" "$(SAMEBOY)" --capture
	node tools/capture.mjs

.PHONY: music-check
music-check: all build/sameboy
	build/sameboy build/PikaVolley.gb build/base.noi "$(SAMEBOY)/build/bin/BootROMs/dmg_boot.bin" dmg 5 520 build/music 505
	python3 tests/music.py "$(REF)" build/music.pcm >build/music.json
	cat build/music.json
