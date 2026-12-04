#pragma once
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>
namespace redline {
struct PackageEntry {std::string name;uint32_t offset,size,packed;};
// Original disk format. No host structs, SDK types or unbounded decoder calls.
struct Redplug {
    std::vector<uint8_t> bytes;std::vector<PackageEntry> entries;bool replace=false;
    Redplug(const uint8_t* data,size_t size);
    void decode(const PackageEntry& entry,uint8_t* output) const;
};
}
