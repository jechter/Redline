#include "weather_runtime.h"
#include "environment.h"
#include "gameframe.h"
#include <algorithm>
namespace {std::uint32_t rng=1;int flash=-100;std::uint32_t next(){rng^=rng<<13;rng^=rng>>17;rng^=rng<<5;return rng;} }
void PortableWeatherReset(std::uint32_t seed){rng=seed^0x51ed270bu;if(!rng)rng=1;flash=-100;}
void PortableWeatherTick(){if(gEnvironment&&double(next())/4294967296.0<gEnvironment->flashIntensity*kFrameTime)flash=gFrameCount;}
bool PortableLightning(){return gEnvironment&&gEnvironment->flashIntensity>0&&gFrameCount-flash<=10;}
tVector3 PortableLightningCorner(int corner){std::uint32_t n=std::uint32_t(gFrameCount)*747796405u+std::uint32_t(corner)*2891336453u;n=(n^(n>>16))*2246822519u;return gEnvironment->flashColor*(float(n>>8)/16777216.f);}
