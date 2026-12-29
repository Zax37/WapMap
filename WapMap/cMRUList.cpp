#include "cMRUList.h"

#include <codecvt>
#include <filesystem>

#include "globals.h"
#include "states/editing_ww.h"
#include <Shlobj.h>
#include "cAppMenu.h"

inline LPITEMIDLIST PIDLGetNextItem(LPITEMIDLIST pidl) {
    return pidl ? reinterpret_cast<LPITEMIDLIST>(reinterpret_cast<BYTE *>(pidl) + pidl->mkid.cb) : NULL;
}

cMruList::cMruList() {
    Reload();
}

cMruList::~cMruList() {

}

std::wstring ResolveShortcut(const std::wstring& lnkPath)
{
    std::wstring result;

    IShellLinkW* pShellLink = nullptr;
    IPersistFile* pPersistFile = nullptr;

    if (SUCCEEDED(CoCreateInstance(CLSID_ShellLink, nullptr,
                                   CLSCTX_INPROC_SERVER,
                                   IID_IShellLinkW,
                                   (void**)&pShellLink)))
    {
        if (SUCCEEDED(pShellLink->QueryInterface(IID_IPersistFile,
                                                  (void**)&pPersistFile)))
        {
            if (SUCCEEDED(pPersistFile->Load(lnkPath.c_str(), STGM_READ)))
            {
                wchar_t path[MAX_PATH];
                if (SUCCEEDED(pShellLink->GetPath(path, MAX_PATH, nullptr, 0)))
                {
                    result = path;
                }
            }
            pPersistFile->Release();
        }
        pShellLink->Release();
    }

    return result;
}

bool HasExtension(const std::wstring& path, const std::wstring& ext)
{
    if (path.length() < ext.length())
        return false;

    return _wcsicmp(
        path.c_str() + path.length() - ext.length(),
        ext.c_str()
    ) == 0;
}

std::string ws2s(const std::wstring& wstr)
{
    typedef std::codecvt_utf8<wchar_t> convert_typeX;
    std::wstring_convert<convert_typeX, wchar_t> converterX;

    return converterX.to_bytes(wstr);
}

struct entry {
    std::string path;
    std::filesystem::file_time_type time;
};

void cMruList::Reload() {
    bValid = false;
    iFilesCount = 0;

    if (LoadFromSettings()) {
        bValid = true;
        GV->Console->Printf("~g~WWD list loaded from settings (%d positions).", iFilesCount);
        return;
    }

    // first run without our own list - import the one from Windows
    if (GV->iOS >= OS_VISTA) {
        GV->Console->Print("~w~Reloading MRU list...");
        PWSTR recentPath = nullptr;
        if (FAILED(SHGetKnownFolderPath(FOLDERID_Recent, 0, nullptr, &recentPath)))
            return;
        CoInitialize(nullptr);
        std::filesystem::path recentDir(recentPath);
        CoTaskMemFree(recentPath);

        std::vector<std::pair<std::filesystem::file_time_type, std::filesystem::path>> links;
        for (const auto& entry : std::filesystem::directory_iterator(recentDir))
        {
            if (entry.is_regular_file() && entry.path().extension() == L".lnk")
                links.emplace_back(entry.last_write_time(), entry.path());
        }
        std::sort(links.begin(), links.end(), [](const auto& l1, const auto& l2) { return l1.first > l2.first; });

        std::vector<entry> paths;
        for (const auto& link : links)
        {
            if (paths.size() >= 10)
                break;

            std::wstring resolved = ResolveShortcut(link.second.wstring());
            if (resolved.empty())
                continue;

            if (!HasExtension(resolved, L".wwd"))
                continue;

            paths.emplace_back(ws2s(resolved), link.first);
        }
        CoUninitialize();

        bValid = true;
        for (const auto& p : paths) {
            sRecentlyUsed[iFilesCount++] = p.path;
        }
        SaveToSettings();
        GV->Console->Printf("~g~WWD list loaded from registry [pidl] (%d positions).", iFilesCount);
    }
}

// Windows keeps recent documents as shortcuts named after the file, so it can't remember files with very long names.
// That's why we store our own list.
bool cMruList::LoadFromSettings() {
    if (!GV->ini->GetValue("RecentFiles", "Count")) return false;

    const int count = std::min(10, atoi(GV->ini->GetValue("RecentFiles", "Count")));
    for (int i = 0; i < count; i++) {
        const char *path = GV->ini->GetValue("RecentFiles", ("File" + std::to_string(i)).c_str(), "");
        if (path[0] != '\0')
            sRecentlyUsed[iFilesCount++] = path;
    }
    return true;
}

void cMruList::SaveToSettings() {
    GV->ini->SetValue("RecentFiles", "Count", std::to_string(iFilesCount).c_str());
    for (int i = 0; i < iFilesCount; i++)
        GV->ini->SetValue("RecentFiles", ("File" + std::to_string(i)).c_str(), sRecentlyUsed[i].c_str());

    // file dialogs change the working directory
    char exe_name[MAX_PATH + 1];
    exe_name[MAX_PATH] = '\0';
    ::GetModuleFileName(NULL, exe_name, MAX_PATH);
    const std::filesystem::path settings = std::filesystem::path(exe_name).parent_path() / "settings.cfg";
    GV->ini->SaveFile(settings.string().c_str());
}

void cMruList::PushNewFile(const char *path, bool bSaveToRegistry) {
    bool added = false;
    for (int i = 0; i < iFilesCount; i++) {
        if (sRecentlyUsed[i] == path) {
            std::string pathStr = sRecentlyUsed[i];
            for (int y = i; y > 0; --y)
                sRecentlyUsed[y] = sRecentlyUsed[y - 1];
            sRecentlyUsed[0] = pathStr;
            added = true;
            break;
        }
    }
    if (!added) {
        for (int i = (iFilesCount < 10 ? iFilesCount : 9); i > 0; i--)
            sRecentlyUsed[i] = sRecentlyUsed[i - 1];
        if (iFilesCount < 10) iFilesCount++;
        sRecentlyUsed[0] = path;
    }
    if (bSaveToRegistry && bValid) {
        SaveToSettings();
        SaveToRegistry(path);
    }
    GV->editState->MruListUpdated();
}

void cMruList::SaveToRegistry(const char *szNew) {
    if (GV->iOS >= OS_VISTA) {
        SHAddToRecentDocs(SHARD_PATHA, szNew);
        GV->Console->Print("~g~WWD list saved to registry.");
    }
}

const char *cMruList::GetRecentlyUsedFile(int i) {
    if (i < 0 || i >= 10) return "";
    return sRecentlyUsed[i].c_str();
}
