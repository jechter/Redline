#include "road_runtime.h"
#include "runtime_assets.h"
#include "memory.h"
#include "gameinitexit.h"
#include "environment.h"
#include <cmath>
#include <cstring>
#include <map>
#include <memory>
#include <stdexcept>

// The body is the original game's compiler in roads.cpp, without OS/GL code.
void CompileRoadPointsBody(int id);
namespace {
struct Cache {
    redline::AllocationGroup decoded,compiled;
    tRoadData* data=nullptr;
    tConvertedRoad* mesh=nullptr;
    tRoadTypeList* types=nullptr;
};
std::map<int,std::unique_ptr<Cache>> cache;
tGameInfo worldInfo{};
unsigned recoveries=0;
void check(bool valid,const char* why){if(!valid)throw std::runtime_error(why);}
uint32_t be32(const uint8_t* p){return uint32_t(p[0])<<24|uint32_t(p[1])<<16|uint32_t(p[2])<<8|p[3];}
float beFloat(const uint8_t* p){uint32_t bits=be32(p);float n;std::memcpy(&n,&bits,4);return n;}
Cache& entry(int id){
    check(gFileTable&&id>=0&&id<gFileTableSize,"Invalid road reference");
    auto& p=cache[id];if(!p)p=std::make_unique<Cache>();return *p;
}
void validateTypes(const tRoadData* data){
    check(gRoadTypes&&gRoadTypes->types&&gRoadTypes->numTypes>0,"Road types not loaded");
    size_t vertices=0;
    for(int i=0;i<data->roadSize;i++){
        int type=data->road[i].type;check(type>=0&&type<gRoadTypes->numTypes,"Invalid road type index");
        const auto& t=gRoadTypes->types[type];
        check(t.vertices&&t.numVertices>=2&&t.numVertices<=1024,"Invalid road cross-section size");
        check(t.startTopVertices>=0&&t.endTopVertices<=t.numVertices&&t.endTopVertices>t.startTopVertices+1,"Invalid drivable road cross-section range");
        check(std::isfinite(t.minTrack)&&std::isfinite(t.maxTrack)&&t.maxTrack>t.minTrack,"Invalid road track limits");
        if(i<data->roadSize-1)vertices+=size_t(t.numVertices)+2;
        if(gSurfaceTypes){
            check(gMapInfo&&gMapInfo->baseSurfaceType>=0&&gMapInfo->baseSurfaceType<gSurfaceTypes->numTypes,"Invalid map base surface");
            for(int j=0;j<t.numVertices;j++)check(t.vertices[j].surfaceType>=0&&t.vertices[j].surfaceType<gSurfaceTypes->numTypes,"Invalid road surface index");
        }
    }
    check(vertices<=redline::AllocationGroup::limit/sizeof(tConvertedRoadVertex),"Road geometry exceeds allocation budget");
}
}

tRoadData* PortableRoadData(int id){
    auto& c=entry(id);if(c.data)return c.data;
    auto* bytes=static_cast<const uint8_t*>(FileGetDataPtr(id));size_t size=FileGetSize(id);
    check(size>=4,"Truncated road header");uint32_t count=be32(bytes);
    check(count>=3&&count<=65536&&size>=4+size_t(count)*44,"Invalid road segment count");
    redline::AllocationScope scope(&c.decoded);
    auto* road=static_cast<tRoadData*>(redline::allocate(sizeof(tRoadData)+(count-1)*sizeof(tRoadSeg),true));
    road->roadSize=int(count);
    try{
        for(uint32_t i=0;i<count;i++){
            auto* p=bytes+4+size_t(i)*44;auto& r=road->road[i];
            r.pos=Vector(beFloat(p),beFloat(p+4),beFloat(p+8));
            r.normal=Vector(beFloat(p+12),beFloat(p+16),beFloat(p+20));
            uint32_t type=be32(p+24);check(type<=INT32_MAX,"Invalid road type");r.type=int(type);
            r.speedModifier=beFloat(p+28);r.unused2=0;r.track=beFloat(p+36);r.typeSeg=beFloat(p+40);
            check(std::isfinite(r.pos.x)&&std::isfinite(r.pos.y)&&std::isfinite(r.pos.z)&&std::isfinite(r.normal.x)&&std::isfinite(r.normal.y)&&std::isfinite(r.normal.z)&&std::isfinite(r.speedModifier)&&std::isfinite(r.typeSeg),"Nonfinite road geometry");
            check(!std::isnan(r.track)&&r.track!=-INFINITY,"Invalid road racing-line sentinel");
            check(sqr(r.normal)>.0001f,"Zero road normal");
            if(i)check(sqr(r.pos-road->road[i-1].pos)>1e-8f,"Zero-length road segment");
        }
    }catch(...){redline::freeBlock(road);throw;}
    c.data=road;return road;
}
void CompileRoadPoints(int id){
    auto& c=entry(id);
    auto* data=PortableRoadData(id);validateTypes(data);
    if(c.mesh&&c.types==gRoadTypes)return;
    // Parsed road geometry depends on the cross-section definitions, not only
    // the .road file: shared paths must be rebuilt when road types change.
    if(c.mesh){
        while(c.compiled.first)redline::freeBlock(c.compiled.first+1);
        c.mesh=nullptr;gFileTable[id].parsed=false;gFileTable[id].parsedData=nullptr;
    }
    redline::AllocationScope scope(&c.compiled);
    try{
        CompileRoadPointsBody(id);
        c.mesh=static_cast<tConvertedRoad*>(gFileTable[id].parsedData);c.types=gRoadTypes;
    }catch(...){
        gFileTable[id].parsed=false;gFileTable[id].parsedData=nullptr;
        while(c.compiled.first)redline::freeBlock(c.compiled.first+1);
        throw;
    }
}
void PortableResetRoadRuntime(){
    if(gFileTable)for(auto& [id,c]:cache)if(id<gFileTableSize&&gFileTable[id].parsedData==c->mesh){gFileTable[id].parsed=false;gFileTable[id].parsedData=nullptr;}
    cache.clear();recoveries=0;gEnvironment=nullptr;gMapEnv=nullptr;gMapInfo=nullptr;gGameInfo=nullptr;gRoadTypes=nullptr;gSurfaceTypes=nullptr;
    for(auto& c:gCarEntities)c=nullptr;gNumCornerSigns=0;worldInfo={};
}
void PortableOpenRoadWorld(const char* mapName,const char* environmentName){
    auto parse=[](const char* name,int type,size_t size){int id=FileGetReference(const_cast<char*>(name));check(id>=0,"Missing road-world definition");return FileGetParsedDataPtr(id,type,int(size));};
    auto* map=static_cast<tMapInfo*>(parse(mapName,kParserTypeMapInfoDesc,sizeof(tMapInfo)));
    int environment=FileGetReference(const_cast<char*>(environmentName));check(environment>=0,"Missing road environment");
    auto* types=static_cast<tRoadTypeList*>(FileGetParsedDataPtr(map->roadTypes,kParserTypeRoadTypeDesc,sizeof(tRoadTypeList)));
    auto* previousMap=gMapInfo;auto* previousTypes=gRoadTypes;auto* previousSurfaces=gSurfaceTypes;auto* previousGame=gGameInfo;
    auto previousInfo=worldInfo;auto* previousEnvironment=gEnvironment;auto* previousMapEnv=gMapEnv;
    gMapInfo=map;gRoadTypes=types;gGameInfo=&worldInfo;worldInfo={};
    worldInfo.map=FileGetReference(const_cast<char*>(mapName));worldInfo.reverse=map->reverse;
    try{LoadEnvironment(environment);gMapEnv=nullptr;for(int i=0;i<map->numMapEnvs;i++)if(map->mapEnv[i].envFlags&gEnvironment->envFlags)gMapEnv=map->mapEnv+i;worldInfo.environment=environment;CompileRoadPoints(map->road);}
    catch(...){gMapInfo=previousMap;gRoadTypes=previousTypes;gSurfaceTypes=previousSurfaces;gGameInfo=previousGame;worldInfo=previousInfo;gEnvironment=previousEnvironment;gMapEnv=previousMapEnv;throw;}
}
int PortableRoadSegmentCount(){return gMapInfo?PortableRoadData(gMapInfo->road)->roadSize-1:0;}

unsigned PortableRoadRecoveryCount(){return recoveries;}
void PortableResetRoadRecoveries(){recoveries=0;}
void PortableRecordRoadRecovery(){++recoveries;}
