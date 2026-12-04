#pragma once
#include <cstddef>
#include <cstdint>
#include <vector>
namespace redline {
struct TextureLevel {uint32_t level,internal,width,height,format,type;const uint8_t* pixels;size_t bytes;bool compressed;};
std::vector<TextureLevel> CachedTexture(const uint8_t* data,size_t size);
std::vector<uint8_t> TextureRGBA(const TextureLevel& level);
}
