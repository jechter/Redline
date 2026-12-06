// Bounded JPEG texture bridge. JPEG is opaque: Canvas readback cannot destroy
// hidden RGB through alpha premultiplication (unlike PNG, which stays separate).
(function(root){
'use strict';
const need=(ok,message)=>{if(!ok)throw new Error(message);};
function parse(input){
 const bytes=input instanceof Uint8Array?input:new Uint8Array(input),parts=[];
 need(bytes.length>=4&&bytes.length<=128*1048576,'Invalid JPEG size');need(bytes[0]===255&&bytes[1]===216,'Invalid JPEG signature');parts.push(bytes.subarray(0,2));
 let offset=2,width=0,height=0,scans=0,markers=0,ended=false;
 while(offset<bytes.length){
  need(++markers<=65536,'Too many JPEG markers');const start=offset;need(bytes[offset++]===255,'Invalid JPEG marker');while(bytes[offset]===255)offset++;need(offset<bytes.length,'Truncated JPEG marker');const marker=bytes[offset++];
  if(marker===217){need(width&&scans,'Missing JPEG image data');parts.push(bytes.subarray(start,offset));ended=true;need(offset===bytes.length,'Trailing JPEG data');break;}
  need(marker!==0&&marker!==216&&marker!==1&&!(marker>=208&&marker<=215),'Unexpected JPEG marker');
  need(offset+2<=bytes.length,'Truncated JPEG segment');const length=bytes[offset]*256+bytes[offset+1],end=offset+length;need(length>=2&&end<=bytes.length,'Truncated JPEG segment');
  if(marker>=192&&marker<=207&&![196,200,204].includes(marker)){
   need([192,193,194].includes(marker),'Unsupported JPEG coding (requires Huffman 8-bit sequential/progressive)');need(!width&&length>=11,'Invalid JPEG frame');
   const depth=bytes[offset+2];height=bytes[offset+3]*256+bytes[offset+4];width=bytes[offset+5]*256+bytes[offset+6];const channels=bytes[offset+7];
   need(width>0&&height>0&&width<=4096&&height<=4096,'JPEG dimensions exceed 4096');need(depth===8&&(channels===1||channels===3)&&length===8+3*channels,'Unsupported JPEG format (requires 8-bit grayscale or RGB/YCbCr)');
  }
  if(marker===218){
   need(width&&length>=6&&++scans<=1024,'Invalid JPEG scan');const channels=bytes[offset+2];need(channels>=1&&channels<=3&&length===6+2*channels,'Invalid JPEG scan header');
   // Bound entropy data structurally, retaining stuffed FF bytes and restart
   // markers. The platform decoder remains responsible for entropy validity.
   offset=end;let next=false;
   while(offset<bytes.length){if(bytes[offset]!==255){offset++;continue;}const at=offset;while(bytes[offset]===255)offset++;need(offset<bytes.length,'Truncated JPEG entropy data');const code=bytes[offset++];if(code===0||code>=208&&code<=215)continue;offset=at;next=true;break;}
   need(next,'Missing JPEG end');parts.push(bytes.subarray(start,offset));continue;
  }
  // Texture pixels have no EXIF rotation or embedded ICC transform. Preserve
  // JFIF and Adobe APP14, which can determine the JPEG's RGB/YCbCr coding.
  if(marker!==225&&marker!==226)parts.push(bytes.subarray(start,end));offset=end;
 }
 need(ended,'Missing JPEG end');return {width,height,parts};
}
function inspect(input){const {width,height}=parse(input);return {width,height};}
async function decode(input){
 const {width,height,parts}=parse(input);need(typeof createImageBitmap==='function','JPEG decoding requires createImageBitmap support');
 let bitmap,canvas;
 try{
  bitmap=await createImageBitmap(new Blob(parts,{type:'image/jpeg'}),{colorSpaceConversion:'none',premultiplyAlpha:'none',imageOrientation:'none'});
  need(bitmap.width===width&&bitmap.height===height,'JPEG decoder dimension mismatch');
  canvas=typeof OffscreenCanvas==='function'?new OffscreenCanvas(width,height):document.createElement('canvas');canvas.width=width;canvas.height=height;
  const context=canvas.getContext('2d',{willReadFrequently:true,colorSpace:'srgb'});need(context,'JPEG pixel readback unavailable');context.drawImage(bitmap,0,0);
  const pixels=context.getImageData(0,0,width,height).data;return {width,height,pixels:new Uint8Array(pixels.buffer,pixels.byteOffset,pixels.byteLength)};
 }catch(error){throw new Error('JPEG decode failed: '+error.message);}
 finally{bitmap?.close();if(canvas){canvas.width=0;canvas.height=0;}}
}
root.RedlineJPEG={inspect,decode};
})(globalThis);
