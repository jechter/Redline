'use strict';
const assert=require('node:assert/strict'),{execFileSync}=require('node:child_process'),{chromium}=require('playwright');
// Generated fixtures only; no third-party package bytes are redistributed.
const fixtures=JSON.parse(execFileSync('python3',['-c',`
from PIL import Image,ImageCms
import io,json,base64
out=[]
for mode,progressive,metadata in [('RGB',False,False),('RGB',True,False),('L',False,False),('RGB',False,True)]:
 im=Image.new(mode,(3,2));im.putdata([(30,60,90),(240,20,50),(20,230,60),(50,70,200),(0,0,0),(255,255,255)] if mode=='RGB' else [0,32,64,128,192,255])
 options=dict(quality=100,subsampling=0,progressive=progressive)
 if metadata:
  exif=Image.Exif();exif[274]=6;options.update(exif=exif,icc_profile=ImageCms.ImageCmsProfile(ImageCms.createProfile('sRGB')).tobytes())
 b=io.BytesIO();im.save(b,format='JPEG',**options);data=b.getvalue();expected=Image.open(io.BytesIO(data)).convert('RGBA').tobytes()
 out.append(dict(name=str((mode,progressive,metadata)),data=base64.b64encode(data).decode(),pixels=list(expected)))
print(json.dumps(out))
`],{encoding:'utf8'}));
(async()=>{const browser=await chromium.launch({headless:true,args:['--no-sandbox']});try{
 const page=await browser.newPage();await page.goto('about:blank');await page.addScriptTag({path:'browser/jpeg.js'});
 for(const fallback of [false,true]){
  const results=await page.evaluate(async({fixtures,fallback})=>{if(fallback)window.OffscreenCanvas=undefined;const out=[];for(const f of fixtures){const input=Uint8Array.from(atob(f.data),c=>c.charCodeAt(0)),image=await RedlineJPEG.decode(input);out.push({size:[image.width,image.height],pixels:[...image.pixels]});}return out;},{fixtures,fallback});
  for(let i=0;i<results.length;i++){assert.deepEqual(results[i].size,[3,2]);for(let j=0;j<results[i].pixels.length;j++){if(j%4===3)assert.equal(results[i].pixels[j],255);else assert.ok(Math.abs(results[i].pixels[j]-fixtures[i].pixels[j])<=2,fixtures[i].name+' pixel '+j);}}
 }
 assert.equal(await page.evaluate(async()=>{try{await RedlineJPEG.decode(new Uint8Array([255,216,255,217]));return false;}catch{return true;}}),true);
 console.log('PASS: real baseline/progressive/grayscale JPEG pixels versus independent Pillow (±2), opaque alpha, ICC/EXIF policy, OffscreenCanvas and HTML Canvas fallback.');
}finally{await browser.close()}})().catch(error=>{console.error(error);process.exit(1)});
