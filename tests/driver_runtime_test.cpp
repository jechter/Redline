#include "rendercar.h"
#include "carphysics.h"
#include "gameframe.h"
#include "random.h"
#include <cassert>
#include <cmath>
#include <cstring>
#include <cstdio>
int main(){
 tCarPhysics p{};tGameEntity actor{};actor.physics=&p;
 p.car.driverPos=Vector(.4f,.1f,-.2f);p.car.steeringWheelPos=Vector(.4f,.4f,.4f);
 p.car.steeringWheelRadius=.18f;p.car.steeringWheelAngle=20;p.car.steeringWheelTurns=2;
 gFrameCount=100;p.lastGearSwitch=-100;
 const auto rest=CarDriverPose(&actor);auto mesh=CarDriverArmMesh(&actor);assert(mesh.size()==2160);
 for(float v:mesh)assert(std::isfinite(v));
 p.steering=.7f;const auto turn=CarDriverPose(&actor);assert(sqr(turn.outerHand-rest.outerHand)>.001f);
 p.handbrake=1;const auto handbrake=CarDriverPose(&actor);assert(sqr(handbrake.innerHand-turn.innerHand)>.01f);assert(sqr(handbrake.outerHand-turn.outerHand)==0);
 p.lastGearSwitch=gFrameCount*kFrameTime;const auto shift=CarDriverPose(&actor);assert(sqr(shift.innerHand-handbrake.innerHand)>.01f);
 p.lastGearSwitch-=.15f;const auto shiftMid=CarDriverPose(&actor);assert(shiftMid.innerHand.z<shift.innerHand.z);
 for(float x:{-.4f,.4f,0.f}){p.car.driverPos.x=x;for(float steer:{-1.f,0.f,1.f}){p.steering=steer;const auto before=p;const auto entityBefore=actor;RandomSeed(719);const float expected=RandomFl(0,1);RandomSeed(719);auto vertices=CarDriverArmMesh(&actor);assert(vertices.size()==2160);for(float v:vertices)assert(std::isfinite(v));assert(std::memcmp(&before,&p,sizeof(p))==0);assert(std::memcmp(&entityBefore,&actor,sizeof(actor))==0);assert(RandomFl(0,1)==expected);}}
 p.car.noDriverModel=1;assert(CarDriverArmMesh(&actor).empty());p.car.noDriverModel=2;assert(CarDriverArmMesh(&actor).size()==2160);
 std::puts("PASS: original driver steering/handbrake/shifter pose and arm topology, LHD/RHD, no-driver/arms-only rules, finite geometry and exact physics/RNG isolation");
}
