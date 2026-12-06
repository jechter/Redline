// Original UI immediate commands captured as triangles for the browser backend.
#include "ui_gl.h"
#include "fileio.h"
#include "screen.h"
#include "text.h"
#include "textures.h"
#include "environment.h"
#include "config.h"
#include "controls.h"
#include "carphysics.h"
#include "gameframe.h"
#include "gameinitexit.h"
#include "tracker.h"
#include "gametime.h"
#include "menu_runtime.h"
#include <algorithm>
#include <cmath>
#include <map>
#include <stdexcept>
#include <cstring>

void InitInfoDisplay();void GameShowInfo();void HandleEscModeInput();
extern int gEscPress,gArrowPress;
float gFOVY=kNormalFOVY,gFOVX=kNormalFOVY*4/3;
int gTexturesQualityModifier=0;
// No online tracker or OS music integration is active in the offline race slice.
int gWaitingForRecord=0,giTunesPlaying=0;
float giTunesLastStatusUpdate=-1e9f;
char giTunesSong[1024]={},giTunesArtist[1024]={};
void NetworkGetStatusString(char*){throw std::runtime_error("Network UI is not enabled");}
void NetworkGetBandwidth(float*,float*){throw std::runtime_error("Network UI is not enabled");}
int ScreenSupportsBlendColor(){return 1;}
namespace redline::ui {
namespace {
using Matrix=std::array<float,16>;
struct State{int texture=-1,wrapS=GL_REPEAT,wrapT=GL_REPEAT,minFilter=GL_LINEAR_MIPMAP_LINEAR,magFilter=GL_LINEAR,src=GL_SRC_ALPHA,dst=GL_ONE_MINUS_SRC_ALPHA;bool textured=true,depth=false,blended=false;std::array<float,4> color{1,1,1,1},blend{0,0,0,0};};
State state;Matrix model;std::vector<Matrix> matrices;
struct Saved{unsigned mask;State state;};std::vector<Saved> attributes;
std::map<int,std::array<int,2>> textureSizes;
std::vector<Vertex> primitive;unsigned mode=0;
Frame frame,published;bool menuFrame=false;double(*clockProvider)()=nullptr;double seconds=0;float aspect=4.f/3;
std::vector<std::string> messages,publishedMessages;
std::array<bool,kInterfaceNumKeys> heldKeys{};
constexpr size_t maxVertices=131072,maxMessages=128;
void triangle(const Vertex& a,const Vertex& b,const Vertex& c){
    if(frame.vertices.size()+3>maxVertices)throw std::runtime_error("Original UI draw budget exceeded");
    if(frame.batches.empty()||frame.batches.back().texture!=(state.textured?state.texture:-1)||frame.batches.back().wrapS!=state.wrapS||frame.batches.back().wrapT!=state.wrapT||frame.batches.back().minFilter!=state.minFilter||frame.batches.back().magFilter!=state.magFilter||frame.batches.back().depth!=state.depth||frame.batches.back().blended!=state.blended||frame.batches.back().src!=state.src||frame.batches.back().dst!=state.dst||frame.batches.back().blendColor!=state.blend)
        frame.batches.push_back({state.textured?state.texture:-1,int(frame.vertices.size()),0,state.wrapS,state.wrapT,state.minFilter,state.magFilter,state.src,state.dst,state.depth,state.blended,state.blend});
    frame.vertices.insert(frame.vertices.end(),{a,b,c});frame.batches.back().count+=3;
}
}
const Frame& DrawFrame(){return menuFrame?published:frame;}
void MenuFrame(bool enabled){menuFrame=enabled;}
void Publish(){published=frame;publishedMessages=messages;}
void ClearAssetBindings(){textureSizes.clear();published={};publishedMessages.clear();ClearDrawing();}
void ClearDrawing(){frame.vertices.clear();frame.batches.clear();messages.clear();frame.car=-1;}
void Resize(int width,int height){aspect=float(std::max(width,1))/std::max(height,1);}
void Clock(double(*provider)()){clockProvider=provider;}
void Held(int key,bool down){if(key>0&&key<kInterfaceNumKeys)heldKeys[key]=down;}
bool Held(int key){return key>0&&key<kInterfaceNumKeys&&heldKeys[key];}
void ClearHeld(){heldKeys.fill(false);gEscPress=gArrowPress=false;}
void Preview(int car,int color,float time){frame.car=car;frame.color=color;frame.carTime=time;frame.batches.push_back({-2,int(frame.vertices.size()),0,0,0,0,0,0,0,false,false,{}});}
void Clear(unsigned){ClearDrawing();}
void Color3(float r,float g,float b){Color(r,g,b,1);}
void Color3v(const float* color){Color3(color[0],color[1],color[2]);}
const std::vector<std::string>& Messages(){return menuFrame?publishedMessages:messages;}
void ClearMessages(){messages.clear();}
void RecordMessage(const char* text){if(messages.size()<maxMessages)messages.emplace_back(text);}
void BindTextureSize(int reference,int width,int height){if(width<=0||height<=0||width>4096||height>4096)throw std::runtime_error("Invalid original UI texture dimensions");textureSizes[reference]={width,height};}
void LoadIdentity(){model={1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1};}
void PushMatrix(){if(matrices.size()>=32)throw std::runtime_error("Original UI matrix stack overflow");matrices.push_back(model);}
void PopMatrix(){if(matrices.empty())throw std::runtime_error("Original UI matrix stack underflow");model=matrices.back();matrices.pop_back();}
void Translate(float x,float y,float z){for(int i=0;i<4;i++)model[12+i]+=model[i]*x+model[4+i]*y+model[8+i]*z;}
void Scale(float x,float y,float z){for(int i=0;i<4;i++){model[i]*=x;model[4+i]*=y;model[8+i]*=z;}}
void PushAttrib(unsigned mask){if(attributes.size()>=32)throw std::runtime_error("Original UI attribute stack overflow");attributes.push_back({mask,state});}
void PopAttrib(){if(attributes.empty())throw std::runtime_error("Original UI attribute stack underflow");auto saved=attributes.back();attributes.pop_back();
    if(saved.mask&GL_CURRENT_BIT)state.color=saved.state.color;
    if(saved.mask&GL_DEPTH_BUFFER_BIT)state.depth=saved.state.depth;
    if(saved.mask&GL_COLOR_BUFFER_BIT){state.blended=saved.state.blended;state.src=saved.state.src;state.dst=saved.state.dst;state.blend=saved.state.blend;}
    if(saved.mask&GL_TEXTURE_BIT){state.texture=saved.state.texture;state.textured=saved.state.textured;state.wrapS=saved.state.wrapS;state.wrapT=saved.state.wrapT;state.minFilter=saved.state.minFilter;state.magFilter=saved.state.magFilter;}
}
void Enable(unsigned cap){if(cap==GL_BLEND)state.blended=true;if(cap==GL_TEXTURE_2D)state.textured=true;if(cap==GL_DEPTH_TEST)state.depth=true;}
void Disable(unsigned cap){if(cap==GL_BLEND)state.blended=false;if(cap==GL_TEXTURE_2D)state.textured=false;if(cap==GL_DEPTH_TEST)state.depth=false;}
void DepthMask(bool){} // All UI submissions preserve the world's depth buffer.
void Color(float r,float g,float b,float a){state.color={r,g,b,a};}
static float u=0,v=0;
void Texcoord(double x,double y){u=float(x);v=float(y);}
void Begin(unsigned primitiveMode){mode=primitiveMode;primitive.clear();}
void Vertex3(float x,float y,float z){
    if(primitive.size()>=16384)throw std::runtime_error("Original UI primitive budget exceeded");
    float p[4]={};for(int i=0;i<4;i++)p[i]=model[i]*x+model[4+i]*y+model[8+i]*z+model[12+i];
    float f=1/std::tan(gFOVY*.5f),near=.1f,far=320.f+480.f*(gConfig?gConfig->gfxDynamics:0.f);
    for(float value:p)if(!std::isfinite(value))throw std::runtime_error("Nonfinite original UI vertex");
    primitive.push_back({p[0]*f/aspect,p[1]*f,((far+near)/(near-far))*p[2]+2*far*near/(near-far)*p[3],-p[2],u,v,state.color[0],state.color[1],state.color[2],state.color[3]});
}
void Vertex2(float x,float y){Vertex3(x,y,0);}
void End(){
    if(mode==GL_TRIANGLES)for(size_t i=0;i+2<primitive.size();i+=3)triangle(primitive[i],primitive[i+1],primitive[i+2]);
    else if(mode==GL_TRIANGLE_STRIP)for(size_t i=2;i<primitive.size();i++)if(i%2)triangle(primitive[i-1],primitive[i-2],primitive[i]);else triangle(primitive[i-2],primitive[i-1],primitive[i]);
    else throw std::runtime_error("Unsupported original UI primitive");primitive.clear();
}
void TexParameter(unsigned,unsigned parameter,int value){if(parameter==GL_TEXTURE_WRAP_S)state.wrapS=value;if(parameter==GL_TEXTURE_WRAP_T)state.wrapT=value;if(parameter==GL_TEXTURE_MIN_FILTER)state.minFilter=value;if(parameter==GL_TEXTURE_MAG_FILTER)state.magFilter=value;}
void TexLevel(unsigned,int,unsigned parameter,int* value){auto i=textureSizes.find(state.texture);*value=i==textureSizes.end()?1:i->second[parameter==GL_TEXTURE_HEIGHT?1:0];}
void BlendFunc(unsigned source,unsigned dest){state.src=int(source);state.dst=int(dest);}
void BlendColor(float r,float g,float b,float a){state.blend={r,g,b,a};}
void BeginFrame(int width,int height,double time){state=State{};matrices.clear();attributes.clear();LoadIdentity();frame.vertices.clear();frame.batches.clear();messages.clear();seconds=time;frame.car=-1;aspect=float(std::max(width,1))/std::max(height,1);gFOVY=kNormalFOVY;gFOVX=gFOVY*aspect;}
void Reset(){frame.vertices.clear();frame.batches.clear();messages.clear();heldKeys.fill(false);gInputEscMode=kInputEscModeNone;gReplayViewedEntityID=gGameInfo->playerID;gEscPress=gArrowPress=false;TextClearBufferFading();TextLoadFont(FileGetReference("test.font"));InitInfoDisplay();
    if(gConfig){static tKeyConfig keys[kInputNumControls]{};std::snprintf(keys[kInputPause].identifier,32,"%s",redline::menus::BindingName(kInputPause)[0]?redline::menus::BindingName(kInputPause):"P");gConfig->keys=keys;gConfig->numKeys=kInputNumControls;gConfig->guideSigns=1;}
}
int Key(int key,bool down){
    if(key<=kInterfaceKeyNone||key>=kInterfaceNumKeys||!gViewedEntity)return 0;
    heldKeys[key]=down;
    if(gReplay&&key==kInterfaceKeyEsc&&down)return 1;
    if(gInputEscMode)HandleEscModeInput();
    else if(key==kInterfaceKeyEsc&&down){
        const auto& p=*static_cast<tCarPhysics*>(gViewedEntity->physics);
        if(p.lapCount>gGameInfo->numLaps&&gGameInfo->numLaps!=-1)gGameEnd=kEndGame;
        else{gEscPress=true;gInputEscMode=kInputEscModeNormal;gInputEscSelection=1;gPaused=true;gStartPauseTime=TimeGetSeconds();}
    }
    int action=gGameEnd;gGameEnd=0;return action;
}
void Render(){GameShowInfo();if(!matrices.empty()||!attributes.empty())throw std::runtime_error("Unbalanced original UI stacks");}
void SelectTexture(int reference){state.texture=reference;state.textured=true;}
}
void TexturesSelectTex(int reference){redline::ui::SelectTexture(reference);}
void SetupAspect(float fovy){gFOVY=fovy;}
float TimeGetSeconds(){return float(redline::ui::clockProvider?redline::ui::clockProvider():redline::ui::seconds);}

int GetInterfaceKey(int key){if(redline::menus::Active()&&redline::ui::Held(key))redline::menus::Poll();return redline::ui::Held(key);}
void UnPauseGame(){if(gPaused){gPaused=false;gStartTime+=TimeGetSeconds()-gStartPauseTime;}}
void Exit(){gGameEnd=kEndGame;} // browser cannot close a tab: return to the launcher
