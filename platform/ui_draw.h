#pragma once
#include <vector>
#include <string>
#include <array>
#include <cstdint>
namespace redline::ui {
struct Vertex{float x,y,z,w,u,v,r,g,b,a;};
struct Batch{int texture,first,count,wrapS,wrapT,minFilter,magFilter,src,dst;bool depth,blended;std::array<float,4> blendColor;};
struct Frame{std::vector<Vertex> vertices;std::vector<Batch> batches;int car=-1,color=0;float carTime=0;};
const Frame& DrawFrame();
void BeginFrame(int width,int height,double seconds);
void Resize(int width,int height);void Publish();void MenuFrame(bool enabled);
void Clock(double(*provider)());void Held(int key,bool down);bool Held(int key);
void ClearAssetBindings();
void ClearHeld();void Preview(int car,int color,float time);void ClearDrawing();
void Clear(unsigned);void Color3(float,float,float);void Color3v(const float*);
void BindTextureSize(int reference,int width,int height);
void Reset();
int Key(int key,bool down);
void Render();
const std::vector<std::string>& Messages();
void ClearMessages();
void RecordMessage(const char* text);
void PushMatrix();void PopMatrix();void LoadIdentity();
void Translate(float,float,float);void Scale(float,float,float);
void PushAttrib(unsigned);void PopAttrib();
void Enable(unsigned);void Disable(unsigned);void DepthMask(bool);
void Color(float,float,float,float);void Texcoord(double,double);
void Begin(unsigned);void End();void Vertex3(float,float,float);void Vertex2(float,float);
void TexParameter(unsigned,unsigned,int);void TexLevel(unsigned,int,unsigned,int*);
void BlendFunc(unsigned,unsigned);void BlendColor(float,float,float,float);
}
