#pragma once
#include <cstddef>
#include <cstdint>

namespace redline {
// Match the original material flags; never infer alpha intent from an asset name.
constexpr int kUseAlpha=1<<1;
constexpr int kAlphaTest=1<<4;
constexpr float kSolidAlpha=254.5f/255.f;
inline bool UsesAlpha(int flags){return (flags&kUseAlpha)!=0;}
inline float CameraDepth(const float* view,float x,float y,float z){return -(x*view[2]+y*view[6]+z*view[10]+view[14]);}
struct TransparentTriangle {float depth;std::size_t draw;std::uint32_t first;};
// View-space depth, not distance from the eye: off-axis geometry must not jump ahead.
inline bool FartherFirst(const TransparentTriangle& a,const TransparentTriangle& b){return a.depth>b.depth;}
}
