#include "runtime_assets.h"
#include "menu_runtime.h"
#include "carselection.h"
#include "config.h"
#include "random.h"
#include <cassert>
#include <fstream>
#include <iterator>
#include <vector>
#include <string>
#include <cstdio>
int main(int argc,char** argv){if(argc<2)return 0;std::ifstream f(argv[1],std::ios::binary);assert(f.good());std::vector<unsigned char> data((std::istreambuf_iterator<char>(f)),{});PortableMountAssets(data.data(),data.size());gFileErrorReporting=false;
 std::vector<std::string> cars,maps;for(int i=0;i<gFileTableSize;i++){auto* ext=FileGetExtension(i);if(ext&&std::string(ext)==".car")cars.push_back(FileGetName(i));if(ext&&std::string(ext)==".mapinfo")maps.push_back(FileGetName(i));}redline::menus::Catalog(cars,maps);
 auto* defaults=(tSysConfig*)FileGetParsedDataPtr(FileGetReference("default32.cfg"),kParserTypeConfigDesc,sizeof(tSysConfig));
 RandomSeed(774);float expected=RandomFl(0,1);RandomSeed(774);redline::menus::Init();assert(RandomFl(0,1)==expected);
 for(int i=0;i<11;i++){assert(gConfig->opponentCars[i]==defaults->opponentCars[i]);assert(gConfig->opponentColors[i]==defaults->opponentColors[i]);}
 assert(gConfig->opponentCars[0]==FileGetReference("gti.car")&&gConfig->opponentColors[0]==2);assert(gConfig->opponentCars[2]==FileGetReference("mini.car")&&gConfig->opponentColors[2]==1);
 bool nondefault=false;for(int seed=1;seed<65;seed++){tFileRef car=FileGetReference("mini.car");UInt8 color=0;RandomSeed(seed);SelectNextCar(&car,&color,false,false);auto* def=(tCarDefinition*)FileGetParsedDataPtr(car,kParserTypeCarDesc,sizeof(tCarDefinition));assert(color<std::max(1,def->numColors));nondefault|=color!=0;}assert(nondefault);
redline::menus::Catalog({"mini.car"},maps);redline::menus::Init();for(int i=0;i<11;i++){assert(gConfig->opponentCars[i]==FileGetReference("mini.car"));auto* c=(tCarDefinition*)FileGetParsedDataPtr(gConfig->opponentCars[i],kParserTypeCarDesc,sizeof(tCarDefinition));assert(gConfig->opponentColors[i]>=0&&gConfig->opponentColors[i]<std::max(1,c->numColors));}
 PortableUnmountAssets();std::puts("PASS: exact authored opponent cars/paints, original random palette selection on car cycling, valid colors and no startup RNG consumption");
}
