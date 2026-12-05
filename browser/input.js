// Browser-device normalization only. Throttle assistance, steering, clutch and
// gear selection remain in the original controls.cpp at fixed physics cadence.
(function(root){
'use strict';
const keys={ArrowUp:0,KeyW:0,ArrowDown:1,KeyS:1,ArrowLeft:2,KeyA:2,ArrowRight:3,KeyD:3,Space:4,ShiftLeft:5,ShiftRight:5,KeyE:6,KeyZ:7,KeyQ:7,KeyL:8,KeyF:8,KeyX:9,KeyH:9,Backslash:10,KeyC:11,KeyB:14,MetaLeft:14,MetaRight:14,Digit1:15,Digit2:16,Digit3:17,Digit4:18,Digit5:19,KeyV:20,Comma:24,Period:25};
const primary=['ArrowUp','ArrowDown','ArrowLeft','ArrowRight','Space','ShiftLeft','KeyE','KeyZ','KeyL','KeyX','Backslash','KeyC','KeyP','Escape','KeyB','Digit1','Digit2','Digit3','Digit4','Digit5','KeyV','','','','Comma','Period'];
function hash(code){if(!code)return 0;let h=2166136261;for(const c of code)h=Math.imul(h^c.charCodeAt(0),16777619)>>>0;return (h&0x7fffffff)||1;}
function keyboard(held,bindings){let mask=0;for(const code of held){if(bindings){const id=hash(code);let matched=false;for(let i=0;i<bindings.length;i++)if(bindings[i].key===id){mask|=1<<i;matched=true;}if(matched)continue;const action=keys[code];if(action!==undefined&&bindings[action].key===hash(primary[action]))mask|=1<<action;}else if(keys[code]!==undefined)mask|=1<<keys[code];}return mask;}
function pad(gamepad,bindings){
 if(!gamepad||gamepad.mapping!=='standard'||!gamepad.connected)return {mask:0,steer:0,gas:0,brake:0,pause:false,accept:false,cancel:false};
 const value=i=>Math.max(0,Math.min(1,Number(gamepad.buttons[i]?.value)||0)),down=i=>gamepad.buttons[i]?.pressed||value(i)>.5;
 let mask=0;if(bindings){for(let action=0;action<bindings.length;action++)if(bindings[action].pad>=0&&down(bindings[action].pad))mask|=1<<action;}else for(const [button,action] of [[0,4],[1,5],[2,9],[3,8],[4,7],[5,6],[8,11],[10,20],[11,14],[14,24],[15,25]])if(down(button))mask|=1<<action;
 let axis=Number(gamepad.axes[0])||0;axis=Math.max(-1,Math.min(1,axis));const steer=Math.abs(axis)<.08?0:-Math.sign(axis)*(Math.abs(axis)-.08)/.92;
 return {mask,steer,gas:value(7),brake:value(6),pause:!!(bindings?(mask&(1<<12)):down(9)),accept:!!down(0),cancel:!!down(1),up:!!down(12),down:!!down(13),left:!!down(14),right:!!down(15)};
}
root.RedlineInput={keys,hash,primary,keyboard,pad};
})(globalThis);
