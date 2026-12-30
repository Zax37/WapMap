#include "zipFile.h"
#include <zlib.h>
#include <algorithm>
#include <cstdint>

namespace {
    const size_t endSize = 22, centralSize = 46, localSize = 30;

    uint32_t number(const std::string &data, size_t offset, int bytes) {
        uint32_t value = 0;
        for (int i = 0; i < bytes; ++i) value |= static_cast<uint32_t>(static_cast<unsigned char>(data[offset + i])) << i * 8;
        return value;
    }

    bool inside(const std::string &data, size_t offset, size_t size) {
        return offset <= data.size() && size <= data.size() - offset;
    }

    bool safeName(const std::string &name) {
        if (name.empty() || name[0] == '/' || name.find(':') != std::string::npos || name.find('\0') != std::string::npos)
            return false;
        for (size_t start = 0; start < name.size();) {
            const size_t end = std::min(name.find('/', start), name.size());
            if (name.compare(start, end - start, "..") == 0) return false;
            start = end + 1;
        }
        return true;
    }

    bool unpack(const std::string &archive, size_t offset, size_t packed, size_t size, std::string &out) {
        // Deflate can't pack better than about 1:1032, so a bigger size is a lie.
        if (size / 1040 > packed) return false;
        out.resize(size);
        z_stream stream{};
        if (inflateInit2(&stream, -MAX_WBITS) != Z_OK) return false;
        char none;
        stream.next_in = reinterpret_cast<Bytef *>(const_cast<char *>(archive.data() + offset));
        stream.avail_in = static_cast<uInt>(packed);
        stream.next_out = reinterpret_cast<Bytef *>(size ? out.data() : &none);
        stream.avail_out = static_cast<uInt>(size);
        const int result = inflate(&stream, Z_FINISH);
        const bool complete = result == Z_STREAM_END && stream.total_out == size;
        inflateEnd(&stream);
        return complete;
    }
}

bool ReadZip(const std::string &archive, std::vector<ZipEntry> &entries) {
    entries.clear();
    if (archive.size() < endSize) return false;

    // The end record is followed only by a comment of up to 64 KB.
    size_t end = archive.size() - endSize;
    const size_t last = end > 0xFFFF ? end - 0xFFFF : 0;
    while (number(archive, end, 4) != 0x06054b50 || end + endSize + number(archive, end + 20, 2) != archive.size()) {
        if (end == last) return false;
        --end;
    }

    const size_t count = number(archive, end + 10, 2);
    size_t offset = number(archive, end + 16, 4);
    std::vector<ZipEntry> result;
    for (size_t i = 0; i < count; ++i) {
        if (!inside(archive, offset, centralSize) || number(archive, offset, 4) != 0x02014b50) return false;
        const uint32_t flags = number(archive, offset + 8, 2), method = number(archive, offset + 10, 2);
        const uint32_t crc = number(archive, offset + 16, 4);
        const uint32_t packed = number(archive, offset + 20, 4), size = number(archive, offset + 24, 4);
        const size_t nameSize = number(archive, offset + 28, 2);
        const size_t extras = number(archive, offset + 30, 2) + number(archive, offset + 32, 2);
        const size_t local = number(archive, offset + 42, 4);
        if (!inside(archive, offset + centralSize, nameSize) || (flags & 1)) return false;

        ZipEntry entry;
        entry.name = archive.substr(offset + centralSize, nameSize);
        std::replace(entry.name.begin(), entry.name.end(), '\\', '/'); // some Windows programs write it
        if (!safeName(entry.name)) return false;
        offset += centralSize + nameSize + extras;

        if (!inside(archive, local, localSize) || number(archive, local, 4) != 0x04034b50) return false;
        const size_t data = local + localSize + number(archive, local + 26, 2) + number(archive, local + 28, 2);
        if (!inside(archive, data, packed)) return false;
        if (method == 0) {
            if (packed != size) return false;
            entry.data = archive.substr(data, size);
        } else if (method != 8 || !unpack(archive, data, packed, size, entry.data)) {
            return false;
        }
        if (crc32(0, reinterpret_cast<const Bytef *>(entry.data.data()), static_cast<uInt>(entry.data.size())) != crc) return false;
        result.push_back(std::move(entry));
    }
    entries = std::move(result);
    return true;
}
