; Three sprite writers called from sprites.c. GBDK keeps a copy of OAM at $c000 (checked
; by tools/pack.mjs) and transfers it to the LCD by DMA at VBlank.
;
; HL walks the destination (Y, X, tile ID, attributes), DE walks the tile IDs. B holds the
; row Y and C the first column X. Using HL for the four writes lets us use (HL+) four
; times for each INC DE. Source tile IDs may cross a page boundary. Macros unroll the rows
; at assembly time.
.module objects
.globl _tile_ptr,_attr,_obj_y,_obj_x,_obj_dst
.area _CODE
.macro beginObj
    ld hl,#_tile_ptr
    ld a,(hl+)
    ld d,(hl)
    ld e,a
    ld a,(_obj_dst)
    ld l,a
    ld h,#0xc0
    ld a,(_obj_y)
    ld b,a
    ld a,(_obj_x)
    ld c,a
.endm
.macro cell plus
    ld a,b
    ld (hl+),a
    ld a,c
    .ifne plus
        add a,#plus
    .endif
    ld (hl+),a
    ld a,(de)
    inc de
    ld (hl+),a
    ld a,(_attr)
    ld (hl+),a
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
