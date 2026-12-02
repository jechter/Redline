#include "runtime_assets.h"
#include "fileio.h"
#include "carphysics.h"
#include "roads.h"
#include "environment.h"
#include "config.h"
#include "text.h"
#include "textures.h"
#include "texturesimport.h"
#include "rendercar.h"
#include "challenges.h"
#include "gamemem.h"
#include <cassert>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

namespace {
using Bytes=std::vector<uint8_t>;
void u32(Bytes& b,uint32_t n){for(int i=0;i<4;i++)b.push_back(uint8_t(n>>(8*i)));}
void entry(Bytes& b,const std::string& name,const std::string& data,bool present=true){u32(b,name.size());u32(b,data.size());u32(b,present?data.size():0xffffffffu);b.insert(b.end(),name.begin(),name.end());if(present)b.insert(b.end(),data.begin(),data.end());}
Bytes fixture(const std::string& car){Bytes b={'R','L','R','1'};u32(b,4);entry(b,"one.car",car);entry(b,"wheel.mdl","",false);entry(b,"paint.pct.txr","pixels",false);entry(b,"paint#1.pct.txr","pixels",false);return b;}
template<class F> void rejects(F fn){bool caught=false;try{fn();}catch(const std::exception&){caught=true;}assert(caught);}
std::pair<int,int> schema(const std::string& name){
    auto dot=name.rfind('.');std::string ext=dot==std::string::npos?"":name.substr(dot);
    if(ext==".car")return {kParserTypeCarDesc,sizeof(tCarDefinition)};
    if(ext==".mapinfo")return {kParserTypeMapInfoDesc,sizeof(tMapInfo)};
    if(ext==".roadtypes")return {kParserTypeRoadTypeDesc,sizeof(tRoadTypeList)};
    if(ext==".ent")return {kParserTypeSolidEntityDesc,sizeof(tSolidEntityPhysics)};
    if(ext==".env"||ext==".senv")return {kParserTypeEnvironmentDesc,sizeof(tEnvironment)};
    if(ext==".font")return {kParserTypeFontInfoDesc,sizeof(tFontInfo)};
    if(ext==".surfaces")return {kParserTypeSurfaceTypeDesc,sizeof(tSurfaceTypeList)};
    if(ext==".url")return {kParserTypeImageURL,sizeof(tImageURL)};
    if(name=="challenges.cfg")return {kParserTypeChallengeList,sizeof(tChallengeList)};
    if(name=="gauges.cfg")return {kParserTypeGaugesListDesc,sizeof(tGaugesList)};
    if(ext==".cfg")return {kParserTypeConfigDesc,sizeof(tSysConfig)};
    return {-1,0};
}
}
int main(int argc,char** argv){
    gFileErrorReporting=false;
    const std::string source="mass 1528\rnumWheels 1\r# 0\rwheels.pos {-1,0.3,1}\rwheels.radius 0.34\rwheels.model \"wheel.mdl\"\rcarName \"Test\"";
    auto bytes=fixture(source);
    for(int repeat=0;repeat<3;repeat++){
        PortableMountAssets(bytes.data(),bytes.size());FileInitIO();
        int ref=FileGetReference(const_cast<char*>("ONE.CAR"));assert(ref>=0);
        assert(FileGetReference(nullptr)==kFileErr);
        std::string tooLong(32,'a');assert(FileGetReference(tooLong.data())==kFileErr);
        auto* raw=FileGetDataPtr(ref);assert(FileGetSize(ref)==int(source.size()));
        auto* car=static_cast<tCarDefinition*>(FileGetParsedDataPtr(ref,kParserTypeCarDesc,sizeof(tCarDefinition)));
        assert(car->mass==1528&&car->numWheels==1&&car->wheels[0].pos.x==-1&&car->wheels[0].radius==.34f);
        assert(FileGetParsedDataPtr(ref,kParserTypeCarDesc,sizeof(tCarDefinition))==car);
        assert(std::memcmp(raw,source.data(),source.size())==0);
        rejects([&]{FileGetParsedDataPtr(ref,kParserTypeEnvironmentDesc,sizeof(tEnvironment));});
        rejects([&]{FileGetParsedDataPtr(ref,kParserTypeCarDesc,1);});
        int paint=FileGetReference(const_cast<char*>("paint.pct"));assert(std::strcmp(FileGetName(paint),"paint.pct.txr")==0);
        assert(std::strcmp(FileGetName(FileGetIndexedReference(paint,1)),"paint#1.pct.txr")==0);
        assert(FileGetIndexedReference(0,1)==0);
        rejects([&]{FileGetDataPtr(paint);});
        rejects([&]{FileGetChecksum(ref);});
        rejects([&]{FileSetData(ref,raw);});assert(FileGetDataPtr(ref)==raw);
        void* partial=FileGetPartialDataPtr(ref,0,4);assert(!std::memcmp(partial,"mass",4));MemoryFreeBlock(partial);
        rejects([&]{FileGetPartialDataPtr(ref,-1,4);});
        FileReleaseData(-1);FileReleaseData(99999);FileReleaseData(ref);
        assert(static_cast<tCarDefinition*>(FileGetParsedDataPtr(ref,kParserTypeCarDesc,sizeof(tCarDefinition)))->mass==1528);
        assert(!std::memcmp(FileGetDataPtr(ref),source.data(),source.size()));
    }
    // A released cache must not be freed again by remount/unmount.
    int released=FileGetReference(const_cast<char*>("one.car"));
    FileReleaseData(released);assert(gFileTable[released].data==nullptr);
    PortableUnmountAssets();
    for(const std::string& bad:std::vector<std::string>{"numWheels -1", "numWheels 7", "mass nan", "numWheels 1\n# -1\nwheels.radius 1", "wheels.radius 1", "numWheels 1\n# 99999999999999999999999999\nwheels.radius 1", "numWheels 1\n# 1\nwheels.radius 1", "carName \""+std::string(500,'a')+"\"", std::string(512,'a')}){
        auto badbytes=fixture(bad);PortableMountAssets(badbytes.data(),badbytes.size());
        int ref=FileGetReference(const_cast<char*>("one.car"));
        rejects([&]{FileGetParsedDataPtr(ref,kParserTypeCarDesc,sizeof(tCarDefinition));});
        assert(!gFileTable[ref].parsed&&gFileTable[ref].parsedData==nullptr);
    }
    auto truncated=bytes;truncated.pop_back();rejects([&]{PortableMountAssets(truncated.data(),truncated.size());});
    PortableUnmountAssets();
    if(argc>1){
        std::ifstream in(argv[1],std::ios::binary);assert(in.good());Bytes stock((std::istreambuf_iterator<char>(in)),{});
        for(int repeat=0;repeat<2;repeat++){
            PortableMountAssets(stock.data(),stock.size());int count=0;
            for(int ref=0;ref<gFileTableSize;ref++){
                auto [type,size]=schema(FileGetName(ref));if(type<0)continue;
                std::string name=FileGetName(ref);
                try{
                    auto* data=static_cast<uint8_t*>(FileGetDataPtr(ref));Bytes before(data,data+FileGetSize(ref));
                    FileGetParsedDataPtr(ref,type,size);assert(std::memcmp(before.data(),FileGetDataPtr(ref),before.size())==0);count++;
                }catch(const std::exception& e){std::fprintf(stderr,"%s: %s\n",name.c_str(),e.what());return 1;}
            }
            assert(count==108);std::printf("Original parser: %d stock definitions; %d indexed assets; raw bytes unchanged\n",count,gFileTableSize);
            auto* car=static_cast<tCarDefinition*>(FileGetParsedDataPtr(FileGetReference(const_cast<char*>("500gt.car")),kParserTypeCarDesc,sizeof(tCarDefinition)));
            assert(car->mass==1528&&car->power==264723&&car->numWheels==4);
        }
        PortableUnmountAssets();
    }
    std::puts("PASS: original parser/runtime asset API, failures, cache ownership, remount");
}
