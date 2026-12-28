#pragma once
// The editor keeps all its texts in UTF-8. The files of the games and the bitmap fonts use single-byte code pages.
#include "platform/codePages.h"
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

namespace LegacyText {
// The code page of the texts in WWD files, 0 leaves them as they are.
inline unsigned mapCodePage = 0;

inline unsigned CodePage(const char* language) {
    if (language[0] == 'P') return 1250;
    if (language[0] == 'R') return 1251;
    return 1252;
}

inline const char16_t* Table(unsigned codePage) {
    return codePage == 1250 ? codePage1250 : codePage == 1251 ? codePage1251 : codePage1252;
}

// Reads one character and moves past it. Returns -1 for invalid UTF-8.
inline std::int32_t NextCharacter(std::string_view text, size_t& position) {
    const auto first = static_cast<unsigned char>(text[position++]);
    if (first < 0x80) return first;
    const int following = first >= 0xF0 && first < 0xF5 ? 3 : first >= 0xE0 && first < 0xF0 ? 2 : first >= 0xC2 && first < 0xE0 ? 1 : 0;
    if (!following) return -1;
    std::int32_t code = first & (0x3F >> following);
    for (int i = 0; i < following; ++i) {
        if (position >= text.size() || (text[position] & 0xC0) != 0x80) return -1;
        code = code << 6 | (text[position++] & 0x3F);
    }
    constexpr std::int32_t smallest[] = {0, 0x80, 0x800, 0x10000};
    if (code < smallest[following] || code > 0x10FFFF || (code >= 0xD800 && code < 0xE000)) return -1;
    return code;
}

inline bool IsUtf8(std::string_view text) {
    for (size_t position = 0; position < text.size();)
        if (NextCharacter(text, position) < 0) return false;
    return true;
}

// Where the character before the position starts, and where the one at it ends.
inline size_t PreviousCharacter(std::string_view text, size_t position) {
    if (position > 0) --position;
    while (position > 0 && (text[position] & 0xC0) == 0x80) --position;
    return position;
}

inline size_t FollowingCharacter(std::string_view text, size_t position) {
    if (position < text.size()) ++position;
    while (position < text.size() && (text[position] & 0xC0) == 0x80) ++position;
    return position;
}

inline void Append(std::string& text, std::int32_t code) {
    const auto follow = [&](int shift) { text += static_cast<char>(0x80 | (code >> shift & 0x3F)); };
    if (code < 0x80) text += static_cast<char>(code);
    else if (code < 0x800) text += static_cast<char>(0xC0 | code >> 6), follow(0);
    else if (code < 0x10000) text += static_cast<char>(0xE0 | code >> 12), follow(6), follow(0);
    else text += static_cast<char>(0xF0 | code >> 18), follow(12), follow(6), follow(0);
}

inline std::string ToUtf8(std::string_view text, unsigned codePage) {
    const char16_t* table = Table(codePage);
    std::string result;
    result.reserve(text.size());
    for (const char c : text) {
        const auto byte = static_cast<unsigned char>(c);
        Append(result, byte < 0x80 ? byte : table[byte - 0x80]);
    }
    return result;
}

// Returns -1 for characters missing from the code page.
inline int Encode(std::int32_t code, const char16_t* table) {
    if (code < 0x80) return code;
    for (int i = 0; i < 128; ++i)
        if (table[i] == code) return 0x80 + i;
    return -1;
}

// Characters missing from the code page become question marks.
inline std::string FromUtf8(std::string_view text, unsigned codePage, bool* substituted = nullptr) {
    std::string result;
    result.reserve(text.size());
    for (size_t position = 0; position < text.size();) {
        const auto code = NextCharacter(text, position);
        const int byte = code < 0 ? -1 : Encode(code, Table(codePage));
        if (byte < 0 && substituted) *substituted = true;
        result += byte < 0 ? '?' : static_cast<char>(byte);
    }
    return result;
}

inline std::string FromMap(std::string_view text) {
    return mapCodePage ? ToUtf8(text, mapCodePage) : std::string(text);
}

inline std::string ToMap(std::string_view text) {
    return mapCodePage ? FromUtf8(text, mapCodePage) : std::string(text);
}

// Gives the text back if a map file can hold it.
inline std::optional<std::string> MapText(std::string_view text, size_t maximumBytes) {
    bool substituted = false;
    const size_t bytes = mapCodePage ? FromUtf8(text, mapCodePage, &substituted).size() : text.size();
    if (substituted || bytes > maximumBytes) return std::nullopt;
    return std::string(text);
}
}
