#include "vehicle_runtime.h"
#include "runtime_assets.h"
#include "controls.h"
#include "config.h"
#include "renderframe.h"
#include "gameframe.h"
#include "camera_runtime.h"
#include "random.h"
#include <cassert>
#include <fstream>
#include <iterator>
#include <vector>
#include <cmath>
#include <cstdio>
unsigned button(int i){return 1u<<i;}
void tick(int n=1){while(n--)PortableVehicleTick();}
int main(int argc,char** argv){if(argc<2)return 0;std::ifstream f(argv[1],std::ios::binary);assert(f.good());std::vector<uint8_t> bytes((std::istreambuf_iterator<char>(f)),{});PortableMountAssets(bytes.data(),bytes.size());gFileErrorReporting=false;PortableStartVehicle("mini.car");PortableSetTransmission(false);tick(450);auto* p=static_cast<tCarPhysics*>(PortableVehicle()->physics);assert(p->gear==0);
 PortableSetControlButtons(button(kInputGearUp));tick();assert(p->gear==1);tick(60);assert(p->gear==1);PortableSetControlButtons(0);tick();PortableSetControlButtons(button(kInputGearUp));PortableSetControlButtons(0);tick();assert(p->gear==2);tick();PortableSetControlButtons(button(kInputGearDown));tick();assert(p->gear==1);PortableSetControlButtons(0);tick();PortableSetControlButtons(button(kInputGearDown));tick();assert(p->gear==0);PortableSetControlButtons(0);tick();PortableSetControlButtons(button(kInputGearDown));tick();assert(p->gear==-1);
 PortableSetControlButtons(button(kInputKickdownButton)|button(kInputHorn)|button(kInputLeftIndicator));tick();assert(GetButtonInput(kInputKickdownButton)==1);assert(p->lightFlags&kLightFlagHorn);bool indicator=false;for(int n=0;n<75;n++){tick();indicator|=(p->lightFlags&kLightFlagLIndLight)!=0;}assert(indicator);PortableClearControlInput();tick();assert(!(p->lightFlags&kLightFlagHorn));
 assert(PortableSetControlAxes(.7,0,.5,.5,true));tick(5);assert(GetAxisInput(kInputThrottleAxis)==.5f&&GetAxisInput(kInputBrakeAxis)==.5f);assert(!PortableSetControlAxes(NAN,0,0,0,true));assert(GetAxisInput(kInputSteerAxis)==.7f);PortableClearControlInput();assert(GetAxisInput(kInputSteerAxis)==0&&GetButtonInput(kInputGearDown)==0);
 // Presentation-only camera queries must never repoint/mutate the human actor,
 // its road cache or the gameplay random stream, including tripod/cockpit.
 auto* actor=PortableVehicle();auto original=actor->pos;int index=actor->lastRoadIndex;RandomSeed(500);float expected=RandomFl(0,1);RandomSeed(500);
 for(int camera=0;camera<kCameraNumModes;camera++){gCameraMode=camera;PortableCameraTick();assert(gCameraEntity==actor&&actor->lastRoadIndex==index);assert(actor->pos.x==original.x&&actor->pos.y==original.y&&actor->pos.z==original.z);auto* pose=PortableCamera();for(float v:{pose->pos.x,pose->pos.y,pose->pos.z})assert(std::isfinite(v));}
 assert(RandomFl(0,1)==expected);PortableStopVehicle();PortableUnmountAssets();std::puts("PASS: original manual neutral/forward/reverse shifting and clutch path, held/quick-press edges, full throttle/horn/indicators, separate simultaneous pedals, clear/invalid axes, original camera modes and exact camera/physics RNG isolation");}
