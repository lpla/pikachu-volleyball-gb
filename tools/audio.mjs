/* FFmpeg handles audio decode and antialias filtering at build time.
 * PCM on channel 3, 32 samples (16 bytes) per 256 Hz interrupt. */
import {writeFileSync as write} from 'node:fs';
import {execFileSync} from 'node:child_process';
const base=process.argv[2]+'/src/resources/assets/sounds/';
function wave(file,fx) {
    const raw=execFileSync('ffmpeg',['-v','error','-i',base+file,'-ac','1','-ar','8192','-f','s16le','-'],{maxBuffer:2<<20});
    const v=new Int16Array(raw.buffer,raw.byteOffset,raw.length/2);
    const sorted=Int16Array.from(v,x=>Math.min(32767,Math.abs(x))).sort();
    // Headroom for adding two packed nibbles without spilling into the
    // adjacent sample. Shape the rounding residual toward high frequencies.
    const top=fx?4:7.5;
    const gain=top/Math.max(1,sorted[Math.floor(v.length*(fx ? .996 : .997))]);
    const packed=Buffer.alloc(Math.ceil(v.length/32)*16,fx?0x44:0x88);
    let residual=0;
    const quant=i=>{
        const demand=Math.max(0,Math.min(top*2,top-(v[i]||0)*gain));
        const value=Math.round(demand+0.32*residual);
        residual=demand+0.32*residual-value;
        return value;
    };
    for(let i=0;i<v.length;i+=2)packed[i>>1]=(quant(i)<<4)|quant(i+1);
    return packed;
}
const pcm=Buffer.alloc(24*16384,255);
const bgm=wave('bgm.mp3',false);
if(bgm.length>21*16384) throw Error('music banks');
pcm.set(bgm);
let table=[0],lens=[0],pos=21*16384;
for(let i=140;i<=146;i++){
    const a=wave('WAVE'+i+'_1.wav',true);
    if((pos&16383)+a.length>16384)pos=(pos+16383)&~16383;
    table.push(pos/16);lens.push(a.length/16);pcm.set(a,pos);pos+=a.length;
}
write('build/audio.bin',pcm);
write('build/audio.h','#define MUSIC_PACKETS_ASM '+(bgm.length/16)+'\nstatic const uint16_t fx_ptr[]={'+table.map(n=>16384+n*16%16384)+'};\nstatic const uint8_t fx_bank[]={'+table.map(n=>8+(n>>10))+'};\nstatic const uint16_t fx_length[]={'+lens+'};\n');
console.log('Audio 8192 Hz, music packets '+bgm.length/16+', sfx '+lens.slice(1).join('/'));
