/* The browser owns time and input. SameBoy owns the LCD, APU and cartridge.
 * Only these buffers cross the Wasm boundary, once per frame. */
#include <Core/gb.h>

#ifdef __wasm__
#define EXPORT(name) __attribute__((export_name(#name)))
#else
#define EXPORT(name)
#endif

enum { RATE = 48000, MAX_SAMPLES = 2048 };
static GB_gameboy_t console;
static uint8_t cartridge[2 * 1024 * 1024], dmg[0x100], cgb[0x900];
static uint32_t pixels[160 * 144];
static float left[MAX_SAMPLES], right[MAX_SAMPLES];
static unsigned count;

EXPORT(rom) uint8_t *rom(void) {
    return cartridge;
}
EXPORT(boot) uint8_t *boot(int color) {
    return color ? cgb : dmg;
}
EXPORT(screen) uint32_t *screen(void) {
    return pixels;
}
EXPORT(channel) float *channel(int side) {
    return side ? right : left;
}

static uint32_t rgba(GB_gameboy_t *gb, uint8_t r, uint8_t g, uint8_t b) {
    /* WebAssembly is little endian. Canvas reads bytes in R, G, B, A order. */
    return r | (g << 8) | (b << 16) | 0xff000000u;
}

static void sample(GB_gameboy_t *gb, GB_sample_t *s) {
    if (count < MAX_SAMPLES) {
        left[count] = s->left / 32768.0f;
        right[count] = s->right / 32768.0f;
    }
    ++count;
}

EXPORT(start) int start(int color) {
    if (GB_is_inited(&console)) {
        GB_free(&console);
    }
    GB_init(&console, color ? GB_MODEL_CGB_E : GB_MODEL_DMG_B);
    GB_set_emulate_joypad_bouncing(&console, false);
    GB_set_pixels_output(&console, pixels);
    GB_set_rgb_encode_callback(&console, rgba);
    GB_set_color_correction_mode(&console, GB_COLOR_CORRECTION_DISABLED);
    if (!color) {
        GB_set_palette(&console, &GB_PALETTE_GREY);
    }
    GB_load_rom_from_buffer(&console, cartridge, sizeof cartridge);
    GB_load_boot_rom_from_buffer(&console, boot(color), color ? sizeof cgb : sizeof dmg);

    /* Run the replacement boot ROM up to the cartridge entry point. This
     * skips wall-clock waiting for the hardware logo, never game code. */
    GB_set_turbo_mode(&console, true, true);
    for (unsigned cycles = 0; GB_get_registers(&console)->pc != 0x100;) {
        cycles += GB_run(&console);
        if (cycles >= 5 * 8388608u) {
            return 0;
        }
    }
    GB_apu_set_sample_callback(&console, sample);
    GB_set_highpass_filter_mode(&console, GB_HIGHPASS_ACCURATE);
    GB_set_sample_rate(&console, RATE);
    return RATE;
}

EXPORT(frame) int frame(unsigned buttons) {
    count = 0;
    GB_set_key_mask(&console, buttons);
    GB_run_frame(&console);
    /* At 48 kHz one refresh normally produces 803 or 804 stereo samples.
     * LCD shutdowns during scene changes may shorten or extend a frame. */
    return count > MAX_SAMPLES ? -1 : (int)count;
}
