#ifndef H_SHARED_COMMONFUNC
#define H_SHARED_COMMONFUNC

#ifdef WAP_MAP
#define COMMON_SFS
#include "hgefont.h"
#endif

#include "platformTypes.h"
#ifdef _WIN32
#include <windows.h>
#endif

#include <filesystem>
#include <vector>

#ifdef COMMON_SFS
#include "cSFS.h"
#endif

#include "fileUtils.h"

namespace SHR {
    struct DisplayMode {
        int iWidth, iHeight, iDepth, iFrequency;
    };
#ifdef COMMON_SFS

    hgeFont *LoadFontFromSFS(cSFS_Repository *phRepo, const char *pszDesc, const char *pszTex);

#endif

    char *FormatSize(DWORD bytes);

    char *GetDir(const char *filepath);

    char *GetFile(const char *filepath);

    char *GetExtension(const char *file);

    char *GetFileWithoutExt(const char *file);

    char *ToLower(const char *str);

    char *ToUpper(const char *str);

    char *Replace(const char *replacein, const char *searchfor, const char *replacefor);

    int RoundTo2Power(int i);

#ifdef _WIN32

    char *GetClipboard();

    int SetClipboard(const char *str);

#endif

    // like strcmp, but ignores the case of ASCII letters
    int CompareNoCase(const char *str1, const char *str2);

    bool CompareStrings(const char *str1, const char *str2);

    bool CompareStringsIntSupport(const char *str1, const char *str2);

#ifdef WAP_MAP
    void SetQuad(hgeQuad *q, DWORD col, float x1, float y1, float x2, float y2, float z = 1.0f);
#endif

#ifdef _WIN32

    std::vector<DisplayMode> GetDisplayModes();

#endif

    char *GetLine(const char *source, char *ptr);

    char *FormatTimeFromUnix(time_t tim);
};

#endif
