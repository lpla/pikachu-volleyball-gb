#include <gb/gb.h>
#include "audio.h"
#include "sound.h"
#include "physics.h"

/* Mix three sources into one wave channel (CH3). The format comes from tools/audio.mjs.
 * Every 16384 T-cycles, the timer delivers 16 bytes or 32 four-bit samples. 256 packets
 * per second give 8192 samples per second.
 *
 * Play the packet prepared by the PREVIOUS interrupt. The path to triggering NR34 then has
 * fixed cost even with simultaneous music, voice and impact. The first packet needs one
 * period to prepare. Pausing preserves the buffered packet.
 *
 * Music occupies 0..15 per nibble and each effect 0..8. Halve music before adding the
 * first effect. With two effects, halve the sum again before adding the impact. At most 7
 * + 8 = 15, so adding a byte never carries from one sample to the next. AND $ee then RRCA
 * shifts each nibble independently. An isolated effect uses a separate 0..15 copy in the
 * upper half of the same ROM bank. */
volatile uint8_t music_enabled, audio_hold;
static volatile uint16_t music_cursor, voice_left, hit_left;
static volatile uint16_t voice_ptr, hit_ptr;
static volatile uint8_t voice_bank, hit_bank, buffered;
/* Byte 16 holds the NR50 gain for the same packet, even when a new
 * effect starts between preparation and playback. */
static uint8_t mix[17];
/* The $0050 vector jumps here directly. Save the registers and return with RETI ourselves.
 * The assembler expands .irp and .rept so the mixer pays no loop branch per sample. */
// clang-format off
void wave_isr(void) __naked {
    __asm
        push af
        push bc
        push de
        push hl
        ld a,(_audio_hold)
        or a
        jp nz,wave_silence
        ; 0 = empty, 1 = fresh data, 2 = first flat packet, 3 = still flat.
        ; Repeating a constant table needs no DAC restart. A restart
        ; would insert a short gap 256 times per second even in silence.
        ld a,(_buffered)
        or a
        jr z,wave_prepare
        cp #3
        jr z,wave_prepare
        ; Leave NR51 connected. Muting and reconnecting both outputs
        ; around a wave RAM write adds another step to the waveform.
        ld a,(_mix+16)
        ldh (_NR50_REG),a
        ld hl,#_mix
        xor a
        ldh (_NR30_REG),a
        .irp offset,0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15
            ld a,(hl+)
            ldh (__AUD3WAVERAM+offset),a
        .endm
        ld a,#0x80
        ldh (_NR30_REG),a
        ld a,#0x87
        ldh (_NR34_REG),a
wave_prepare:
        ; STAT and VBlank may now interrupt mixing. Neither changes ROM banks. Delaying EI
        ; until the end can visibly offset one cloud row during a smash. B tracks pending
        ; voice data and C tracks impact data.
        ei
        ld a,#0x77
        ld (_mix+16),a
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
        jr nz,wave_music
        ld a,b
        or c
        jp z,wave_drain
        ; Two effects need a half-level silent base. For a single
        ; source start at zero and use the full-range copy instead.
        ld a,b
        or a
        jr z,wave_solo
        ld a,c
        or a
        jr z,wave_solo
        ld a,#0x44
        jr wave_base
wave_solo:
        ; The wide copy has 7.5/4 times the amplitude. Use 4/8
        ; output gain to keep it close to the mixed version.
        ld a,#0x33
        ld (_mix+16),a
        xor a
wave_base:
        ld hl,#_mix
        .rept 16
            ld (hl+),a
        .endm
        jp wave_voice
wave_music:
        ; A 16 KiB bank holds 1024 packets. Music bank = 8 + (cursor >> 10). Advance the
        ; cursor and wrap at the end of the track.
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
        jr nz,wave_store_cursor
        ld a,l
        cp #<MUSIC_PACKETS_ASM
        jr nz,wave_store_cursor
        xor a
        ld (_music_cursor),a
        ld (_music_cursor+1),a
        jr wave_address
wave_store_cursor:
        ld a,l
        ld (_music_cursor),a
        ld a,h
        ld (_music_cursor+1),a
wave_address:
        ; Recover the current index and point into $4000..$7fff. Copy full volume when no
        ; effects are active, otherwise halve it.
        dec hl
        .rept 4
            add hl,hl
        .endm
        res 7,h
        set 6,h
        ld a,b
        or c
        jr nz,wave_attenuate
        .irp offset,0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15
            ld a,(hl+)
            ld (_mix+offset),a
        .endm
        jp wave_restore_bank
wave_attenuate:
        .irp offset,0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15
            ld a,(hl+)
            and #0xee
            rrca
            ld (_mix+offset),a
        .endm
wave_voice:
        ; Each effect fits one bank and starts on a 16-byte boundary. INC E is safe within
        ; a packet even if its final byte is at $xxff.
        ld a,b
        or a
        jp z,wave_impact
        ld a,(_voice_bank)
        ld (_rROMB0),a
        ld hl,#_voice_ptr
        ld a,(hl+)
        ld e,a
        ld d,(hl)
        add a,#16
        jr nc,wave_store_voice
        inc (hl)
wave_store_voice:
        dec hl
        ld (hl),a
        ld hl,#_voice_left
        ld a,(hl)
        sub #1
        ld (hl+),a
        jr nc,wave_mix_voice
        dec (hl)
wave_mix_voice:
        ; Select $6000..$7fff only when no other source is playing.
        ld a,(_music_enabled)
        or c
        jr nz,wave_add_voice
        set 5,d
wave_add_voice:
        ld hl,#_mix
        ld a,c
        or a
        jr nz,wave_two_effects
        .rept 16
            ld a,(de)
            inc e
            add a,(hl)
            ld (hl+),a
        .endm
        jp wave_restore_bank
wave_two_effects:
        .rept 16
            ld a,(de)
            inc e
            add a,(hl)
            and #0xee
            rrca
            ld (hl+),a
        .endm
wave_impact:
        ; Impact is the last source. No further attenuation is needed.
        ld a,(_hit_bank)
        ld (_rROMB0),a
        ld hl,#_hit_ptr
        ld a,(hl+)
        ld e,a
        ld d,(hl)
        add a,#16
        jr nc,wave_store_hit
        inc (hl)
wave_store_hit:
        dec hl
        ld (hl),a
        ld hl,#_hit_left
        ld a,(hl)
        sub #1
        ld (hl+),a
        jr nc,wave_mix_hit
        dec (hl)
wave_mix_hit:
        ; Select $6000..$7fff only when no other source is playing.
        ld a,(_music_enabled)
        or b
        jr nz,wave_add_hit
        set 5,d
wave_add_hit:
        ld hl,#_mix
        .rept 16
            ld a,(de)
            inc e
            add a,(hl)
            ld (hl+),a
        .endm
wave_restore_bank:
        ; Restore the bank used by the interrupted code. That may be a temporary
        ; prediction bank selected in predict.s.
        ld a,(#__current_bank)
        ld (_rROMB0),a
        ; Test for exact silence after mixing. Stop at the first
        ; unequal byte. Quiet non-zero samples must still play.
        ld hl,#_mix
        ld a,#0x88
        .rept 16
            cp (hl)
            jr nz,wave_fresh
            inc hl
        .endm
        ld a,(_buffered)
        cp #2
        ld a,#2
        jr c,wave_queued
        inc a
        jr wave_queued
wave_fresh:
        ld a,#1
wave_queued:
        ld (_buffered),a
        jr wave_return
wave_drain:
        ; Let the final packet play for a whole period.
        ld a,(_buffered)
        or a
        jr z,wave_silence
        xor a
        ld (_buffered),a
        jr wave_return
wave_silence:
        xor a
        ldh (_NR30_REG),a
wave_return:
        pop hl
        pop de
        pop bc
        pop af
        reti
    __endasm;
}
// clang-format on

/* Publish all three fields together. The interrupt must never pair one effect's address
 * with another effect's length or bank. A new effect replaces only its own class, allowing
 * one voice and one impact to overlap. See playSoundEffect in pikavolley.js. */
void sample(uint8_t id) __critical {
    if (id >= S_SMASH) {
        hit_ptr = fx_ptr[id];
        hit_bank = fx_bank[id];
        hit_left = fx_length[id];
    } else {
        voice_ptr = fx_ptr[id];
        voice_bank = fx_bank[id];
        voice_left = fx_length[id];
    }
}
void music(uint8_t enabled) __critical {
    music_cursor = 0;
    music_enabled = enabled;
    audio_hold = 0;
    voice_left = hit_left = buffered = 0;
}
uint8_t audio_busy(void) {
    return voice_left != 0 || hit_left != 0 || buffered;
}
/* The channel period is $700. The wave timer advances every 2 × (2048 - 1792) = 512
 * T-cycles. TAC selects 4096 Hz and TMA = $f0 overflows TIMA every 16 increments. Normal
 * CPU speed on both models keeps these clocks in sync. */
void init_audio(void) {
    NR52_REG = 0x80;
    NR51_REG = 0x44;
    NR50_REG = 0x77;
    NR32_REG = 0x20;
    NR33_REG = 0;
    music(0);
    TMA_REG = 0xf0;
    TIMA_REG = 0xf0;
    set_interrupts(VBL_IFLAG | TIM_IFLAG);
    TAC_REG = 4;
}
