; Direct vectors. $0048 handles LY=LYC and $0050 handles TIMA overflow. Both routines end
; in RETI. GBDK owns the other vectors, including VBlank. Keep these two jumps in a single
; absolute area so the linker cannot shift the second one. tools/pack.mjs verifies both
; addresses in the final ROM.
.module vectors
.globl _sky_isr, _wave_isr
.area _GAME_IRQ (ABS)
.org 0x0048
    jp _sky_isr
.org 0x0050
    jp _wave_isr
