#ifndef H_ZIP_FILE
#define H_ZIP_FILE

#include <string>
#include <vector>

struct ZipEntry {
    std::string name; // with '/' between directories, and at the end of a directory's name
    std::string data;
};

// Unpacks a whole ZIP archive. Returns false when it's damaged, encrypted, needs ZIP64, uses a method other than deflate,
// or has a name that would lead out of the directory it's unpacked to.
bool ReadZip(const std::string &archive, std::vector<ZipEntry> &entries);

#endif
