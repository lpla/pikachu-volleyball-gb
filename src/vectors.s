; Fixed-bank handlers end in RETI. Keep their jumps in one absolute
; area so the linker cannot shift the vectors. GBDK still owns VBlank.
; tools/pack.mjs checks all three jump destinations in the linked ROM.
.module vectors
.globl _sky_isr, _wave_isr, _serial_isr
.area _GAME_IRQ (ABS)
.org 0x0048
    jp _sky_isr
.org 0x0050
    jp _wave_isr
.org 0x0058
    jp _serial_isr

; The linker places this buffer after GBDK's OAM transfer routine.
; Sending each packet to HRAM saves four T-cycles per byte with LDH.
.area _HRAM
_mix:: .ds 17
