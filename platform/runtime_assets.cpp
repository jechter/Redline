#include "runtime_assets.h"
#include "road_runtime.h"
#include "vehicle_runtime.h"
#include "memory.h"
#include "fileio.h"
#include "carphysics.h"
#include "roads.h"
#include "config.h"
#include "environment.h"
#include "text.h"
#include "challenges.h"
#include "rendercar.h"
#include "textures.h"
#include "texturesimport.h"
#include <algorithm>
#include <cstdarg>
#include <cstdio>
#include <memory>
#include <stdexcept>
#include <string>
#include <vector>

extern int gFileTableExtendedSize;

namespace {
struct Asset {std::string name;size_t size;bool present;std::vector<uint8_t> bytes;};
std::vector<Asset> assets;
std::vector<std::unique_ptr<redline::AllocationGroup>> parsed;
std::vector<int> parsedTypes;
unsigned ignoredStrings=0;
void require(bool ok,const char* why){if(!ok)throw std::runtime_error(why);}
struct Reader {
    const uint8_t* p;size_t left;
    const uint8_t* take(size_t n){require(n<=left,"Truncated runtime asset bundle");auto* r=p;p+=n;left-=n;return r;}
    uint32_t u32(){auto* b=take(4);return b[0]|uint32_t(b[1])<<8|uint32_t(b[2])<<16|uint32_t(b[3])<<24;}
};
size_t expectedSize(int type){
    switch(type){
    case kParserTypeCarDesc:return sizeof(tCarDefinition);
    case kParserTypeRoadTypeDesc:return sizeof(tRoadTypeList);
    case kParserTypeSurfaceTypeDesc:return sizeof(tSurfaceTypeList);
    case kParserTypeConfigDesc:return sizeof(tSysConfig);
    case kParserTypeEnvironmentDesc:return sizeof(tEnvironment);
    case kParserTypeMapInfoDesc:return sizeof(tMapInfo);
    case kParserTypeSolidEntityDesc:return sizeof(tSolidEntityPhysics);
    case kParserTypeFontInfoDesc:return sizeof(tFontInfo);
    case kParserTypeGaugesListDesc:return sizeof(tGaugesList);
    case kParserTypeChallengeList:return sizeof(tChallengeList);
    case kParserTypeTexturePriorityList:return sizeof(tTexturePriorityList);
    case kParserTypeImageURL:return sizeof(tImageURL);
    default:throw std::runtime_error("Unsupported legacy parser type");
    }
}
Asset& asset(int ref){require(ref>=0&&ref<gFileTableSize,"Invalid asset reference");return assets.at(size_t(ref));}
}

void PortableUnmountAssets(){
    PortableStopVehicle();
    PortableResetRoadRuntime();
    parsed.clear();parsedTypes.clear();
    if(gFileTable){for(int i=0;i<gFileTableSize;i++)redline::freeBlock(gFileTable[i].data);std::free(gFileTable);}
    gFileTable=nullptr;gFileTableSize=0;gFileTableExtendedSize=0;assets.clear();ignoredStrings=0;
}
void PortableMountAssets(const uint8_t* bytes,size_t size){
    require(bytes&&size>=8,"Missing runtime asset bundle");Reader r{bytes,size};
    require(std::memcmp(r.take(4),"RLR1",4)==0,"Wrong runtime asset bundle magic");
    uint32_t count=r.u32();require(count>0&&count<=kMaxFiles,"Invalid runtime asset count");
    std::vector<Asset> incoming;incoming.reserve(count);
    for(uint32_t i=0;i<count;i++){
        uint32_t len=r.u32(),length=r.u32(),payload=r.u32();
        require(len>0&&len<kMaxFileNameLength&&length<=128*1024*1024,"Invalid runtime asset record");
        require(payload==0xffffffffu||payload==length,"Runtime asset size mismatch");
        auto* n=r.take(len);std::string name(reinterpret_cast<const char*>(n),len);
        require(name.find('\0')==std::string::npos&&name.find('/')==std::string::npos&&name.find('\\')==std::string::npos&&name!="."&&name!="..","Invalid runtime asset name");
        Asset a{name,length,payload!=0xffffffffu,{}};
        if(a.present){auto* data=r.take(payload);a.bytes.assign(data,data+payload);}
        incoming.push_back(std::move(a));
    }
    require(r.left==0,"Trailing runtime bundle bytes");
    std::sort(incoming.begin(),incoming.end(),[](const Asset& a,const Asset& b){return _stricmp(a.name.c_str(),b.name.c_str())<0;});
    for(size_t i=1;i<incoming.size();i++)require(_stricmp(incoming[i-1].name.c_str(),incoming[i].name.c_str())!=0,"Duplicate runtime asset name");
    PortableUnmountAssets();assets=std::move(incoming);
    PortableInitializeIO();
}
void PortableInitializeIO(){
    require(!assets.empty(),"Mount an asset bundle before FileInitIO");
    // Reinitializing would invalidate every live numeric reference/cache.
    if(gFileTable)return;
    gFileTable=static_cast<tFileTableEntry*>(std::calloc(assets.size(),sizeof(tFileTableEntry)));
    if(!gFileTable)throw std::bad_alloc();
    gFileTableSize=int(assets.size());gFileTableExtendedSize=0;gFileTampered=false;
    parsed.resize(assets.size());parsedTypes.assign(assets.size(),-1);
    for(size_t i=0;i<assets.size();i++){
        std::strcpy(gFileTable[i].name,assets[i].name.c_str());gFileTable[i].size=int(assets[i].size);
    }
}
int FileLoadData(tFileRef ref){
    auto& a=asset(ref);
    if(!a.present)throw std::runtime_error("Asset payload not resident: "+a.name);
    redline::AllocationScope raw(nullptr); // raw cache is independent of parsed lifetime
    void* data=redline::allocate(a.bytes.size());
    if(!a.bytes.empty())std::memcpy(data,a.bytes.data(),a.bytes.size());
    gFileTable[ref].data=data;gFileTable[ref].size=int(a.size);return true;
}
void FileStoreData(tFileRef){throw std::runtime_error("Runtime stock assets are read-only; user overlay not implemented");}
void FileAppendData(tFileRef,void*,int){FileStoreData(0);}
void FileInitFileTable(tFileTableEntry*,int,int*,int){throw std::runtime_error("Runtime asset rescan unsupported");}
void* FileGetPartialDataPtr(tFileRef ref,int offset,int size){
    auto& a=asset(ref);require(a.present&&offset>=0&&size>=0&&size_t(offset)<=a.size&&size_t(size)<=a.size-size_t(offset),"Invalid partial asset read");
    redline::AllocationScope raw(nullptr);auto* copy=redline::allocate(size);if(size)std::memcpy(copy,a.bytes.data()+offset,size);return copy;
}
void* PortableParsedData(int ref,int type,int size){
    asset(ref);require(size>0&&size_t(size)==expectedSize(type),"Incorrect parsed asset struct size");
    if(gFileTable[ref].parsed){require(parsedTypes[ref]==type,"Asset already cached with a different parser type");return gFileTable[ref].parsedData;}
    auto group=std::make_unique<redline::AllocationGroup>();redline::AllocationScope scope(group.get());
    void* root=redline::allocate(size,true);
    // Exception safety: nested allocations belong to group until parsing succeeds.
    if(!ParseFile(ref,root,type))throw std::runtime_error("Definition parse failed: "+assets[ref].name);
    gFileTable[ref].parsedData=root;gFileTable[ref].parsed=true;parsedTypes[ref]=type;parsed[ref]=std::move(group);return root;
}
unsigned int PortableLegacyChecksum(int){throw std::runtime_error("Legacy MemoryChecksum is not implemented; no substitute checksum is used");}
void FailWithErrorString(char* message){throw std::runtime_error(message?message:"Game error");}
void PrintConsoleString(const char* format,...){va_list a;va_start(a,format);std::vfprintf(stderr,format,a);va_end(a);}
void ShowAlert(char* a,char* b){PrintConsoleString("%s: %s\n",a,b);}
void HandleError(int code){if(code)throw std::runtime_error("Game error "+std::to_string(code));}

void PortableIgnoredDefinitionString(){++ignoredStrings;}
unsigned PortableDefinitionWarnings(){return ignoredStrings;}
unsigned PortableValidateDefinitions(){
    unsigned count=0;
    for(int ref=0;ref<gFileTableSize;ref++){
        const auto& a=asset(ref);if(!a.present)continue;
        auto dot=a.name.rfind('.');std::string ext=dot==std::string::npos?"":a.name.substr(dot);
        int type=-1;
        if(ext==".car")type=kParserTypeCarDesc;
        else if(ext==".mapinfo")type=kParserTypeMapInfoDesc;
        else if(ext==".roadtypes")type=kParserTypeRoadTypeDesc;
        else if(ext==".ent")type=kParserTypeSolidEntityDesc;
        else if(ext==".env"||ext==".senv")type=kParserTypeEnvironmentDesc;
        else if(ext==".font")type=kParserTypeFontInfoDesc;
        else if(ext==".surfaces")type=kParserTypeSurfaceTypeDesc;
        else if(ext==".url")type=kParserTypeImageURL;
        else if(a.name=="challenges.cfg")type=kParserTypeChallengeList;
        else if(a.name=="gauges.cfg")type=kParserTypeGaugesListDesc;
        else if(a.name=="texturepriorities.cfg")type=kParserTypeTexturePriorityList;
        else if(ext==".cfg")type=kParserTypeConfigDesc;
        if(type>=0){
            try{PortableParsedData(ref,type,int(expectedSize(type)));++count;}
            catch(const std::exception& e){throw std::runtime_error(a.name+": "+e.what());}
        }
    }
    return count;
}
