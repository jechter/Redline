// Browser presentation only: all instruments read the real original engine state.
(function(root){
'use strict';
class RedlineHUD{
  constructor(canvas){this.canvas=canvas;this.context=canvas.getContext('2d');}
  draw(drive,race,extra,track){
    const c=this.context;if(!c)return;const rect=this.canvas.parentElement.getBoundingClientRect(),ratio=Math.min(devicePixelRatio||1,2),w=rect.width,h=rect.height;
    const width=Math.round(w*ratio),height=Math.round(h*ratio);if(this.canvas.width!==width||this.canvas.height!==height){this.canvas.width=width;this.canvas.height=height;}
    c.setTransform(ratio,0,0,ratio,0,0);c.clearRect(0,0,w,h);
    const compact=w<600,size=compact?132:182,x=w-size-14,y=h-size-50,cx=x+size/2,cy=y+size/2;
    c.fillStyle='#0b1019d9';c.beginPath();c.arc(cx,cy,size/2,0,Math.PI*2);c.fill();
    const max=Math.max(1000,extra[0]),fraction=Math.max(0,Math.min(1,drive[4]/max)),start=Math.PI*.75,sweep=Math.PI*1.5;
    c.lineWidth=7;c.strokeStyle='#46505e';c.beginPath();c.arc(cx,cy,size*.39,start,start+sweep);c.stroke();
    c.strokeStyle='#ef514b';c.beginPath();c.arc(cx,cy,size*.39,start+sweep*.82,start+sweep);c.stroke();
    c.strokeStyle=fraction>.82?'#ff6861':'#5ee4ba';c.beginPath();c.arc(cx,cy,size*.39,start,start+sweep*fraction);c.stroke();
    c.textAlign='center';c.fillStyle='#f6f7fb';c.font='700 '+(compact?30:42)+'px system-ui';c.fillText(String(Math.round(drive[3])),cx,cy+4);
    c.font='11px system-ui';c.fillStyle='#adb8c7';c.fillText('KM/H',cx,cy+21);c.fillText(Math.round(drive[4])+' RPM',cx,cy-size*.20);
    c.fillStyle='#fff';c.font='700 18px system-ui';c.fillText(drive[5]===0?'N':drive[5]===-1?'R':String(Math.round(drive[5])),cx,cy+43);
    const mapSize=compact?105:145,mx=w-mapSize-14,my=14,path=track.mapPath;
    if(path?.length){
      const xs=path.map(p=>p[0]),zs=path.map(p=>p[1]),minX=Math.min(...xs),maxX=Math.max(...xs),minZ=Math.min(...zs),maxZ=Math.max(...zs),scale=(mapSize-20)/Math.max(maxX-minX,maxZ-minZ,1);
      const point=(x,z)=>[mx+mapSize/2+(x-(minX+maxX)/2)*scale,my+mapSize/2+(z-(minZ+maxZ)/2)*scale];
      c.fillStyle='#0b1019bd';c.fillRect(mx,my,mapSize,mapSize);c.strokeStyle='#b8c2cf';c.lineWidth=3;c.beginPath();path.forEach((p,i)=>{const a=point(...p);i?c.lineTo(...a):c.moveTo(...a);});c.stroke();
      if(extra[6]){const p=point(extra[4],extra[5]);c.fillStyle='#5ee4ba';c.beginPath();c.arc(...p,3,0,Math.PI*2);c.fill();}
      const p=point(drive[0],drive[2]);c.fillStyle='#ff5a52';c.beginPath();c.arc(...p,4,0,Math.PI*2);c.fill();c.strokeStyle='#ff5a52';c.lineWidth=2;c.beginPath();c.moveTo(...p);c.lineTo(p[0]+extra[2]*10,p[1]+extra[3]*10);c.stroke();
    }
    const bx=14,by=h-85,bw=compact?95:140;c.textAlign='left';c.font='10px system-ui';
    for(const [i,label,value,color]of [[0,'THROTTLE',extra[7],'#5ee4ba'],[1,'BRAKE',extra[8],'#f76c63']]){c.fillStyle='#0b1019dc';c.fillRect(bx,by+i*26,bw,20);c.fillStyle=color;c.fillRect(bx,by+i*26,Math.max(0,Math.min(1,value))*bw,3);c.fillStyle='#bfc9d5';c.fillText(label,bx+5,by+i*26+15);}
    if(extra[1]>.05){c.fillStyle='#ffb267';c.fillText('DAMAGE '+Math.round(Math.min(1,extra[1])*100)+'%',bx,by-8);}
    c.textAlign='center';c.font='800 '+(compact?22:34)+'px system-ui';c.fillStyle='#fff';
    if(race[4])c.fillText('FINISH',w/2,h*.28);else if(drive[11])c.fillText('PAUSED',w/2,h*.28);else if(drive[12]>0)c.fillText(String(Math.ceil(drive[12])),w/2,h*.28);
  }
  clear(){this.context?.clearRect(0,0,this.canvas.width,this.canvas.height);}
}
root.RedlineHUD=RedlineHUD;
})(globalThis);
