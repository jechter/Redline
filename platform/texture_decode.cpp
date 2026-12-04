#include "texture_decode.h"
#include <algorithm>
#include <cstring>
#include <stdexcept>
namespace redline {
namespace {
void need(bool b){if(!b)throw std::runtime_error("Invalid cached texture/mip chain");}
uint32_t be(const uint8_t* p){return uint32_t(p[0])<<24|uint32_t(p[1])<<16|uint32_t(p[2])<<8|p[3];}
void color(uint16_t c,uint8_t* p){p[0]=uint8_t((c>>11)*255/31);p[1]=uint8_t(((c>>5)&63)*255/63);p[2]=uint8_t((c&31)*255/31);p[3]=255;}
}
std::vector<TextureLevel> CachedTexture(const uint8_t* p,size_t size){
    need(p&&size>=8);uint32_t n=be(p);need(n&&n<=16&&4+4*n<=size);std::vector<TextureLevel> out;size_t total=0;
    for(uint32_t i=0;i<n;i++){
        uint32_t offset=be(p+4+i*4);need(offset>=4+4*n&&offset<=size&&size-offset>=36);const auto* h=p+offset;
        uint32_t packed=be(h),target=be(h+4),level=be(h+8),internal=be(h+12),w=be(h+16),height=be(h+20),border=be(h+24),format=be(h+28),type=be(h+32);
        need(target==0xde1&&level==i&&w&&height&&w<=4096&&height<=4096&&!border);
        size_t bytes=0;if(packed){need(internal>=0x83f0&&internal<=0x83f3);bytes=size_t((w+3)/4)*((height+3)/4)*(internal<=0x83f1?8:16);need(bytes==packed);}
        else{need(type==0x1401&&(format==0x1907||format==0x1908||format==0x1909));bytes=size_t(w)*height*(format==0x1907?3:format==0x1908?4:1);}
        need(bytes<=size-offset-36);if(i)need(w==std::max(1u,out[0].width>>i)&&height==std::max(1u,out[0].height>>i));
        total+=size_t(w)*height*4;need(total<=96*1024*1024);out.push_back({level,internal,w,height,format,type,h+36,bytes,packed!=0});
    }return out;
}
bool UniformCompressedTexture(const std::vector<TextureLevel>& levels){
    return !levels.empty()&&levels.front().compressed&&std::all_of(levels.begin(),levels.end(),[&](const TextureLevel& l){return l.compressed&&l.internal==levels.front().internal;});
}
std::vector<uint8_t> TextureRGBA(const TextureLevel& l){
    need(l.width&&l.height&&l.width<=4096&&l.height<=4096);std::vector<uint8_t> out(size_t(l.width)*l.height*4);
    if(!l.compressed){unsigned channels=l.format==0x1907?3:l.format==0x1908?4:1;need(l.bytes==size_t(l.width)*l.height*channels);for(size_t i=0;i<size_t(l.width)*l.height;i++){auto* d=out.data()+4*i;auto* s=l.pixels+channels*i;if(channels==1)d[0]=d[1]=d[2]=s[0];else std::memcpy(d,s,3);d[3]=channels==4?s[3]:255;}return out;}
    need(l.internal>=0x83f0&&l.internal<=0x83f3);unsigned block=l.internal<=0x83f1?8:16;need(l.bytes==size_t((l.width+3)/4)*((l.height+3)/4)*block);
    size_t off=0;for(unsigned y=0;y<l.height;y+=4)for(unsigned x=0;x<l.width;x+=4,off+=block){
        const uint8_t* b=l.pixels+off;const uint8_t* c=b+(block==16?8:0);uint16_t a=c[0]|uint16_t(c[1])<<8,z=c[2]|uint16_t(c[3])<<8;uint8_t palette[4][4]{};color(a,palette[0]);color(z,palette[1]);
        for(int k=0;k<3;k++)if(a>z||block==16){palette[2][k]=uint8_t((2*palette[0][k]+palette[1][k])/3);palette[3][k]=uint8_t((palette[0][k]+2*palette[1][k])/3);}else palette[2][k]=uint8_t((palette[0][k]+palette[1][k])/2);
        palette[2][3]=255;palette[3][3]=(a>z||block==16||l.internal==0x83f0)?255:0;
        uint32_t indices=c[4]|uint32_t(c[5])<<8|uint32_t(c[6])<<16|uint32_t(c[7])<<24;uint8_t alpha[8]{};uint64_t alphaBits=0;
        if(l.internal==0x83f3){alpha[0]=b[0];alpha[1]=b[1];if(b[0]>b[1])for(int i=1;i<=6;i++)alpha[i+1]=uint8_t(((7-i)*b[0]+i*b[1])/7);else{for(int i=1;i<=4;i++)alpha[i+1]=uint8_t(((5-i)*b[0]+i*b[1])/5);alpha[6]=0;alpha[7]=255;}for(int i=0;i<6;i++)alphaBits|=uint64_t(b[2+i])<<(8*i);}
        for(unsigned j=0;j<16;j++){unsigned px=x+j%4,py=y+j/4;if(px>=l.width||py>=l.height)continue;auto* d=out.data()+(size_t(py)*l.width+px)*4;std::memcpy(d,palette[(indices>>(2*j))&3],4);if(l.internal==0x83f2)d[3]=uint8_t(((b[j/2]>>((j%2)*4))&15)*17);if(l.internal==0x83f3)d[3]=alpha[(alphaBits>>(3*j))&7];}
    }return out;
}
}
