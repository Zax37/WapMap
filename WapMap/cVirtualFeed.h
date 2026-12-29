#ifndef H_C_VIRTUALFEED
#define H_C_VIRTUALFEED

#include "cFileSystem.h"
#include <functional>
#include <map>
#include <string>
#include <vector>

// Stands for an archive when the files of a game are kept in another way: the asset banks see files like in an archive.
class cVirtualFeed : public cFileFeed {
public:
    bool FileExists(const char *path) override { return files.count(path) != 0; }

    int GetFileSize(const char *path) override;

    unsigned char *GetFileContent(const char *path, unsigned int &oiDataLength, unsigned int iReadStart = 0,
                                  unsigned int iReadLen = 0) override;

    bool DirectoryExists(const char *path) override;

    std::vector<std::string> GetDirectoryContents(const char *path, bool bRecursive) override;

protected:
    // An empty file is made by Make() each time it's read.
    std::map<std::string, std::vector<unsigned char>, std::less<>> files;

    // Called from many threads.
    virtual std::vector<unsigned char> Make(const std::string &path) { return {}; }
};

#endif
