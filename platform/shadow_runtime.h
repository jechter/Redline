#pragma once
#include "vectors.h"
#include <vector>
namespace redline {
// GPU-independent translation of models.cpp ModelShadowPassZ{Fail,Pass},
// rendercar.cpp CarRender{Entity,Wheel}Shadow and renderframe.cpp's passes.
struct ShadowBatch {unsigned first,count;bool zFail,reverse=false;};
struct ShadowGeometry {std::vector<tVector3> vertices;std::vector<ShadowBatch> batches;unsigned cars=0,solids=0,wheels=0;};
void ClearShadowModels();
void PrepareShadowWorld();
void AppendModelShadow(ShadowGeometry&,int ref,tVector3 position,tMatrix3 orientation,tVector3 eye,tVector3 light,float length,float zoom);
void AppendWheelShadow(ShadowGeometry&,float width,float radius,float length,tVector3 position,tMatrix3 orientation,tVector3 light);
void BuildShadowScene(ShadowGeometry&,tVector3 eye,tVector3 cameraBack,float zoom,bool nearPass,int hiddenCar=-1);
}
