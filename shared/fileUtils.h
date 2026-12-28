#ifndef H_SHARED_FILEUTILS
#define H_SHARED_FILEUTILS

#include <ctime>
#include <string>

namespace SHR {
    // Replaces the file without ever leaving a partially written one under the target name. iBackups is how many
    // previous versions to keep next to it (.bak is the newest, then .bak2, .bak3...). A failed backup doesn't
    // fail the save, it's only reported through pbBackupFailed.
    bool WriteFileAtomically(const std::string &strPath, const std::string &strContent, int iBackups,
                             bool *pbBackupFailed = nullptr);

    // Unix time of the last modification, 0 if the file can't be accessed.
    time_t GetFileModificationTime(const std::string &strPath);

    // Copies the contents of a directory with all its subdirectories, overwriting files that already exist.
    void CopyDirR(const char *szSource, const char *szDest);
}

#endif
