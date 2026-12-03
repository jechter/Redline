#include "../browser/render_policy.h"
#include <algorithm>
#include <array>
#include <cassert>
#include <cstdio>
int main(){
    using namespace redline;
    assert(!UsesAlpha(0)&&UsesAlpha(2)&&UsesAlpha(35));
    // Force-opaque is represented by clearing the original alpha-use flag.
    assert(!UsesAlpha(35&~2));
    float view[16]={1,0,0,0,0,1,0,0,0,0,1,0,0,0,-4,1};
    assert(CameraDepth(view,0,0,1)==3&&CameraDepth(view,0,0,-2)==6);
    // Radial distance would wrongly put the off-axis near triangle first.
    std::array<TransparentTriangle,4> triangles={{{CameraDepth(view,100,0,1),0,0},{CameraDepth(view,0,0,-2),1,0},{6,2,0},{3,3,0}}};
    std::stable_sort(triangles.begin(),triangles.end(),FartherFirst);
    assert(triangles[0].draw==1&&triangles[1].draw==2&&triangles[2].draw==0&&triangles[3].draw==3);
    assert(kSolidAlpha>.99f&&kSolidAlpha<1.f);
    std::puts("PASS: original alpha intent, forced opaque, camera-depth sorting and stable ties");
}
