// Bounded static PNG -> unassociated RGBA8. No Canvas round-trip: retain RGB
// under transparent texels and avoid browser ICC/premultiplication changes.
(function(root){
'use strict';
const fail=message=>{throw new Error(message)},need=(condition,message)=>{if(!condition)fail(message)};
const table=Uint32Array.from({length:256},(_,n)=>{for(let k=0;k<8;k++)n=n&1?0xedb88320^(n>>>1):n>>>1;return n>>>0});
function crc(bytes,start,end){let n=0xffffffff;for(let i=start;i<end;i++)n=table[(n^bytes[i])&255]^(n>>>8);return(n^0xffffffff)>>>0;}
function parse(input){
 const bytes=input instanceof Uint8Array?input:new Uint8Array(input),view=new DataView(bytes.buffer,bytes.byteOffset,bytes.byteLength);
 need(bytes.length>=45&&bytes.length<=128*1048576,'Invalid PNG size');need([137,80,78,71,13,10,26,10].every((v,i)=>bytes[i]===v),'Invalid PNG signature');
 let width=0,height=0,channels=0,color=-1,palette=null,alpha=null,ended=false,closed=false,seenData=false,seenTransparency=false,count=0;const parts=[];
 for(let offset=8;offset<bytes.length;){
  need(++count<=65536&&offset+12<=bytes.length,'Truncated PNG chunk');const size=view.getUint32(offset),end=offset+12+size;need(end<=bytes.length,'Truncated PNG chunk');
  const kind=String.fromCharCode(...bytes.subarray(offset+4,offset+8));need(/^[A-Za-z]{4}$/.test(kind),'Invalid PNG chunk type');need(crc(bytes,offset+4,offset+8+size)===view.getUint32(offset+8+size),'PNG chunk CRC mismatch');const data=bytes.subarray(offset+8,offset+8+size);
  if(count===1)need(kind==='IHDR','Missing PNG header');
  if(kind==='IHDR'){
   need(count===1&&size===13,'Invalid PNG header');width=view.getUint32(offset+8);height=view.getUint32(offset+12);color=data[9];channels=({0:1,2:3,3:1,4:2,6:4})[color];
   need(width>0&&height>0&&width<=4096&&height<=4096,'PNG dimensions exceed 4096');need(data[8]===8&&channels&&data[10]===0&&data[11]===0&&data[12]===0,'Unsupported PNG format: requires non-interlaced 8-bit RGB/RGBA, grayscale or indexed color');
  }else if(kind==='PLTE'){
   need(!palette&&!seenData&&size>0&&size<=768&&size%3===0&&color!==0&&color!==4,'Invalid PNG palette');palette=data;
  }else if(kind==='tRNS'){
   need(!seenTransparency&&!seenData,'Invalid PNG transparency order');seenTransparency=true;
   if(color===3)need(palette&&size>0&&size<=palette.length/3,'Invalid PNG palette transparency');
   else if(color===0)need(size===2&&data[0]===0,'Invalid PNG grayscale transparency');
   else if(color===2)need(size===6&&data[0]===0&&data[2]===0&&data[4]===0,'Invalid PNG RGB transparency');
   else fail('Invalid PNG transparency');alpha=data;
  }else if(kind==='IDAT'){
   need(!closed&&(color!==3||palette),'Invalid PNG data order');seenData=true;parts.push(data);
  }else if(kind==='IEND'){
   need(size===0&&seenData&&end===bytes.length,'Invalid PNG end');ended=true;break;
  }else need((bytes[offset+4]&32)!==0,'Unsupported PNG critical chunk: '+kind);
  if(seenData&&kind!=='IDAT')closed=true;offset=end;
 }
 need(ended,'Missing PNG end');return{width,height,channels,color,palette,alpha,parts};
}
function inspect(input){const{width,height}=parse(input);return{width,height};}
function paeth(a,b,c){const p=a+b-c,x=Math.abs(p-a),y=Math.abs(p-b),z=Math.abs(p-c);return x<=y&&x<=z?a:y<=z?b:c;}
async function decode(input){
 const p=parse(input),stride=p.width*p.channels,expected=(stride+1)*p.height;need(expected<=96*1048576,'PNG decoded data exceeds limit');need(typeof DecompressionStream==='function','PNG decoding requires a current browser with DecompressionStream support');
 const raw=new Uint8Array(expected),reader=new Blob(p.parts).stream().pipeThrough(new DecompressionStream('deflate')).getReader();let used=0;
 try{while(true){const{done,value}=await reader.read();if(done)break;need(value.length<=expected-used,'PNG inflated data exceeds declared dimensions');raw.set(value,used);used+=value.length;}need(used===expected,'Truncated PNG image data');}catch(error){try{await reader.cancel();}catch{}throw new Error('Invalid PNG compressed data: '+error.message);}finally{reader.releaseLock();}
 for(let y=0;y<p.height;y++){
  const row=y*(stride+1)+1,filter=raw[row-1],prev=row-(stride+1);need(filter<=4,'Invalid PNG row filter');
  for(let x=0;x<stride;x++){const a=x>=p.channels?raw[row+x-p.channels]:0,b=y?raw[prev+x]:0,c=y&&x>=p.channels?raw[prev+x-p.channels]:0;const prediction=filter===1?a:filter===2?b:filter===3?(a+b)>>>1:filter===4?paeth(a,b,c):0;raw[row+x]=(raw[row+x]+prediction)&255;}
 }
 const pixels=new Uint8Array(p.width*p.height*4);
 for(let y=0;y<p.height;y++)for(let x=0;x<p.width;x++){
  const s=y*(stride+1)+1+x*p.channels,d=(y*p.width+x)*4;
  if(p.color===6)pixels.set(raw.subarray(s,s+4),d);
  else if(p.color===2){pixels.set(raw.subarray(s,s+3),d);pixels[d+3]=p.alpha&&raw[s]===p.alpha[1]&&raw[s+1]===p.alpha[3]&&raw[s+2]===p.alpha[5]?0:255;}
  else if(p.color===3){const i=raw[s];need(i<p.palette.length/3,'PNG palette index out of bounds');pixels.set(p.palette.subarray(i*3,i*3+3),d);pixels[d+3]=p.alpha&&i<p.alpha.length?p.alpha[i]:255;}
  else{pixels[d]=pixels[d+1]=pixels[d+2]=raw[s];pixels[d+3]=p.color===4?raw[s+1]:p.alpha&&raw[s]===p.alpha[1]?0:255;}
 }
 return{width:p.width,height:p.height,pixels};
}
root.RedlinePNG={inspect,decode};
})(globalThis);
