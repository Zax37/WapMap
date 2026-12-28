#pragma once
#include <engine/wap/WWDFile.h>
#if __has_include("zlib/zlib.h")
#include "zlib/zlib.h"
#else
#include <zlib.h>
#endif
#include <bit>
#include <cstring>
#include <limits>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

// Owns decompressed bytes; copies records instead of exposing unaligned pointers.
class WWDDocument {
    std::vector<char> bytes;
    void check(size_t offset, size_t count) const {
        if (offset > bytes.size() || count > bytes.size() - offset)
            throw std::runtime_error("WWD range outside file");
    }
    template<class T> T record(size_t offset) const {
        check(offset, sizeof(T));
        T result; std::memcpy(&result, bytes.data() + offset, sizeof(T)); return result;
    }
    size_t dataStart() const {
        return static_cast<size_t>(header.planesStart)
            + static_cast<size_t>(header.planesCount) * sizeof(WWDPlaneData);
    }
    void validatePlaneRecords() const {
        bool hasMainPlane = false;
        for (size_t i = 0; i < static_cast<size_t>(header.planesCount); ++i) {
            const auto plane = record<WWDPlaneData>(
                static_cast<size_t>(header.planesStart) + i * sizeof(WWDPlaneData));
            if (plane.size != static_cast<std::int32_t>(sizeof(WWDPlaneData)))
                throw std::runtime_error("Invalid WWD plane record size");
            if (plane.tilesWide <= 0 || plane.tilesHigh <= 0
                || plane.tileWidthPx <= 0 || plane.tileHeightPx <= 0
                || !std::has_single_bit(static_cast<unsigned>(plane.tileWidthPx))
                || !std::has_single_bit(static_cast<unsigned>(plane.tileHeightPx))
                || std::int64_t(plane.tilesWide) * plane.tileWidthPx != plane.planeWidthPx
                || std::int64_t(plane.tilesHigh) * plane.tileHeightPx != plane.planeHeightPx
                || plane.fillColor < 0 || plane.fillColor > 255)
                throw std::runtime_error("Invalid WWD plane dimensions or fill color");
            if (plane.flags & 1) {
                if (hasMainPlane) throw std::runtime_error("Multiple main WWD planes");
                hasMainPlane = true;
            }
        }
        if (!hasMainPlane) throw std::runtime_error("No main WWD plane");
    }
    void validateTileTables() const {
        for (size_t i = 0; i < static_cast<size_t>(header.planesCount); ++i) {
            const auto plane = record<WWDPlaneData>(
                static_cast<size_t>(header.planesStart) + i * sizeof(WWDPlaneData));
            const auto pointer = static_cast<size_t>(plane.tilesDataPointer);
            const auto count = std::uint64_t(plane.tilesWide) * plane.tilesHigh;
            if (plane.tilesDataPointer < 0 || pointer < dataStart() || pointer > bytes.size()
                || count > (bytes.size() - pointer) / sizeof(std::int32_t))
                throw std::runtime_error("Invalid WWD tile table");
        }
    }
    void validateImageSetTables() const {
        std::uint64_t loadedStorage = 0;
        for (size_t i = 0; i < static_cast<size_t>(header.planesCount); ++i) {
            const auto plane = record<WWDPlaneData>(
                static_cast<size_t>(header.planesStart) + i * sizeof(WWDPlaneData));
            if (plane.imageSetsCount < 0 || plane.imageSetsCount > 65536
                || plane.imageSetsDataPointer < 0
                || static_cast<size_t>(plane.imageSetsDataPointer) > bytes.size()
                || (plane.imageSetsCount > 0
                    && (static_cast<size_t>(plane.imageSetsDataPointer) < dataStart()
                        || static_cast<size_t>(plane.imageSetsDataPointer) >= bytes.size())))
                throw std::runtime_error("Invalid image set table");
            const auto tableStorage = std::uint64_t(plane.imageSetsCount) * sizeof(std::string);
            if (!canLoadImageSetStorage(loadedStorage, tableStorage))
                throw std::runtime_error("Map exceeds the supported image set storage");
            loadedStorage += tableStorage;

            size_t cursor = static_cast<size_t>(plane.imageSetsDataPointer);
            for (int imageSetIndex = 0; imageSetIndex < plane.imageSetsCount; ++imageSetIndex) {
                check(cursor, 1);
                const char* begin = bytes.data() + cursor;
                const char* end = static_cast<const char*>(
                    std::memchr(begin, 0, bytes.size() - cursor));
                if (!end) throw std::runtime_error("Unterminated image set name");
                const auto stringStorage = static_cast<std::uint64_t>(end - begin) + 1;
                if (!canLoadImageSetStorage(loadedStorage, stringStorage))
                    throw std::runtime_error("Map exceeds the supported image set storage");
                loadedStorage += stringStorage;
                cursor += static_cast<size_t>(end - begin) + 1;
            }
        }
    }
    void validateObjectTables() const {
        std::uint64_t loadedCount = 0;
        std::uint64_t loadedStorage = 0;
        for (size_t i = 0; i < static_cast<size_t>(header.planesCount); ++i) {
            const auto plane = record<WWDPlaneData>(
                static_cast<size_t>(header.planesStart) + i * sizeof(WWDPlaneData));
            if (plane.objectsCount < 0
                || !canLoadObjectCount(loadedCount, static_cast<std::uint64_t>(plane.objectsCount)))
                throw std::runtime_error("Map exceeds the supported aggregate object count");
            loadedCount += static_cast<std::uint64_t>(plane.objectsCount);
            if (plane.objectsDataPointer < 0
                || ((plane.objectsCount > 0 || plane.objectsDataPointer > 0)
                    && static_cast<size_t>(plane.objectsDataPointer) < dataStart())
                || static_cast<size_t>(plane.objectsDataPointer) > bytes.size())
                throw std::runtime_error("Invalid object table");
            size_t cursor = static_cast<size_t>(plane.objectsDataPointer);
            for (int objectIndex = 0; objectIndex < plane.objectsCount; ++objectIndex) {
                const auto object = record<WWDObjectData>(cursor);
                if (object.nameLength < 0 || object.logicLength < 0
                    || object.imagesetLength < 0 || object.animationLength < 0)
                    throw std::runtime_error("Invalid WWD object string length");
                const auto stringsSize = std::uint64_t(object.nameLength) + object.logicLength
                    + object.imagesetLength + object.animationLength;
                const auto objectSize = sizeof(WWDObjectData) + stringsSize;
                if (stringsSize > bytes.size() - cursor - sizeof(WWDObjectData)
                    || !canLoadObjectStorage(loadedStorage, objectSize))
                    throw std::runtime_error("WWD object data exceeds supported bounds");
                cursor += static_cast<size_t>(objectSize);
                loadedStorage += objectSize;
            }
        }
    }
    void validateTileAttributes() const {
        if (header.tileAttributesStart == 0) return;
        const size_t offset = static_cast<size_t>(header.tileAttributesStart);
        check(offset, offsetof(WWDTileAttributesHeader, attributes));
        std::int32_t tableHeader[offsetof(WWDTileAttributesHeader, attributes)
            / sizeof(std::int32_t)]{};
        std::memcpy(tableHeader, bytes.data() + offset, sizeof(tableHeader));
        const auto attributesCount = tableHeader[offsetof(WWDTileAttributesHeader, attributesCount)
            / sizeof(std::int32_t)];
        if (tableHeader[0] != static_cast<std::int32_t>(offsetof(WWDTileAttributesHeader, attributes))
            || attributesCount < 0
            || static_cast<std::uint64_t>(attributesCount)
                > (bytes.size() - offset - offsetof(WWDTileAttributesHeader, attributes))
                    / (4 * sizeof(std::int32_t) + 1))
            throw std::runtime_error("Invalid WWD tile attribute table header");

        size_t cursor = offset + offsetof(WWDTileAttributesHeader, attributes);
        for (int i = 0; i < attributesCount; ++i) {
            check(cursor, 4 * sizeof(std::int32_t));
            std::int32_t fields[4]{};
            std::memcpy(fields, bytes.data() + cursor, 4 * sizeof(std::int32_t));
            if (fields[2] <= 0 || fields[3] <= 0)
                throw std::runtime_error("Invalid WWD tile attribute dimensions");
            size_t recordSize = 0;
            switch (fields[0]) {
            case 1: recordSize = 5 * sizeof(std::int32_t); break;
            case 2: {
                recordSize = sizeof(WWDTileAttributesData);
                check(cursor, recordSize);
                const auto rectangle = record<WWDRect>(cursor + offsetof(WWDTileAttributesData, rect));
                if (rectangle.left < 0 || rectangle.top < 0
                    || rectangle.left > rectangle.right || rectangle.top > rectangle.bottom
                    || rectangle.right >= fields[2] || rectangle.bottom >= fields[3])
                    throw std::runtime_error("Invalid WWD tile attribute collision rectangle");
                break;
            }
            case 3: {
                if (!std::has_single_bit(static_cast<unsigned>(fields[2]))
                    || fields[2] > (std::numeric_limits<std::int32_t>::max() - 16) / fields[3])
                    throw std::runtime_error("Unsupported WWD tile attribute mask dimensions");
                if (fields[3] > fields[2]
                    || (fields[2] > 1 && fields[3] <= fields[2] / 2))
                    throw std::runtime_error("Inconsistent WWD tile attribute mask stride");
                const auto maskSize = std::uint64_t(fields[2]) * fields[3];
                if (maskSize > bytes.size() - cursor - 4 * sizeof(std::int32_t))
                    throw std::runtime_error("WWD tile attribute mask exceeds file bounds");
                recordSize = 4 * sizeof(std::int32_t) + static_cast<size_t>(maskSize);
                break;
            }
            default: throw std::runtime_error("Unsupported WWD tile attribute type");
            }
            check(cursor, recordSize);
            cursor += recordSize;
        }
    }
public:
    // Owned collision data for consumers that need terrain queries after loading.
    struct TileCollision {
        int type = 0, width = 0, height = 0, outside = 0, inside = 0;
        WWDRect rectangle{};
        std::vector<unsigned char> mask;
        int data = 0;  // Not known to mean anything.

        int at(int x, int y) const {
            if (x < 0 || y < 0 || x >= width || y >= height) return outside;
            if (type == 3) return mask.at(std::size_t(y) * width + x);
            if (type == 2 && x >= rectangle.left && x <= rectangle.right &&
                y >= rectangle.top && y <= rectangle.bottom) return inside;
            return outside;
        }
    };

    std::vector<TileCollision> tileCollision() const {
        std::vector<TileCollision> result;
        if (!header.tileAttributesStart) return result;
        const auto start = std::size_t(header.tileAttributesStart);
        const int count = record<std::int32_t>(start + 8);
        std::size_t cursor = start + offsetof(WWDTileAttributesHeader, attributes);
        for (int i = 0; i < count; ++i) {
            TileCollision tile;
            tile.type = record<std::int32_t>(cursor);
            tile.data = record<std::int32_t>(cursor + 4);
            tile.width = record<std::int32_t>(cursor + 8);
            tile.height = record<std::int32_t>(cursor + 12);
            if (tile.type == 1) {
                tile.outside = record<std::int32_t>(cursor + 16);
                cursor += 20;
            } else if (tile.type == 2) {
                tile.outside = record<std::int32_t>(cursor + 16);
                tile.inside = record<std::int32_t>(cursor + 20);
                tile.rectangle = record<WWDRect>(cursor + 24);
                cursor += 40;
            } else {
                const auto size = std::size_t(tile.width) * tile.height;
                check(cursor + 16, size);
                const auto* begin = reinterpret_cast<const unsigned char*>(bytes.data() + cursor + 16);
                tile.mask.assign(begin, begin + size);
                cursor += 16 + size;
            }
            result.push_back(std::move(tile));
        }
        return result;
    }

    struct Object {
        WWDObjectData data{};
        std::string name, logic, imageSet, animation;
    };

    static constexpr size_t MaxFileSize = 64 * 1024 * 1024;
    static constexpr std::uint64_t MaxLoadedTileCount =
        MaxFileSize / (sizeof(std::int32_t) + sizeof(int));
    static constexpr std::uint64_t MaxLoadedImageSetStorage = MaxFileSize;
    static constexpr std::uint64_t MaxLoadedObjectCount = 65536;
    static constexpr std::uint64_t MaxLoadedObjectStorage = MaxFileSize;
    static constexpr bool isFileSizeAllowed(std::uintmax_t size) {
        return size <= MaxFileSize;
    }
    static constexpr bool canLoadTileCount(std::uint64_t loaded, std::uint64_t next) {
        return loaded <= MaxLoadedTileCount && next <= MaxLoadedTileCount - loaded;
    }
    static constexpr bool canLoadImageSetStorage(std::uint64_t loaded, std::uint64_t next) {
        return loaded <= MaxLoadedImageSetStorage
            && next <= MaxLoadedImageSetStorage - loaded;
    }
    static constexpr bool canLoadObjectCount(std::uint64_t loaded, std::uint64_t next) {
        return loaded <= MaxLoadedObjectCount && next <= MaxLoadedObjectCount - loaded;
    }
    static constexpr bool canLoadObjectStorage(std::uint64_t loaded, std::uint64_t next) {
        return loaded <= MaxLoadedObjectStorage && next <= MaxLoadedObjectStorage - loaded;
    }

    WWDHeader header{};
    explicit WWDDocument(std::vector<char> input) : bytes(std::move(input)) {
        static_assert(std::endian::native == std::endian::little, "WWD needs little-endian decoding");
        header = record<WWDHeader>(0);
        if (!isFileSizeAllowed(bytes.size()) || header.header_size != sizeof(WWDHeader)
            || header.planesCount <= 0 || header.planesCount > 1024)
            throw std::runtime_error("Invalid WWD header");
        if (header.flags & 2) {
            if (header.unpackedSize <= 0
                || size_t(header.unpackedSize) > MaxFileSize - sizeof(WWDHeader))
                throw std::runtime_error("Invalid WWD unpacked size");
            std::vector<char> decoded(sizeof(WWDHeader) + header.unpackedSize);
            std::memcpy(decoded.data(), bytes.data(), sizeof(WWDHeader));
            uLongf written = header.unpackedSize;
            if (uncompress(reinterpret_cast<Bytef*>(decoded.data() + sizeof(WWDHeader)), &written,
                reinterpret_cast<const Bytef*>(bytes.data() + sizeof(WWDHeader)),
                static_cast<uLong>(bytes.size() - sizeof(WWDHeader))) != Z_OK || written != header.unpackedSize)
                throw std::runtime_error("Invalid compressed WWD");
            bytes = std::move(decoded);
        }
        if (header.planesStart < header.header_size) throw std::runtime_error("Invalid plane offset");
        check(header.planesStart, size_t(header.planesCount) * sizeof(WWDPlaneData));
        validatePlaneRecords();
        validateTileTables();
        validateImageSetTables();
        validateObjectTables();
        if (header.tileAttributesStart < 0 || header.tileAttributesStart > bytes.size())
            throw std::runtime_error("Invalid tile attribute table offset");
        if (header.tileAttributesStart != 0
            && header.tileAttributesStart < static_cast<std::int32_t>(dataStart()))
            throw std::runtime_error("Tile attribute table must start after the plane table");
        validateTileAttributes();
    }
    WWDPlaneData plane(size_t index) const {
        if (index >= size_t(header.planesCount)) throw std::runtime_error("Invalid plane index");
        return record<WWDPlaneData>(header.planesStart + index * sizeof(WWDPlaneData));
    }
    size_t mainPlaneIndex() const {
        size_t result = 0;
        bool found = false;
        for (size_t i = 0; i < static_cast<size_t>(header.planesCount); ++i) {
            if (!(plane(i).flags & 1)) continue;
            if (found) throw std::runtime_error("Multiple main WWD planes");
            result = i;
            found = true;
        }
        if (!found) throw std::runtime_error("No main WWD plane");
        return result;
    }
    std::vector<std::int32_t> tiles(const WWDPlaneData& p) const {
        if (p.tilesWide <= 0 || p.tilesHigh <= 0
            || p.tilesDataPointer < 0 || static_cast<size_t>(p.tilesDataPointer) < dataStart())
            throw std::runtime_error("Invalid tile dimensions");
        const auto count = std::uint64_t(p.tilesWide) * p.tilesHigh;
        if (count > bytes.size() / sizeof(std::int32_t)) throw std::runtime_error("Invalid tile count");
        check(p.tilesDataPointer, size_t(count) * sizeof(std::int32_t));
        std::vector<std::int32_t> result(size_t(count), 0);
        std::memcpy(result.data(), bytes.data() + p.tilesDataPointer, result.size() * sizeof(std::int32_t));
        return result;
    }
    std::vector<Object> objects(const WWDPlaneData& p) const {
        std::vector<Object> result;
        if (p.objectsCount == 0) return result;
        size_t cursor = static_cast<size_t>(p.objectsDataPointer);
        result.reserve(static_cast<size_t>(p.objectsCount));
        for (int i = 0; i < p.objectsCount; ++i) {
            Object object;
            object.data = record<WWDObjectData>(cursor);
            cursor += sizeof(WWDObjectData);
            const auto readString = [&](std::int32_t length) {
                check(cursor, static_cast<size_t>(length));
                std::string value(bytes.data() + cursor, static_cast<size_t>(length));
                cursor += static_cast<size_t>(length);
                return value;
            };
            object.name = readString(object.data.nameLength);
            object.logic = readString(object.data.logicLength);
            object.imageSet = readString(object.data.imagesetLength);
            object.animation = readString(object.data.animationLength);
            result.push_back(std::move(object));
        }
        return result;
    }
    std::vector<std::string> imageSets(const WWDPlaneData& p,
        std::uint64_t& loadedStorage) const {
        if (p.imageSetsCount < 0 || p.imageSetsCount > 65536 || p.imageSetsDataPointer < 0
            || static_cast<size_t>(p.imageSetsDataPointer) > bytes.size()
            || (p.imageSetsCount > 0
                && static_cast<size_t>(p.imageSetsDataPointer) < dataStart()))
            throw std::runtime_error("Invalid image set table");
        const auto tableStorage = std::uint64_t(p.imageSetsCount) * sizeof(std::string);
        if (!canLoadImageSetStorage(loadedStorage, tableStorage))
            throw std::runtime_error("Map exceeds the supported image set storage");
        size_t cursor = p.imageSetsDataPointer;
        std::vector<std::string> result;
        result.reserve(static_cast<size_t>(p.imageSetsCount));
        loadedStorage += tableStorage;
        for (int i=0; i<p.imageSetsCount; ++i) {
            check(cursor, 1);
            const char* begin = bytes.data() + cursor;
            const char* end = static_cast<const char*>(std::memchr(begin, 0, bytes.size() - cursor));
            if (!end) throw std::runtime_error("Unterminated image set name");
            const auto stringStorage = std::uint64_t(end - begin) + 1;
            if (!canLoadImageSetStorage(loadedStorage, stringStorage))
                throw std::runtime_error("Map exceeds the supported image set storage");
            loadedStorage += stringStorage;
            result.emplace_back(begin, end);
            cursor += size_t(end - begin) + 1;
        }
        return result;
    }
};
