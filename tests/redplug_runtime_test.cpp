#include "redplug.h"
#include "texture_decode.h"
#include "runtime_assets.h"
#include "fileio.h"
#include <cassert>
#include <cstring>
#include <fstream>
#include <iterator>
#include <cstdio>
#include <stdexcept>
namespace {
using Bytes=std::vector<uint8_t>;
void be(Bytes& b,size_t p,uint32_t n){b[p]=n>>24;b[p+1]=n>>16;b[p+2]=n>>8;b[p+3]=n;}
Bytes pack(std::vector<std::pair<std::string,std::string>> files,bool replace=false){Bytes b(24+268*files.size());std::memcpy(b.data(),"R3Dl1n3\0",8);be(b,8,files.size());be(b,12,replace);for(size_t i=0;i<files.size();i++){const auto& f=files[i];size_t p=24+268*i;be(b,p,b.size());be(b,p+4,f.second.size());be(b,p+8,f.second.size()+4);std::memcpy(b.data()+p+12,f.first.c_str(),f.first.size());b.insert(b.end(),{1,0,0,0});b.insert(b.end(),f.second.begin(),f.second.end());}return b;}
bool bad(const Bytes& b){try{redline::Redplug p(b.data(),b.size());return false;}catch(const std::runtime_error&){return true;}}
Bytes file(const char* path){std::ifstream f(path,std::ios::binary);assert(f.good());return Bytes(std::istreambuf_iterator<char>(f),{});}
}
int main(int argc,char** argv){
 auto base=pack({{"test.raw","old"},{"test.car","original car"},{"test.mapinfo","original map"},{"a.cfg","old config"}});redline::Redplug p(base.data(),base.size());assert(p.entries.size()==4);uint8_t decoded[3];p.decode(p.entries[0],decoded);assert(!std::memcmp(decoded,"old",3));
 auto b=base;b[0]=0;assert(bad(b));b=base;b.resize(25);assert(bad(b));b=base;be(b,24,1);assert(bad(b));b=base;be(b,24+4,0xffffffff);assert(bad(b));assert(bad(pack({{"A.raw","a"},{"a.raw","b"}})));assert(bad(pack({{"../bad","x"}})));b=base;be(b,24+268,24+268*4);assert(bad(b));
 auto overlay=pack({{"TEST.raw","new"},{"test.car","wrong"},{"test.mapinfo","wrong"},{"new.car","new car"},{"a.cfg","new config"}},true);
 PortableMountRedplug(base.data(),base.size());PortableMountRedplug(overlay.data(),overlay.size(),true);assert(gFileTableSize==5);gFileErrorReporting=false;
 auto refOf=[](const char* n){return FileGetReference(const_cast<char*>(n));};int ref=refOf("test.raw");assert(PortableAssetOrigin(ref)==1);assert(!std::memcmp(FileGetDataPtr(ref),"new",3));assert(!std::memcmp(FileGetDataPtr(refOf("test.car")),"original car",12));assert(!std::memcmp(FileGetDataPtr(refOf("test.mapinfo")),"original map",12));assert(PortableAssetOrigin(refOf("new.car"))==1);
 bool threw=false;try{PortableMountRedplug(base.data(),base.size(),true);}catch(const std::runtime_error&){threw=true;}assert(threw);assert(!std::memcmp(FileGetDataPtr(ref),"new",3));PortableUnmountAssets();
 PortableMountRedplug(base.data(),base.size());auto noReplace=pack({{"test.raw","ignored"},{"extra.raw","added"}});PortableMountRedplug(noReplace.data(),noReplace.size(),true);assert(!std::memcmp(FileGetDataPtr(refOf("test.raw")),"old",3));PortableUnmountAssets();
 b=pack({{"bad.raw","payload"}});b.back()=0;b[24+268]=7;PortableMountRedplug(b.data(),b.size());threw=false;try{FileGetDataPtr(0);}catch(const std::runtime_error&){threw=true;}assert(threw&&!gFileTable[0].loaded);PortableUnmountAssets();
 if(argc>1){auto stock=file(argv[1]);PortableMountRedplug(stock.data(),stock.size());assert(gFileTableSize==1623);gFileErrorReporting=false;assert(PortableValidateDefinitions()==108);for(int i=0;i<gFileTableSize;i++){auto* p=static_cast<uint8_t*>(FileGetDataPtr(i));assert(p);if(!std::strcmp(FileGetExtension(i),".txr")){auto levels=redline::CachedTexture(p,FileGetSize(i));for(const auto& l:levels)assert(redline::TextureRGBA(l).size()==size_t(l.width)*l.height*4);}FileReleaseData(i);}PortableUnmountAssets();}
 std::puts("PASS: original redplug directory/lazy decoding, corruption/bounds, deterministic replaceFlag overlays, protected car/map names, cache guard and stock raw assets");
}
