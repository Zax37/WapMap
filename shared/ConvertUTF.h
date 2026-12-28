#ifndef H_SHARED_CONVERTUTF
#define H_SHARED_CONVERTUTF

// The few names SimpleIni.h needs from the Unicode Consortium's ConvertUTF library outside of Windows, where wchar_t
// holds a whole character. Invalid input becomes U+FFFD, like in the lenient mode of the original.

#include <cstdint>

using UTF8 = unsigned char;
using UTF16 = char16_t;
using UTF32 = wchar_t;

static_assert(sizeof(UTF32) == 4, "SimpleIni.h would need UTF-16 conversions");

enum ConversionResult {
    conversionOK, targetExhausted
};

enum ConversionFlags {
    lenientConversion
};

inline ConversionResult ConvertUTF8toUTF32(const UTF8 **source, const UTF8 *sourceEnd, UTF32 **target,
                                           UTF32 *targetEnd, ConversionFlags) {
    while (*source < sourceEnd) {
        if (*target >= targetEnd) return targetExhausted;
        const UTF8 first = *(*source)++;
        int following = first < 0x80 ? 0 : first >= 0xC2 && first < 0xE0 ? 1 : first >= 0xE0 && first < 0xF0 ? 2
                      : first >= 0xF0 && first < 0xF5 ? 3 : -1;
        std::uint32_t code = following < 0 ? 0xFFFD : following ? first & (0x3F >> following) : first;
        const std::uint32_t smallest = following == 1 ? 0x80 : following == 2 ? 0x800 : following == 3 ? 0x10000 : 0;
        for (; following > 0; --following) {
            if (*source >= sourceEnd || (**source & 0xC0) != 0x80) {
                code = 0xFFFD;
                break;
            }
            code = code << 6 | (*(*source)++ & 0x3F);
        }
        if (code < smallest || code > 0x10FFFF || (code >= 0xD800 && code < 0xE000)) code = 0xFFFD;
        *(*target)++ = static_cast<UTF32>(code);
    }
    return conversionOK;
}

inline ConversionResult ConvertUTF32toUTF8(const UTF32 **source, const UTF32 *sourceEnd, UTF8 **target,
                                           UTF8 *targetEnd, ConversionFlags) {
    while (*source < sourceEnd) {
        auto code = static_cast<std::uint32_t>(**source);
        if (code > 0x10FFFF || (code >= 0xD800 && code < 0xE000)) code = 0xFFFD;
        const int length = code < 0x80 ? 1 : code < 0x800 ? 2 : code < 0x10000 ? 3 : 4;
        if (targetEnd - *target < length) return targetExhausted;
        ++*source;
        constexpr UTF8 marks[] = {0, 0, 0xC0, 0xE0, 0xF0};
        for (int i = length - 1; i > 0; --i) {
            (*target)[i] = static_cast<UTF8>(0x80 | (code & 0x3F));
            code >>= 6;
        }
        (*target)[0] = static_cast<UTF8>(marks[length] | code);
        *target += length;
    }
    return conversionOK;
}

// Never called, the choice between these and the ones above isn't made by the preprocessor.
inline ConversionResult ConvertUTF8toUTF16(const UTF8 **, const UTF8 *, UTF16 **, UTF16 *, ConversionFlags) {
    return targetExhausted;
}

inline ConversionResult ConvertUTF16toUTF8(const UTF16 **, const UTF16 *, UTF8 **, UTF8 *, ConversionFlags) {
    return targetExhausted;
}

#endif
