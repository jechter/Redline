#include "redplug.h"
#include <algorithm>
#include <cstring>
#include <set>
#include <stdexcept>
extern "C" int redline_decode(const uint8_t*,size_t,uint8_t*,size_t);
namespace redline {
namespace {
void require(bool b,const char* why){if(!b)throw std::runtime_error(why);}
uint32_t be(const uint8_t* p){return uint32_t(p[0])<<24|uint32_t(p[1])<<16|uint32_t(p[2])<<8|p[3];}
std::string lower(std::string s){for(auto& c:s)if(c>='A'&&c<='Z')c+=32;return s;}
}
Redplug::Redplug(const uint8_t* data,size_t size){
    require(data&&size>=24&&size<=512u*1024*1024,"Invalid redplug size (limit 512 MiB)");
    require(!std::memcmp(data,"R3Dl1n3\0",8),"Invalid redplug magic");
    uint32_t count=be(data+8);require(count&&count<=32768,"Invalid redplug slot count");
    size_t end=24+size_t(count)*268;require(end<=size,"Truncated redplug directory");replace=be(data+12)!=0;
    std::set<std::string> names;std::vector<std::pair<size_t,size_t>> ranges;
    for(uint32_t i=0;i<count;i++){
        const auto* p=data+24+size_t(i)*268;uint32_t offset=be(p),unpacked=be(p+4),packed=be(p+8);const auto* n=p+12;
        if(!offset&&!unpacked&&!packed&&std::all_of(n,n+256,[](uint8_t c){return !c;}))continue;
        const auto* zero=static_cast<const uint8_t*>(std::memchr(n,0,256));require(zero&&zero>n&&zero-n<32,"Invalid redplug filename");
        std::string name(reinterpret_cast<const char*>(n),size_t(zero-n));require(name!="."&&name!=".."&&name.find('/')==name.npos&&name.find('\\')==name.npos,"Unsafe redplug filename");
        require(names.insert(lower(name)).second,"Duplicate redplug filename");
        require(unpacked<=128u*1024*1024&&packed>=4&&offset>=end&&offset<=size&&packed<=size-offset,"Invalid redplug payload range/size");
        entries.push_back({name,offset,unpacked,packed});ranges.push_back({offset,size_t(offset)+packed});
    }
    require(!entries.empty(),"Empty redplug");std::sort(ranges.begin(),ranges.end());for(size_t i=1;i<ranges.size();i++)require(ranges[i-1].second<=ranges[i].first,"Overlapping redplug payloads");
    bytes.assign(data,data+size);
}
void Redplug::decode(const PackageEntry& e,uint8_t* output)const{if(redline_decode(bytes.data()+e.offset,e.packed,output,e.size))throw std::runtime_error("Invalid compressed redplug entry: "+e.name);}
}
