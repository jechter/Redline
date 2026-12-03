#include "road_runtime.h"
#include "runtime_assets.h"
#include "gameinitexit.h"
#include "fileio.h"
#include <cassert>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <iterator>
#include <limits>
#include <random>
#include <string>
#include <vector>

int RoadGetRoadSegment(tVector3 pos,int lastSegment);
namespace {
using Bytes=std::vector<uint8_t>;
void le32(Bytes& b,uint32_t n){for(int i=0;i<4;i++)b.push_back(uint8_t(n>>(8*i)));}
void be32(Bytes& b,uint32_t n){for(int i=3;i>=0;i--)b.push_back(uint8_t(n>>(8*i)));}
void f32(Bytes& b,float n){uint32_t bits;std::memcpy(&bits,&n,4);be32(b,bits);}
void entry(Bytes& b,const std::string& n,const Bytes& data){le32(b,n.size());le32(b,data.size());le32(b,data.size());b.insert(b.end(),n.begin(),n.end());b.insert(b.end(),data.begin(),data.end());}
void text(Bytes& b,const char* n,const std::string& data){entry(b,n,Bytes(data.begin(),data.end()));}
Bytes fixture(float slope=0,bool invalidType=false){
    Bytes b={'R','L','R','1'};le32(b,7);
    text(b,"test.mapinfo","road \"test.road\"\nroadTypes \"test.roadtypes\"\nbaseSurfaceType 0\nname \"Analytic\"\n");
    text(b,"test.env","surfaceTypes \"test.surfaces\"\ngravity 9.81\n");
    text(b,"test.surfaces","numTypes 1\n# 0\ngrip 1\nbumpHeight 0\nbumpFreq 0\n");
    text(b,"test.roadtypes","numTypes 1\n# 0\nminTrack -4\nmaxTrack 4\nnumVertices 2\nstartTopVertices 0\nendTopVertices 2\n## 0\nvertex1 {-5,0}\nvertex2 {-5,0}\nsurfaceType 0\n## 1\nvertex1 {5,0}\nvertex2 {5,0}\nsurfaceType 0\n");
    text(b,"wide.mapinfo","road \"test.road\"\nroadTypes \"wide.roadtypes\"\nbaseSurfaceType 0\n");
    text(b,"wide.roadtypes","numTypes 1\n# 0\nminTrack -7\nmaxTrack 7\nnumVertices 2\nstartTopVertices 0\nendTopVertices 2\n## 0\nvertex1 {-8,0}\nvertex2 {-8,0}\nsurfaceType 0\n## 1\nvertex1 {8,0}\nvertex2 {8,0}\nsurfaceType 0\n");
    Bytes path;be32(path,12);
    for(int i=0;i<12;i++){
        f32(path,0);f32(path,slope*i*10);f32(path,i*10);
        f32(path,0);f32(path,1);f32(path,0);be32(path,invalidType?8:0);
        f32(path,0);be32(path,0);f32(path,i==0||i==11?0:INFINITY);f32(path,1);
    }
    entry(b,"test.road",path);return b;
}
void near(float a,float b,float tolerance=1e-4f){assert(std::isfinite(a)&&std::abs(a-b)<=tolerance);}
template<class F> void rejects(F fn){bool caught=false;try{fn();}catch(const std::exception&){caught=true;}assert(caught);}
}
int main(int argc,char** argv){
    gFileErrorReporting=false;
    bool trace=argc>2&&std::strcmp(argv[2],"--trace")==0;
    for(float slope:{0.f,.2f}){
        auto bytes=fixture(slope);PortableMountAssets(bytes.data(),bytes.size());
        PortableOpenRoadWorld("test.mapinfo","test.env");assert(PortableRoadSegmentCount()==11);
        RoadInitCheckPoints(Vector(0,15*slope,15));
        for(int i=0;i<kNumCheckPoints;i++)near(gCheckPoints[i].index,std::fmod(1.5f+float(i)*9/kNumCheckPoints,9.f));
        assert(gCheckPoints[0].index!=gCheckPoints[1].index); // 9 spans / 64 gates must not truncate to zero.
        auto* selected=gMapInfo;rejects([]{PortableOpenRoadWorld("missing.mapinfo","test.env");});assert(gMapInfo==selected);
        auto* raw=static_cast<uint8_t*>(FileGetDataPtr(gMapInfo->road));Bytes before(raw,raw+FileGetSize(gMapInfo->road));
        auto* compiled=gFileTable[gMapInfo->road].parsedData;CompileRoadPoints(gMapInfo->road);assert(gFileTable[gMapInfo->road].parsedData==compiled);
        for(float z:{5.f,15.f,35.f,75.f,95.f}){
            int last=0,surface=-1;tVector3 normal{};float bump=99;
            float y=RoadGetYValue(Vector(0,z*slope+3,z),&last,&normal,&surface,&bump);
            near(y,3);near(~normal,1);assert(normal.y>0&&surface==0);near(bump,0);
            float track=-1;float position=RoadGetPosition(Vector(0,z*slope,z),last,&track);
            near(position,z/10);near(track,.5f);near(RoadGetLength(Vector(0,z*slope,z),last),z*std::sqrt(1+slope*slope),1e-3f);
            near(~RoadGetDir(last),1);
            float overtake=0,speed=0;int index=last;
            tVector3 waypoint=RoadGetNextWaypoint(Vector(0,z*slope,z),&index,&overtake,&speed,2);
            assert(std::isfinite(waypoint.x)&&std::isfinite(waypoint.y)&&std::isfinite(waypoint.z)&&std::isfinite(speed));
        }
        {
            int last=3;tVector3 normal{};float bump=0;int surface=0;
            RoadGetYValue(Vector(6,3+35*slope,35),&last,&normal,&surface,&bump);near(normal.y,0);
            PortableOpenRoadWorld("wide.mapinfo","test.env");
            last=3;near(RoadGetYValue(Vector(6,3+35*slope,35),&last,&normal,&surface,&bump),3);
            assert(normal.y>.9f);
            PortableOpenRoadWorld("test.mapinfo","test.env");
            last=3;RoadGetYValue(Vector(6,3+35*slope,35),&last,&normal,&surface,&bump);near(normal.y,0);
        }
        assert(RoadGetRoadSegment(Vector(10000,1,10000),0)==-1);
        for(int cached:{-1,INT32_MAX,0,5}){
            float side=0,speed=0;int index=cached;
            auto point=RoadGetNextWaypoint(Vector(10000,1,10000),&index,&side,&speed,15);
            assert(index>=0&&index<12&&std::isfinite(point.x)&&std::isfinite(point.y)&&std::isfinite(point.z)&&std::isfinite(speed));
            float lo=0,hi=0;RoadGetWayPointData(cached,50,&lo,&hi,&speed);assert(std::isfinite(lo)&&std::isfinite(hi)&&std::isfinite(speed));
        }
        assert(!std::memcmp(before.data(),FileGetDataPtr(gMapInfo->road),before.size()));
        PortableUnmountAssets();assert(gMapInfo==nullptr&&gRoadTypes==nullptr);
    }
    auto bad=fixture(0,true);PortableMountAssets(bad.data(),bad.size());rejects([]{PortableOpenRoadWorld("test.mapinfo","test.env");});PortableUnmountAssets();
    if(argc>1){
        std::ifstream in(argv[1],std::ios::binary);assert(in.good());Bytes stock((std::istreambuf_iterator<char>(in)),{});
        PortableMountAssets(stock.data(),stock.size());
        int decoded=0;
        for(int i=0;i<gFileTableSize;i++){
            std::string name=FileGetName(i);if(name.size()>5&&name.substr(name.size()-5)==".road"){
                assert(PortableRoadData(i)->roadSize>2);decoded++;
            }
        }
        assert(decoded==7);
        std::vector<std::string> maps;
        for(int i=0;i<gFileTableSize;i++){std::string name=FileGetName(i);if(name.size()>8&&name.substr(name.size()-8)==".mapinfo")maps.push_back(name);}
        int tested=0;
        for(const auto& map:maps){
            try{
                PortableOpenRoadWorld(map.c_str(),"daylight.env");auto* data=PortableRoadData(gMapInfo->road);
                auto* raw=static_cast<uint8_t*>(FileGetDataPtr(gMapInfo->road));Bytes before(raw,raw+FileGetSize(gMapInfo->road));
                auto* conv=static_cast<tConvertedRoad*>(gFileTable[gMapInfo->road].parsedData);
                int hits=0;
                for(int i=1;i<data->roadSize-3;i++){
                    tVector3 point=(data->road[i].pos+data->road[i+1].pos)*.5f+Vector(0,3,0);
                    int last=i,surface=-1;float bump=0;tVector3 normal{};
                    float distance=RoadGetYValue(point,&last,&normal,&surface,&bump);
                    assert(std::isfinite(distance)&&std::isfinite(normal.x)&&std::isfinite(normal.y)&&std::isfinite(normal.z));
                    assert(surface>=0&&surface<gSurfaceTypes->numTypes);
                    assert(std::isfinite(conv->road[i].track)&&std::isfinite(conv->road[i].speedIndex));
                    if(trace&&i%23==1)std::printf("TRACE|%s|%d|%.9g|%.9g|%.9g|%.9g|%.9g|%.9g\n",map.c_str(),i,distance,normal.x,normal.y,normal.z,conv->road[i].track,conv->road[i].speedIndex);
                    if(RoadGetRoadSegment(point,i)>=0)hits++;
                }
                std::mt19937 rng(12345);std::uniform_real_distribution<float> offset(-100,100);
                for(int sample=0;sample<200;sample++){
                    int i=1+int(rng()%unsigned(data->roadSize-4));
                    tVector3 p=data->road[i].pos+Vector(offset(rng),10,offset(rng));
                    int last=sample%2?i:INT32_MAX,surface=-1;tVector3 normal{};float bump=0;
                    float value=RoadGetYValue(p,&last,&normal,&surface,&bump);
                    assert(std::isfinite(value)&&std::isfinite(normal.x)&&std::isfinite(normal.y)&&std::isfinite(normal.z));
                }
                assert(hits>0);assert(!std::memcmp(before.data(),FileGetDataPtr(gMapInfo->road),before.size()));
                std::printf("%s: %d segments, %d centerline contacts\n",map.c_str(),PortableRoadSegmentCount(),hits);tested++;
            }catch(const std::exception& e){std::fprintf(stderr,"%s: %s\n",map.c_str(),e.what());return 1;}
        }
        assert(tested==19);PortableUnmountAssets();
    }
    std::puts("PASS: original road compiler/contact, analytic slopes, source immutability, repeat compile, teardown");
}
