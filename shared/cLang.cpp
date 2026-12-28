#include "cLang.h"
#include "../WapMap/legacyText.h"
#include <algorithm>
#include <locale>
#include <codecvt>
#include <cwchar>
#include <iterator>

void ReplaceStringInPlace(std::string &subject, const std::string &search,
                          const std::string &replace) {
    size_t pos = 0;
    while ((pos = subject.find(search, pos)) != std::string::npos) {
        subject.replace(pos, search.length(), replace);
        pos += replace.length();
    }
}

std::string SHR::cLanguage::ws2s(const std::wstring& wstr)
{
    std::string str;
    for (const wchar_t c : wstr)
        LegacyText::Append(str, c);
    return str;
}

SHR::cLanguage::cLanguage(const char *pszName, int piLang) {
    szName = pszName;
    char *path = new char[strlen(pszName) + 10];
    sprintf(path, "lang/%s.ini", pszName);
    hINI = new CSimpleIniW(true);
    if (hINI->LoadFile(path) != SI_OK) {
        delete[] path;
        throw -1;
    }
    delete[] path;
    int lver = wcstol(hINI->GetValue(L"Info", L"Version", L"0"), nullptr, 10);
    if (lver != piLang)
        throw -2;
    std::wstring code = hINI->GetValue(L"Info", L"Code", L"EN");
    szCode = ws2s(code);
}

SHR::cLanguage::~cLanguage() {
    delete hINI;
}

constexpr uint32_t Hash(std::wstring_view s)
{
    uint32_t h = 2166136261u;
    for (wchar_t c : s)
        h = (h ^ c) * 16777619u;
    return h;
}

const char *SHR::cLanguage::GetString(const wchar_t *pszSection, int piID) {
    uint32_t key = Hash(pszSection) + piID;
    auto it = cache.find(key);
    if (it == cache.end()) {
        wchar_t tmp[12];
        swprintf(tmp, std::size(tmp), L"%d", piID);
        cache[key] = ws2s(hINI->GetValue(pszSection, tmp, tmp));
        return cache[key].c_str();
    }
    return it->second.c_str();
}

const char* SHR::cLanguage::GetStringS(const wchar_t *pszSection, const wchar_t *pszID) {
    uint32_t key = Hash(pszSection) + Hash(pszID);
    auto it = cache.find(key);
    if (it == cache.end()) {
        cache[key] = ws2s(hINI->GetValue(pszSection, pszID, L"[unset_lang]"));
        return cache[key].c_str();
    }
    return it->second.c_str();
}
