/* Pair two independent libsameboy cores via data lines only. Nothing writes
 * cartridge state. Commands are normal joypad events in each console. */
#include <sameboy/gb.h>
#include "record.h"
#include <string.h>
#include <stdlib.h>
#include <assert.h>

typedef struct {
    GB_gameboy_t *gb;
    uint64_t time;
    unsigned frames, match, attempts, ticks, pause, connected;
    uint8_t *ram;
    uint32_t pixels[160*144];
    bool vbl,ready,active,skip;
    FILE *out;
} Unit;
static Unit unit[2];
static bool line, unplug;
static unsigned bits, split;
static uint16_t at_left,at_right,at_ball,at_in1,at_in2,at_rng,at_on_floor,at_server,at_match_seed,at_paused,at_link_status,at_hz,at_goal;
#define R(k) u->ram[at_##k]
#define R16(k) (R(k)+u->ram[at_##k+1]*256)
static uint32_t rgb(GB_gameboy_t *g,uint8_t r,uint8_t v,uint8_t b){(void)g;return r|(v<<8)|(b<<16);}
static void start(GB_gameboy_t *gb,bool b){(void)gb;line=b;}
static bool done(GB_gameboy_t *gb){
    (void)gb;
    ++bits;
    if(unplug)return true;
    bool ret=GB_serial_get_data_bit(unit[1].gb);
    GB_serial_set_data_bit(unit[1].gb,line);
    return ret;
}
static void blank(GB_gameboy_t *gb,GB_vblank_type_t type){
    if(type!=GB_VBLANK_TYPE_NORMAL_FRAME)return;
    Unit *u=unit+(gb==unit[1].gb);
    if(u->skip)u->vbl=true;
    if(u->ready){
        u->frames++;
        u->vbl=true;
        if(u->active) {
            u->match++;
            if(R(paused))u->pause++;
            if(R(link_status)==3)u->connected++;
        }
    }
}
static bool mark(GB_gameboy_t *gb,uint16_t addr,uint8_t val){
    if(addr!=0xcf00)return true;
    Unit *u=unit+(gb==unit[1].gb);
    switch(val) {
    case 0x60:u->skip=true;break;
    case 0x73:u->ready=false;break;
    case 0x71:u->skip=false;u->ready=true;u->active=false;break;
    case 0x72:u->ready=true;u->active=true;fprintf(u->out,"N 0 %d\n",R16(match_seed));break;
    case 0x55:fprintf(u->out,"S %u\n",R(server));break;
    case 0x56:fprintf(u->out,"W %u\n",R(server));break;
    case 0x32:{
        ++u->ticks;
        Player l,r;Ball b;Input a,c;
        memcpy(&b,&R(ball),22);memcpy(&l,&R(left),15);memcpy(&r,&R(right),15);
        memcpy(&a,&R(in1),3);memcpy(&c,&R(in2),3);
        fprintf(u->out,"T %d %d %d %d %d %d ",a.x,a.y,a.hit,c.x,c.y,c.hit);
        record(u->out,R(on_floor),&b,&l,&r,&a,&c,R16(rng));
        break;
    }
    }
    return true;
}
static unsigned keys(Unit *u,int side) {
    if(u->skip)return 64;
    unsigned n=u->active?u->match:u->frames;
    if(!u->active) {
        if(n==6||n==13||(side&&n==20))return 1;
        if(!side&&(n==27||n==41))return 8;
        if(!side&&n==34)return 1;
        if(!side&&n==48)return 2;
        return n==(side?30:62)?128:0;
    }
    if(n==(side?940:860))return 128;
    if(n<240)return 0;
    return (n%(side?147:113)<63?1:2)|((n%(side?83:91))<8?16:0)|((n%(side?27:33))==5?32:0);
}
int main(int argc,char **argv){
    if(argc!=9){fprintf(stderr,"cable ROM NOI BOOT1 BOOT2 dmg|cgb dmg|cgb frame_limit prefix\n");return 2;}
    FILE *map=fopen(argv[2],"r");assert(map);
    char row[256],sym[120],path[512];unsigned address;
    while(fgets(row,sizeof row,map)){
        if(sscanf(row,"DEF _%119s %x",sym,&address)!=2||address<0xc000||address>0xdfff)continue;
#define FIND(k) if(!strcmp(#k,sym))at_##k=address-0xc000;
        FIND(left)FIND(right)FIND(ball)FIND(in1)FIND(in2)FIND(rng)FIND(on_floor)FIND(server)FIND(match_seed)FIND(paused)FIND(link_status)FIND(hz)FIND(goal)
    }
    fclose(map);
    unsigned limit=atoi(argv[7]);
    for(int i=0;i<2;i++){
        Unit *u=&unit[i];
        GB_gameboy_t *g=u->gb=GB_init(GB_alloc(),!strcmp(argv[5+i],"cgb")?GB_MODEL_CGB_E:GB_MODEL_DMG_B);
        GB_set_turbo_mode(g,true,true);
        GB_set_emulate_joypad_bouncing(g,false);GB_set_pixels_output(g,u->pixels);
        GB_set_rgb_encode_callback(g,rgb);
        GB_set_vblank_callback(g,blank);GB_set_write_memory_callback(g,mark);
        if(GB_load_boot_rom(g,argv[3+i])||GB_load_rom(g,argv[1]))return 3;
        u->ram=GB_get_direct_access(g,GB_DIRECT_ACCESS_RAM,NULL,NULL);
        snprintf(path,sizeof path,"%s%d.trace",argv[8],i+1);
        u->out=fopen(path,"w");assert(u->out);
    }
    GB_set_serial_transfer_bit_start_callback(unit[0].gb,start);
    GB_set_serial_transfer_bit_end_callback(unit[0].gb,done);
    while(unit[0].time<((uint64_t)(limit+1200)*140448)){
        int side=unit[0].time>unit[1].time;
        Unit *u=&unit[side];
        u->time+=GB_run(u->gb);
        if(u->vbl){
            u->vbl=false;
            GB_set_key_mask(u->gb,keys(u,side));
            if(!unplug && unit[0].connected>=limit && unit[0].ticks==unit[1].ticks){
                unplug=true;split=unit[0].frames;
            }
            if(unplug && unit[0].frames>split+110)break;
        }
    }
    int ok=unit[0].ticks==unit[1].ticks&&unit[0].ticks>100;
    for(int i=0;i<2;i++){
        Unit *u=&unit[i];
        printf("J%d %s linked=%u ticks=%u paused_frames=%u hz=%d goal=%d bits=%u timeout=%d\n",i+1,argv[5+i],u->connected,u->ticks,u->pause,R(hz),R(goal),bits,R(link_status)==4);
        if(!u->pause||R(link_status)!=4||R(hz)!=30||R(goal)!=10)ok=0;
        fclose(u->out);GB_free(u->gb);GB_dealloc(u->gb);
    }
    return ok?0:1;
}
