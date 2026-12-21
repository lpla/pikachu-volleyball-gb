#include <gb/gb.h>
#include "audio.h"
#include "sound.h"
#include "physics.h"

/* One 32-sample wave at 8192 Hz. Emit the previous packet at a fixed
 * offset from the interrupt before touching the mapper or the mixer.
 * Each effect lives wholly inside one MBC5 bank. */
volatile uint8_t music_enabled, audio_hold;
static volatile uint16_t music_cursor,voice_left,hit_left;
static volatile uint16_t voice_ptr,hit_ptr;
static volatile uint8_t voice_bank,hit_bank,buffered;
static uint8_t mix[16];
void wave_isr(void) __naked {
    __asm
        push af
        push bc
        push de
        push hl
        ld a,(_audio_hold)
        or a
        jp nz,00990$
        ld a,(_buffered)
        or a
        jr z,00900$
        ld hl,#_mix
        xor a
        ldh (_NR51_REG),a
        ldh (_NR30_REG),a
        .irp offset,0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15
            ld a,(hl+)
            ldh (__AUD3WAVERAM+offset),a
        .endm
        ld a,#0x80
        ldh (_NR30_REG),a
        ld a,#0x87
        ldh (_NR34_REG),a
        ld a,#0x44
        ldh (_NR51_REG),a
00900$:
        ; The APU write is now complete. Let the LCD split and VBlank
        ; pre-empt packet preparation. Neither handler changes ROM banks.
        ; TIMA fires every 16384 T, far beyond this mix and a nested DMA.
        ei
        ld hl,#_voice_left
        ld a,(hl+)
        or (hl)
        ld b,a
        ld hl,#_hit_left
        ld a,(hl+)
        or (hl)
        ld c,a
        ld a,(_music_enabled)
        or a
        jr nz,00901$
        ld a,b
        or c
        jp z,00980$
        ld a,#0x44
        ld hl,#_mix
        .rept 16
            ld (hl+),a
        .endm
        jp 00920$
00901$:
        ld hl,#_music_cursor
        ld a,(hl+)
        ld h,(hl)
        ld l,a
        ld a,h
        srl a
        srl a
        add a,#8
        ld (_rROMB0),a
        inc hl
        ld a,h
        cp #>MUSIC_PACKETS_ASM
        jr nz,00903$
        ld a,l
        cp #<MUSIC_PACKETS_ASM
        jr nz,00903$
        xor a
        ld (_music_cursor),a
        ld (_music_cursor+1),a
        jr 00904$
00903$:
        ld a,l
        ld (_music_cursor),a
        ld a,h
        ld (_music_cursor+1),a
00904$:
        dec hl
        .rept 4
            add hl,hl
        .endm
        res 7,h
        set 6,h
        ld a,b
        or c
        jr nz,00910$
        .irp offset,0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15
            ld a,(hl+)
            ld (_mix+offset),a
        .endm
        jp 00970$
00910$:
        .irp offset,0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15
            ld a,(hl+)
            and #0xee
            rrca
            ld (_mix+offset),a
        .endm
00920$:
        ld a,b
        or a
        jp z,00940$
        ld a,(_voice_bank)
        ld (_rROMB0),a
        ld hl,#_voice_ptr
        ld a,(hl+)
        ld e,a
        ld d,(hl)
        add a,#16
        jr nc,00921$
        inc (hl)
00921$:
        dec hl
        ld (hl),a
        ld hl,#_voice_left
        ld a,(hl)
        sub #1
        ld (hl+),a
        jr nc,00922$
        dec (hl)
00922$:
        ld hl,#_mix
        ld a,c
        or a
        jr nz,00930$
        .rept 16
            ld a,(de)
            inc e
            add a,(hl)
            ld (hl+),a
        .endm
        jp 00970$
00930$:
        .rept 16
            ld a,(de)
            inc e
            add a,(hl)
            and #0xee
            rrca
            ld (hl+),a
        .endm
00940$:
        ld a,(_hit_bank)
        ld (_rROMB0),a
        ld hl,#_hit_ptr
        ld a,(hl+)
        ld e,a
        ld d,(hl)
        add a,#16
        jr nc,00941$
        inc (hl)
00941$:
        dec hl
        ld (hl),a
        ld hl,#_hit_left
        ld a,(hl)
        sub #1
        ld (hl+),a
        jr nc,00942$
        dec (hl)
00942$:
        ld hl,#_mix
        .rept 16
            ld a,(de)
            inc e
            add a,(hl)
            ld (hl+),a
        .endm
00970$:
        ld a,(#__current_bank)
        ld (_rROMB0),a
        ld a,#1
        ld (_buffered),a
        jr 00995$
00980$:
        ld a,(_buffered)
        or a
        jr z,00990$
        xor a
        ld (_buffered),a
        jr 00995$
00990$:
        xor a
        ldh (_NR30_REG),a
00995$:
        pop hl
        pop de
        pop bc
        pop af
        reti
    __endasm;
}
void sample(uint8_t id) __critical {
    if(id>=S_SMASH) {
        hit_ptr=fx_ptr[id];hit_bank=fx_bank[id];hit_left=fx_length[id];
    }else{
        voice_ptr=fx_ptr[id];voice_bank=fx_bank[id];voice_left=fx_length[id];
    }
}
void music(uint8_t enabled) __critical {
    music_cursor=0;
    music_enabled=enabled; audio_hold=0;
    voice_left=hit_left=buffered=0;
}
uint8_t audio_busy(void){return voice_left!=0||hit_left!=0||buffered;}
void init_audio(void){
    NR52_REG=0x80; NR51_REG=0x44; NR50_REG=0x77;
    NR32_REG=0x20;NR33_REG=0;
    music(0);
    TMA_REG=0xf0; TIMA_REG=0xf0;
    set_interrupts(VBL_IFLAG|TIM_IFLAG);
    TAC_REG=4;
}
