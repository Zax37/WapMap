// Unpacking of ZIP archives, as updates of the editor are.
#include "zipFile.h"
#include <zlib.h>
#include <cstdio>

static int failures = 0;

#define CHECK(cond) \
    do { if (!(cond)) { printf("%s:%d: failed: %s\n", __FILE__, __LINE__, #cond); ++failures; } } while (0)

static std::string Little(size_t value, int bytes) {
    std::string out;
    for (int i = 0; i < bytes; ++i) out.push_back(static_cast<char>(value >> i * 8));
    return out;
}

static std::string Deflate(const std::string &data) {
    z_stream stream{};
    deflateInit2(&stream, 9, Z_DEFLATED, -MAX_WBITS, 8, Z_DEFAULT_STRATEGY);
    std::string out(deflateBound(&stream, static_cast<uLong>(data.size())), '\0');
    stream.next_in = reinterpret_cast<Bytef *>(const_cast<char *>(data.data()));
    stream.avail_in = static_cast<uInt>(data.size());
    stream.next_out = reinterpret_cast<Bytef *>(out.data());
    stream.avail_out = static_cast<uInt>(out.size());
    deflate(&stream, Z_FINISH);
    out.resize(stream.total_out);
    deflateEnd(&stream);
    return out;
}

struct Source {
    std::string name, data;
    bool deflated = true;
    int flags = 0;
};

static std::string MakeZip(const std::vector<Source> &files, const std::string &comment = "") {
    std::string out, central;
    for (const auto &file : files) {
        const std::string packed = file.deflated ? Deflate(file.data) : file.data;
        const std::string common = Little(20, 2) + Little(file.flags, 2) + Little(file.deflated ? 8 : 0, 2) + Little(0, 4) +
            Little(crc32(0, reinterpret_cast<const Bytef *>(file.data.data()), static_cast<uInt>(file.data.size())), 4) +
            Little(packed.size(), 4) + Little(file.data.size(), 4) + Little(file.name.size(), 2);
        central += "PK\x01\x02" + Little(20, 2) + common + Little(3, 2) + Little(0, 10) + Little(out.size(), 4) + file.name + "abc";
        out += "PK\x03\x04" + common + Little(5, 2) + file.name + "extra" + packed;
    }
    return out + central + "PK\x05\x06" + Little(0, 4) + Little(files.size(), 2) + Little(files.size(), 2) +
        Little(central.size(), 4) + Little(out.size(), 4) + Little(comment.size(), 2) + comment;
}

int main() {
    std::string big;
    for (int i = 0; i < 200000; ++i) big += static_cast<char>(i * i >> 7);
    const std::vector<Source> files = {{"WapMap.exe", big}, {"lang/", "", false}, {"lang\\pl.lng", "tekst", false}, {"empty", ""},
        {"zeros", std::string(1000000, '\0')}};

    std::vector<ZipEntry> entries;
    for (const std::string comment : {"", "a comment with PK\x05\x06 in it"}) {
        CHECK(ReadZip(MakeZip(files, comment), entries));
        CHECK(entries.size() == files.size());
        if (entries.size() != files.size()) return 1;
        for (size_t i = 0; i < files.size(); ++i) CHECK(entries[i].data == files[i].data);
        CHECK(entries[1].name == "lang/");
        CHECK(entries[2].name == "lang/pl.lng");
    }
    CHECK(ReadZip(MakeZip({}), entries) && entries.empty());

    for (const char *name : {"../up", "a/../../up", "a\\..\\..\\up", "/root", "\\root", "C:\\file", "..", ""})
        CHECK(!ReadZip(MakeZip({{name, "x"}}), entries));
    CHECK(ReadZip(MakeZip({{"a..b/..c", "x"}}), entries));
    CHECK(!ReadZip(MakeZip({{"secret", "x", true, 1}}), entries));

    const auto small = MakeZip({{"WapMap.exe", big.substr(0, 3000)}, {"text", "tekst", false}});
    CHECK(ReadZip(small, entries));
    for (size_t size = 0; size < small.size(); ++size) CHECK(!ReadZip(small.substr(0, size), entries));
    // Whatever is damaged, it must not crash, and what's read must have the right sums.
    for (size_t i = 0; i < small.size(); ++i) {
        for (int bit : {1, 0x80, 0xFF}) {
            auto damaged = small;
            damaged[i] = static_cast<char>(damaged[i] ^ bit);
            if (!ReadZip(damaged, entries)) continue;
            for (const auto &entry : entries) CHECK(entry.data == big.substr(0, 3000) || entry.data == "tekst");
        }
    }

    if (!failures) printf("All tests passed\n");
    return failures != 0;
}
