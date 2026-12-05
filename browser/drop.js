// Browser-only import affordance; live native package references are never mutated.
(function(root){
'use strict';
root.RedlineDrop={attach({install,confirmRace,isRacing,onPause,onStatus,reload}){
 const hint=document.getElementById('packageDropHint'),notice=document.getElementById('packageDropNotice'),dismiss=document.getElementById('dismissPackageDrop');let depth=0,busy=false;
 const hasFiles=e=>Array.from(e.dataTransfer?.types||[]).includes('Files')||Array.from(e.dataTransfer?.items||[]).some(i=>i.kind==='file');
 const hide=()=>{depth=0;hint.hidden=true};
 const status=(message,error=false)=>{notice.hidden=false;notice.classList.toggle('error',error);document.getElementById('packageDropMessage').textContent=message;onStatus(message);};
 notice.addEventListener('keydown',e=>e.stopPropagation());notice.addEventListener('keyup',e=>e.stopPropagation());
 dismiss.onclick=()=>{notice.hidden=true;document.getElementById('canvas').focus();};
 window.addEventListener('dragenter',e=>{if(!hasFiles(e))return;e.preventDefault();depth++;if(!busy)hint.hidden=false;});
 window.addEventListener('dragover',e=>{if(!hasFiles(e))return;e.preventDefault();if(e.dataTransfer)e.dataTransfer.dropEffect=busy?'none':'copy';if(!busy)hint.hidden=false;});
 window.addEventListener('dragleave',e=>{if(depth>0&&--depth===0)hide();});
 window.addEventListener('dragend',hide);window.addEventListener('blur',hide);
 window.addEventListener('drop',async e=>{
  if(!hasFiles(e))return;e.preventDefault();hide();if(busy)return;
  const files=Array.from(e.dataTransfer.files||[]);busy=true;
  try{
   if(Array.from(e.dataTransfer.items||[]).some(i=>i.webkitGetAsEntry?.()?.isDirectory))throw new Error('Drop .redplug files, not folders.');
   if(!files.length)throw new Error('No readable files were dropped.');
   if(files.some(f=>!(/\.redplug$/i.test(f.name))))throw new Error('Only .redplug plug-in files can be dropped.');
   // Validate before interrupting a race or touching installed packages.
   status('Checking dropped plug-ins…');await root.RedlinePackages.validate(files);
   if(isRacing()){onPause();if(!await confirmRace(files)){status('Import cancelled. Your race remains paused.');return;}}
   status('Saving plug-ins locally…');await install(files);status('Plug-ins added. Reloading Redline…');reload();
  }catch(error){status('Plug-in import failed: '+error.message,true);}finally{busy=false;}
 });
 return {get busy(){return busy;}};
}};
})(globalThis);
