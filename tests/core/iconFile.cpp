// Icons of games. Also takes names of *.ico files and only checks that they can be read.
#include "iconFile.h"

#include <cstdio>
#include <fstream>
#include <iterator>
#include <stdexcept>

static int failures = 0;

#define CHECK(cond) \
    do { if (!(cond)) { printf("%s:%d: failed: %s\n", __FILE__, __LINE__, #cond); ++failures; } } while (0)

using Bytes = std::vector<unsigned char>;

static void Write(Bytes &out, std::uint32_t value, int bytes) {
    for (int i = 0; i < bytes; ++i) out.push_back(static_cast<unsigned char>(value >> i * 8));
}

// Every pixel gets the number (x + y) % 2, and the first one is transparent.
static Bytes Bitmap(int size, int bits) {
    Bytes data;
    Write(data, 40, 4), Write(data, size, 4), Write(data, size * 2, 4), Write(data, 1, 2), Write(data, bits, 2);
    data.resize(40);
    if (bits == 4) {
        Write(data, 0x102030, 4), Write(data, 0xFF0000, 4);
        data.resize(40 + 16 * 4);
    }
    for (int y = size; y--;) {
        Bytes row((size * bits + 31) / 32 * 4);
        for (int x = 0; x < size; ++x) {
            const int odd = (x + y) % 2;
            if (bits == 4) row[x / 2] |= odd << (x % 2 ? 0 : 4);
            else row[x * 4] = odd ? 0 : 0x30, row[x * 4 + 1] = odd ? 0 : 0x20, row[x * 4 + 2] = odd ? 0xFF : 0x10, row[x * 4 + 3] = x + y ? 0xFF : 0;
        }
        data.insert(data.end(), row.begin(), row.end());
    }
    for (int y = size; y--;) {
        Bytes row((size + 31) / 32 * 4);
        if (!y) row[0] = 0x80;
        data.insert(data.end(), row.begin(), row.end());
    }
    return data;
}

static Bytes Icon(const std::vector<std::pair<int, Bytes>> &images) {
    Bytes file;
    Write(file, 0x10000, 4), Write(file, static_cast<std::uint32_t>(images.size()), 2);
    size_t at = 6 + images.size() * 16;
    for (const auto &[size, data] : images) {
        Write(file, size, 1), Write(file, size, 1), Write(file, 0, 2), Write(file, 1, 2), Write(file, data[14], 2);
        Write(file, static_cast<std::uint32_t>(data.size()), 4), Write(file, static_cast<std::uint32_t>(at), 4);
        at += data.size();
    }
    for (const auto &[size, data] : images) file.insert(file.end(), data.begin(), data.end());
    return file;
}

int main(int argc, char **argv) {
    for (int i = 1; i < argc; ++i) {
        std::ifstream file(argv[i], std::ios::binary);
        try {
            CHECK(IconFile::Read({std::istreambuf_iterator<char>(file), {}}, 16).size() == 256);
        } catch (const std::exception &error) {
            printf("%s: %s\n", argv[i], error.what());
            ++failures;
        }
    }
    for (const int bits : {4, 32}) {
        const auto pixels = IconFile::Read(Icon({{32, Bitmap(32, 4)}, {16, Bitmap(16, bits)}}), 16);
        CHECK(pixels.size() == 256 && pixels[0] >> 24 == 0 && pixels[1] == 0xFFFF0000 && pixels[2] == 0xFF102030 && pixels[16] == 0xFFFF0000);
    }
    const auto smaller = IconFile::Read(Icon({{32, Bitmap(32, 4)}}), 16);
    CHECK(smaller.size() == 256 && smaller[1] == 0xFF871018 && smaller[0] >> 24 == 191);
    const auto whole = Icon({{16, Bitmap(16, 4)}});
    for (size_t length = 0; length < whole.size(); ++length) {
        bool failed = false;
        try {
            IconFile::Read(Bytes(whole.begin(), whole.begin() + length), 16);
        } catch (const std::runtime_error &) {
            failed = true;
        }
        CHECK(failed);
    }
    if (!failures) puts("ok");
    return failures != 0;
}
