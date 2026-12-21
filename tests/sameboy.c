/* Test the actual final ROM without patches or savestates, from open boot ROMs.
 * GB_run reports 8 MHz units. The display frame has 140448 such units. */
#include <sameboy/gb.h>
#include <stdint.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <assert.h>
#include "record.h"
#define FIELDS(X) X(left) X(right) X(in1) X(in2) X(ball) X(rng) X(on_floor) X(pad) X(cpu_mask) X(match_seed) X(server) X(paused) X(screen) X(score1) X(score2) X(hz) X(goal) X(ended) X(audio) X(wait_ticks) X(break_ticks) X(slow) X(cursor) X(play_mode) X(sound) X(voice_sound)
#define DECLARE(k) static uint8_t *s_##k;
FIELDS(DECLARE)
#define R(k) (*s_##k)
#define R16(k) (s_##k[0]+256*s_##k[1])
static FILE *trace,*stats,*vid,*snd;
static char prefix[512];
static uint32_t pixels[160*144];
static uint64_t counter, lastv, begin, phys, span, peak, misses, active, steps, timing, samples, loud, samples_match;
static unsigned late_scroll,scroll_writes,max_delay;
static int skip,opening_stage,entrance[5],voice_count,impact_count,simultaneous;
static unsigned front_start,front_max,front_gaps,front_tasks;
static int in_frame,started, on_court, sequence, frame, local, line_max, oam_max, frame_end, capture, scored, matches, wins, paused_frames;
static int begin_id, step_id, diagnostics;
static void diag(GB_gameboy_t *gb, const char *s, GB_log_attributes_t a) {
    (void)gb;(void)a;
    if(diagnostics++<5) fputs(s,stderr);
    if(diagnostics>300){fprintf(stderr,"Too many emulator diagnostics\n"); exit(4);}
}
static uint8_t *oam;
static unsigned stream_frames;
static uint32_t color(GB_gameboy_t *gb, uint8_t r,uint8_t g,uint8_t b) {
    (void)gb;
    return r | (g<<8) | (b<<16) | 0xff000000u;
}
static void sample_cb(GB_gameboy_t *gb,GB_sample_t *s) {
    (void)gb;
    if(!started)return;
    ++samples;
    if(on_court) {samples_match++; if(abs(s->left)>256)++loud;}
    if(snd && stream_frames<(unsigned)capture) fwrite(s,sizeof(*s),1,snd);
}
static void picture(const char *id){
    char file[640];snprintf(file,sizeof file,"%s-%s.ppm",prefix,id);
    FILE *f=fopen(file,"wb");assert(f);
    fprintf(f,"P6\n160 144\n255\n");
    for(int i=0;i<160*144;i++)fwrite(pixels+i,1,3,f);
    fclose(f);
}
static void vblank(GB_gameboy_t *gb,GB_vblank_type_t type){
    (void)gb;
    if(type!=GB_VBLANK_TYPE_NORMAL_FRAME)return;
    lastv=counter;
    if(skip){frame_end=1;return;}
    if(!started)return;
    ++frame;
    ++local;
    frame_end=1;
    if(sequence==4&&!on_court&&opening_stage&&local==12)picture(opening_stage==1?"mark":opening_stage==2?"burst":opening_stage==3?"main":"fade");
    if(sequence==4&&local==95&&opening_stage==1)picture("studio");
    if(sequence==4&&opening_stage==2&&local==98)picture("slide");
    if(sequence==4&&opening_stage==3&&local==71)picture("link");
    if(local==4 && !on_court && !matches)picture("title");
    if(on_court){
        if(R(paused))paused_frames++;
        if(matches==1) {
            if(local==13)picture("start");
            if(local==182)picture("serve");
            if(local==209)picture("play");
            if(local==320)picture("rally");
            if(R(paused)&&paused_frames==3)picture("pause");
            if(R(ended)&&R(wait_ticks)==0&&R(score2)+R(score1)==R(goal)+1 && !(local%110))picture("end");
        }
        int scan[160]={0},objects=0;
        for(int i=0;i<40;i++){
            int top=oam[i*4]-16;
            if(top>=144||top+8<=0) continue;
            objects++;
            for(int j=top;j<top+8;j++) if(j>=0 && j<144) {
                ++scan[j]; if(scan[j]>line_max)line_max=scan[j];
            }
        }
        if(objects>oam_max)oam_max=objects;
    }
    if(vid&&stream_frames<(unsigned)capture){fwrite(pixels,sizeof pixels,1,vid);stream_frames++;}
}
static void emit_trace(void){
    Ball b;Player l,r;Input a,c;
    memcpy(&b,s_ball,22);memcpy(&l,s_left,15);memcpy(&r,s_right,15);
    memcpy(&a,s_in1,3);memcpy(&c,s_in2,3);
    int d=R(pad);
    int x=(d&2)?-1:(d&1)?1:0, y=(d&20)?-1:(d&8)?1:0,hit=!!(d&32);
    fprintf(trace,"T %d %d %d %d %d %d ",R(cpu_mask)&1?0:x,R(cpu_mask)&1?0:y,R(cpu_mask)&1?0:hit,
            R(cpu_mask)&2?0:x,R(cpu_mask)&2?0:y,R(cpu_mask)&2?0:hit);
    record(trace,R(on_floor),&b,&l,&r,&a,&c,R16(rng));
}
static bool write_cb(GB_gameboy_t *gb,uint16_t addr,uint8_t v){
    if(addr==0xff43 && on_court){
        unsigned y=GB_safe_read_memory(gb,0xff44);
        // Verify all four writes to SCX are inside empty bands.
        if(y<144) {
            unsigned base=y<32?16:y<56?32:y<72?56:72;
            if(y<16 || (y>=20 && y<32) || (y>=40 && y<56) || (y>=61 && y<72) || y>=80)late_scroll++;
            if(y>=base&&y-base>max_delay)max_delay=y-base;
            scroll_writes++;
        }
    }
    if(addr!=0xcf00)return true;
    switch(v) {
    case 0x60:
        if(sequence==4){started=1;local=0;opening_stage=1;}
        else skip=1;
        break;
    case 0x61: if(sequence==4){local=0;opening_stage=2;entrance[1]=frame;}break;
    case 0x62: if(sequence==4){local=0;opening_stage=3;entrance[2]=frame;}break;
    case 0x73: if(sequence==4){local=0;opening_stage=4;entrance[3]=frame;}else started=0;break;
    case 0x70: on_court=0;in_frame=0;break;
    case 0x71: skip=0;started=1;on_court=0;local=0;break;
    case 0x72:
        started=on_court=1;local=0;matches++;entrance[4]=frame;opening_stage=0;
        fprintf(trace,"N %u %u\n",R(cpu_mask),R16(match_seed));
        break;
    case 0x11:
        if(!on_court){if(sequence==4&&started)front_start=frame;break;}
        begin=lastv;in_frame=1;span=0;begin_id=local;step_id=0;
        break;
    case 0x31: phys=counter;break;
    case 0x32:
        ++steps;
        if(R(voice_sound))voice_count++;
        if(R(sound))impact_count++;
        if(R(voice_sound)&&R(sound))simultaneous++;
        step_id=1;span=(counter-phys)/2;emit_trace();
        break;
    case 0x55:
        scored++;
        fprintf(trace,"S %u\n",R(server));break;
    case 0x56:
        scored++;wins++;fprintf(trace,"W %u\n",R(server));break;
    case 0x22:
        if(!on_court&&sequence==4&&front_start&&local>1){
            if(front_start!=(unsigned)frame)front_gaps++;
            unsigned cost=(unsigned)((counter-lastv)/2);
            if(cost>front_max)front_max=cost;
            ++front_tasks;
        }
        front_start=0;
        if(in_frame){
            uint64_t elapsed=(counter-begin)/2;
            if(elapsed>peak)peak=elapsed;
            if(local!=begin_id||elapsed>=70224)misses++;
            active++;timing+=elapsed;
            fprintf(stats,"%d,%d,%llu,%llu,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d\n",
                    matches,begin_id,(unsigned long long)elapsed,(unsigned long long)span,step_id,R(hz),R(goal),R(cpu_mask),R(paused),R(wait_ticks),R(slow),R(break_ticks),R(score1),R(score2),R(ended),R(audio),R16(ball),s_ball[13],s_ball[18]);
            in_frame=0;
        }
        break;
    }
    (void)gb;return true;
}
static unsigned keys(void){
    if(skip)return 64;
    if(!started)return 0;
    int n=local;
    if(!on_court){
        if(sequence==4)return opening_stage!=3?0:n==45?8:n==88?4:n==125?128:0;
        switch(sequence){
            case 1:return n==7?2:n==15?8:n==23?1:n==31?8:n==39||n==47?2:n==55?128:0;
            case 2:return n==7?1:n==15?8:n==23?2:n==31?8:n==39?1:n==47?128:0;
            case 3:return n==7?2:n==39?128:0;
            case 5:return n==7||n==15||n==23?8:n==31||n==39?1:n==47?128:0;
            default:return n==16?128:0;
        }
    }
    if(sequence==1 || sequence==3 || sequence==4) return 0;
    if(n==440||n==493)return 128;
    if(n>440&&n<493)return 0;
    if(n<171)return 0;
    return (n%127<65?1:2) | ((n%83)<9?16:0) | ((n%41)==5?32:0) | (n%31>26?8:0);
}
static FILE *output(const char *suffix){
    char file[640];snprintf(file,sizeof file,"%s.%s",prefix,suffix);
    FILE *f=fopen(file,"wb");assert(f);return f;
}
int main(int argc,char **argv){
    if(argc!=9){fprintf(stderr,"usage: sameboy ROM NOI BOOT dmg|cgb profile frames output_prefix video_frames\n");return 2;}
    int cgb=!strcmp(argv[4],"cgb");
    sequence=atoi(argv[5]);int limit=atoi(argv[6]);capture=atoi(argv[8]);
    snprintf(prefix,sizeof prefix,"%s",argv[7]);
    GB_gameboy_t *gb=GB_init(GB_alloc(),cgb?GB_MODEL_CGB_E:GB_MODEL_DMG_B);
    GB_set_log_callback(gb,diag);
    GB_set_turbo_mode(gb,true,true);
    GB_set_emulate_joypad_bouncing(gb,false);
    GB_set_pixels_output(gb,pixels);
    GB_set_rgb_encode_callback(gb,color);
    GB_set_color_correction_mode(gb,GB_COLOR_CORRECTION_DISABLED);
    if(!cgb)GB_set_palette(gb,&GB_PALETTE_GREY);
    GB_set_vblank_callback(gb,vblank);
    GB_set_sample_rate(gb,32768);GB_apu_set_sample_callback(gb,sample_cb);
    if(GB_load_boot_rom(gb,argv[3])||GB_load_rom(gb,argv[1]))return 3;
    uint8_t *w=GB_get_direct_access(gb,GB_DIRECT_ACCESS_RAM,NULL,NULL);
    oam=GB_get_direct_access(gb,GB_DIRECT_ACCESS_OAM,NULL,NULL);
    FILE *map=fopen(argv[2],"r");assert(map);
    char line[256],name[120];unsigned addr=0;
    while(fgets(line,sizeof line,map)){
        if(sscanf(line,"DEF _%119s %x",name,&addr)!=2||addr<0xc000||addr>=0xe000)continue;
#define FIND(k) if(!strcmp(name,#k))s_##k=w+(addr-0xc000);
        FIELDS(FIND)
    }
#define CHECK(k) assert(s_##k);
    FIELDS(CHECK)
    fclose(map);
    trace=output("trace");stats=output("csv");
    fprintf(stats,"match,frame,elapsed,physics,tick,hz,goal,cpu,paused,ready,slow,intermission,left,right,ended,audio,x,y,power\n");
    if(capture){vid=output("rgba");snd=output("pcm");}
    GB_set_write_memory_callback(gb,write_cb);
    while(frame<limit && counter<(uint64_t)(limit+1500)*140448){
        counter+=GB_run(gb);
        if(frame_end){frame_end=0;GB_set_key_mask(gb,keys());}
    }
    int is_color=GB_is_cgb_in_cgb_mode(gb);
    int fast=cgb?(GB_safe_read_memory(gb,0xff4d)>>7):0;
    printf("%s cgb=%d double=%d frames=%d active=%llu steps=%llu points=%d wins=%d pause=%d peak=%llu mean=%llu misses=%llu OAM=%d line=%d audio=%llu/%llu PC=%04x\n",
            prefix,is_color,fast,frame,(unsigned long long)active,(unsigned long long)steps,scored,wins,paused_frames,
            (unsigned long long)peak,(unsigned long long)(timing/(active?active:1)),(unsigned long long)misses,oam_max,line_max,
            (unsigned long long)loud,(unsigned long long)samples_match,GB_get_registers(gb)->pc);
    if(sequence==4)printf("Opening VBlanks %d %d %d %d\n",entrance[1],entrance[2],entrance[3],entrance[4]);
    if(sequence==4)printf("Front tasks=%u peak=%u gaps=%u\n",front_tasks,front_max,front_gaps);
    printf("Scroll writes=%u late=%u max_lines=%u\n",scroll_writes,late_scroll,max_delay);
    printf("Events voice=%d impact=%d simultaneous=%d\n",voice_count,impact_count,simultaneous);
    picture("last");fclose(trace);fclose(stats);
    if(vid){fclose(vid);fclose(snd);}
    GB_free(gb);GB_dealloc(gb);
    return frame!=limit||!steps||!loud||line_max>10||cgb!=is_color||fast||misses;
}
