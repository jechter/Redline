#include "camera_runtime.h"
#include "controls.h"
#include "renderframe.h"
#include "gameframe.h"
#include "gameinitexit.h"
#include "carphysics.h"
#include "config.h"
#include "particles.h"
#include "ui_draw.h"
#include <cstdint>
void CalcCamera();extern tVector3 gCameraViewPos;
int gCameraReverse=0;
namespace {tGameEntity camera{};int cameraPress=0;bool viewPress=false;std::uint32_t rng=0x65b23d1;}
int PortableCameraInterfaceKey(int key){return redline::ui::Held(key);}
float PortableCameraRandom(float min,float max){rng^=rng<<13;rng^=rng>>17;rng^=rng<<5;return min+(max-min)*(double(rng)/4294967296.0);}
void PortableCameraClearInput(){cameraPress=0;viewPress=false;gCameraReverse=false;}
void PortableCameraReset(){camera={};MatrixIdentity(camera.dir);camera.pos=Vector(10000,10000,10000);cameraPress=0;viewPress=false;gCameraReverse=false;gCameraViewPos={};rng=0x65b23d1;gCameraMode=gConfig?gConfig->cameraMode:kCameraChase;}
const tGameEntity* PortableCamera(){return &camera;}
void PortableCameraTick(){if(!gConfig||!gViewedEntity)return;
 auto* p=static_cast<tCarPhysics*>(gCarEntities[0]->physics);
 if(GetButtonInput(kInputCamera)){if(!cameraPress){ParticlesClearScreen();gCameraMode=(gCameraMode+1)%((gConfig->allCams||gReplay||(p->lapCount>gGameInfo->numLaps&&gGameInfo->numLaps!=-1))?kCameraNumModes:kCameraLeftWheel);gReplayAutoCam=false;}if(++cameraPress>=kFPS)gCameraMode=kCameraFree;}else cameraPress=0;
 if(GetButtonInput(kInputCameraChangeCar)){if(!viewPress&&(gReplay||(p->lapCount>gGameInfo->numLaps&&gGameInfo->numLaps!=-1)))gReplayViewedEntityID=(gReplayViewedEntityID+1)%gGameInfo->numPlayers;viewPress=true;}else viewPress=false;
 gCameraReverse=GetButtonInput(kInputCameraReverse);auto* saved=gCameraEntity;gCameraEntity=&camera;
 struct Restore{tGameEntity* value;~Restore(){gCameraEntity=value;}} restore{saved};CalcCamera();
}
