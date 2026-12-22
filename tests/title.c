/* Check the animated half of the title after real menu and match exits.
 * The tile map can be perfect while a layer loses the last bytes of
 * every tile on scanlines where a court sprite used to be. */
#include <sameboy/gb.h>
#include "keys.h"
#include "game.h"
#include "front.h"
#include "opening.h"
#include "cartridge.h"

static GB_gameboy_t *gb;
static uint32_t pixels[160 * 144];
static uint32_t rgb(GB_gameboy_t *g, uint8_t r, uint8_t v, uint8_t b) {
    (void)g;
    return r | v << 8 | b << 16;
}
static Cartridge ram;
static const uint8_t *rom, *vram, *io;
static bool watching, ready, done;
static unsigned visits, frames, flips, damaged, blocked, page, last_base;

/* Read the ROM as a flat file. An address inside the switchable window
 * is relative to $4000, even when the CPU has since selected another bank. */
static const uint8_t *bank_address(unsigned bank, unsigned address) {
    assert(bank < 128 && address >= 0x4000 && address < 0x8000);
    return rom + bank * 0x4000 + (address - 0x4000);
}
static bool page_matches(unsigned base) {
    static const unsigned counts[] = {25, 49, 52};
    const uint8_t *layers =
        bank_address(LANGUAGE_BANK + *ram.language, (uintptr_t)UI_FRAMES + 9 * page);
    const uint8_t *actual = vram + base;
    for (unsigned i = 0; i < 3; ++i, layers += 3) {
        const uint8_t *list = bank_address(layers[0], word_at(layers + 1));
        for (unsigned t = 0; t < counts[i]; ++t, actual += 16) {
            const uint8_t *tile = bank_address(layers[0], word_at(list + 2 * t));
            if (memcmp(actual, tile, 16)) {
                return false;
            }
        }
    }
    return true;
}
static void vblank(GB_gameboy_t *g, GB_vblank_type_t type) {
    (void)g;
    if (!watching || type != GB_VBLANK_TYPE_NORMAL_FRAME) {
        return;
    }
    /* A timed register read here could re-enter the display callback.
     * Inspect LCDC directly, once the entire visible page has been scanned. */
    unsigned base = io[0x40] & 16 ? 0 : 0x1000;
    if (base != last_base) {
        ++flips;
        last_base = base;
        if (++page == OPENING_PAGES) {
            page = FIRST_MENU_PAGE;
        }
    }
    ++frames;
    damaged += !page_matches(base);
}
static bool observe(GB_gameboy_t *g, uint16_t address, uint8_t value) {
    if (address == PROBE_ADDRESS) {
        switch (value) {
        case STUDIO_VISIBLE:
            ready = true;
            break;
        case TITLE_INTERACTIVE:
            ++visits;
            watching = true;
            page = FIRST_MENU_PAGE;
            last_base = 0x1000;
            break;
        case SCREEN_LOADING:
        case TITLE_FADING:
            watching = false;
            break;
        case FRAME_END:
            done = true;
            break;
        }
    }
    if (watching && address >= 0x8000 && address < 0xa000 && (io[0x40] & 128) &&
        (GB_safe_read_memory(g, 0xff41) & 3) == 3) {
        ++blocked;
    }
    return true;
}

static void frame(unsigned buttons) {
    GB_set_key_mask(gb, buttons);
    done = false;
    unsigned cycles = 0;
    while (!done) {
        cycles += GB_run(gb);
        assert(cycles < 8000000);
    }
}
static void wait_frames(unsigned count) {
    while (count--) {
        frame(0);
    }
}
static void tap(unsigned button) {
    frame(button);
    frame(0);
}
int main(int argc, char **argv) {
    bool extended = argc == 6 && !strcmp(argv[5], "--long");
    assert(argc == 5 || extended);
    /* 4 return paths x 6 sound combinations x 5 languages. Twice through
     * the matrix varies the exit time within the same combination. */
    enum { SOUND_COUNT = 2 * MUSIC_COUNT };
    unsigned returns = extended ? 2 * 4 * SOUND_COUNT * LANGUAGE_COUNT : 40;
    bool covered[LANGUAGE_COUNT][SOUND_COUNT] = {0};
    bool color = !strcmp(argv[4], "cgb");
    gb = GB_init(GB_alloc(), color ? GB_MODEL_CGB_E : GB_MODEL_DMG_B);
    GB_set_turbo_mode(gb, true, true);
    GB_set_pixels_output(gb, pixels);
    GB_set_rgb_encode_callback(gb, rgb);
    GB_set_emulate_joypad_bouncing(gb, false);
    assert(!GB_load_boot_rom(gb, argv[3]) && !GB_load_rom(gb, argv[1]));
    ram = inspect_cartridge(argv[2], GB_get_direct_access(gb, GB_DIRECT_ACCESS_RAM, NULL, NULL));
    rom = GB_get_direct_access(gb, GB_DIRECT_ACCESS_ROM, NULL, NULL);
    vram = GB_get_direct_access(gb, GB_DIRECT_ACCESS_VRAM, NULL, NULL);
    io = GB_get_direct_access(gb, GB_DIRECT_ACCESS_IO, NULL, NULL);
    GB_set_write_memory_callback(gb, observe);
    GB_set_vblank_callback(gb, vblank);
    for (unsigned cycles = 0; !ready;) {
        cycles += GB_run(gb);
        assert(cycles < 140448 * 800);
    }
    wait_frames(4);
    tap(KEY_START);
    for (unsigned i = 0; i < returns; ++i) {
        wait_frames(31 + i % 13);
        assert(*ram.screen == FRONT);
        if (!(i % 7)) {
            tap(KEY_DOWN);
            wait_frames(4);
            tap(KEY_UP);
        }
        switch (i % 4) {
        case 0:
            tap(KEY_UP);
            tap(KEY_A);
            if (extended) {
                unsigned previous = *ram.audio;
                tap(KEY_DOWN);
                tap(KEY_DOWN);
                tap(KEY_RIGHT);
                assert(*ram.audio == (previous + 1) % MUSIC_COUNT);
                if (*ram.audio == PCM_AUDIO) {
                    tap(KEY_DOWN);
                    tap(KEY_RIGHT);
                }
            }
            wait_frames((i / 4) % 10);
            tap(KEY_B);
            break;
        case 1:
            tap(KEY_DOWN); /* Options to Classic */
            tap(KEY_DOWN);
            tap(KEY_A);
            assert(*ram.screen == PICK_ROLE);
            tap(KEY_DOWN);
            tap(KEY_B);
            tap(KEY_UP);
            break;
        case 2:
            tap(KEY_UP);
            tap(KEY_A);
            tap(KEY_UP);
            tap(KEY_RIGHT);
            tap(KEY_B);
            tap(KEY_DOWN);
            break;
        default:
            covered[*ram.language][*ram.audio + MUSIC_COUNT * *ram.effects] = true;
            tap(KEY_START);
            wait_frames(235 + i);
            assert(*ram.screen == MATCH);
            tap(KEY_START);
            assert(*ram.paused);
            if (extended) {
                wait_frames(i % 23);
                tap(KEY_START);
                assert(!*ram.paused);
                wait_frames(31 + i % 47);
                tap(KEY_START);
                assert(*ram.paused);
            }
            tap(KEY_SELECT);
            if (*ram.screen == INTRO) {
                tap(KEY_START);
            }
        }
    }
    if (extended) {
        for (unsigned lang = 0; lang < LANGUAGE_COUNT; ++lang) {
            for (unsigned mode = 0; mode < SOUND_COUNT; ++mode) {
                assert(covered[lang][mode]);
            }
        }
    }
    wait_frames(350);
    printf("%s visits=%u title frames=%u page flips=%u damaged=%u blocked=%u\n", argv[4], visits,
           frames, flips, damaged, blocked);
    GB_free(gb);
    GB_dealloc(gb);
    return visits != returns + 1 || flips < 500 || damaged || blocked;
}
