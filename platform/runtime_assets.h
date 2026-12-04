#pragma once
#include <cstddef>
#include <cstdint>
// Read-only original redplug packages (lazy decoding) or the historical RLR1
// bootstrap (selected resident payloads; unshipped payloads fail explicitly).
// Mount before parsing/starting menus. Append honours package replaceFlag, but
// does not replace existing car/map definitions (original intended plug-in policy).
void PortableMountRedplug(const uint8_t* bytes,size_t size,bool append=false);
int PortableAssetOrigin(int reference);
unsigned PortableParsedCount();
const double* PortablePackageDecodeStats();
void PortableMountAssets(const uint8_t* bytes,size_t size);
void PortableUnmountAssets();
void PortableInitializeIO();
void* PortableParsedData(int reference,int parserType,int dataSize);
unsigned int PortableLegacyChecksum(int reference);

// Compatibility diagnostics for malformed stock strings ignored by the old parser.
void PortableIgnoredDefinitionString();
unsigned PortableDefinitionWarnings();
// Diagnostic sweep of known resident text formats (normally parsing is lazy).
unsigned PortableValidateDefinitions();
