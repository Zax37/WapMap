#ifndef H_SHARED_FILEUTILS
#define H_SHARED_FILEUTILS

#include <ctime>
#include <string>
#include <vector>

namespace SHR {
    // Replaces the file without ever leaving a partially written one under the target name. iBackups is how many
    // previous versions to keep next to it (.bak is the newest, then .bak2, .bak3...). A failed backup doesn't
    // fail the save, it's only reported through pbBackupFailed.
    bool WriteFileAtomically(const std::string &strPath, const std::string &strContent, int iBackups,
                             bool *pbBackupFailed = nullptr);

    // Unix time of the last modification, 0 if the file can't be accessed.
    time_t GetFileModificationTime(const std::string &strPath);

    struct DirectoryEntry {
        std::string strName;
        bool bDirectory;
    };

    // Sorted by name, without "." and "..". Empty if the directory can't be read.
    std::vector<DirectoryEntry> ListDirectory(const std::string &strPath);

    // The games and their assets were made for Windows, so they don't care about the case of file names. On systems
    // that do, this finds the file whatever its case is. Returns the given path if there's no such file.
    std::string FindPath(const std::string &strPath);

    // Any kind of file, including directories. Finds them like FindPath().
    bool PathExists(const std::string &strPath);

    // Creates the last directory of the path, unless it already exists.
    bool MakeDirectory(const std::string &strPath);

    // Copies the contents of a directory with all its subdirectories, overwriting files that already exist.
    void CopyDirR(const char *szSource, const char *szDest);
}

#endif
