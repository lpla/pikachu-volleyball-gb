#pragma bank 121
#include <gb/cgb.h>
#include "modes.h"
#include "video.h"
#include "stages.inc"

void set_scene(void) BANKED {
    uint8_t i = beach_id - 1;
    write_blocks((uint8_t *)(0x9000u + 86 * 16u), island[i], 42 * 2);
    write_blocks((uint8_t *)(0x8000u + 240 * 16u), island[i] + 42 * 16, 7 * 2);
    field_rows(9, 4, horizon[i]);
}

void load_header(uint8_t beach) BANKED {
    uint8_t top[80];
    for (uint8_t i = 0; i < 80; ++i) {
        top[i] = i;
    }
    set_bkg_data(0, 80, banners[beach]);
    set_bkg_tiles(0, 0, 20, 4, top);
    set_sprite_data(0, sizeof(menu_sprites) / 16, menu_sprites);
    if (_cpu == CGB_TYPE) {
        set_bkg_palette(0, 1, seaside[beach]);
        set_sprite_palette(0, 2, menu_colors);
    }
}
