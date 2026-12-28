#ifndef H_SHARED_PLATFORMTYPES
#define H_SHARED_PLATFORMTYPES

#include <cstdint>

// The fixed-size integer names used across the code. On Windows these are the same types as in windows.h, so both
// can be included together. Elsewhere "unsigned long" won't do, because it has 8 bytes on 64-bit Linux and macOS.
#ifdef _WIN32
typedef unsigned long DWORD;
#else
typedef uint32_t DWORD;
#endif
typedef uint16_t WORD;
typedef uint8_t BYTE;

static_assert(sizeof(DWORD) == 4, "DWORD has to have 32 bits, it's used for pixels and file formats");

#endif
