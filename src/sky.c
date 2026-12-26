/* Four horizontal scroll changes, no sprite slots. LYC requests an interrupt on a specific
 * line. SCX changes when the CPU services STAT. Put each split in a solid band to tolerate
 * a brief delay while writing wave RAM. tests/sameboy.c observes the actual scanline of
 * each write. */
#include <gb/gb.h>
#include "sky.h"

uint8_t beach_pending;
static volatile uint8_t near_clouds, far_clouds;
static uint8_t wind;

void sky_isr(void) __critical __interrupt {
    switch (LYC_REG) {
    case 16: /* The score occupies two fixed tile rows. */
        SCX_REG = far_clouds;
        LYC_REG = 32;
        break;
    case 32: /* The banner and its two flanking clouds share one scroll register.
              * Keep their anchors fixed even during the off phase of READY. */
        SCX_REG = 0;
        LYC_REG = 56;
        break;
    case 56:
        SCX_REG = near_clouds;
        LYC_REG = 72;
        break;
    default: /* Keep the court and next frame's score fixed. */
        SCX_REG = 0;
        LYC_REG = 16;
        break;
    }
}

void sky(uint8_t on) __critical {
    SCX_REG = 0;
    LYC_REG = 16;
    near_clouds = far_clouds = wind = beach_pending = 0;
    STAT_REG = on ? STATF_LYC : 0;
    IF_REG &= ~LCD_IFLAG;
    IE_REG = VBL_IFLAG | TIM_IFLAG | (on ? LCD_IFLAG : 0);
}

/* One source unit spans 10/27 pixels. Retain the remainder to reproduce the two cloud
 * speeds without division. Decreasing SCX moves the image to the right. */
void wind_step(void) {
    ++beach_pending;
    wind += 10;
    if (wind >= 27) {
        wind -= 27;
        --far_clouds;
    }
    near_clouds = far_clouds * 2 - (wind >= 14);
}
