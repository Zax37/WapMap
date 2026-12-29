#pragma once
#include <cstddef>
#include <cstdint>

// Disk coordinates are always four signed 32-bit integers, independent of OS ABI.
struct WWDRect { std::int32_t left, top, right, bottom; };
static_assert(sizeof(WWDRect) == 16, "WWD rectangle record size");

struct WWDHeader
{
	std::int32_t header_size;
	std::int32_t null;
	std::int32_t flags;
	std::int32_t null2;
	char name[64];
	char author[64];
	char date[64];
	char rezPath[256];
	char tilesPath[128];
	char palettePath[128];
	std::int32_t startX;
	std::int32_t startY;
	std::int32_t null3;
	std::int32_t planesCount;
	std::int32_t planesStart;
	std::int32_t tileAttributesStart;
	std::int32_t unpackedSize;
	std::int32_t checksume;
	std::int32_t null4;
	char exePath[128];
	char imageSet1[128];
	char imageSet2[128];
	char imageSet3[128];
	char imageSet4[128];
	char prefix1[32];
	char prefix2[32];
	char prefix3[32];
	char prefix4[32];
};

struct WWDPlaneData
{
	std::int32_t size;
	std::int32_t field_4;
	std::int32_t flags;
	std::int32_t field_C;
	char name[64];
	std::int32_t planeWidthPx;
	std::int32_t planeHeightPx;
	std::int32_t tileWidthPx;
	std::int32_t tileHeightPx;
	std::int32_t tilesWide;
	std::int32_t tilesHigh;
	std::int32_t startXOffset;
	std::int32_t startYOffset;
	std::int32_t moveXPercent;
	std::int32_t moveYPercent;
	std::int32_t fillColor;
	std::int32_t imageSetsCount;
	std::int32_t objectsCount;
	std::int32_t tilesDataPointer;
	std::int32_t imageSetsDataPointer;
	std::int32_t objectsDataPointer;
	std::int32_t zCoord;
	std::int32_t field_94;
	std::int32_t field_98;
	std::int32_t field_9C;
};

struct WWDTileAttributesData
{
	std::int32_t type;
	std::int32_t data;
	std::int32_t width;
	std::int32_t height;
	std::int32_t outside;
	std::int32_t inside;
	WWDRect rect;
};

struct WWDTileAttributesHeader
{
	std::int32_t size;
	std::int32_t field_4;
	std::int32_t attributesCount;
	std::int32_t field_C;
	std::int32_t field_10;
	std::int32_t field_14;
	std::int32_t field_18;
	std::int32_t field_1C;
	WWDTileAttributesData attributes;
};

struct WWDObjectData
{
	std::int32_t id;
	std::int32_t nameLength;
	std::int32_t logicLength;
	std::int32_t imagesetLength;
	std::int32_t animationLength;
	std::int32_t x;
	std::int32_t y;
	std::int32_t z;
	std::int32_t i;
	std::int32_t flags;
	std::int32_t dynamicFlags;
	std::int32_t drawFlags;
	std::int32_t userFlags;
	std::int32_t score;
	std::int32_t points;
	std::int32_t powerup;
	std::int32_t damage;
	std::int32_t smarts;
	std::int32_t health;
	WWDRect moveRect;
	WWDRect hitRect;
	WWDRect attackRect;
	WWDRect clipRect;
	WWDRect user1Rect;
	WWDRect user2Rect;
	std::int32_t userValues[8];
	WWDRect minMaxRect;
	std::int32_t speedX;
	std::int32_t speedY;
	std::int32_t tweakX;
	std::int32_t tweakY;
	std::int32_t counter;
	std::int32_t speed;
	std::int32_t width;
	std::int32_t height;
	std::int32_t direction;
	std::int32_t faceDirection;
	std::int32_t timeDelay;
	std::int32_t frameDelay;
	std::int32_t typeFlags;
	std::int32_t hitFlags;
	std::int32_t moveResX;
	std::int32_t moveResY;
};

constexpr std::uint64_t wwdMapObjectIdentity(std::uint32_t planeIndex, std::uint32_t objectIndex) {
	return (std::uint64_t(planeIndex) << 32) | objectIndex;
}

// An object is 71 32-bit fields before its four variable-length strings.
static_assert(sizeof(WWDHeader) == 1524, "WWD header size");
static_assert(sizeof(WWDPlaneData) == 160, "WWD plane record size");
static_assert(sizeof(WWDTileAttributesData) == 40, "WWD rectangle tile record size");
static_assert(offsetof(WWDTileAttributesHeader, attributes) == 32, "WWD attributes offset");
static_assert(sizeof(WWDObjectData) == 284, "WWD object record size");
static_assert(offsetof(WWDObjectData, dynamicFlags) == 40, "WWD dynamic flags offset");
static_assert(offsetof(WWDObjectData, userFlags) == 48, "WWD user flags offset");
static_assert(offsetof(WWDObjectData, score) == 52, "WWD score offset");
static_assert(offsetof(WWDObjectData, moveRect) == 76, "WWD collision rectangle offset");
static_assert(offsetof(WWDObjectData, moveResX) == 276, "WWD movement resolution offset");
