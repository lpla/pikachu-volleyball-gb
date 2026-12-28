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
PARTS := main options match pages video sprites physics atlas sound score predict objects link sky vectors front lighting modes fonts scenery
OBJS := $(addprefix build/,$(addsuffix .o,$(PARTS)))
NATIVE := fades.inc opening.h opening.inc opening.bin art.h art.inc audio.h audio.bin drums.bin
ENGINE := src/physics.c src/physics.h src/player.inc src/remainders.h
HOST := $(ENGINE) src/round.h tests/record.h tests/host.c
OBSERVERS := tests/cartridge.h tests/record.h tests/keys.h src/probe.h src/physics.h
CHECK_DEPS := all build/host build/host-fast build/sameboy build/cable build/coast
.PHONY: all clean unit rally reference assets assets-check check capture music-check arrangement-check stress stress-gb verify
all: build/PikaVolley.gb

build:
	mkdir -p build

# The web build packages the same cartridge as the download.
.PHONY: web web-check
web: build/PikaVolley.gb
	python3 web/build.py "$(SAMEBOY)" "$(WASI_SDK)"
web-check: web
	node tests/web.mjs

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
build/video.o: src/beach.h src/game.h src/physics.h
build/sprites.o build/sound.o: src/physics.h
build/front.o build/pages.o build/options.o build/video.o: src/language.h build/opening.h
build/front.o: build/opening.inc
build/lighting.o: build/fades.inc build/stage-light.inc
build/options.o build/link.o build/lighting.o build/video.o build/main.o build/match.o build/modes.o build/scenery.o: src/modes.h
build/modes.o: build/labels.inc src/game.h src/physics.h src/probe.h src/front.h src/sound.h src/sky.h
build/fonts.o build/modes.o: src/language.h build/opening.h
build/fonts.o: src/video.h src/physics.h build/font.inc src/modes.h build/art.h
build/scenery.o: build/stages.inc src/video.h

# Each generator emits two files. Name a primary target for Make 3.81.
build/labels.inc: tools/modes.mjs tools/pause.mjs tools/mode-text.mjs tools/tiles.mjs tools/languages.mjs tools/font/glyphs.json | build
	node tools/modes.mjs
build/font.inc: build/labels.inc
	@test -s $@ || node tools/modes.mjs
build/stages.inc: tools/coastline.mjs tools/tiles.mjs tools/palettes.mjs native/art.inc | build
	node tools/coastline.mjs
build/stage-light.inc: build/stages.inc
	@test -s $@ || node tools/coastline.mjs

build/sound.o: build/audio.h src/sound.h src/score.h
build/score.o: src/score.h build/score.inc
build/score.inc: tools/score.mjs tools/song.mjs build/drums.bin | build
	node tools/score.mjs
build/match.o: src/round.h
build/main.o build/match.o build/options.o build/front.o build/link.o: src/game.h src/physics.h
build/main.o build/match.o build/options.o build/front.o: src/probe.h src/front.h src/sound.h
build/match.o build/options.o build/front.o: src/timing.h src/link.h
build/match.o build/options.o build/lighting.o build/front.o: src/video.h
build/pages.o build/front.o: src/modes.h
build/pages.o: src/front.h src/video.h src/game.h src/physics.h src/sound.h
build/match.o build/video.o build/sky.o build/front.o: src/sky.h
build/link.o: src/link.h

build/%.o: src/%.s | build
	$(LCC) -c -o $@ $<
build/%.o: src/%.c | build
	$(LCC) $(GB_CFLAGS) -c -o $@ $<

# Dual-mode DMG/CGB (-yc), MBC5 without battery (0x19), 128 banks.
build/base.gb: $(OBJS) Makefile
	$(LCC) -Wm-yc -Wm-yn"PIKAVOLLEY" -Wl-yt0x19 -Wl-yo128 -Wl-m -Wl-j -o $@ $(OBJS)
build/PikaVolley.gb: build/base.gb build/shots.bin build/flight.bin build/audio.bin build/opening.bin build/drums.bin tools/layout.mjs tools/pack.mjs tools/sides.mjs tools/sport.mjs tools/pages.mjs tools/tiles.mjs tools/languages.mjs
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
build/sameboy: tests/sameboy.c src/game.h src/front.h src/timing.h $(OBSERVERS) build/art.h build/opening.h build/opening.inc build/font.inc | build
	$(CC) $(EMU_CFLAGS) -Ibuild -o $@ tests/sameboy.c $(EMU_LIB)
build/cable: tests/cable.c $(OBSERVERS) src/link.h src/game.h src/modes.h build/opening.h build/font.inc | build
	$(CC) $(EMU_CFLAGS) -Ibuild -o $@ tests/cable.c $(EMU_LIB)
build/modes-test: tests/modes.c $(OBSERVERS) src/modes.h src/game.h src/timing.h build/font.inc | build
	$(CC) $(EMU_CFLAGS) -Ibuild -o $@ tests/modes.c $(EMU_LIB)
build/difficulty: tests/difficulty.c $(ENGINE) src/round.h src/timing.h | build
	$(CC) $(HOST_CFLAGS) -o $@ tests/difficulty.c src/physics.c

.PHONY: difficulty modes-check
difficulty: build/difficulty
	build/difficulty
modes-check: all difficulty build/modes-test build/cable
	@set -e; for model in dmg cgb; do \
		build/modes-test build/PikaVolley.gb build/base.noi "$(SAMEBOY)/build/bin/BootROMs/$${model}_boot.bin" \
			$$model build/modes-$$model; \
	done
	build/cable build/PikaVolley.gb build/base.noi "$(SAMEBOY)/build/bin/BootROMs/dmg_boot.bin" \
		"$(SAMEBOY)/build/bin/BootROMs/cgb_boot.bin" dmg cgb 18000 build/legs --legs
	cmp build/legs1.trace build/legs2.trace

build/title-test: tests/title.c $(OBSERVERS) src/game.h src/front.h build/opening.h build/opening.inc | build
	$(CC) $(EMU_CFLAGS) -Ibuild -o $@ tests/title.c $(EMU_LIB)
# Every scenario starts with a new boot so its first RNG seed is reproducible.
.PHONY: classic-check
classic-check: all build/modes-test
	@set -e; for model in dmg cgb; do \
		for path in cold warm double 20 25 30 session; do \
			build/modes-test build/PikaVolley.gb build/base.noi "$(SAMEBOY)/build/bin/BootROMs/$${model}_boot.bin" \
				$$model build/classic-$$model $$path; \
		done; \
	done

.PHONY: title-check endurance
# Keep the longer return-path and GB soundtrack runs out of the quick checks.
endurance: all build/title-test build/cable
	@set -e; boots="$(SAMEBOY)/build/bin/BootROMs"; for model in dmg cgb; do \
		build/title-test build/PikaVolley.gb build/base.noi "$$boots/$${model}_boot.bin" $$model --long; \
		if [ "$$model" = dmg ]; then peer=cgb; else peer=dmg; fi; \
		prefix="build/endurance-$$model"; \
		build/cable build/PikaVolley.gb build/base.noi "$$boots/$${model}_boot.bin" \
			"$$boots/$${peer}_boot.bin" $$model $$peer 18000 "$$prefix" --gb-legs; \
		cmp "$${prefix}1.trace" "$${prefix}2.trace"; \
	done

title-check: all build/title-test
	@set -e; for model in dmg cgb; do \
		build/title-test build/PikaVolley.gb build/base.noi "$(SAMEBOY)/build/bin/BootROMs/$${model}_boot.bin" $$model; \
	done
# Only normal key events and snapshots of the running cartridge.
build/input-test: tests/input.c $(OBSERVERS) src/game.h build/font.inc | build
	$(CC) $(EMU_CFLAGS) -Ibuild -o $@ tests/input.c $(EMU_LIB)
.PHONY: input-check
input-check: all build/input-test
	@set -e; for model in dmg mgb cgb; do \
		build/input-test $$model "$(SAMEBOY)/build/bin/BootROMs/$${model}_boot.bin" >build/$$model-input.csv; \
	done

# Long test, kept separate so the default checks remain practical.
.PHONY: input-sweep
input-sweep: all build/input-test
	@set -e; for model in dmg mgb cgb; do \
		for test in sweep bounce; do \
			build/input-test $$model "$(SAMEBOY)/build/bin/BootROMs/$${model}_boot.bin" --$$test >build/$$model-$$test.csv; \
		done; \
	done

# Paused cable drop: no rally in either core, then restore both languages.
.PHONY: disconnect-check
disconnect-check: all build/cable
	@set -e; boots="$(SAMEBOY)/build/bin/BootROMs"; for model in dmg cgb; do \
		if [ "$$model" = dmg ]; then peer=cgb; else peer=dmg; fi; \
		prefix="build/disconnect-$$model"; \
		build/cable build/PikaVolley.gb build/base.noi "$$boots/$${model}_boot.bin" \
			"$$boots/$${peer}_boot.bin" $$model $$peer 832 "$$prefix" --unplug-paused; \
		cmp "$${prefix}1.trace" "$${prefix}2.trace"; \
		prefix="build/disconnect-serve-$$model"; \
		build/cable build/PikaVolley.gb build/base.noi "$$boots/$${model}_boot.bin" \
			"$$boots/$${peer}_boot.bin" $$model $$peer 832 "$$prefix" --unplug-on-serve; \
		cmp "$${prefix}1.trace" "$${prefix}2.trace"; \
	done

check: title-check input-check disconnect-check
check capture: $(CHECK_DEPS) unit
	node tests/tools.mjs
	node tests/coast.mjs "$(REF)"
	node tests/check.mjs "$(REF)" "$(SAMEBOY)" $(TEST_FLAGS) $(if $(filter capture,$@),--capture)
	$(if $(filter capture,$@),node tools/capture.mjs)

stress: all build/sameboy build/shots-test build/shot-rom
	build/shots-test
	build/shot-rom
	node tests/check.mjs "$(REF)" "$(SAMEBOY)" --stress

.PHONY: stress-phase
stress-phase: all build/sameboy
	node tests/check.mjs "$(REF)" "$(SAMEBOY)" --phase

stress-gb: all build/sameboy
	node tests/check.mjs "$(REF)" "$(SAMEBOY)" --stress --gb

arrangement-check: all build/sameboy
	node tests/arrangement.mjs "$(SAMEBOY)"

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
