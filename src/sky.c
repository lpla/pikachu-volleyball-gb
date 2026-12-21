#include <gb/gb.h>
#include "sky.h"

/* Scroll on uniform bands. Only the wave-RAM transfer can postpone
 * these LCD interrupts. The emulator test checks SCX against the start
 * of each cloud, banner and landscape. No sprite slots are used. */
volatile uint8_t wind_locked;
static volatile uint8_t near_clouds, far_clouds;
static uint8_t wind;
void sky_isr(void) __critical __interrupt {
    switch(LYC_REG){
        case 16: SCX_REG=far_clouds;LYC_REG=32;break;
        case 32: SCX_REG=wind_locked?0:far_clouds;LYC_REG=56;break;
        case 56: SCX_REG=near_clouds;LYC_REG=72;break;
        default: SCX_REG=0;LYC_REG=16;break;
    }
}
void sky(uint8_t on) __critical {
    SCX_REG=0;LYC_REG=16;
    near_clouds=far_clouds=wind=0;
    STAT_REG=on ? 0x40:0;
    IF_REG&=~LCD_IFLAG;
    IE_REG=VBL_IFLAG|TIM_IFLAG|(on?LCD_IFLAG:0);
}
void wind_step(void) {
    wind+=10;
    if(wind>=27){wind-=27;--far_clouds;}
    near_clouds=far_clouds*2-(wind>=14);
}
