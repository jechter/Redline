#include "texture_decode.h"
#include <cassert>
#include <cstring>
#include <cstdio>
#include <stdexcept>
#include <vector>
using namespace redline;
int main(){
 uint8_t red[]={0,0xf8,0,0,0,0,0,0};TextureLevel l{0,0x83f1,4,4,0,0,red,8,true};auto rgba=TextureRGBA(l);for(int i=0;i<16;i++)assert(rgba[i*4]==255&&rgba[i*4+1]==0&&rgba[i*4+2]==0&&rgba[i*4+3]==255);
 uint8_t transparent[]={0,0,0,0xf8,255,255,255,255};l.pixels=transparent;rgba=TextureRGBA(l);assert(rgba[3]==0);l.internal=0x83f0;rgba=TextureRGBA(l);assert(rgba[3]==255);
 uint8_t dxt3[16]{};std::memset(dxt3,0xff,8);std::memcpy(dxt3+8,red,8);l={0,0x83f2,3,2,0,0,dxt3,16,true};rgba=TextureRGBA(l);assert(rgba.size()==24&&rgba[0]==255&&rgba[3]==255);
 uint8_t dxt5[16]{};dxt5[0]=255;std::memcpy(dxt5+8,red,8);l={0,0x83f3,4,4,0,0,dxt5,16,true};rgba=TextureRGBA(l);assert(rgba[0]==255&&rgba[3]==255);
 uint8_t gray[]={5,99};l={0,0,2,1,0x1909,0x1401,gray,2,false};rgba=TextureRGBA(l);assert(rgba[0]==5&&rgba[4]==99&&rgba[7]==255);
 // Legacy mixed chains must NEVER be uploaded with different internal formats.
 assert(UniformCompressedTexture({l})==false);TextureLevel compressed{0,0x83f2,4,4,0,0,dxt3,16,true};
 assert(UniformCompressedTexture({compressed,compressed}));assert(!UniformCompressedTexture({compressed,l}));
 auto other=compressed;other.internal=0x83f3;assert(!UniformCompressedTexture({compressed,other}));assert(!UniformCompressedTexture({}));
 bool threw=false;try{CachedTexture(red,8);}catch(const std::runtime_error&){threw=true;}assert(threw);
 std::puts("PASS: bounded cached-texture validation and DXT1 RGB/RGBA, DXT3, DXT5, luminance fallback pixels including partial edge blocks");
}
