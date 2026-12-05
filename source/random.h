#ifndef __RANDOM
#define __RANDOM

void RandomInit();
float RandomFl(float min,float max);
int RandomInt(int min,int max);
int RandomProb(float prob);

#ifdef REDLINE_PORTABLE
#include <cstdint>
void RandomSeed(std::uint32_t seed);
struct PortableRandomState {std::uint32_t words[25];int index;};
PortableRandomState PortableRandomSave();void PortableRandomRestore(const PortableRandomState& state);
#endif

#endif // __RANDOM
