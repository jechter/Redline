#include "effects_runtime.h"
#include "tracks.h"
#include <cassert>
#include <climits>
#include <cmath>
#include <cstdio>
int main(){
    const auto a=Vector(0,0,0),b=Vector(0,0,1),n=Vector(0,1,0);
    TracksClear();PortableTracksEnable(true);
    int first=TracksAdd(a,b,n,.2f,7,1,0);assert(first>0&&PortableTracks().size()==1);
    auto t=PortableTracks()[0];assert(std::abs(t.pos1l.y-.02f)<1e-6&&std::abs(~(t.pos1l-t.pos1r)-.2f)<1e-6&&t.intensity1==.8f);
    int second=TracksAdd(b,Vector(0,0,2),n,.2f,7,.5f,first);assert(second>first&&PortableTracks()[1].l1>0);
    assert(PortableTracks()[0].intensity2==.4f);
    // Future, negative and evicted handles must never index the fixed buffer.
    TracksAdd(a,b,n,.2f,7,1,INT_MAX);TracksAdd(a,b,n,.2f,7,1,INT_MIN);
    for(int i=0;i<1500;i++)TracksAdd(a,b,n,.2f,7,1,first);
    assert(PortableTracks().size()<=512);
    TracksClear();assert(PortableTracks().empty());
    TracksAdd(a,b,n,.2f,7,1,second);assert(PortableTracks()[0].l1==0);
    TracksAdd(b,Vector(0,0,2),n,.2f,8,1,second);assert(PortableTracks()[1].l1==0);
    auto count=PortableTracks().size();assert(TracksAdd(a,Vector(1e30f,0,0),n,.2f,7,1,0)==0);assert(TracksAdd(a,a,n,.2f,7,1,0)==0);
    assert(TracksAdd(a,b,n,NAN,7,1,0)==0&&TracksAdd(a,b,n,.2f,7,NAN,0)==0&&PortableTracks().size()==count);
    PortableTracksEnable(false);assert(PortableTracks().empty()&&TracksAdd(a,b,n,.2f,7,1,0)==0);
    PortableTracksEnable(true);assert(TracksAdd(a,b,n,.2f,7,1,first)>0&&PortableTracks()[0].l1==0);TracksClear();
    std::puts("PASS: original skid strip width/lift/intensity/continuity, bounded eviction, stale/invalid handles, clear/toggle and malformed inputs");
}
