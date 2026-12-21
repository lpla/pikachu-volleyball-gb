#include <stdlib.h>
#include "record.h"
uint8_t flight_rom[65536];
uint8_t shot_rom[524288];
int main(void) {
    FILE *shot=fopen("build/shots.bin","rb");
    if(!shot||fread(shot_rom,1,524288,shot)!=524288) return 1;
    fclose(shot);
    FILE *lut=fopen("build/flight.bin","rb");
    if(!lut||fread(flight_rom,1,65536,lut)!=65536) return 1;
    fclose(lut);
    int op,a,b,c,d,e,f;
    while(scanf("%d %d %d %d %d %d %d",&op,&a,&b,&c,&d,&e,&f)==7){
        if(op==0) new_match(a,b);
        else if(op==1) serve(a);
        else if(op==2) {
            in1=(Input){a,b,c};in2=(Input){d,e,f};
            step();
            record(stdout,on_floor,&ball,&left,&right,&in1,&in2,rng);
            if(ball.radius) ball.radius-=2;
        } else if(op==3) {
            left.ended=right.ended=1;left.won=!a;right.won=a;
        } else if(op==4) {
            ball.x=a;ball.y=b;printf("%d\n",predict(c,d,e));
        }
    }
    return ferror(stdout);
}
