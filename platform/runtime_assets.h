#pragma once
#include <cstddef>
#include <cstdint>
// Read-only RLR1 bootstrap bundle. All names are indexed; only selected payloads
// are resident. Missing/unshipped payloads fail explicitly on access.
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
