#pragma once
#include <cstddef>
#include <cstdint>
#include <vector>
namespace redline {
struct TextureLevel {uint32_t level,internal,width,height,format,type;const uint8_t* pixels;size_t bytes;bool compressed;};
std::vector<TextureLevel> CachedTexture(const uint8_t* data,size_t size);
// WebGL mip completeness requires the SAME internal format at every level.
// Legacy .txr files often have DXT upper levels but raw 2x2/1x1 tails.
bool UniformCompressedTexture(const std::vector<TextureLevel>& levels);
std::vector<uint8_t> TextureRGBA(const TextureLevel& level);
}
