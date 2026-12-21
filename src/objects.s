; Shadow OAM starts at $c000 (asserted by tests). DE walks its low byte.
; For all calls the source tiles are already ordered left to right.
.module objects
.globl _tile_ptr,_attr,_obj_y,_obj_x,_obj_dst
.area _CODE
.macro beginObj
    ld hl,#_tile_ptr
    ld a,(hl+)
    ld h,(hl)
    ld l,a
    ld a,(_obj_dst)
    ld e,a
    ld d,#0xc0
    ld a,(_obj_y)
    ld b,a
    ld a,(_obj_x)
    ld c,a
.endm
.macro cell plus
    ld a,b
    ld (de),a
    inc e
    ld a,c
    add a,#plus
    ld (de),a
    inc e
    ld a,(hl+)
    ld (de),a
    inc e
    ld a,(_attr)
    ld (de),a
    inc e
.endm
.macro nextline
    ld a,b
    add a,#8
    ld b,a
.endm
_put_player::
    beginObj
    cell 0
    cell 8
    cell 16
    nextline
    cell 0
    cell 8
    cell 16
    nextline
    cell 0
    cell 8
    cell 16
    ret

_put_orb::
    beginObj
    cell 0
    cell 8
    nextline
    cell 0
    cell 8
    ret

_put_shadow::
    beginObj
    cell 0
    cell 8
    ret
