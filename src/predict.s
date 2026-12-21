; Hot path of power search. SDCC sm83 register ABI, A = signed vx,
; DE = signed vy, returns BC = landing x or -1 to request scalar code.
; Only switches to ROM data while running in the fixed bank. The audio
; interrupt always restores __current_bank, including in the middle of this.
.module predict
.globl _ball, _rROMB0, __current_bank
.area _CODE
_fast_shot::
    bit 7,a
    jr z,00100$
    cpl
    inc a
00100$:
    ld c,#56
    cp #10
    jr z,00101$
    ld c,#60
00101$:
    ld hl,#80
    add hl,de
    ld a,h
    or a
    jp nz,00199$
    ld a,l
    srl a
    cp #80
    jp nc,00199$
    ld b,#4
00102$:
    cp #20
    jr c,00103$
    inc b
    sub #20
    jr 00102$
00103$:
    ld h,a
    ld a,b
    ldh (__current_bank),a
    ld (_rROMB0),a
    ld a,(_ball+13)
    ld l,a
    ld e,l
    ld d,h
    add hl,hl
    add hl,de
    set 6,h
    ld a,(hl+)
    add a,a
    ld b,a
    ld a,(hl+)
    ld d,a
    ld e,(hl)
    ; BC = (2 * time, base bank), DE = (y, vy).
    ld hl,#_ball
    ld a,(hl+)
    ld h,(hl)
    ld l,a
    add hl,hl
    ld a,h
    add a,c
    ldh (__current_bank),a
    ld (_rROMB0),a
    ld a,l
    rrca
    rrca
    ld l,#0
    bit 7,a
    jr z,00104$
    set 7,l
00104$:
    and #0x3f
    or #0x40
    ld h,a
    ld a,b
    or l
    ld l,a
    ld a,d
    cp #255
    jr nz,00106$
    dec hl
    dec hl
    ld a,(hl+)
    ld b,(hl)
    ld c,a
    res 1,b
    jp 00190$
00106$:
    ; The final low section lasts at most twelve steps.
    ld a,(hl+)
    ld b,(hl)
    inc hl
    bit 0,b
    jr nz,00107$
    cp #192
    jr c,00107$
    cp #241
    jr c,00108$
00107$:
    ld (spare_x),a
    ld a,d
    add a,e
    jr c,00110$
    cp #253
    jr nc,00110$
    ld d,a
    inc e
    jr 00106$
00110$:
    ld a,(spare_x)
    ld c,a
    res 1,b
    jp 00190$
00108$:
    ; Bank 31 + vy. Offset is group * 4096 + (x-192)*80 + y-177.
    ld (spare_x),a
    ld a,e
    cp #25
    jr nc,00199$
    add a,#31
    ldh (__current_bank),a
    ld (_rROMB0),a
    ld a,(spare_x)
    sub #192
    ld l,a
    ld h,#0
    ld e,a
    ld a,d
    sub #177
    ld d,#0
    add hl,hl
    add hl,hl
    add hl,de
    add hl,hl
    add hl,hl
    add hl,hl
    add hl,hl
    ld e,a
    add hl,de
    ld a,#0x40
    bit 2,c
    jr z,00109$
    or #0x20
00109$:
    bit 1,b
    jr z,00111$
    or #0x10
00111$:
    or h
    ld h,a
    ld a,(hl)
    ld l,a
    add a,a
    sbc a,a
    ld h,a
    ld e,l
    ld d,h
    add hl,hl
    add hl,hl
    add hl,de
    add hl,hl
    ld a,(spare_x)
    ld e,a
    ld d,#0
    add hl,de
    ld c,l
    ld b,h
00190$:
    ld a,#1
    ldh (__current_bank),a
    ld (_rROMB0),a
    ret
00199$:
    ld bc,#0xffff
    jp 00190$

; Scalar prediction used when the ball is actually hit. HL = x-20,
; DE = sign-extended dx, B = y and C = dy, regular (>191 side) rule.
; Position and velocity have already been range-checked in C.
.globl _px,_py,_pv,_dx,_power_path
_regular::
    ld a,(_dx)
    ld e,a
    add a,a
    sbc a,a
    ld d,a
    ld a,(_py)
    ld b,a
    ld a,(_pv)
    ld c,a
    ld hl,#_px
    ld a,(hl+)
    ld h,(hl)
    ld l,a
    ld a,l
    sub #20
    ld l,a
    jr nc,00200$
    dec h
00200$:
    ld a,#232
    ld (budget_lo),a
    ld a,#4
    ld (budget_hi),a
00201$:
    ld a,b
    cp #177
    jr c,00205$
    ld a,h
    or a
    jr nz,00205$
    ld a,l
    sub #172
    cp #49
    jr nc,00205$
    ld a,(_power_path)
    or a
    jr nz,00220$
    ld a,b
    cp #192
    jr nc,00202$
00220$:
    bit 7,c
    jr nz,00205$
    xor a
    sub c
    ld c,a
    jr 00205$
00202$:
    ld a,l
    cp #196
    jr nc,00203$
    bit 7,e
    jr nz,00205$
    jr 00204$
00203$:
    bit 7,e
    jr z,00205$
00204$:
    xor a
    sub e
    ld e,a
    sbc a,a
    sub d
    ld d,a
00205$:
    bit 7,c
    ld a,b
    jr nz,00206$
    add a,c
    jr c,00210$
    cp #253
    jr nc,00210$
    jr 00207$
00206$:
    add a,c
    jr c,00207$
    ld c,#1
    ld a,b
    inc a
00207$:
    ld b,a
    inc c
    ld a,(budget_lo)
    dec a
    ld (budget_lo),a
    jr nz,00208$
    ld a,(budget_hi)
    dec a
    ld (budget_hi),a
    jr z,00210$
00208$:
    add hl,de
    ld a,h
    or a
    jp z,00201$
    dec a
    jr nz,00209$
    ld a,l
    cp #157
    jp c,00201$
00209$:
    xor a
    sub e
    ld e,a
    sbc a,a
    sub d
    ld d,a
    add hl,de
    add hl,de
    jp 00201$
00210$:
    ld de,#20
    add hl,de
    ld c,l
    ld b,h
    ret

.area _DATA
spare_x: .ds 1
budget_lo: .ds 1
budget_hi: .ds 1


; The six AI trials in JS order. Precompute signed vertical velocities
; once. Return A = 1 on the first acceptable landing, 0 otherwise.
.globl _trial_v,_trial_y,_trial_x,_trial_dir,_trial_side,_rival_x,_fallback_shot
.area _CODE
_six::
    ld a,#1
    ld (_trial_x),a
00300$:
    ld a,(_trial_dir)
    ld (_trial_y),a
    call 00301$
    or a
    ret nz
    xor a
    ld (_trial_y),a
    call 00301$
    or a
    ret nz
    ld a,(_trial_dir)
    cpl
    inc a
    ld (_trial_y),a
    call 00301$
    or a
    ret nz
    ld a,(_trial_x)
    or a
    ret z
    xor a
    ld (_trial_x),a
    jr 00300$
00301$:
    ld hl,#_trial_v
    ld de,#0
    ld a,(_trial_y)
    or a
    jr z,00303$
    bit 7,a
    jr nz,00302$
    ld a,(hl+)
    ld e,a
    ld d,(hl)
    jr 00303$
00302$:
    xor a
    sub (hl)
    ld e,a
    inc hl
    ld a,#0
    sbc a,(hl)
    ld d,a
00303$:
    ld a,(_trial_x)
    or a
    ld a,#10
    jr z,00304$
    add a,a
00304$:
    ld b,a
    ld a,(_ball+1)
    or a
    jr nz,00305$
    ld a,(_ball)
    cp #216
    ld a,b
    jr c,00306$
00305$:
    xor a
    sub b
00306$:
    call _fast_shot
    bit 7,b
    jr z,00307$
    call _fallback_shot
00307$:
    ld a,(_trial_side)
    or a
    jr nz,00308$
    ld a,b
    or a
    jr nz,00309$
    ld a,c
    cp #216
    jr c,00310$
    jr 00309$
00308$:
    ld a,b
    or a
    jr nz,00310$
    ld a,c
    cp #217
    jr nc,00310$
00309$:
    ld hl,#64
    add hl,bc
    ld a,(_rival_x)
    ld e,a
    ld a,l
    sub e
    ld l,a
    ld a,(_rival_x+1)
    ld e,a
    ld a,h
    sbc a,e
    jr nz,00311$
    ld a,l
    cp #129
    jr nc,00311$
00310$:
    xor a
    ret
00311$:
    ld a,#1
    ret
