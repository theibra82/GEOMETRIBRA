// Construction de l'icone isometrique native 55 x 56, RGB.
const fs = require('node:fs'), z = require('node:zlib');
const w=55,h=56,buf=Buffer.alloc(h*(3*w+1));
const vertices=[[27,7],[46,17],[46,38],[27,49],[8,38],[8,17],[27,27]];
function inside(x,y,ids){
  return ids.every((id,i)=>{
    const [a,b]=vertices[id],[c,d]=vertices[ids[(i+1)%ids.length]];
    return (c-a)*(y-b)>=(d-b)*(x-a);
  });
}
function sample(x,y){
  if(Math.hypot(Math.max(0,Math.abs(x-27)-18),Math.max(0,Math.abs(y-27.5)-18))>9)
    return 0xffffff;
  for(const [a,b] of vertices) if(Math.hypot(x-a,y-b)<2.35) return 0xffffff;
  for(const [i,j] of [[0,1],[1,2],[2,3],[3,4],[4,5],[5,0],[1,6],[3,6],[5,6]]){
    const [a,b]=vertices[i],[c,d]=vertices[j];
    const t=Math.max(0,Math.min(1,((x-a)*(c-a)+(y-b)*(d-b))/((c-a)**2+(d-b)**2)));
    if(Math.hypot(x-a-t*(c-a),y-b-t*(d-b))<0.92) return 0xffffff;
  }
  if(inside(x,y,[0,1,6,5]))return 0xffae35;
  if(inside(x,y,[5,6,3,4]))return 0x167f95;
  if(inside(x,y,[1,2,3,6]))return 0x245274;
  return 0x172b47;
}
for(let y=0;y<h;y++)for(let x=0;x<w;x++){
  const rgb=[0,0,0];
  for(let i=0;i<16;i++){
    const c=sample(x+((i%4)-1.5)/4,y+((i>>2)-1.5)/4);
    for(let k=0;k<3;k++)rgb[k]+=((c>>(16-8*k))&255)/16;
  }
  buf.set(rgb.map(Math.round),y*(w*3+1)+1+x*3);
}
function word(n){const b=Buffer.alloc(4);b.writeUInt32BE(n>>>0);return b;}
function chunk(name,data){
  const s=Buffer.concat([Buffer.from(name),data]);
  let crc=-1;
  for(const v of s){crc^=v;for(let i=0;i<8;i++)crc=(crc>>>1)^((crc&1)?0xedb88320:0);}
  return Buffer.concat([word(data.length),s,word(~crc)]);
}
fs.writeFileSync('src/icon.png',Buffer.concat([Buffer.from('89504e470d0a1a0a','hex'),
  chunk('IHDR',Buffer.concat([word(w),word(h),Buffer.from([8,2,0,0,0])])),
  chunk('IDAT',z.deflateSync(buf)),chunk('IEND',Buffer.alloc(0))]));
