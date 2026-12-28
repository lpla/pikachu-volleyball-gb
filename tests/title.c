/* Check the animated half of the title after real menu and match exits.
 * Check the selected background page, sprite patterns and LCD deadlines
 * separately. A correct VRAM dump alone cannot rule out tearing. */
#include <sameboy/gb.h>
#include "keys.h"
#include "game.h"
#include "front.h"
#include "opening.h"
#include "opening.inc"
#include "cartridge.h"

static GB_gameboy_t *gb;
static uint32_t pixels[160 * 144];
static uint32_t rgb(GB_gameboy_t *g, uint8_t r, uint8_t v, uint8_t b) {
    (void)g;
    return r | v << 8 | b << 16;
}
static Cartridge ram;
static const uint8_t *rom, *vram, *io, *oam;
static bool watching, ready, done, burst_written;
static unsigned visits, frames, flips, damaged, blocked, late, page, last_base;

/* Read the ROM as a flat file. An address inside the switchable window
 * is relative to $4000, even when the CPU has since selected another bank. */
static const uint8_t *bank_address(unsigned bank, unsigned address) {
    assert(bank < 128 && address >= 0x4000 && address < 0x8000);
    return rom + bank * 0x4000 + (address - 0x4000);
}
static unsigned next_page(unsigned n) {
    return n + 1 == OPENING_PAGES ? FIRST_MENU_PAGE : n + 1;
}
static const uint8_t *layer(unsigned n, unsigned index) {
    const uint8_t *entry =
        bank_address(LANGUAGE_BANK + *ram.language, (uintptr_t)UI_FRAMES + 9 * n + 3 * index);
    return bank_address(entry[0], word_at(entry + 1));
}
static bool page_matches(unsigned base) {
    /* At VBlank the LCD has just finished page n. If this refresh
     * streamed the next burst below line 55, its patterns already
     * belong to n+1. The background won't flip until the CPU wakes. */
    unsigned burst = burst_written ? next_page(page) : page;
    return (io[0x40] & 6) == 6 && !memcmp(oam, burst_oam, sizeof(burst_oam)) &&
           !memcmp(vram + base, layer(page, 0), MOSAIC_TILES * 16) &&
           !memcmp(vram + base + MOSAIC_TILES * 16, layer(page, 1), LOGO_TILES * 16) &&
           !memcmp(vram + BURST_TILE * 16, layer(burst, 2), BURST_TILES * 16);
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
        page = next_page(page);
    }
    ++frames;
    damaged += !page_matches(base);
    burst_written = false;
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
            burst_written = false;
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
    /* Include the uploads between visits. A stale sprite can shorten
     * HBlank while the screen is black, corrupting a later title page. */
    if (ready && address >= 0x8000 && address < 0xa000 && (io[0x40] & 128)) {
        blocked += (GB_safe_read_memory(g, 0xff41) & 3) == 3;
        if (!watching) {
            return true;
        }
        const unsigned ly = io[0x44];
        if (address >= 0x8000 + BURST_TILE * 16 && address < 0x8800) {
            burst_written = true;
            late += ly < 56 || ly >= 144;
        }
        /* Both tile numbers and CGB colors must arrive before the first
         * scanline of their row. The shared label goes in before row 8. */
        if (ly < 144 && address >= 0x9900 && address < 0x9a00) {
            late += ly >= ((address - 0x9800) / 32) * 8;
        }
        if (ly < 144 && address >= 0x8000 + TITLE_ACTIVE_TILE * 16 &&
            address < 0x8000 + TITLE_ARROW_TILE * 16) {
            late += ly >= 64;
        }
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
    oam = GB_get_direct_access(gb, GB_DIRECT_ACCESS_OAM, NULL, NULL);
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
    /* Keep the display active long enough to cross the 360-page wrap.
     * Alternate the selection to reset the attract-mode countdown. */
    for (unsigned i = 0; i < 10; ++i) {
        wait_frames(105);
        tap(i & 1 ? KEY_UP : KEY_DOWN);
    }
    printf("%s visits=%u title frames=%u page flips=%u damaged=%u blocked=%u late=%u\n", argv[4],
           visits, frames, flips, damaged, blocked, late);
    GB_free(gb);
    GB_dealloc(gb);
    return visits != returns + 1 || flips < 500 || damaged || blocked || late;
}
