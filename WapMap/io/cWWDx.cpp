#include "cWWDx.h"
#include "../cMDI.h"
#include "../legacyText.h"
#include "../../incl/json.hpp"

#include <cstdint>
#include <fstream>
#include <sstream>

enum WWDx_BlockType {
    BlockType_MetaInfo = 0,
    BlockType_MetaEndInfo,
    BlockType_WapMapHeader,
    BlockType_Guides,
    BlockType_Favourites,
    BlockType_Toolbar
};

std::string cIO_WWDx::ReadCString(std::istream *hStream) {
    std::string acc("");
    char h = 0;
    while (hStream->RBYTE(h)) {
        if (h == 0) break;
        acc.append(1, h);
    }
    return acc;
}

void cIO_WWDx::SerializeTo(std::iostream *hStream) {
    char hBlockType;
    int iBlockSize = 0;
    const int iInitPos = hStream->tellp();

    StartTag: {
        hStream->WLEN(m_startTag, WWDX_START_TAG_SIZE);
    }

    MetaInfo: {
        hBlockType = BlockType_MetaInfo;
        hStream->WBYTE(hBlockType);
        iBlockSize = 4;
        hStream->WLEN(&iBlockSize, 4);

        int iTemp = 0; // temporarily set to 0, write in MetaSize
        hStream->WLEN(&iTemp, 4);
    }

    WapMapHeader: {
        hBlockType = BlockType_WapMapHeader;
        hStream->WBYTE(hBlockType);
        const int iPosBlockSize = hStream->tellp();
        iBlockSize = 0; // temporarily set to 0 and save the p position, write here later
        hStream->WLEN(&iBlockSize, 4);

        hStream->WLEN(&(hDocumentData->iWapMapBuild), 4);
        iBlockSize = 4;

        int iLen = hDocumentData->strWapMapVersion.length() + 1;
        hStream->WLEN(hDocumentData->strWapMapVersion.c_str(), iLen);
        iBlockSize += iLen;

        hStream->WLEN(&(hDocumentData->iMapBuild), 4);
        iBlockSize += 4;

        const std::string mapVersion = LegacyText::ToMap(hDocumentData->strMapVersion);
        iLen = mapVersion.length() + 1;
        hStream->WLEN(mapVersion.c_str(), iLen);
        iBlockSize += iLen;

        const std::string mapDescription = LegacyText::ToMap(hDocumentData->strMapDescription);
        iLen = mapDescription.length() + 1;
        hStream->WLEN(mapDescription.c_str(), iLen);
        iBlockSize += iLen;

        const int iPos = hStream->tellp();
        hStream->seekp(iPosBlockSize, std::ios_base::beg);
        hStream->WLEN(&iBlockSize, 4);
        hStream->seekp(iPos, std::ios_base::beg);
    }

    Guides: {
        const int iGuidesCount = hDocumentData->vGuides.size();
        if (iGuidesCount == 0)
            goto Favourites;

        hBlockType = BlockType_Guides;
        hStream->WBYTE(hBlockType);
        iBlockSize = 4 + 5 * iGuidesCount;
        hStream->WLEN(&iBlockSize, 4);

        hStream->WLEN(&iGuidesCount, 4);
        char cOrient;
        for (int i = 0; i < iGuidesCount; i++) {
            cOrient = hDocumentData->vGuides[i].bOrient;
            hStream->WBYTE(cOrient);
            hStream->WLEN(&(hDocumentData->vGuides[i].iPos), 4);
        }
    }

    Favourites: {
        const int iFavsCount = hDocumentData->vFavLocations.size();
        if (iFavsCount == 0)
            goto Toolbar;

        hBlockType = BlockType_Favourites;
        hStream->WBYTE(hBlockType);
        iBlockSize = 0;
        const int iBlockSizePos = hStream->tellp();
        hStream->WLEN(&iBlockSize, 4); // temporarily set to 0 and save the p position, write here later
        
        hStream->WLEN(&iFavsCount, 4);
        iBlockSize += 4;

        int iLen;
        for (int i = 0; i < iFavsCount; i++) {
            auto fav = hDocumentData->vFavLocations[i];
            fav.Name = LegacyText::ToMap(fav.Name);
            iLen = fav.Name.length() + 1;
            hStream->WLEN(fav.Name.c_str(), iLen);
            hStream->WLEN(&(fav.X), 4);
            hStream->WLEN(&(fav.Y), 4);
            iBlockSize += iLen + 4 + 4;
        }

        const int iPos = hStream->tellp();
        hStream->seekp(iBlockSizePos, std::ios_base::beg);
        hStream->WLEN(&iBlockSize, 4);
        hStream->seekp(iPos, std::ios_base::beg);
    }

    Toolbar: {
        if (hDocumentData->vOwnObjects.empty())
            goto MetaEndInfo;

        const std::string json = WriteOwnObjects(hDocumentData->vOwnObjects);
        hBlockType = BlockType_Toolbar;
        hStream->WBYTE(hBlockType);
        iBlockSize = json.length() + 1;
        hStream->WLEN(&iBlockSize, 4);
        hStream->WLEN(json.c_str(), iBlockSize);
    }

    MetaEndInfo: {
        hBlockType = BlockType_MetaEndInfo;
        hStream->WBYTE(hBlockType);
        iBlockSize = 4;
        hStream->WLEN(&iBlockSize, 4);

        int iTemp = 0; // temporarily set to zero, write in MetaSize
        hStream->WLEN(&iTemp, 4);
    }

    EndTag: {
        hStream->WLEN(m_endTag, WWDX_END_TAG_SIZE);
    }

    MetaSize: {
        const int iMetaSize = (int)(hStream->tellp()) - iInitPos;
        hStream->seekp(iInitPos + WWDX_START_TAG_SIZE + WWDX_TAG_HEADER_SIZE, std::ios_base::beg);
        hStream->WLEN(&iMetaSize, 4);
        hStream->seekp(iInitPos + iMetaSize - WWDX_END_TAG_SIZE - 4, std::ios_base::beg);
        hStream->WLEN(&iMetaSize, 4);
    }
}

void cIO_WWDx::DeserializeFrom(std::istream *hStream) {
    char buff[32] = {0};
    char hBlockType;
    int iBlockSize, iMetaSize;

    hStream->clear();
    hStream->seekg(-WWDX_END_TAG_SIZE, std::ios_base::cur);
    hStream->read(buff, WWDX_END_TAG_SIZE);
    if (strncmp(buff, m_endTag, WWDX_END_TAG_SIZE))
        return;

    hStream->seekg(-WWDX_END_TAG_SIZE - 4, std::ios_base::cur);

    hStream->RINT(iMetaSize);
    m_metaSize = iMetaSize;
    if (iMetaSize < WWDX_META_MIN_SIZE)
        return;
    
    memset(buff, 0, sizeof(buff));

    hStream->seekg(WWDX_END_TAG_SIZE - iMetaSize, std::ios_base::cur);

    hStream->RLEN(buff, WWDX_START_TAG_SIZE);
    if (strncmp(buff, m_startTag, WWDX_START_TAG_SIZE))
        return;

    while (1) {
        hStream->RBYTE(hBlockType);
        WWDx_BlockType id = (WWDx_BlockType) hBlockType;
        hStream->RINT(iBlockSize);
        const int iBlockPos = hStream->tellg();

        switch (id) {
            case BlockType_MetaEndInfo:
                return;
            case BlockType_WapMapHeader: {
                hStream->RINT(hDocumentData->iWapMapBuild);
                hDocumentData->strWapMapVersion = ReadCString(hStream);
                hStream->RINT(hDocumentData->iMapBuild);
                hDocumentData->strMapVersion = LegacyText::FromMap(ReadCString(hStream));
                hDocumentData->strMapDescription = LegacyText::FromMap(ReadCString(hStream));
                break;
            }
            case BlockType_Guides: {
                std::int32_t guideCount = 0;
                hStream->RINT(guideCount);

                for (int i = 0; i < guideCount && *hStream; i++) {
                    stGuideLine guide;
                    hStream->RBYTE(guide.bOrient);
                    hStream->RINT(guide.iPos);
                    hDocumentData->vGuides.push_back(guide);
                }
                break;
            }
            case BlockType_Favourites: {
                std::int32_t favCount = 0;
                hStream->RINT(favCount);

                for (int i = 0; i < favCount && *hStream; i++) {
                    stLocation fav;
                    fav.Name = LegacyText::FromMap(ReadCString(hStream).substr(0, 63));
                    hStream->RINT(fav.X);
                    hStream->RINT(fav.Y);
                    hDocumentData->vFavLocations.push_back(fav);
                }
                break;
            }
            case BlockType_Toolbar:
                hDocumentData->vOwnObjects = ReadOwnObjects(ReadCString(hStream));
                break;
            default:
                break;
        }

        int iPos = hStream->tellg();
        if (iPos != iBlockPos + iBlockSize)
            hStream->seekg(iBlockPos + iBlockSize - iPos, std::ios_base::cur);
    }
}

constexpr std::string_view defaultMapVersion = "1.0"; // of a new document

std::string cIO_WWDx::GetEditorData() {
    auto data = nlohmann::ordered_json::object();
    for (const auto &guide : hDocumentData->vGuides)
        data["guides"].push_back({{guide.bOrient ? "y" : "x", guide.iPos}});
    for (const auto &place : hDocumentData->vFavLocations)
        data["places"].push_back({{"name", place.Name}, {"x", place.X}, {"y", place.Y}});
    if (!hDocumentData->vOwnObjects.empty())
        data["toolbar"] = nlohmann::ordered_json::parse(WriteOwnObjects(hDocumentData->vOwnObjects));
    if (hDocumentData->strMapVersion != defaultMapVersion || bHadVersion) data["version"] = hDocumentData->strMapVersion;
    if (bHadBuild) data["build"] = hDocumentData->iMapBuild; // not added, so that saving changes only what was edited
    if (!hDocumentData->strMapDescription.empty()) data["description"] = hDocumentData->strMapDescription;
    return data.dump();
}

void cIO_WWDx::SetEditorData(const std::string &json) {
    const auto data = nlohmann::json::parse(json, nullptr, false);
    const auto number = [](const nlohmann::json &item, const char *key) {
        const auto found = item.find(key);
        return found != item.end() && found->is_number_integer() ? found->get<int>() : 0;
    };
    const auto each = [&](const char *key, auto &&f) {
        const auto list = data.is_object() ? data.find(key) : data.end();
        if (!data.is_object() || list == data.end() || !list->is_array()) return;
        for (const auto &item : *list) if (item.is_object()) f(item);
    };
    if (!data.is_object()) return;
    const auto text = [&](const char *key, std::string &value) {
        const auto found = data.find(key);
        if (found == data.end() || !found->is_string()) return false;
        value = found->get<std::string>();
        return true;
    };
    bHadVersion = text("version", hDocumentData->strMapVersion);
    text("description", hDocumentData->strMapDescription);
    bHadBuild = data.contains("build");
    if (bHadBuild) hDocumentData->iMapBuild = number(data, "build");
    if (data.contains("toolbar")) hDocumentData->vOwnObjects = ReadOwnObjects(data["toolbar"].dump());
    each("guides", [&](const nlohmann::json &item) {
        const bool horizontal = item.contains("y");
        hDocumentData->vGuides.push_back({number(item, horizontal ? "y" : "x"), horizontal});
    });
    each("places", [&](const nlohmann::json &item) {
        stLocation place;
        const auto name = item.find("name");
        if (name != item.end() && name->is_string()) place.Name = name->get<std::string>();
        place.X = number(item, "x");
        place.Y = number(item, "y");
        hDocumentData->vFavLocations.push_back(place);
    });
}
