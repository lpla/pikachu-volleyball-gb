# Build the cartridge offline with make all. Start with make unit for the C engine alone.
GBDK_HOME ?= $(HOME)/.cache/gbdk-2020/4.5.0/gbdk
REF ?= $(HOME)/pikachu-volleyball
SAMEBOY ?= $(HOME)/SameBoy
LCC := $(GBDK_HOME)/bin/lcc
GB_CFLAGS := -Isrc -Ibuild -Wf--opt-code-speed
HOST_CFLAGS := -std=c11 -O3 -Wall -Wextra -Isrc
EMU_CFLAGS := -std=gnu11 -O3 -Wall -Wextra -Isrc -I"$(SAMEBOY)/build/include"
EMU_LIB := "$(SAMEBOY)/build/lib/libsameboy.a" -lm

# Link order also determines code addresses in fixed ROM.
PARTS := main options match pages video sprites physics atlas sound predict objects link sky vectors front lighting
OBJS := $(addprefix build/,$(addsuffix .o,$(PARTS)))
NATIVE := fades.inc opening.h opening.inc opening.bin art.h art.inc audio.h audio.bin
ENGINE := src/physics.c src/physics.h src/player.inc src/remainders.h
HOST := $(ENGINE) src/round.h tests/record.h tests/host.c
OBSERVERS := tests/cartridge.h tests/record.h tests/keys.h src/probe.h src/physics.h
CHECK_DEPS := all build/host build/host-fast build/sameboy build/cable build/coast
.PHONY: all clean unit rally reference assets assets-check check capture music-check stress verify
all: build/PikaVolley.gb

build:
	mkdir -p build

# Optional source conversion. Only make assets writes native/.
assets: | build
	node tools/import.mjs "$(REF)" --update
assets-check: | build
	node tools/import.mjs "$(REF)" --check
$(addprefix build/,$(NATIVE)): build/%: native/% | build
	cp "$<" "$@"

# Compute trajectories even in an offline build. Keep the two outputs compatible with GNU
# Make 3.81 on macOS.
build/flight.bin: tools/flight.mjs tools/layout.mjs | build
	node tools/flight.mjs
build/shots.bin: build/flight.bin
	@test -s $@ || node tools/flight.mjs

# Keep the large generated tables separate from their declarations.
build/physics.o: src/physics.h src/player.inc src/remainders.h
build/atlas.o: build/art.h build/art.inc
build/video.o build/sprites.o: build/art.h src/video.h
build/video.o: src/beach.h
build/sprites.o build/sound.o: src/physics.h
build/front.o build/pages.o build/options.o build/video.o: src/language.h build/opening.h
build/front.o: build/opening.inc
build/lighting.o: build/fades.inc
build/sound.o: build/audio.h
build/match.o: src/round.h
build/main.o build/match.o build/options.o build/front.o build/link.o: src/game.h src/physics.h
build/main.o build/match.o build/options.o build/front.o: src/probe.h src/front.h src/sound.h
build/match.o build/options.o build/front.o: src/timing.h src/link.h
build/match.o build/options.o build/lighting.o build/front.o: src/video.h
build/pages.o: src/front.h
build/match.o build/video.o build/sky.o build/front.o: src/sky.h
build/link.o: src/link.h

build/%.o: src/%.s | build
	$(LCC) -c -o $@ $<
build/%.o: src/%.c | build
	$(LCC) $(GB_CFLAGS) -c -o $@ $<

# Dual-mode DMG/CGB (-yc), MBC5 without battery (0x19), 128 banks.
build/base.gb: $(OBJS)
	$(LCC) -Wm-yc -Wm-yn"PIKAVOLLEY" -Wl-yt0x19 -Wl-yo128 -Wl-m -Wl-j -o $@ $(OBJS)
build/PikaVolley.gb: build/base.gb build/shots.bin build/flight.bin build/audio.bin build/opening.bin tools/layout.mjs tools/pack.mjs
	node tools/pack.mjs

# Desktop examples and reference tests.
build/rules: tests/rules.c $(ENGINE) src/round.h src/beach.h src/timing.h | build
	$(CC) $(HOST_CFLAGS) -o $@ tests/rules.c src/physics.c
build/rally: examples/rally.c $(ENGINE) src/round.h | build
	$(CC) $(HOST_CFLAGS) -o $@ examples/rally.c src/physics.c
build/coast: tests/coast.c src/beach.h | build
	$(CC) $(HOST_CFLAGS) -o $@ tests/coast.c
build/host: $(HOST) | build
	$(CC) $(HOST_CFLAGS) -o $@ tests/host.c src/physics.c
# Keep the oracle scalar. Only the implementation under test reads the tables.
build/shots-test: tests/shots.c tests/lookup.c $(ENGINE) | build
	$(CC) $(HOST_CFLAGS) -o $@ tests/shots.c tests/lookup.c src/physics.c
build/shot-rom: tests/shot_rom.c $(ENGINE) | build
	$(CC) $(EMU_CFLAGS) -o $@ tests/shot_rom.c src/physics.c $(EMU_LIB)
build/host-fast: $(HOST) tests/lookup.c | build
	$(CC) $(HOST_CFLAGS) -DSIM_TABLES -o $@ tests/host.c src/physics.c tests/lookup.c
rally: build/rally
	build/rally
unit: build/rules
	build/rules
reference: unit build/host build/host-fast build/flight.bin build/shots.bin build/coast
	node tests/tools.mjs
	node tests/coast.mjs "$(REF)"
	node tests/oracle.mjs "$(REF)"

# Run the final ROM. The optional capture target records the same runs.
build/sameboy: tests/sameboy.c $(OBSERVERS) build/art.h build/opening.h build/opening.inc | build
	$(CC) $(EMU_CFLAGS) -Ibuild -o $@ tests/sameboy.c $(EMU_LIB)
build/cable: tests/cable.c $(OBSERVERS) src/link.h | build
	$(CC) $(EMU_CFLAGS) -o $@ tests/cable.c $(EMU_LIB)
check capture: $(CHECK_DEPS) unit
	node tests/tools.mjs
	node tests/coast.mjs "$(REF)"
	node tests/check.mjs "$(REF)" "$(SAMEBOY)" $(TEST_FLAGS) $(if $(filter capture,$@),--capture)
	$(if $(filter capture,$@),node tools/capture.mjs)

stress: all build/sameboy build/shots-test build/shot-rom
	build/shots-test
	build/shot-rom
	node tests/check.mjs "$(REF)" "$(SAMEBOY)" --stress

music-check: all build/sameboy
	@set -e; for model in dmg cgb; do \
		build/sameboy build/PikaVolley.gb build/base.noi "$(SAMEBOY)/build/bin/BootROMs/$${model}_boot.bin" \
			$$model 5 5150 build/music-$$model 0; \
		python3 tests/music.py "$(REF)" build/music-$$model.pcm $$model >build/music-$$model.json; \
		cat build/music-$$model.json; \
	done

# Check the code and asset formats without fetching the reference project.
verify: all unit
	node tests/tools.mjs

clean:
	rm -rf build
