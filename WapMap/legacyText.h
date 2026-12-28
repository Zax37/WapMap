#pragma once
#ifdef _WIN32
#include <Windows.h>
#else
#include "platform/codePages.h"
#include <cstdint>
#endif
#include <optional>
#include <string>
#include <string_view>

#ifndef _WIN32
using UINT = unsigned int;
constexpr UINT CP_ACP = 0;
constexpr UINT CP_UTF8 = 65001;
#endif

namespace LegacyText {
inline UINT CodePage(const char* language) {
    if (language[0] == 'P') return 1250;
    if (language[0] == 'R') return 1251;
    return 1252;
}

#ifdef _WIN32
inline std::string ToUtf8(std::string_view text, UINT codePage) {
    if (text.empty()) return {};
    const int length = static_cast<int>(text.size());
    const int wideLength = MultiByteToWideChar(codePage, 0, text.data(), length, nullptr, 0);
    std::wstring wide(wideLength, 0);
    MultiByteToWideChar(codePage, 0, text.data(), length, wide.data(), wideLength);
    const int bytes = WideCharToMultiByte(CP_UTF8, 0, wide.data(), wideLength, nullptr, 0, nullptr, nullptr);
    std::string result(bytes, 0);
    WideCharToMultiByte(CP_UTF8, 0, wide.data(), wideLength, result.data(), bytes, nullptr, nullptr);
    return result;
}

inline std::optional<std::string> FromUtf8(std::string_view text, UINT codePage, size_t maximumBytes) {
    if (text.empty()) return std::string{};
    const int length = static_cast<int>(text.size());
    const int wideLength = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, text.data(), length, nullptr, 0);
    if (!wideLength) return std::nullopt;
    std::wstring wide(wideLength, 0);
    MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, text.data(), length, wide.data(), wideLength);
    if (codePage == CP_ACP) codePage = GetACP();
    if (codePage == CP_UTF8) {
        if (text.size() > maximumBytes) return std::nullopt;
        return std::string(text);
    }
    BOOL substituted = FALSE;
    const int bytes = WideCharToMultiByte(codePage, WC_NO_BEST_FIT_CHARS, wide.data(), wideLength,
                                         nullptr, 0, nullptr, &substituted);
    if (!bytes || substituted || static_cast<size_t>(bytes) > maximumBytes) return std::nullopt;
    std::string result(bytes, 0);
    WideCharToMultiByte(codePage, WC_NO_BEST_FIT_CHARS, wide.data(), wideLength,
                        result.data(), bytes, nullptr, &substituted);
    if (substituted) return std::nullopt;
    return result;
}

// Characters missing from the code page are replaced instead of rejected.
inline std::string FromUtf8Lossy(std::string_view text, UINT codePage) {
    if (text.empty()) return {};
    const int length = static_cast<int>(text.size());
    std::wstring wide(MultiByteToWideChar(CP_UTF8, 0, text.data(), length, nullptr, 0), 0);
    const int wideLength = static_cast<int>(wide.size());
    MultiByteToWideChar(CP_UTF8, 0, text.data(), length, wide.data(), wideLength);
    std::string result(WideCharToMultiByte(codePage, 0, wide.data(), wideLength, nullptr, 0, nullptr, nullptr), 0);
    WideCharToMultiByte(codePage, 0, wide.data(), wideLength, result.data(), static_cast<int>(result.size()),
                        nullptr, nullptr);
    return result;
}
#else
// Stands in for the ANSI code page of Windows. Set to the one of the interface language.
inline UINT ansiCodePage = 1252;

inline const char16_t* Table(UINT codePage) {
    if (codePage == CP_ACP) codePage = ansiCodePage;
    return codePage == 1250 ? codePage1250 : codePage == 1251 ? codePage1251 : codePage1252;
}

inline std::string ToUtf8(std::string_view text, UINT codePage) {
    if (codePage == CP_UTF8) return std::string(text);
    const char16_t* table = Table(codePage);
    std::string result;
    for (const char c : text) {
        const auto byte = static_cast<unsigned char>(c);
        const char16_t code = byte < 0x80 ? byte : table[byte - 0x80];
        if (code < 0x80) result += static_cast<char>(code);
        else if (code < 0x800) (result += static_cast<char>(0xC0 | code >> 6)) += static_cast<char>(0x80 | (code & 0x3F));
        else ((result += static_cast<char>(0xE0 | code >> 12)) += static_cast<char>(0x80 | (code >> 6 & 0x3F))) +=
                 static_cast<char>(0x80 | (code & 0x3F));
    }
    return result;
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

// Returns -1 for characters missing from the code page.
inline int Encode(std::int32_t code, const char16_t* table) {
    if (code < 0x80) return code;
    for (int i = 0; i < 128; ++i)
        if (table[i] == code) return 0x80 + i;
    return -1;
}

inline std::optional<std::string> FromUtf8(std::string_view text, UINT codePage, size_t maximumBytes) {
    std::string result;
    for (size_t position = 0; position < text.size();) {
        const size_t start = position;
        const auto code = NextCharacter(text, position);
        if (code < 0) return std::nullopt;
        if (codePage == CP_UTF8) {
            result += text.substr(start, position - start);
            continue;
        }
        const int byte = Encode(code, Table(codePage));
        if (byte < 0) return std::nullopt;
        result += static_cast<char>(byte);
    }
    if (result.size() > maximumBytes) return std::nullopt;
    return result;
}

// Characters missing from the code page are replaced instead of rejected.
inline std::string FromUtf8Lossy(std::string_view text, UINT codePage) {
    if (codePage == CP_UTF8) return std::string(text);
    std::string result;
    for (size_t position = 0; position < text.size();) {
        const auto code = NextCharacter(text, position);
        const int byte = code < 0 ? -1 : Encode(code, Table(codePage));
        result += byte < 0 ? '?' : static_cast<char>(byte);
    }
    return result;
}
#endif
}
