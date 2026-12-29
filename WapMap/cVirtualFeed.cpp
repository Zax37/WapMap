#include "cVirtualFeed.h"
#include <algorithm>
#include <cstring>

int cVirtualFeed::GetFileSize(const char *path) {
    const auto found = files.find(path);
    if (found == files.end()) return 0;
    return static_cast<int>(found->second.empty() ? Make(found->first).size() : found->second.size());
}

unsigned char *cVirtualFeed::GetFileContent(const char *path, unsigned int &oiDataLength, unsigned int iReadStart,
                                            unsigned int iReadLen) {
    oiDataLength = 0;
    const auto found = files.find(path);
    if (found == files.end()) return nullptr;
    const auto made = found->second.empty() ? Make(found->first) : std::vector<unsigned char>();
    const auto &file = found->second.empty() ? made : found->second;
    if (file.empty() || iReadStart > file.size()) return nullptr;
    const size_t left = file.size() - iReadStart, length = iReadLen ? std::min<size_t>(iReadLen, left) : left;
    auto *result = new unsigned char[length + 1];
    memcpy(result, file.data() + iReadStart, length);
    oiDataLength = static_cast<unsigned int>(length);
    return result;
}

bool cVirtualFeed::DirectoryExists(const char *path) {
    const auto prefix = std::string(path) + '/';
    const auto found = files.lower_bound(prefix);
    return found != files.end() && found->first.starts_with(prefix);
}

std::vector<std::string> cVirtualFeed::GetDirectoryContents(const char *path, bool bRecursive) {
    const auto prefix = std::string(path) + '/';
    std::vector<std::string> result;
    for (auto it = files.lower_bound(prefix); it != files.end() && it->first.starts_with(prefix); ++it) {
        auto name = it->first.substr(prefix.size());
        if (bRecursive) result.push_back(std::move(name));
        else if (name.erase(std::min(name.find('/'), name.size())); result.empty() || result.back() != name)
            result.push_back(std::move(name));
    }
    return result;
}
