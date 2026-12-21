; Keep both raw vectors in ONE absolute area. Splitting them across
; independently emitted _CABS0 areas can add an offset at link time.
.module vectors
.globl _sky_isr, _wave_isr
.area _GAME_IRQ (ABS)
.org 0x0048
    jp _sky_isr
.org 0x0050
    jp _wave_isr
