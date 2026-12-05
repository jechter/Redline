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
extern int gReplayNextCam;void CalcCamera();extern tVector3 gCameraViewPos;
int gCameraReverse=0;
namespace {tGameEntity camera{};int cameraPress=0;bool viewPress=false;std::uint32_t rng=0x65b23d1;}
int PortableCameraInterfaceKey(int key){return redline::ui::Held(key);}
float PortableCameraRandom(float min,float max){rng^=rng<<13;rng^=rng>>17;rng^=rng<<5;return min+(max-min)*(double(rng)/4294967296.0);}
void PortableCameraStartReplay(){gReplayAutoCam=true;gReplayNextCam=gFrameCount+PortableCameraRandom(4,12)*kFPS;}
void PortableCameraClearInput(){cameraPress=0;viewPress=false;gCameraReverse=false;}
void PortableCameraReset(){gReplayAutoCam=false;camera={};MatrixIdentity(camera.dir);camera.pos=Vector(10000,10000,10000);cameraPress=0;viewPress=false;gCameraReverse=false;gCameraViewPos={};rng=0x65b23d1;gCameraMode=gConfig?gConfig->cameraMode:kCameraChase;}
const tGameEntity* PortableCamera(){return &camera;}
void PortableCameraTick(){if(!gConfig||!gViewedEntity)return;
 if(gReplay&&gReplayAutoCam&&gFrameCount>=gReplayNextCam){
  ParticlesClearScreen();gCameraReverse=PortableCameraRandom(0,1)<.4f;gCameraMode=PortableCameraRandom(0,1)<.3f?kCameraTripod:int(PortableCameraRandom(kCameraChase,kCameraTop+1));
  int next=int(PortableCameraRandom(0,gGameInfo->numPlayers));if(sqr(gCarEntities[next]->velo)>=1){gViewedEntity=gCarEntities[next];gReplayViewedEntityID=next;}
  float duration=5;switch(gCameraMode){case kCameraChase:case kCameraChaseClose:duration=PortableCameraRandom(3,10);break;case kCameraLeftSide:case kCameraLeftWheel:duration=PortableCameraRandom(2,5);break;case kCameraTop:duration=PortableCameraRandom(3,6);break;case kCameraTripod:duration=PortableCameraRandom(8,18);break;case kCameraCockpit:case kCameraCockpitCarHidden:duration=PortableCameraRandom(2,5);gCameraReverse=false;break;}
  gReplayNextCam+=duration*kFPS;
 }
 auto* p=static_cast<tCarPhysics*>(gCarEntities[0]->physics);
 if(GetButtonInput(kInputCamera)){if(!cameraPress){ParticlesClearScreen();gCameraMode=(gCameraMode+1)%((gConfig->allCams||gReplay||(p->lapCount>gGameInfo->numLaps&&gGameInfo->numLaps!=-1))?kCameraNumModes:kCameraLeftWheel);gReplayAutoCam=false;}if(++cameraPress>=kFPS)gCameraMode=kCameraFree;}else cameraPress=0;
 if(GetButtonInput(kInputCameraChangeCar)){if(!viewPress&&(gReplay||(p->lapCount>gGameInfo->numLaps&&gGameInfo->numLaps!=-1)))gReplayViewedEntityID=(gReplayViewedEntityID+1)%gGameInfo->numPlayers;viewPress=true;}else viewPress=false;
 if(!gReplay||!gReplayAutoCam)gCameraReverse=GetButtonInput(kInputCameraReverse);auto* saved=gCameraEntity;gCameraEntity=&camera;
 struct Restore{tGameEntity* value;~Restore(){gCameraEntity=value;}} restore{saved};CalcCamera();
}
