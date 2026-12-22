; Read these routines alongside their C models.
;   _six         decideWhetherInputPowerHit     best_hit in physics.c
;   _fast_shot   table lookup                   fast_shot in tests/lookup.c
;   _regular     step-by-step prediction        predict in physics.c
;
; The SDCC SM83 ABI returns 16-bit integers in BC and bytes in A. The routines share
; scratch RAM and must run outside interrupts. All three execute in fixed ROM at
; $0000..$3fff and only use $4000..$7fff for data.
.module predict
.globl _ball, _rROMB0, __current_bank
.area _CODE

; Update the GBDK shadow first. If the timer interrupts between these two writes, wave_isr
; will restore the new bank.
.macro map_bank
    ldh (__current_bank),a
    ld (_rROMB0),a
.endm

; A = vx towards the other court (+/-10 or +/-20), DE = even vy. Return landing X in BC,
; or $ffff to request simulation outside the table domain.
;
; 1. Vertical acceleration is independent of X until the ball descends into net range.
; Skip that part of the flight with flight.bin.
_fast_shot::
    bit 7,a
    jr z,shot_speed
    cpl
    inc a
shot_speed:
    ld c,#56
    cp #10
    jr z,shot_vertical_index
    ld c,#60
shot_vertical_index:
    ; 80 even velocities in [-80,78]. Each bank holds 20. A few subtractions cost less
    ; than a 16-bit division.
    ld hl,#80
    add hl,de
    ld a,h
    or a
    jp nz,shot_wide
    ld a,l
    srl a
    cp #80
    jp nc,shot_wide
    ; Start at t=0. L holds Y (Ball.y is at offset 13, checked in
    ; physics.c). E is the byte offset into the horizontal path.
    ld b,a
    ld a,(_ball+13)
    ld l,a
    ld a,b
    ld e,#0
shot_vertical:
    ; A = vertical page, L = current Y, E = 2*t. A fast net bounce
    ; can re-enter here without restarting horizontal motion.
    ld b,#4
shot_find_bank:
    cp #20
    jr c,shot_read_flight
    inc b
    sub #20
    jr shot_find_bank
shot_read_flight:
    ld h,a
    ld a,b
    map_bank
    ld b,e
    ; HL = $4000 + 3 * (page * 256 + y).
    ld e,l
    ld d,h
    add hl,hl
    add hl,de
    set 6,h
    ld a,(hl+)
    add a,a
    add a,b
    ld b,a
    ld a,(hl+)
    ld d,a
    ld e,(hl)
shot_horizontal:
    ; 2. B = 2*t, C = base bank (56 or 60), D = y, E = vy. Each horizontal path has 64
    ; pairs. Select the bank with x/128 and the byte within it with (x mod 128)*128 + 2*t.
    ; The low nine bits store X. Bit 9 means leftward travel.
    ld hl,#_ball
    ld a,(hl+)
    ld h,(hl)
    ld l,a
    add hl,hl
    ld a,h
    add a,c
    map_bank
    ld a,l
    rrca
    rrca
    ld l,#0
    bit 7,a
    jr z,shot_path_index
    set 7,l
shot_path_index:
    and #0x3f
    or #0x40
    ld h,a
    ld a,b
    or l
    ld l,a
    ld a,d
    ; y == 255 means the vertical path already hit the floor. Return X(t-1) since the
    ; scoring tick stops horizontal motion.
    cp #255
    jr nz,shot_scan
    dec hl
    dec hl
    ld a,(hl+)
    ld b,(hl)
    ld c,a
    res 1,b
    jp shot_return
shot_scan:
    ; Scan until a net bounce or the floor. Net X spans 192..240 inclusive.
    ; A set bit 8 rules out the entire strip.
    ld a,(hl+)
    ld b,(hl)
    inc hl
    bit 0,b
    jr nz,shot_fall
    cp #192
    jr c,shot_fall
    cp #241
    jr c,shot_at_net
shot_fall:
    ld (spare_x),a
shot_advance_y:
    ld a,d
    add a,e
    jr c,shot_on_ground
    cp #253
    jr nc,shot_on_ground
    ld d,a
    inc e
    jr shot_scan
shot_on_ground:
    ld a,(spare_x)
    ld c,a
    res 1,b
    jp shot_return
shot_at_net:
    ; 3. Predicted net bounce. Each vertical speed 1..24 has a bank with four groups for
    ; horizontal speed and direction.
    ;   Address = $4000 + group*4096 + (x-192)*80 + y-177.
    ; Multiply by 80 as (4*n+n)*16.
    ld (spare_x),a
    ; A very steep shot can start its scan above the net.
    ld a,d
    cp #177
    jr c,shot_advance_y
    ld a,e
    cp #25
    jr nc,shot_fast_bounce
    add a,#31
    map_bank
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
    jr z,shot_width_set
    or #0x20
shot_width_set:
    bit 1,b
    jr z,shot_direction_set
    or #0x10
shot_direction_set:
    or h
    ld h,a
    ; The result is a signed distance in units of ten. Sign extend before multiplying by
    ; (4+1)*2 and adding the starting X.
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
shot_return:
    ; The match code expects the atlas in bank 1 on return.
    ld a,#1
    map_bank
    ret
shot_fallback:
    ld bc,#0xffff
    jp shot_return

shot_fast_bounce:
    ; The forecast reverses a descent before moving. Above speed 24
    ; we can jump to the ceiling instead of simulating the rest of the
    ; rally. Horizontal motion is independent of every net bounce.
    ; HL points to the pair AFTER the current X. Recover 2*t.
    ld a,l
    and #0x7f
    sub #2
    ld b,a
    jr shot_rise

shot_wide:
    ; A second smash can double the incoming speed again. Handle
    ; magnitudes up to NET_TOP. Beyond that the ceiling and the net
    ; can interact in one step, so keep the full simulation.
    ld a,d
    or a
    jr z,shot_down
    inc a
    jr nz,shot_fallback
    xor a
    sub e
    jr z,shot_fallback
    cp #177
    jr nc,shot_fallback
    ld e,a
    ld a,(_ball+13)
    ld d,a
    ld b,#0
    jr shot_rise
shot_down:
    ld a,e
    cp #177
    jr nc,shot_fallback
    ld a,(_ball+13)
    ld d,a
    ld b,#0
    jp shot_horizontal

shot_rise:
    ; D = height, E = positive upward speed, B = 2*t. The smallest
    ; speed here is 25. Its rise of 25 + ... + 1 = 325 exceeds the
    ; entire 252-unit court. Until the ceiling, vy stays negative and
    ; the smash rule cannot change it. See tests/lookup.c.
    ld a,d
    sub e
    jr c,shot_ceiling
    ld d,a
    dec e
    inc b
    inc b
    jr shot_rise
shot_ceiling:
    ; On crossing y=0 the original replaces vy with +1 BEFORE moving.
    ; After that tick the state is y+1, vy=+2, and t+1. Reuse the
    ; vertical table, keeping the original horizontal path and speed.
    ld l,d
    inc l
    ld e,b
    inc e
    inc e
    ld a,#41 ; (+2 + 80) / 2
    jp shot_vertical

; Iterative predictor. On entry px, py, pv and dx hold a copy of the ball. power_path
; selects the net rule. The caller has checked that vy fits a signed byte. HL=x-20,
; DE=sign-extended dx, B=y, C=vy. Moving the origin lets a single unsigned test catch both
; walls. A negative x-20 wraps outside 0..412.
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
    jr nc,predict_init_budget
    dec h
predict_init_budget:
    ; Match the physics.js loop bound. The low counter expires after 232 steps, then three
    ; more times after 256. Total 232 + 3*256 = 1000.
    ld a,#232
    ldh (budget_lo),a
    ld a,#4
    ldh (budget_hi),a
predict_next_position:
    ld a,b
    cp #177
    ; Most of a long flight stays above the net. Let this path fall
    ; through, keeping the less frequent checks out of the loop body.
    jr nc,predict_check_net
predict_vertical_step:
    ; For positive vy, an 8-bit carry means the ball crossed the floor. For negative vy, a
    ; missing carry means the ball crossed the ceiling, which sets vy to +1.
    bit 7,c
    ld a,b
    jr nz,predict_rising
    add a,c
    jr c,predict_land
    cp #253
    jr nc,predict_land
    jr predict_apply_gravity
predict_rising:
    add a,c
    jr c,predict_apply_gravity
    ld c,#1
    ld a,b
    inc a
predict_apply_gravity:
    ld b,a
    inc c
    ldh a,(budget_lo)
    dec a
    ldh (budget_lo),a
    jr z,predict_more_steps
predict_horizontal_step:
    add hl,de
    ld a,h
    or a
    jr z,predict_next_position
    dec a
    jr nz,predict_reflect_x
    ld a,l
    cp #157
    jr c,predict_next_position
predict_reflect_x:
    ; x + dx fell outside the court. Adding -dx twice gives x - dx.
    xor a
    sub e
    ld e,a
    sbc a,a
    sub d
    ld d,a
    add hl,de
    add hl,de
    jr predict_next_position
predict_more_steps:
    ldh a,(budget_hi)
    dec a
    ldh (budget_hi),a
    jr nz,predict_horizontal_step
predict_land:
    ld de,#20
    add hl,de
    ld c,l
    ld b,h
    ret

predict_check_net:
    ld a,h
    or a
    jr nz,predict_vertical_step
    ld a,l
    ; 172 = 192 - 20. Exactly 49 positions lie inside the net.
    sub #172
    cp #49
    jr nc,predict_vertical_step
    ld a,(_power_path)
    or a
    jr nz,predict_net_top
    ld a,b
    cp #192
    jr nc,predict_net_side
predict_net_top:
    bit 7,c
    jr nz,predict_vertical_step
    xor a
    sub c
    ld c,a
    jr predict_vertical_step
predict_net_side:
    ld a,l
    ; 196 = 216 - 20. The side pushes the ball towards its own half.
    cp #196
    jr nc,predict_push_right
    bit 7,e
    jr nz,predict_vertical_step
    jr predict_reverse_x
predict_push_right:
    bit 7,e
    jr z,predict_vertical_step
predict_reverse_x:
    xor a
    sub e
    ld e,a
    sbc a,a
    sub d
    ld d,a
    jr predict_vertical_step

.area _DATA
spare_x: .ds 1
; _regular uses every register for position and velocity. Keep the
; two-byte loop counter in high RAM so LDH saves eight T-cycles on
; every simulated step, including the long flights over the net.
.area _HRAM
budget_lo: .ds 1
budget_hi: .ds 1


; decideWhetherInputPowerHit (FUN_00402630). Try two speeds, each in the order [random
; first direction, straight, opposite direction]. Accept the first good shot. A=1 leaves
; trial_x and trial_y ready for the CPU player's input. A=0 means no candidate landed far
; enough from the opponent.
.globl _trial_v,_trial_y,_trial_x,_trial_dir,_trial_side,_rival_x,_fallback_shot
.area _CODE
_six::
    ld a,#1
    ld (_trial_x),a
trial_try_three:
    ld a,(_trial_dir)
    ld (_trial_y),a
    call trial_try_one
    or a
    ret nz
    xor a
    ld (_trial_y),a
    call trial_try_one
    or a
    ret nz
    ld a,(_trial_dir)
    cpl
    inc a
    ld (_trial_y),a
    call trial_try_one
    or a
    ret nz
    ld a,(_trial_x)
    or a
    ret z
    xor a
    ld (_trial_x),a
    jr trial_try_three
trial_try_one:
    ld hl,#_trial_v
    ld de,#0
    ld a,(_trial_y)
    or a
    jr z,trial_vx
    bit 7,a
    jr nz,trial_up
    ld a,(hl+)
    ld e,a
    ld d,(hl)
    jr trial_vx
trial_up:
    xor a
    sub (hl)
    ld e,a
    inc hl
    ld a,#0
    sbc a,(hl)
    ld d,a
trial_vx:
    ld a,(_trial_x)
    or a
    ld a,#10
    jr z,trial_speed
    add a,a
trial_speed:
    ld b,a
    ld a,(_ball+1)
    or a
    jr nz,trial_leftward
    ld a,(_ball)
    cp #216
    ld a,b
    jr c,trial_simulate
trial_leftward:
    xor a
    sub b
trial_simulate:
    call _fast_shot
    bit 7,b
    jr z,trial_court
    call _fallback_shot
trial_court:
    ld a,(_trial_side)
    or a
    jr nz,trial_right_player
    ld a,b
    or a
    jr nz,trial_distance
    ld a,c
    cp #216
    jr c,trial_reject
    jr trial_distance
trial_right_player:
    ld a,b
    or a
    jr nz,trial_reject
    ld a,c
    cp #217
    jr nc,trial_reject
trial_distance:
    ; An absolute distance greater than 64 is equivalent to checking whether
    ; (uint16_t)(landing + 64 - opponent) exceeds 128. A negative difference wraps to a
    ; large unsigned value. The court is only 432 units wide, so adding 64 is safe.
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
    jr nz,trial_accept
    ld a,l
    cp #129
    jr nc,trial_accept
trial_reject:
    xor a
    ret
trial_accept:
    ld a,#1
    ret
