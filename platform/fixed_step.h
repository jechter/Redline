#pragma once
#include <algorithm>
#include <cmath>
#include "gameframe.h"
namespace redline {
// Browser presentation clock only. The original force integrator still uses
// kFrameTime unchanged. Bounded catch-up avoids blocking after a slow frame.
class FixedStepClock {
    double remainder=0,dropped=0;
public:
    void reset(){remainder=0;dropped=0;}
    void suspend(){remainder=0;}
    double droppedSeconds()const{return dropped;}
    template<class Tick> unsigned advance(double elapsed,Tick tick){
        if(!std::isfinite(elapsed)||elapsed<0)return 0;
        if(elapsed>.25){dropped+=elapsed-.25;elapsed=.25;}
        remainder+=elapsed;unsigned count=0;
        constexpr double step=1.0/kFPS;
        while(remainder+1e-12>=step&&count<8){tick();remainder-=step;if(remainder<0)remainder=0;++count;}
        if(remainder>=step){double discard=std::floor(remainder/step)*step;dropped+=discard;remainder-=discard;}
        return count;
    }
};
}
