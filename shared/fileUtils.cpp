#include "fileUtils.h"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <vector>
#include <sys/stat.h>

#ifdef _WIN32
#include <windows.h>
#else
#include <cerrno>
#include <cstdio>
#include <fcntl.h>
#include <strings.h>
#include <unistd.h>
#endif

#ifdef _WIN32

static bool FileExists(const std::string &strPath) {
    return GetFileAttributesA(strPath.c_str()) != INVALID_FILE_ATTRIBUTES;
}

static void RemoveFile(const std::string &strPath) {
    DeleteFileA(strPath.c_str());
}

static bool MoveOver(const std::string &strFrom, const std::string &strTo) {
    return MoveFileExA(strFrom.c_str(), strTo.c_str(), MOVEFILE_REPLACE_EXISTING);
}

static bool WriteAndFlush(const std::string &strPath, const std::string &strContent, const std::string &) {
    HANDLE hFile = CreateFileA(strPath.c_str(), GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (hFile == INVALID_HANDLE_VALUE)
        return false;

    DWORD dwWritten = 0;
    bool bOk = WriteFile(hFile, strContent.data(), (DWORD) strContent.size(), &dwWritten, NULL)
               && dwWritten == strContent.size()
               && FlushFileBuffers(hFile);
    return CloseHandle(hFile) && bOk;
}

static bool HardLink(const std::string &strPath, const std::string &strLink) {
    return CreateHardLinkA(strLink.c_str(), strPath.c_str(), NULL);
}

static bool SwapIn(const std::string &strTempPath, const std::string &strPath) {
    // antivirus or indexing software may hold either file open for a moment
    for (int i = 0; i < 10; i++) {
        if (MoveFileExA(strTempPath.c_str(), strPath.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
            return true;
        DWORD dwError = GetLastError();
        if (dwError != ERROR_SHARING_VIOLATION && dwError != ERROR_ACCESS_DENIED)
            break;
        Sleep(50);
    }
    return false;
}

#else

static bool FileExists(const std::string &strPath) {
    struct stat st {};
    return lstat(strPath.c_str(), &st) == 0;
}

static void RemoveFile(const std::string &strPath) {
    unlink(strPath.c_str());
}

static bool MoveOver(const std::string &strFrom, const std::string &strTo) {
    return rename(strFrom.c_str(), strTo.c_str()) == 0;
}

// strReplaced is the file that's going to be replaced; if it exists, the new one gets the same permissions
static bool WriteAndFlush(const std::string &strPath, const std::string &strContent, const std::string &strReplaced) {
    const int fd = open(strPath.c_str(), O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC, 0666);
    if (fd < 0)
        return false;

    struct stat st {};
    if (stat(strReplaced.c_str(), &st) == 0)
        (void) !fchmod(fd, st.st_mode & 07777);

    bool bOk = true;
    size_t uWritten = 0;
    while (bOk && uWritten < strContent.size()) {
        const ssize_t n = write(fd, strContent.data() + uWritten, strContent.size() - uWritten);
        if (n > 0)
            uWritten += n;
        else if (n == 0 || errno != EINTR)
            bOk = false;
    }
    bOk = bOk && fsync(fd) == 0;
    return close(fd) == 0 && bOk;
}

static bool HardLink(const std::string &strPath, const std::string &strLink) {
    return link(strPath.c_str(), strLink.c_str()) == 0;
}

static bool SwapIn(const std::string &strTempPath, const std::string &strPath) {
    if (rename(strTempPath.c_str(), strPath.c_str()) != 0)
        return false;

    // the new name also has to reach the disk, but the file is already in place, so a failure here isn't an error
    const size_t uSlash = strPath.find_last_of('/');
    const std::string strDir = uSlash == std::string::npos ? "." : strPath.substr(0, uSlash + 1);
    const int fd = open(strDir.c_str(), O_RDONLY | O_CLOEXEC);
    if (fd >= 0) {
        fsync(fd);
        close(fd);
    }
    return true;
}

#endif

static bool CopyToNewFile(const std::string &strFrom, const std::string &strTo) {
    std::error_code ec;
    return std::filesystem::copy_file(strFrom, strTo, std::filesystem::copy_options::none, ec);
}

static std::string GetBackupPath(const std::string &strPath, int iNumber) {
    return strPath + ".bak" + (iNumber > 1 ? std::to_string(iNumber) : "");
}

// Makes the given file the newest backup, shifting the older ones and removing those above the limit.
static bool RotateBackups(const std::string &strPath, const std::string &strNewBackup, int iBackups) {
    for (int i = iBackups + 1; FileExists(GetBackupPath(strPath, i)); i++)
        RemoveFile(GetBackupPath(strPath, i));

    int iLast = 1;
    while (iLast < iBackups && FileExists(GetBackupPath(strPath, iLast)))
        iLast++;
    for (int i = iLast; i > 1; i--) {
        if (!MoveOver(GetBackupPath(strPath, i - 1), GetBackupPath(strPath, i)))
            return false;
    }
    return MoveOver(strNewBackup, GetBackupPath(strPath, 1));
}

// The data goes to a temporary file next to the target, is flushed to disk, and only then takes the place of
// the original.
bool SHR::WriteFileAtomically(const std::string &strPath, const std::string &strContent, int iBackups,
                              bool *pbBackupFailed) {
    if (pbBackupFailed)
        *pbBackupFailed = false;

    const std::string strTempPath = strPath + ".tmp";
    bool bOk = WriteAndFlush(strTempPath, strContent, strPath);

    // The current version stays under its own name until the swap. It only gets a second name (or a copy on
    // file systems without hard links), and older backups aren't touched until the new version is in place.
    const std::string strNewBackup = strPath + ".bak.tmp";
    const bool bBackup = bOk && iBackups > 0 && FileExists(strPath);
    bool bBackupOk = true;
    RemoveFile(strNewBackup); // may be left over from an interrupted or failed save
    if (bBackup)
        bBackupOk = HardLink(strPath, strNewBackup) || CopyToNewFile(strPath, strNewBackup);

    if (bOk)
        bOk = SwapIn(strTempPath, strPath);

    if (!bOk)
        RemoveFile(strTempPath);

    if (bBackup) {
        if (bOk && bBackupOk)
            bBackupOk = RotateBackups(strPath, strNewBackup, iBackups);
        if (!bOk || !bBackupOk)
            RemoveFile(strNewBackup);
        if (!bBackupOk && pbBackupFailed)
            *pbBackupFailed = true;
    }
    return bOk;
}

time_t SHR::GetFileModificationTime(const std::string &strPath) {
#ifdef _WIN32
    struct _stat64 st {};
    return _stat64(strPath.c_str(), &st) == 0 ? (time_t) st.st_mtime : 0;
#else
    struct stat st {};
    return stat(strPath.c_str(), &st) == 0 ? st.st_mtime : 0;
#endif
}

std::vector<SHR::DirectoryEntry> SHR::ListDirectory(const std::string &strPath) {
    std::vector<DirectoryEntry> entries;
#ifdef _WIN32
    WIN32_FIND_DATAA data;
    const HANDLE hFind = FindFirstFileA((strPath + "/*").c_str(), &data);
    if (hFind == INVALID_HANDLE_VALUE) return entries;
    do {
        const std::string strName = data.cFileName;
        if (strName != "." && strName != "..")
            entries.push_back({strName, (data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0});
    } while (FindNextFileA(hFind, &data));
    FindClose(hFind);
#else
    std::error_code ec, ignored;
    for (std::filesystem::directory_iterator it(FindPath(strPath), ec), end; !ec && it != end; it.increment(ec))
        entries.push_back({it->path().filename().string(), it->is_directory(ignored)});
    std::sort(entries.begin(), entries.end(), [](const DirectoryEntry &a, const DirectoryEntry &b) {
        const int order = strcasecmp(a.strName.c_str(), b.strName.c_str());
        return order ? order < 0 : a.strName < b.strName;
    });
#endif
    return entries;
}

std::string SHR::FindPath(const std::string &strPath) {
#ifdef _WIN32
    return strPath;
#else
    if (strPath.empty() || FileExists(strPath))
        return strPath;

    std::string strFound = strPath[0] == '/' ? "/" : "";
    for (size_t uStart = 0; uStart < strPath.size();) {
        const size_t uEnd = std::min(strPath.find_first_of("/\\", uStart), strPath.size());
        const std::string strName = strPath.substr(uStart, uEnd - uStart);
        uStart = uEnd + 1;
        if (strName.empty()) continue;

        const std::string strDir = strFound;
        if (!strFound.empty() && strFound.back() != '/') strFound += '/';
        strFound += strName;
        if (FileExists(strFound)) continue;

        std::error_code ec;
        std::string strMatch;
        for (std::filesystem::directory_iterator it(strDir.empty() ? "." : strDir, ec), end; !ec && it != end; it.increment(ec)) {
            const std::string strCandidate = it->path().filename().string();
            if (!strcasecmp(strCandidate.c_str(), strName.c_str()) && (strMatch.empty() || strCandidate < strMatch))
                strMatch = strCandidate;
        }
        if (strMatch.empty()) return strPath;
        strFound.replace(strFound.size() - strName.size(), strName.size(), strMatch);
    }
    return strFound;
#endif
}

bool SHR::PathExists(const std::string &strPath) {
    return FileExists(FindPath(strPath));
}

bool SHR::MakeDirectory(const std::string &strPath) {
    std::error_code ec;
    return std::filesystem::create_directory(FindPath(strPath), ec) || std::filesystem::is_directory(FindPath(strPath), ec);
}

void SHR::CopyDirR(const char *szSource, const char *szDest) {
    namespace fs = std::filesystem;
    std::error_code ec;
    const fs::path source(szSource), dest(szDest);

    // listed up front, so that copying into a subdirectory of the source doesn't pick up its own results
    std::vector<fs::directory_entry> entries;
    for (fs::recursive_directory_iterator it(source, ec), end; !ec && it != end; it.increment(ec))
        entries.push_back(*it);

    for (const auto &entry : entries) {
        const fs::path target = dest / entry.path().lexically_relative(source);
        if (entry.is_directory(ec))
            fs::create_directories(target, ec);
        else // not fs::copy_file, because MinGW's can't overwrite files
            std::ofstream(target, std::ios::binary) << std::ifstream(entry.path(), std::ios::binary).rdbuf();
    }
}
