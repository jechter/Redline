#pragma once
#include "gamemem.h"
#include "fileio.h"
#include "environment.h"
#include <cstring>
namespace oracle {
struct FaceVertex{int vertex,normal,texel,neighbor;};
struct tFaceData{int material;FaceVertex vertices[3];};
struct tMaterial{char name[32];struct {int texRef,flags;float other[10];}m;};
struct tModelData{int vertexCount,normalCount,texelCount,faceCount,materialCount,modelFlags;float maxExtends;char data[1];};
struct tModel{tModelData* data;};struct Entry{void* parsedData;};Entry table[1];Entry* gFileTable=table;
static_assert(sizeof(tMaterial)==80&&sizeof(tFaceData)==52&&offsetof(tModelData,data)==28);
float gStencilZoom=1;constexpr float kShadowZoom=.99f;constexpr int kMaterialDisableShadow=32,kFlagShadowFlag=1,kMaterialMask=0x7fffffff;
tMatrix3 gTransformDir;
constexpr unsigned GL_TRIANGLES=4,GL_TRIANGLE_STRIP=5,GL_CW=0x900,GL_CCW=0x901;
unsigned mode;std::vector<tVector3> primitive,vertices;
void glBegin(unsigned m){mode=m;primitive.clear();}void glVertex3fv(const float* p){primitive.push_back(Vector(p[0],p[1],p[2]));}void glFrontFace(unsigned){}
void oracleVertex(tVector3 p){primitive.push_back(p);}
void glEnd(){if(mode==GL_TRIANGLES)vertices.insert(vertices.end(),primitive.begin(),primitive.end());else for(size_t i=2;i<primitive.size();i++){if(i&1)vertices.insert(vertices.end(),{primitive[i-1],primitive[i-2],primitive[i]});else vertices.insert(vertices.end(),{primitive[i-2],primitive[i-1],primitive[i]});}}
#include "shadow_oracle.inc"
// Endian conversion only: retain original face adjacency/materials/geometry.
void compare(int ref,tMatrix3 dir,tVector3 pos,tVector3 eye,tVector3 light,float length,float zoom){
 size_t size=FileGetSize(ref);const auto* b=static_cast<const unsigned char*>(FileGetDataPtr(ref));std::vector<unsigned char> data(b,b+size);FileReleaseData(ref);
 auto swap=[&](size_t p){std::swap(data[p],data[p+3]);std::swap(data[p+1],data[p+2]);};for(int p=0;p<28;p+=4)swap(p);
 auto* m=reinterpret_cast<tModelData*>(data.data());if(m->modelFlags&2)return;size_t start=28+12*size_t(m->vertexCount+m->normalCount)+8*size_t(m->texelCount)+52*size_t(m->faceCount);assert(start+80*size_t(m->materialCount)<=size);
 for(size_t p=28;p<start;p+=4)swap(p);for(int i=0;i<m->materialCount;i++)for(size_t p=start+i*80+32;p<start+(i+1)*80;p+=4)swap(p);
 tModel model{m};table[0].parsedData=&model;gStencilZoom=zoom;
 redline::ShadowGeometry actual;redline::AppendModelShadow(actual,ref,pos,dir,eye,light,length,zoom);
 tMatrix3 transpose;MatrixTranspose(dir,transpose);light=light*transpose;char* sides;CalcFaceSides(0,light,&sides);vertices.clear();
 if(!actual.batches.empty()&&actual.batches[0].zFail)ModelShadowPassZFail(0,light*length,sides);else ModelShadowPassZPass(0,light*length,sides);MemoryFreeBlock(sides);
 assert(actual.vertices.size()==vertices.size());for(size_t i=0;i<vertices.size();i++){auto expected=vertices[i]*dir+pos;assert(~(actual.vertices[i]-expected)<.0001f);}
}
}
