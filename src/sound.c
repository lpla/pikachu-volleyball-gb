#include <gb/gb.h>
#include "audio.h"
#include "sound.h"
#include "score.h"
#include "physics.h"

/* Mix three sources into one wave channel (CH3). The format comes from tools/audio.mjs.
 * Every 16384 T-cycles, the timer delivers 16 bytes or 32 four-bit samples. 256 packets
 * per second give 8192 samples per second.
 *
 * Play the packet prepared by the PREVIOUS interrupt. The path to triggering NR34 then has
 * fixed cost even with simultaneous music, voice and impact. The first packet needs one
 * period to prepare. Pausing preserves the buffered packet.
 *
 * During a CGB palette update, waiting for the whole VBlank handler can
 * delay CH3, but letting the mixer run can push the next color past its
 * first scanline. A pending timer request can play the prepared packet
 * in that window. The interrupt will then only prepare the next one.
 *
 * Music occupies 0..15 per nibble and each effect 0..8. Halve music before adding the
 * first effect. With two effects, halve the sum again before adding the impact. At most 7
 * + 8 = 15, so adding a byte never carries from one sample to the next. AND $ee then RRCA
 * shifts each nibble independently. With music off, a lone effect uses a 0..15 copy in the
 * upper half of the same ROM bank. Between sampled drums, the arrangement adds 4 to
 * center a single 0..8 effect without changing the gain of the pulse channels. GB can
 * use pre-halved drums in the upper half of bank 125 when an effect overlaps. */
static volatile uint8_t track, audio_hold;
volatile uint16_t music_cursor;
static volatile uint8_t voice_end, hit_end;
static volatile uint16_t voice_ptr, hit_ptr;
static volatile uint8_t music_bank, voice_bank, hit_bank, buffered;
/* Byte 16 holds the NR50 gain for the same packet, even when a new
 * effect starts between preparation and playback. */
extern uint8_t mix[17]; /* HRAM storage in vectors.s */
/* The $0050 vector jumps here directly. Save the registers and return with RETI ourselves.
 * The assembler expands .irp and .rept so the mixer pays no loop branch per sample. */
// clang-format off
void wave_isr(void) __naked {
    __asm
        ; Both callers use the same unrolled transfer. Inlining it keeps
        ; the regular timer path and its time to NR34 unchanged.
        .macro play_wave
            ; Leave NR51 connected. Muting and reconnecting both outputs
            ; around a wave RAM write adds another step to the waveform.
            ldh a,(_mix+16)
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
        .endm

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
        ; Bit 2 marks a packet already played by the palette copier.
        cp #3
        jr nc,wave_prepare
        play_wave
wave_prepare:
        ; STAT and VBlank may now interrupt mixing. Neither changes ROM banks. Delaying EI
        ; until the end can visibly offset one cloud row during a smash. B tracks pending
        ; voice data and C tracks impact data.
        ei
        ld a,#0x77
        ldh (_mix+16),a
        ; B and C hold the upper bytes of the effect pointers. All
        ; live samples lie in $4000..$5fff. Zero means idle.
        ld a,(_voice_ptr+1)
        ld b,a
        ld a,(_hit_ptr+1)
        ld c,a
        ; TRACK_PCM = 1. PCM playback skips the score countdown entirely.
        ld a,(_track)
        dec a
        jr z,wave_music
        ; TRACK_OFF wrapped to $ff. Only GB counts score ticks.
        bit 7,a
        jr nz,wave_effects
        ld hl,#_score_delay
        dec (hl)
        jr nz,wave_drums
        ; Only a new row needs the score bank. Keep the interrupted bank
        ; in __current_bank, just as for the PCM fetch below. B and C hold
        ; the current effect flags. STAT and VBlank use fixed ROM.
        push bc
        ld a,#<___bank_score
        ld (_rROMB0),a
        call _play_row
        ld a,(#__current_bank)
        ld (_rROMB0),a
        pop bc
wave_drums:
        ; A drum replaces the sampled song as the base of the mix.
        ; In a rest only effects need a wave packet.
        ld hl,#_drum_left
        ld a,(hl)
        or a
        jr z,wave_effects
        dec (hl)
        jr wave_music
wave_effects:
        ld a,b
        or c
        jp z,wave_drain
        ; NR50 affects all four channels. Keep it at $77 during
        ; the arrangement so a voice cannot turn down the pulses.
        ld a,(_track)
        or a
        jr nz,wave_center
        ld a,b
        or a
        jr z,wave_solo
        ld a,c
        or a
        jr z,wave_solo
wave_center:
        ld a,#0x44
        jr wave_base
wave_solo:
        ; The wide copy has 7.5/4 times the amplitude. Use 4/8
        ; output gain to keep it close to the mixed version.
        ld a,#0x33
        ldh (_mix+16),a
        ; Bit 13 selects the wide copy for this packet only.
        ld a,b
        or a
        jr z,wave_solo_impact
        set 5,b
        jr wave_clear
wave_solo_impact:
        set 5,c
wave_clear:
        xor a
wave_base:
        ld hl,#_mix
        .rept 16
            ld (hl+),a
        .endm
        jp wave_voice
wave_music:
        ; Keep the bank and CPU address of the next packet. Each read
        ; below advances HL. There is no packet-to-address conversion.
        ld a,(_music_bank)
        ld (_rROMB0),a
        ld hl,#_music_cursor
        ld a,(hl+)
        ld h,(hl)
        ld l,a
        ld a,b
        or c
        jr z,wave_copy
        ; Sampled hits already have a half-volume copy at the same
        ; offset in the upper 8 KiB. Only the long song needs shifts.
        ld a,(_track)
        dec a
        jr z,wave_attenuate
        set 5,h
wave_copy:
        .irp offset,0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15
            ld a,(hl+)
            ldh (_mix+offset),a
        .endm
        jr wave_advance
wave_attenuate:
        ; Reusing a register mask saves 4 cycles per byte after setup.
        ld d,#0xee
        .irp offset,0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15
            ld a,(hl+)
            and d
            rrca
            ldh (_mix+offset),a
        .endm
wave_advance:
        ; Every packet is 16-byte aligned, so H only changes at L = 0.
        ld a,l
        ld (_music_cursor),a
        or a
        jr nz,wave_copied
        bit 7,h
        jr nz,wave_next_bank
        ; Advance the original page. Bit 13 of the read address may
        ; have changed for this packet only, depending on the effects.
        ld hl,#_music_cursor+1
        inc (hl)
        jr wave_copied
wave_next_bank:
        ; Crossing $8000 means a new bank. tools/audio.mjs aligns the
        ; end of the last packet to this boundary, too.
        ld hl,#_music_bank
        inc (hl)
        ld a,(hl)
        cp #MUSIC_END_BANK
        ld h,#0x40
        jr nz,wave_page
        ld a,#MUSIC_FIRST_BANK
        ld (_music_bank),a
        ld hl,#MUSIC_START
        ld a,l
        ld (_music_cursor),a
wave_page:
        ld a,h
        ld (_music_cursor+1),a
wave_copied:
        ld a,b
        or c
        jp z,wave_restore_bank
wave_voice:
        ; Packets are aligned to 16 bytes. INC E never crosses a page
        ; inside the read loop. Only the address of the NEXT packet
        ; can cross one. The converter pads each sample at the front
        ; so the end test runs only on those crossings. Clear bit 13
        ; when advancing the pointer, even for the solo copy.
        ld a,b
        or a
        jp z,wave_impact
        ld a,(_voice_bank)
        ld (_rROMB0),a
        ld d,b
        ld a,(_voice_ptr)
        ld e,a
        add a,#16
        ld (_voice_ptr),a
        jr nc,wave_add_voice
        ld a,d
        res 5,a
        inc a
        ld hl,#_voice_end
        cp (hl)
        jr nz,wave_store_voice
        xor a
wave_store_voice:
        ld (_voice_ptr+1),a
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
        ; D now holds the voice page. B is free for the same mask.
        ld b,#0xee
        .rept 16
            ld a,(de)
            inc e
            add a,(hl)
            and b
            rrca
            ld (hl+),a
        .endm
wave_impact:
        ; Impact is the last source. No further attenuation is needed.
        ld a,(_hit_bank)
        ld (_rROMB0),a
        ld d,c
        ld a,(_hit_ptr)
        ld e,a
        add a,#16
        ld (_hit_ptr),a
        jr nc,wave_add_hit
        ld a,d
        res 5,a
        inc a
        ld hl,#_hit_end
        cp (hl)
        jr nz,wave_store_hit
        xor a
wave_store_hit:
        ld (_hit_ptr+1),a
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
        ; Bit 1 still tells us whether the last packet was flat even
        ; when VBlank played it. Publishing the next packet clears bit 2.
        bit 1,a
        ld a,#2
        jr z,wave_queued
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

        ; Called only with IME off and IF.2 set during a CGB fade.
        ; Do not acknowledge TIMA here. Its interrupt still owns the
        ; mix for the next period, including bank changes and draining
        ; the last packet. Preserve BC, DE and HL for the palette loop.
_play_due_wave::
        ld a,(_audio_hold)
        or a
        ret nz
        ld a,(_buffered)
        or a
        ret z
        cp #3
        ret nc
        or #4
        ld (_buffered),a
        push hl
        play_wave
        pop hl
        ret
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
        hit_end = fx_end_page[id];
    } else {
        voice_ptr = fx_ptr[id];
        voice_bank = fx_bank[id];
        voice_end = fx_end_page[id];
    }
}
/* Removing a channel from NR51 silences it without retriggering a
 * note. Pausing freezes both cursors. Hardware envelopes still decay,
 * so a note can end while muted. The next attack resumes normally. */
void hold_audio(uint8_t hold) __critical {
    audio_hold = hold;
    NR51_REG = !hold && track == TRACK_GB ? 0xff : 0x44;
}

void music(uint8_t next) __critical {
    track = next;
    audio_hold = 0;
    drum_left = 0;
    music_bank = next == TRACK_GB ? 125 : MUSIC_FIRST_BANK;
    music_cursor = MUSIC_START;
    voice_ptr = hit_ptr = buffered = 0;
    NR51_REG = 0x44;
    NR12_REG = NR22_REG = NR42_REG = 0;
    NR30_REG = 0;
    if (next == TRACK_GB) {
        score_cursor = 0;
        score_delay = 1;
        NR10_REG = 0;
        NR50_REG = 0x77;
        NR51_REG = 0xff;
    }
}
uint8_t audio_busy(void) {
    return voice_ptr != 0 || hit_ptr != 0 || buffered;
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
    music(TRACK_OFF);
    TMA_REG = 0xf0;
    TIMA_REG = 0xf0;
    set_interrupts(VBL_IFLAG | TIM_IFLAG);
    TAC_REG = 4;
}
