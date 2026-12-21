#include <gb/gb.h>
#include <gb/metasprites.h>
#include <gb/cgb.h>
#include "physics.h"
#include "video.h"
#include "art.h"
#include "sky.h"

static uint8_t text_line[20];
static const uint8_t frames[]={0,5,10,15,17,18,23};
static const uint8_t banner_map[]={BANNER,BANNER+1,BANNER+2,BANNER+3,BANNER+4,BANNER+5,BANNER+6,BANNER+7,BANNER+8,BANNER+9,BANNER+10,BANNER+11,BANNER+12,BANNER+13,BANNER+14,BANNER+15};
static uint8_t wave_pos,previous_height,footer_on,ply,puff_time,puff_last;
static const uint8_t swell[]={0,0,1,1,2,2,2,1,1,0,0};
static const uint8_t tide[]={0,0,0,0,0,1,1,2,2,3,3,4,4,5,5,6,6,7,7,8,8,8,8,7,7,7,7,6,6,6,6,5,5,5,5,4,4,4,4,3,3,3,3,2,2,2,2,1,1,1,1,0,0,0,0,0,0,0,0,0};
extern volatile uint8_t wind_locked;
void beach_step(void){
    extern uint8_t hz;
    uint8_t add=hz==25?5:hz==20?4:6;
    ply+=add;
    if(ply<6)return;
    ply-=6;
    if(++wave_pos==sizeof(tide))wave_pos=0;
    uint8_t level=tide[wave_pos];
    if(++puff_time==11)puff_time=0;
    if(previous_height!=level){
        previous_height=level;
        set_bkg_data(OCEAN,6,surf+((uint16_t)level*96u));
    }else if(puff_last!=swell[puff_time]){
        puff_last=swell[puff_time];
        set_bkg_data(PUFF,6,clouds+(uint16_t)puff_last*96u);
    }
}

void text_at(uint8_t x,uint8_t y,const char *s){
    uint8_t n=0;
    while(*s)text_line[n++]=letters[(uint8_t)*s++];
    set_bkg_tiles(x,y,n,1,text_line);
}
void menu_screen(void) {
    DISPLAY_OFF;
    BGP_REG=0xe4;LCDC_REG=0x41;
    sky(0);
    HIDE_SPRITES;
    hide_sprites_range(0,40);
    if(_cpu==CGB_TYPE){
        set_bkg_palette(0,7,menu_pal);
        set_bkg_attributes(0,0,20,18,title_attr);
    }
    set_bkg_data(0,TITLE_COUNT,title_tiles);
    set_bkg_tiles(0,0,20,18,title);
    text_at(3,9,"MODO");
    text_at(3,11,"RITMO");
    text_at(3,13,"PUNTOS");
    text_at(3,15,"AUDIO");
}
void banner(uint8_t id) {
    if(id) {
        set_bkg_data(BANNER,16,&banners[(uint16_t)(id-1u)<<8]);
        if(!wind_locked) {
            wind_locked=1;
            set_bkg_tiles(6,5,8,2,banner_map);
        }
    } else if(wind_locked) {
        set_bkg_tiles(6,5,8,1,&scene[106]);
        set_bkg_tiles(6,6,8,1,&scene[126]);
        wind_locked=0;
    }
}
void points(uint8_t side,uint8_t score) {
    uint8_t x=side ? 17 : 2;
    uint8_t idx=side?COUNTER+8:COUNTER+4;
    if(score>=10){
        if(score==10){
            const uint8_t one[]={COUNTER,COUNTER+1,COUNTER+2,COUNTER+3};
            set_bkg_tiles(x-2,0,2,2,one);
        }
        score-=10;
    }
    if(!score){
        uint8_t data[4]={idx,idx+1,idx+2,idx+3};
        set_bkg_tiles(x,0,2,2,data);
    }
    set_bkg_data(idx,4,digits+((uint16_t)score<<6));
}
void no_points(void){
    set_bkg_tiles(2,0,2,2,scene);
    set_bkg_tiles(17,0,2,2,scene);
}
void field_screen(uint8_t target){
    DISPLAY_OFF;
    BGP_REG=0xe4;LCDC_REG=0x41;
    sky(0);
    HIDE_SPRITES;
    hide_sprites_range(0,40);
#if BG_COUNT>128
    set_bkg_data(0,128,bg_tiles);
    set_bkg_data(BG_CONT,BG_COUNT-128,bg_tiles+2048);
#else
    set_bkg_data(0,BG_COUNT,bg_tiles);
#endif
    puff_time=puff_last=ply=wave_pos=previous_height=footer_on=wind_locked=0;
    set_sprite_data(0,OBJ_COUNT,obj_tiles);
    set_bkg_tiles(0,0,20,18,scene);
    for(uint8_t j=2;j<10;j++){
        for(uint8_t i=0;i<12;i++)text_line[i]=scene[40];
        if(j==2 || j==7)set_bkg_tiles(20,j,12,1,sky_ext);
        else set_bkg_tiles(20,j,12,1,(j==3||j==8)?sky_ext+12:text_line);
        if(_cpu==CGB_TYPE){
            for(uint8_t i=0;i<12;i++)text_line[i]=0;
            set_bkg_attributes(20,j,12,1,text_line);
        }
    }
    sky(1);
    if(_cpu==CGB_TYPE) {
        set_bkg_palette(0,8,field_pal);
        set_sprite_palette(0,5,sprite_pal);
        set_bkg_attributes(0,0,20,18,scene_attr);
    }
    if(target){points(0,0);points(1,0);}
    light(0);
    SHOW_SPRITES;
}
void footer(uint8_t id) {
    const char *s;
    switch(id){
        case 1: s="PAUSA  SELECT - MENU";break;
        case 4: s="      GANA J1       ";break;
        case 5: s="      GANA J2       ";break;
        case 8: s="   ESPERANDO LINK   ";break;
        case 9: s="   ENLACE PERDIDO   ";break;
        default:
            if(footer_on){set_bkg_tiles(0,17,20,1,scene+340);footer_on=0;}
            return;
    }
    for(uint8_t i=0;i<20;i++)text_line[i]=hud[(uint8_t)s[i]];
    footer_on=1;
    set_bkg_tiles(0,17,20,1,text_line);
}

/* The first 22 OAM entries are always the ball and both players.
 * Hardware-facing coordinates already include the x=8, y=16 bias. */
const uint8_t *tile_ptr;
uint8_t attr,obj_y,obj_x,obj_dst;
void put_player(void);
void put_orb(void);
void put_shadow(void);
static void player(uint8_t id, const Player *p, uint8_t flip){
    uint8_t pose=frames[p->state]+p->frame;
    obj_dst=id;obj_x=scale[p->x]-4;obj_y=scale[p->y]+20;
    if(p->state==DIVE || p->state==DOWN)flip=p->dive==-1;
    attr=flip ? S_FLIPX:0;
    if(pose>27)pose=27;
    if(flip)pose+=28;
    tile_ptr=&poses[(uint16_t)pose*9u];
    put_player();
}
#define ORB(slot,x,y,shape,pal) do { \
    obj_dst=(slot)*4; obj_x=scale[x];obj_y=scale[y]+24; \
    tile_ptr=balls+4*(shape);attr=(pal);put_orb(); \
}while(0)
#define SHADOW(slot,x) do {obj_dst=(slot)*4;obj_x=scale[x];put_shadow();}while(0)
void draw(void){
    player(16,&left,0);player(52,&right,1);
    ORB(0,ball.x,ball.y,ball.rot,1);
    tile_ptr=shade;obj_y=134;attr=3;
    SHADOW(22,left.x);SHADOW(24,right.x);SHADOW(26,ball.x);
    if(ball.power) {
        // On the first two frames after a smash the ghosts pass exactly
        // through the punch coordinates. Reuse those slots for the flash.
        if(ball.radius==18) ORB(28,ball.prev,ball.py,7,4);
        else ORB(28,ball.prev,ball.py,5,1);
        /* 3+3+2+2=10. A second ghost fits only if at least one of the
         * two players cannot overlap the live ball or the ghosts are apart. */
        int16_t gap0=(int16_t)scale[ball.y]-scale[left.y];
        int16_t gap1=(int16_t)scale[ball.y]-scale[right.y];
        int16_t gap2=(int16_t)scale[ball.y]-scale[ball.oy];
        if(gap0>=20||gap0<=-20||gap1>=20||gap1<=-20||gap2>=16||gap2<=-16)
        {
            if(ball.radius==16)ORB(32,ball.older,ball.oy,7,4);
            else ORB(32,ball.older,ball.oy,6,2);
        }else hide_sprites_range(32,36);
    } else if(ball.radius>=14){
        ORB(28,ball.fx,ball.fy,7,4);hide_sprites_range(32,36);
    } else if(ball.radius>2){
        move_sprite(28,scale[ball.fx]+4,scale[ball.fy]+28);
        set_sprite_tile(28,glint[ball.radius>8?0:ball.radius>4?1:2]);
        set_sprite_prop(28,4);
        hide_sprites_range(29,36);
    } else hide_sprites_range(28,36);
}
