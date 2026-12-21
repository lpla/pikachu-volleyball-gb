import {readFileSync as read, writeFileSync as write} from 'node:fs';
const cart=read('build/base.gb');
if(cart.length!==128*16384||cart[0x143]!==0x80||cart[0x147]!==0x19)throw Error('check MBC5 dual-mode header');
const symbols=new Map([...read('build/base.noi','utf8').matchAll(/^DEF (\S+) 0x([\da-f]+)/gmi)].map(m=>[m[1],parseInt(m[2],16)]));
if(symbols.get('_shadow_OAM')!==0xc000)throw Error('OAM base changed');
for(const [addr,name] of [[0x48,'_sky_isr'],[0x50,'_wave_isr']]){
    if(cart[addr]!==0xc3 || cart.readUInt16LE(addr+1)!==symbols.get(name))throw Error('broken vector '+name);
}
for(const [id,n] of [['flight',4],['audio',8],['shots',32],['opening',64]]){
    const src=read('build/'+id+'.bin');
    if(cart.subarray(n*16384,n*16384+src.length).some(x=>x!==255&&x!==0))throw Error('bank collision '+id);
    cart.set(src,n*16384);
}
cart[334]=cart[335]=0;
cart.writeUInt16BE(cart.reduce((s,n)=>s+n,0)&65535,334);
write('build/PikaVolley.gb',cart);
const hex=(n,d=4)=>n.toString(16).padStart(d,'0');
let sym='; PikaVolley for SameBoy / BGB\n';
for(const [name,n] of symbols)if(/^_[a-z][A-Za-z0-9_]*$/.test(name)&&n>=0x200&&n<0x30000&&!(n>=0xff00&&n<0x10000))
    sym+=hex(n>>16,2)+':'+hex(n&65535)+' '+name.slice(1)+'\n';
write('build/PikaVolley.sym',sym);
