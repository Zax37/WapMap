#include "cWWD.h"
#include "fileUtils.h"
#include "../WapMap/legacyText.h"
#include <ctime>
#include <fstream>
#include <sstream>
#include <algorithm>
#include <set>

#ifdef WAP_MAP
#include "cProgressInfo.h"
#include "../WapMap/cParallelLoop.h"
#include "../WapMap/cObjectUserData.h"
#include "../WapMap/globals.h"
#include "../WapMap/states/editing_ww.h"
#endif // WAP_MAP

namespace WWD {
#ifdef WAP_MAP
    structProgressInfo *_ghProgressInfo = 0;
    cParallelLoop *_ghProgressCallback = 0;
#endif // WAP_MAP

    bool SortPlanes(WWD::Plane *a, WWD::Plane *b) {
        return a->GetZCoord() < b->GetZCoord();
    }
}

namespace {
    WWD::GameDetector gameDetector;
    WWD::GameFinder gameFinder;

    WWD::GAME DetectGame(std::string_view path, int &baseLevel) {
        return gameDetector && !path.empty() ? gameDetector(path, "", baseLevel) : WWD::Game_Unknown;
    }
}

void WWD::SetGameDetector(GameDetector detector) {
    gameDetector = std::move(detector);
}

void WWD::SetGameFinder(GameFinder finder) {
    gameFinder = std::move(finder);
}

WWD::GAME WWD::FindGame(std::string_view id) {
    return gameFinder && !id.empty() ? gameFinder(id) : Game_Unknown;
}

WWD::GAME WWD::DetectGameByTilesPath(std::string_view path, int &baseLevel) {
    return DetectGame(path, baseLevel);
}

bool WWD::IsJsonMap(std::string_view path) {
    constexpr std::string_view extension = ".map.json";
    if (path.size() <= extension.size()) return false;
    path.remove_prefix(path.size() - extension.size());
    return std::equal(path.begin(), path.end(), extension.begin(),
                      [](char a, char b) { return tolower(static_cast<unsigned char>(a)) == b; });
}

size_t WWD::GetExtensionLength(std::string_view path) {
    if (IsJsonMap(path)) return 9;
    const size_t dot = path.rfind('.'), slash = path.find_last_of("/\\");
    return dot == path.npos || (slash != path.npos && dot < slash) ? 0 : path.size() - dot;
}

WWD::Parser::Parser(GAME game, int baseLevel, int width, int height) {
    hMetaSerializer = nullptr;
    m_iGame = game;
    m_iBaseLevel = baseLevel;
    memset(&m_Header, 0, sizeof(WWDHeader));
    m_Header.size = sizeof(WWDHeader);
    m_Header.m_iFlags = Flag_w_UseZCoords | Flag_w_Compress;
    mainPlane = new Plane(width, height);
    m_Header.m_iStartX = mainPlane->GetPlaneWidthPx() / 2;
    m_Header.m_iStartY = mainPlane->GetPlaneHeightPx() / 2;
    m_hPlanes.push_back(mainPlane);
}

WWD::Parser::Parser(CustomMetaSerializer *hSerializer) {
    hMetaSerializer = hSerializer;
}

// Texts fill their whole field when they are too long for a terminator.
template <size_t N>
static std::string ReadText(const char (&field)[N]) {
    return LegacyText::FromMap({field, strnlen(field, N)});
}

template <size_t N>
static void WriteText(char (&field)[N], const std::string &text) {
    const std::string encoded = LegacyText::ToMap(text);
    memset(field, 0, N);
    memcpy(field, encoded.data(), std::min(N, encoded.size()));
}

WWD::Parser::Parser(const char *pszFilename, CustomMetaSerializer *hSerializer) {
    hMetaSerializer = hSerializer;
    m_strFile = pszFilename;
}

void WWD::Parser::LoadFileHeader(std::istream *psSource) {
    psSource->read((char*)&m_Header, sizeof(WWDHeader));
    if (m_Header.size != sizeof(WWDHeader))
        throw WWD_EXCEPTION(Error_BadMagicNumber);

    m_strMapName = ReadText(m_Header.m_szMapName);
    m_strAuthor = ReadText(m_Header.m_szAuthor);
    m_strDate = ReadText(m_Header.m_szDate);
    m_strRezPath = ReadText(m_Header.m_szRezPath);
    m_strTilesPath = ReadText(m_Header.m_szTilesPath);
    m_strPalPath = ReadText(m_Header.m_szPalPath);
    m_strExePath = ReadText(m_Header.m_szExePath);
    for (int i = 0; i < 4; ++i) {
        m_strImageSets[i] = ReadText(m_Header.m_szImageSets[i]);
        m_strSetsPrefixes[i] = ReadText(m_Header.m_szSetsPrefixes[i]);
    }

    m_iBaseLevel = 0;
    m_iGame = DetectGame(m_strTilesPath, m_iBaseLevel);
}

void WWD::Parser::LoadFromStream(std::istream *psSource) {
#ifdef WAP_MAP
    if (_ghProgressInfo != 0) {
        _ghProgressInfo->iDetailedProgress = 28;
        _ghProgressInfo->strDetailedCaption = "[NAGLOWEK]";
        _ghProgressInfo->iDetailedEnd = 198;
        _ghProgressCallback->Tick();
    }
#endif // WAP_MAP

    LoadFileHeader(psSource);

    // read meta before inflating
    if (hMetaSerializer != 0) {
        int curPos = psSource->tellg();
        psSource->seekg(0, std::ios_base::end);
        hMetaSerializer->DeserializeFrom(psSource);
        psSource->seekg(curPos, std::ios_base::beg);
    }

	std::stringstream uncompressed_data;
    if (m_Header.m_iFlags & Flag_w_Compress) {
#ifdef WAP_MAP
        if (_ghProgressInfo != 0) {
            _ghProgressInfo->iDetailedProgress = 2 * 28;
            _ghProgressInfo->strDetailedCaption = "[DEKOMPRESJA]";
            _ghProgressCallback->Tick();
        }
#endif // WAP_MAP

		Inflate(psSource, uncompressed_data);
		psSource = &uncompressed_data;
    }

#ifdef WAP_MAP
    if (_ghProgressInfo != 0) {
        _ghProgressInfo->iDetailedProgress = 3 * 28;
        _ghProgressInfo->strDetailedCaption = "[WARSTWY]";
        _ghProgressCallback->Tick();
    }
#endif // WAP_MAP

    size_t pos = m_Header.size;
    // 0 comes from new maps saved by WapMap 0.6.0 and older, which put the planes right after the header, as usual
    if (m_Header.m_hPlanesStart != 0 && pos != m_Header.m_hPlanesStart) {
        psSource->seekg(m_Header.m_hPlanesStart - pos, std::ios_base::cur);
    }

    psSource->sync();

    for (int i = 0; i < m_Header.m_iPlanesCount; i++) {
        Plane *pl = new Plane(false);
        psSource->read((char *) &pl->m_Header, sizeof(PlaneHeader));
        pos += sizeof(PlaneHeader);
        if (pl->m_Header.size != sizeof(PlaneHeader))
            throw WWD_EXCEPTION(Error_BadMagicNumber);
        pl->m_hObjDeletionCB = NULL;

        const auto isTaken = [this](const std::string &candidate) {
            return std::any_of(m_hPlanes.begin(), m_hPlanes.end(),
                               [&](const Plane *other) { return other->m_strName == candidate; });
        };
        pl->m_strName = ReadText(pl->m_Header.m_szName);
        const std::string start = LegacyText::FromMap({pl->m_Header.m_szName, strnlen(pl->m_Header.m_szName, 59)});
        for (int d = 2; isTaken(pl->m_strName); ++d)
            pl->m_strName = start + " (" + std::to_string(d) + ")";

        pl->m_hTiles = new Tile[pl->m_Header.m_iW * pl->m_Header.m_iH];
        pl->rowOffsets = new unsigned[pl->m_Header.m_iH];

        for (int i = 0; i < pl->m_Header.m_iH; ++i) {
            pl->rowOffsets[i] = pl->m_Header.m_iW * i;
        }

        if (pl->m_Header.m_iFillColor < 0) pl->m_Header.m_iFillColor = 0;
        if (pl->m_Header.m_iFillColor > 255) pl->m_Header.m_iFillColor = 255;

        if (pl->m_Header.m_iObjectsCount > 0)
            pl->m_vObjects.reserve(pl->m_Header.m_iObjectsCount);

        m_hPlanes.push_back(pl);

        if (pl->m_Header.m_iFlags & Flag_p_MainPlane) {
            mainPlane = pl;
        }
    }

#ifdef WAP_MAP
        if (_ghProgressInfo != 0) {
            _ghProgressInfo->strDetailedCaption = "[KLOCKI]";
            _ghProgressCallback->Tick();
        }
#endif // WAP_MAP
    for (int i = 0; i < m_Header.m_iPlanesCount; i++) {
        Plane *pl = m_hPlanes[i];
        if (pos != pl->m_Header.m_iTilesDataPtr) {
            psSource->seekg(pl->m_Header.m_iTilesDataPtr - pos, std::ios_base::cur);
        }

        size_t planeSize = pl->m_Header.m_iW * pl->m_Header.m_iH;
        for (size_t i = 0; i < planeSize; ++i) {
            unsigned int tile;
            psSource->RINT(tile);
            if (tile == WWD_TILE_EMPTY) {
                pl->m_hTiles[i].m_bInvisible = 1;
                pl->m_hTiles[i].m_bFilled = 0;
                pl->m_hTiles[i].m_iID = 0;
            } else {
                pl->m_hTiles[i].m_bInvisible = 0;

                if (tile == WWD_TILE_FILL) {
                    pl->m_hTiles[i].m_bFilled = 1;
                    pl->m_hTiles[i].m_iID = 0;
                } else {
                    pl->m_hTiles[i].m_bFilled = 0;
                    pl->m_hTiles[i].m_iID = tile;
                }
            }
        }
        pos += planeSize * 4;
    }

    if (mainPlane == NULL) {
        throw WWD_EXCEPTION(Error_NoMainPlane);
    }

    for (int i = 0; i < m_Header.m_iPlanesCount; ++i) {
        Plane *pl = m_hPlanes[i];

        if (pos != pl->m_Header.m_iSetsDataPtr) {
            psSource->seekg(pl->m_Header.m_iSetsDataPtr - pos, std::ios_base::cur);
        }

        int setsToLoad = m_hPlanes[i]->m_Header.m_iSetsCount;
        m_hPlanes[i]->m_vImageSets.reserve(setsToLoad);

        while (--setsToLoad >= 0) {
            std::string strBuf;
            std::getline( *psSource, strBuf, '\0' );
            pos += strBuf.length() + 1;
            m_hPlanes[i]->m_vImageSets.emplace_back(LegacyText::FromMap(strBuf));
        }
    }

#ifdef WAP_MAP
    if (_ghProgressInfo != 0) {
        _ghProgressInfo->iDetailedProgress = 5 * 28;
        _ghProgressInfo->strDetailedCaption = "[OBIEKTY]";
        _ghProgressCallback->Tick();
    }
#endif // WAP_MAP
    if (mainPlane->m_Header.m_iObjectsDataPtr) {
        if (pos != mainPlane->m_Header.m_iObjectsDataPtr) {
            psSource->seekg(mainPlane->m_Header.m_iObjectsDataPtr - pos, std::ios_base::cur);
        }

        for (int i = 0; i < mainPlane->m_Header.m_iObjectsCount; i++) {
            mainPlane->m_vObjects.push_back(new Object());
            pos += ReadObject(mainPlane->m_vObjects[i], psSource);
        }
    }

#ifdef WAP_MAP
    if (_ghProgressInfo != 0) {
        _ghProgressInfo->iDetailedProgress = 6 * 28;
        _ghProgressInfo->strDetailedCaption = "[ATRYBUTY KLOCKOW]";
        _ghProgressCallback->Tick();
    }
#endif // WAP_MAP
    if (pos != m_Header.m_hTileAttributesStart) {
        psSource->seekg(m_Header.m_hTileAttributesStart - pos, std::ios_base::cur);
    }

    int attribsCount = 0, checksum;
    psSource->RINT(checksum);
    psSource->seekg(4, std::ios_base::cur);
    psSource->RINT(attribsCount);
    psSource->seekg(20, std::ios_base::cur);

    m_hTileAttribs.reserve(attribsCount);

    for (int i = 0; i < attribsCount; i++) {
        int type;
        psSource->RINT(type);
        switch (type) {
        case AttribType_Single:
            m_hTileAttribs.push_back(new SingleTileAttrib());
            break;
        case AttribType_Double:
            m_hTileAttribs.push_back(new DoubleTileAttrib());
            break;
        case AttribType_Mask:
            m_hTileAttribs.push_back(new MaskTileAttrib());
            break;
        default:
            throw WWD_EXCEPTION(Error_InvalidTileProperty);
        }

        m_hTileAttribs[i]->readFromStream(psSource);
    }

    int at = psSource->tellg();
    psSource->seekg(0, std::ios_base::end);
    // In maps without compression, the data of the editor follows the attributes.
    const int metaSize = hMetaSerializer && !(m_Header.m_iFlags & Flag_w_Compress) ? (int) hMetaSerializer->getSize() : 0;
    if (((int) psSource->tellg()) - at != metaSize) {
        throw WWD_EXCEPTION(Error_NotCompleteCRC);
    }
}

void WWD::Parser::CompileToFile(const char *pszFilename, bool pbWithActualDate, int piBackups) {
    if (pszFilename[0] == '\0')
        throw WWD_EXCEPTION(Error_SaveAccess);

    // compile in memory first, so that an error here doesn't touch the disk at all
    std::stringstream data(std::ios_base::binary | std::ios_base::out | std::ios_base::in);
    const std::string previousDate = m_strDate;
    if (pbWithActualDate)
        UpdateDate();
    CompileToStream(&data);
    m_strDate = previousDate;

    bool backupFailed = false;
    const bool saved = !data.fail() && SHR::WriteFileAtomically(pszFilename, data.str(), piBackups, &backupFailed);
#ifdef WAP_MAP
    if (backupFailed)
        GV->Console->Printf("~r~Unable to back up the previous version of ~y~%s~r~.~w~", pszFilename);
#endif // WAP_MAP
    if (!saved)
        throw WWD_EXCEPTION(Error_SaveAccess);
}

void WWD::Parser::CompileToStream(std::iostream *psDestination) {
    if (m_hFormat) {
        try {
            *psDestination << m_hFormat->Write(*this);
        } catch (const std::exception &) {
            throw WWD_EXCEPTION(Error_SaveAccess);
        }
        return;
    }

    m_Header.m_iPlanesCount = m_hPlanes.size();
    m_Header.m_hPlanesStart = m_Header.size;
    unsigned iOverallTilesCount = 0;
    unsigned iTilesStart = m_Header.size + m_hPlanes.size() * sizeof(PlaneHeader);
    unsigned iObjectsStart = iTilesStart;
    for (auto & m_hPlane : m_hPlanes) {
        iOverallTilesCount += m_hPlane->GetPlaneWidth() * m_hPlane->GetPlaneHeight();
        for (int y = 0; y < m_hPlane->GetImageSetsCount(); y++) {
            iObjectsStart += LegacyText::ToMap(m_hPlane->m_vImageSets[y]).length() + 1;
        }
    }
    iObjectsStart += iOverallTilesCount * 4;

    m_Header.m_hTileAttributesStart = iObjectsStart;
    for (auto & m_hPlane : m_hPlanes) {
        for (int y = 0; y < m_hPlane->GetObjectsCount(); y++) {
            Object *obj = m_hPlane->GetObjectByIterator(y);
            m_Header.m_hTileAttributesStart += 284 + LegacyText::ToMap(obj->m_szName).length()
                                                + LegacyText::ToMap(obj->m_szLogic).length()
                                                + LegacyText::ToMap(obj->m_szImageSet).length()
                                                + LegacyText::ToMap(obj->m_szAnim).length()
                                                + (obj->m_stMeta ? sizeof(ObjectMeta) + 4 + 1 : 0);
        }
    }

    WriteText(m_Header.m_szMapName, m_strMapName);
    WriteText(m_Header.m_szAuthor, m_strAuthor);
    WriteText(m_Header.m_szDate, m_strDate);
    WriteText(m_Header.m_szRezPath, m_strRezPath);
    WriteText(m_Header.m_szTilesPath, m_strTilesPath);
    WriteText(m_Header.m_szPalPath, m_strPalPath);
    WriteText(m_Header.m_szExePath, m_strExePath);
    for (int x = 0; x < 4; x++) {
        WriteText(m_Header.m_szImageSets[x], m_strImageSets[x]);
        WriteText(m_Header.m_szSetsPrefixes[x], m_strSetsPrefixes[x]);
    }

    psDestination->WLEN(&m_Header.size, m_Header.size);

    std::iostream *psTrueDestination = psDestination;
    if (m_Header.m_iFlags & Flag_w_Compress) {
        psDestination = new std::stringstream("", std::ios_base::out | std::ios_base::in | std::ios_base::binary);
    }

    int iTOff = 0, iSOff = 0; byte b;
    for (size_t x = 0; x < m_hPlanes.size(); x++) {
        WriteText(m_hPlanes[x]->m_Header.m_szName, m_hPlanes[x]->m_strName);
        m_hPlanes[x]->m_Header.m_iSetsCount = m_hPlanes[x]->m_vImageSets.size();
        m_hPlanes[x]->m_Header.m_iObjectsCount = m_hPlanes[x]->GetObjectsCount();
        m_hPlanes[x]->m_Header.m_iTilesDataPtr = iTilesStart + iTOff;
        m_hPlanes[x]->m_Header.m_iSetsDataPtr = iTilesStart + iOverallTilesCount * 4 + iSOff;
        m_hPlanes[x]->m_Header.m_iObjectsDataPtr = (m_hPlanes[x]->GetObjectsCount() == 0) ? 0 : iObjectsStart;
        psDestination->WLEN(&m_hPlanes[x]->m_Header.size, m_hPlanes[x]->m_Header.size);

        iTOff += m_hPlanes[x]->m_Header.m_iW * m_hPlanes[x]->m_Header.m_iH * 4;
        for (int y = 0; y < m_hPlanes[x]->GetImageSetsCount(); y++) {
            iSOff += LegacyText::ToMap(m_hPlanes[x]->m_vImageSets[y]).length() + 1;
        }
    }

    for (size_t z = 0; z < m_hPlanes.size(); z++) {
        for (int y = 0; y < m_hPlanes[z]->GetPlaneHeight(); y++)
            for (int x = 0; x < m_hPlanes[z]->GetPlaneWidth(); x++) {
                Tile *ptr = m_hPlanes[z]->GetTile(x, y);
                unsigned char tile[4];
                if (ptr->IsInvisible()) {
                    for (int w = 0; w < 4; w++)
                        tile[w] = 0xFF;
                } else if (ptr->IsFilled()) {
                    for (int w = 0; w < 4; w++)
                        tile[w] = 0xEE;
                } else {
                    int id = ptr->GetID();
                    if (id < 256) {
                        tile[0] = id;
                        tile[1] = tile[2] = tile[3] = 0;
                    } else {
                        tile[2] = tile[3] = 0;
                        tile[0] = id % 256;
                        tile[1] = int(id / 256);
                    }
                }
                psDestination->WLEN(&tile, 4);
            }
    }

    for (size_t z = 0; z < m_hPlanes.size(); z++) {
        for (int y = 0; y < m_hPlanes[z]->GetImageSetsCount(); y++) {
            const std::string imageSet = LegacyText::ToMap(m_hPlanes[z]->m_vImageSets[y]);
            psDestination->WLEN(imageSet.c_str(), imageSet.length() + 1);
        }
    }

    for (size_t z = 0; z < m_hPlanes.size(); z++) {
        for (int y = 0; y < m_hPlanes[z]->GetObjectsCount(); y++) {
            WriteObject(m_hPlanes[z]->GetObjectByIterator(y), psDestination);
        }
    }

    int i = 32;
    psDestination->WLEN(&i, 4);
    i = 0;
    psDestination->WLEN(&i, 4);
    i = m_hTileAttribs.size();
    psDestination->WLEN(&i, 4);
    i = 0;
    for (int z = 0; z < 5; z++)
        psDestination->WLEN(&i, 4);

    for (size_t z = 0; z < m_hTileAttribs.size(); z++) {
        if (!m_hTileAttribs[z]) {
            auto* tempAttrib = new WWD::DoubleTileAttrib(0, 0, WWD::Attrib_Clear);
            tempAttrib->compileToStream(psDestination);
            delete tempAttrib;
        } else {
            m_hTileAttribs[z]->compileToStream(psDestination);
        }
    }
    if (m_Header.m_iFlags & Flag_w_Compress) {
        //printf("original: 0x%p, uncompressed: 0x%p\n", psTrueDestination, psDestination);
        //printf("orig pos: %d uncompr pos: %d\n", int(psTrueDestination->tellp()), int(psDestination->tellp()));
        std::iostream *uncompressed = psDestination;
        psDestination = psTrueDestination;
        uncompressed->seekg(0, std::ios_base::end);
        int len = (int) uncompressed->tellp();
        uncompressed->seekg(0, std::ios_base::beg);
        psDestination->seekp(744, std::ios_base::beg);
        psDestination->WLEN(&len, 4);
        psDestination->seekp(1524, std::ios_base::beg);
        Deflate(uncompressed, psDestination, 9);
        delete uncompressed;
    }

    unsigned int sum = CalculateChecksum(psDestination, 1524);
    psDestination->seekp(748, std::ios_base::beg);
    psDestination->WLEN(&sum, 4);

    if (hMetaSerializer != 0) {
        psDestination->seekp(0, std::ios_base::end);
        psDestination->seekg(0, std::ios_base::end);
        hMetaSerializer->SerializeTo(psDestination);
    }
}

unsigned int WWD::Parser::CalculateChecksum(std::istream *psStream, int piOffset) {
    int pos = psStream->tellg();
    unsigned int length;
    psStream->seekg(0, std::ios::end);
    length = psStream->tellg();
    psStream->seekg(piOffset, std::ios::beg);
    unsigned int newCheckSum = 4294967295 - 159;
    for (unsigned int n = piOffset; n < length; n++) {
        unsigned char buffer;
        psStream->read((char *) &buffer, 1);
        newCheckSum = newCheckSum - (n - (piOffset - 1)) + (unsigned int) buffer;
    }
    psStream->seekg(pos);
    return newCheckSum;
}

void WWD::Parser::WriteObject(Object *hObj, std::ostream *psDestination) {
    const std::string name = LegacyText::ToMap(hObj->m_szName), logic = LegacyText::ToMap(hObj->m_szLogic),
                      imageSet = LegacyText::ToMap(hObj->m_szImageSet), anim = LegacyText::ToMap(hObj->m_szAnim);
    psDestination->WLEN(&hObj->m_iParams[Param_ID], 4);
    int i = name.length();
    if (hObj->m_stMeta)
        i += sizeof(ObjectMeta) + 4 + 1;
    psDestination->WLEN(&i, 4);
    i = logic.length();
    psDestination->WLEN(&i, 4);
    i = imageSet.length();
    psDestination->WLEN(&i, 4);
    i = anim.length();
    psDestination->WLEN(&i, 4);
    psDestination->WLEN(&hObj->m_iParams[Param_LocationX], 16);

    WriteFlag(hObj->m_iFlagsAdd, psDestination);
    WriteFlag(hObj->m_iFlagsDynamic, psDestination);
    WriteFlag(hObj->m_iFlagsDraw, psDestination);
    WriteFlag(hObj->m_iFlagsUser, psDestination);

    psDestination->WLEN(&hObj->m_iParams[Param_Score], 24);

    WriteRect(&hObj->m_rMove, psDestination);
    WriteRect(&hObj->m_rHit, psDestination);
    WriteRect(&hObj->m_rAttack, psDestination);
    WriteRect(&hObj->m_rClip, psDestination);
    WriteRect(&hObj->m_rUser[0], psDestination);
    WriteRect(&hObj->m_rUser[1], psDestination);
    psDestination->WLEN(&hObj->m_iUserValues[0], 32);

    psDestination->WLEN(&hObj->m_iParams[Param_MinX], 64);
    WriteFlag(hObj->m_iFlagsType, psDestination);
    WriteFlag(hObj->m_iFlagsHitType, psDestination);
    psDestination->WLEN(&hObj->m_iParams[Param_MoveResX], 8);

    psDestination->WLEN(name.data(), name.length());
    if (hObj->m_stMeta) {
        byte null = 0;
        psDestination->WBYTE(null);
        int metaSize = sizeof(ObjectMeta);
        psDestination->WLEN(&metaSize, 4);
        psDestination->WLEN(hObj->m_stMeta, metaSize);
    }
    psDestination->WLEN(logic.data(), logic.length());
    psDestination->WLEN(imageSet.data(), imageSet.length());
    psDestination->WLEN(anim.data(), anim.length());
}

void WWD::Parser::WriteFlag(int piFlag, std::ostream *psDestination) {
    byte b = piFlag;
    psDestination->WBYTE(b);
    b = piFlag >> 8;
    psDestination->WBYTE(b);
    b = 0;
    psDestination->WBYTE(b);
    psDestination->WBYTE(b);
}

void WWD::Parser::WriteRect(Rect *phRect, std::ostream *psDestination) {
    psDestination->WLEN(&phRect->x1, 4);
    psDestination->WLEN(&phRect->y1, 4);
    psDestination->WLEN(&phRect->x2, 4);
    psDestination->WLEN(&phRect->y2, 4);
}

void WWD::Parser::Deflate(std::istream *psSource, std::ostream *psDest, int iLevel) {
    int iAbsolutePos = psSource->tellg();
    psSource->seekg(0, std::ios_base::end);
    int iSourceLen = psSource->tellg();
    psSource->seekg(0, std::ios_base::beg);
#define ZLIB_CHUNK 262144
    int ret, flush;
    unsigned have;
    z_stream strm;
    unsigned char in[ZLIB_CHUNK];
    unsigned char out[ZLIB_CHUNK];
    /* allocate deflate state */
    strm.zalloc = Z_NULL;
    strm.zfree = Z_NULL;
    strm.opaque = Z_NULL;
    ret = deflateInit(&strm, iLevel);
    if (ret != Z_OK)
        throw WWD_EXCEPTION(WWD::Error_Deflate);
    /* compress until end of file */

    do {
        strm.avail_in = (iSourceLen - ((int) psSource->tellg()) > ZLIB_CHUNK) ? ZLIB_CHUNK : iSourceLen -
                                                                                             ((int) psSource->tellg());
        psSource->read((char *) &in, (int) strm.avail_in);
        if (psSource->fail()) {
            (void) deflateEnd(&strm);
            throw WWD_EXCEPTION(WWD::Error_Deflate);
        }
        flush = (psSource->eof() || iSourceLen == (int) psSource->tellg()) ? Z_FINISH : Z_NO_FLUSH;
        strm.next_in = in;
        /* run deflate() on input until output buffer not full, finish
           compression if all of source has been read in */
        do {
            strm.avail_out = ZLIB_CHUNK;
            strm.next_out = out;
            ret = deflate(&strm, flush);    /* no bad return value */
            if (ret == Z_STREAM_ERROR) throw WWD_EXCEPTION(WWD::Error_Deflate);
            have = ZLIB_CHUNK - strm.avail_out;
            psDest->write((char *) &out, (int) have);
            /*if (fwrite(out, 1, have, dest) != have || ferror(dest)) {
                (void)deflateEnd(&strm);
                return Z_ERRNO;
            }*/
        } while (strm.avail_out == 0);
        if (strm.avail_in != 0) throw WWD_EXCEPTION(WWD::Error_Deflate);
        /* done when last data in file processed */
    } while (flush != Z_FINISH);
    if (ret != Z_STREAM_END) throw WWD_EXCEPTION(WWD::Error_Deflate);
    /* clean up and return */
    (void) deflateEnd(&strm);
    //return Z_OK;
#undef ZLIB_CHUNK
    psSource->seekg(iAbsolutePos, std::ios_base::beg);
}

void WWD::Parser::Inflate(std::istream *psSource, std::stringstream& output) {
    int ret;
    unsigned have;
    z_stream strm;
    int initial = psSource->tellg();
    int compressedEnd = hMetaSerializer ? -(hMetaSerializer->getSize()) : 0;
    psSource->seekg(compressedEnd, std::ios_base::end);
    int len = (int) psSource->tellg() - initial;
    psSource->seekg(initial, std::ios_base::beg);
    unsigned char *in = new unsigned char[len];
    unsigned char *out = new unsigned char[len];
    strm.zalloc = Z_NULL;
    strm.zfree = Z_NULL;
    strm.opaque = Z_NULL;
    strm.avail_in = 0;
    strm.next_in = Z_NULL;
    ret = inflateInit(&strm);
    if (ret != Z_OK) {
        delete[] in;
        delete[] out;
        throw WWD_EXCEPTION(Error_Inflate);
    }
    do {
        strm.avail_in = len;
        psSource->RLEN(in, len);
        if (psSource->fail()) {
            (void) inflateEnd(&strm);
            delete[] in;
            delete[] out;
            throw WWD_EXCEPTION(Error_Inflate);
        }
        if (strm.avail_in == 0)
            break;
        strm.next_in = in;
        do {
#ifdef WAP_MAP
            if (_ghProgressInfo != 0) {
                _ghProgressInfo->iDetailedProgress = 2 * 28 + (float(strm.total_in) / float(len) * 28);
                _ghProgressInfo->strDetailedCaption = "[DEKOMPRESJA]";
                _ghProgressCallback->Tick();
            }
#endif // WAP_MAP
            strm.avail_out = len;
            strm.next_out = out;
            ret = inflate(&strm, Z_NO_FLUSH);
            if (ret == Z_STREAM_ERROR) {
                delete[] in;
                delete[] out;
                throw WWD_EXCEPTION(WWD::Error_Deflate);
            }
            switch (ret) {
                case Z_NEED_DICT:
                    ret = Z_DATA_ERROR;
                case Z_DATA_ERROR:
                case Z_MEM_ERROR:
                    (void) inflateEnd(&strm);
                    delete[] in;
                    delete[] out;
                    throw WWD_EXCEPTION(Error_Inflate);
            }
            have = len - strm.avail_out;
            output.WLEN(out, have);
            /*if (output.WLEN(out, have) != have || ferror(dest)) {
                (void)inflateEnd(&strm);
                return NULL;
            }*/
        } while (strm.avail_out == 0);

    } while (ret != Z_STREAM_END);
    delete[] in;
    delete[] out;
    /* clean up and return */
    (void) inflateEnd(&strm);
    //return ret == Z_STREAM_END ? Z_OK : Z_DATA_ERROR;
}

size_t WWD::Parser::ReadObject(Object *hObj, std::istream *psSource) {
    psSource->RINT(hObj->m_iParams[Param_ID]);
    int iNameLen, iLogicLen, iImageSetLen, iAnimLen;
    psSource->RINT(iNameLen);
    psSource->RINT(iLogicLen);
    psSource->RINT(iImageSetLen);
    psSource->RINT(iAnimLen);
    psSource->RLEN(&hObj->m_iParams[Param_LocationX], 16);
    hObj->m_iFlagsAdd = (WWD::OBJ_ADD_FLAGS)(ReadFlag(psSource) & 0xFF);
    hObj->m_iFlagsDynamic = (WWD::OBJ_DYNAMIC_FLAGS)(ReadFlag(psSource) & 0xFF);
    hObj->m_iFlagsDraw = (WWD::OBJ_DRAW_FLAGS)(ReadFlag(psSource) & 0xFF);
    hObj->m_iFlagsUser = (WWD::OBJ_USER_FLAGS) ReadFlag(psSource);

    psSource->RLEN(&hObj->m_iParams[Param_Score], 24);

    ReadRect(&hObj->m_rMove, psSource);
    ReadRect(&hObj->m_rHit, psSource);
    ReadRect(&hObj->m_rAttack, psSource);
    ReadRect(&hObj->m_rClip, psSource);
    ReadRect(&hObj->m_rUser[0], psSource);
    ReadRect(&hObj->m_rUser[1], psSource);
    psSource->RLEN(&hObj->m_iUserValues[0], 32);

    psSource->RLEN(&hObj->m_iParams[Param_MinX], 64);

    hObj->m_iFlagsType = (WWD::OBJ_TYPE_FLAGS) ReadFlag(psSource);
    hObj->m_iFlagsHitType = (WWD::OBJ_TYPE_FLAGS) ReadFlag(psSource);

    psSource->RLEN(&hObj->m_iParams[Param_MoveResX], 8);

    ReadObjectName(hObj, psSource, iNameLen);

    const auto readText = [psSource](int length) {
        std::string text(length, '\0');
        psSource->RLEN(&text[0], length);
        return LegacyText::FromMap(text.c_str());
    };
    hObj->SetLogic(readText(iLogicLen).c_str());
    hObj->SetImageSet(readText(iImageSetLen).c_str());
    hObj->SetAnim(readText(iAnimLen).c_str());

    return 284 + iNameLen + iLogicLen + iImageSetLen + iAnimLen;
}

int WWD::Parser::ReadFlag(std::istream *psSource) {
    byte b1, b2;
    psSource->RBYTE(b1);
    psSource->RBYTE(b2);
    int ret = b1, add = b2;
    ret += add << 8;
    psSource->seekg(2, std::ios_base::cur);
    return ret;
}

void WWD::Parser::ReadObjectName(Object *hObj, std::istream *psSource, int iNameLen) {
    std::string data(iNameLen, '\0');
    psSource->RLEN(&data[0], iNameLen);
    hObj->SetName(LegacyText::FromMap(data.c_str()).c_str());

    const int nullPos = strlen(data.c_str());
    if (iNameLen - nullPos > 4) { // null terminator in the middle
        const char *metaPtr = data.data() + nullPos + 1;
        int binMetaSize;
        memcpy(&binMetaSize, metaPtr, 4);
        binMetaSize = std::min({binMetaSize, int(sizeof(ObjectMeta)), iNameLen - nullPos - 5});
        if (binMetaSize >= 4) {
            hObj->m_stMeta = new ObjectMeta;
            memcpy(hObj->m_stMeta, metaPtr + 4, binMetaSize);
        }
    }
}

void WWD::Parser::ReadRect(Rect *phRect, std::istream *psSource) {
    psSource->RINT(phRect->x1);
    psSource->RINT(phRect->y1);
    psSource->RINT(phRect->x2);
    psSource->RINT(phRect->y2);
}

WWD::Object::~Object() {
    delete[] m_szName;
    delete[] m_szLogic;
    delete[] m_szImageSet;
    delete[] m_szAnim;
    delete m_stMeta;
}

WWD::Plane::~Plane() {
    for (size_t i = 0; i < m_vObjects.size(); i++)
        delete m_vObjects[i];

    delete[] rowOffsets;
    delete[] m_hTiles;
}

WWD::Parser::~Parser() {
    for (auto & m_hPlane : m_hPlanes)
        delete m_hPlane;
    for (auto & m_hTileAttrib : m_hTileAttribs)
        delete m_hTileAttrib;
}

WWD::Tile *WWD::Plane::GetTile(int piX, int piY) {
    if (piX < 0) {
        if ((m_Header.m_iFlags & Flag_p_XWrapping) != 0) {
            do {
                piX += m_Header.m_iW;
            } while (piX < 0);
        } else {
            return 0;
        }
    } else if (piX >= m_Header.m_iW) {
        if ((m_Header.m_iFlags & Flag_p_XWrapping) != 0) {
            piX = ClampX(piX);
        } else {
            return 0;
        }
    }

    if (piY < 0) {
        if ((m_Header.m_iFlags & Flag_p_YWrapping) != 0) {
            do {
                piY += m_Header.m_iH;
            } while (piY < 0);
        } else {
            return 0;
        }
    } else if (piY >= m_Header.m_iH) {
        if ((m_Header.m_iFlags & Flag_p_YWrapping) != 0) {
            piY = ClampY(piY);
        } else {
            return 0;
        }
    }

    return &m_hTiles[rowOffsets[piY] + piX];
}

WWD::Tile *WWD::Plane::GetTile(int it) {
    return &m_hTiles[it];
}

void WWD::Parser::SetFilePath(const char *nPath) {
    m_strFile = nPath;
}

void WWD::Parser::SetFlag(WWD_FLAGS piFlag, bool pbValue) {
    if ((pbValue && (m_Header.m_iFlags & piFlag)) ||
        (!pbValue && !(m_Header.m_iFlags & piFlag)))
        return;
    if (pbValue) {
        int a = m_Header.m_iFlags;
        a += piFlag;
        m_Header.m_iFlags = a;
    } else {
        int a = m_Header.m_iFlags;
        //a &= piFlag;
        a -= piFlag;
        m_Header.m_iFlags = a;
    }
}

bool WWD::Parser::GetFlag(WWD_FLAGS piFlag) {
    return m_Header.m_iFlags & piFlag;
}

void WWD::Plane::DeleteObject(Object *ptr) {
    for (size_t i = 0; i < m_vObjects.size(); i++)
        if (m_vObjects[i] == ptr) {
            if (m_hObjDeletionCB != NULL)
                (*m_hObjDeletionCB)(ptr, i);
            delete ptr;
            m_vObjects.erase(m_vObjects.begin() + i);
            return;
        }
}

void WWD::Plane::DeleteObjectFromListByIterator(int piID) {
    m_vObjects[piID] = NULL;
    m_vObjects.erase(m_vObjects.begin() + piID);
}

void WWD::Plane::DeleteObjectFromListByID(int piID) {
    for (size_t i = 0; i < m_vObjects.size(); i++) {
        if (m_vObjects[i]->GetParam(Param_ID) == piID) {
            m_vObjects[piID] = NULL;
            m_vObjects.erase(m_vObjects.begin() + i);
            i--;
        }
    }
}

void WWD::Plane::DeleteObjectByIterator(int piID) {
    if (m_hObjDeletionCB != NULL)
        (*m_hObjDeletionCB)(m_vObjects[piID], piID);
    delete m_vObjects[piID];
    m_vObjects[piID] = NULL;
    m_vObjects.erase(m_vObjects.begin() + piID);
}

void WWD::Plane::DeleteObjectByID(int piID) {
    for (size_t i = 0; i < m_vObjects.size(); i++) {
        if (m_vObjects[i]->GetParam(Param_ID) == piID) {
            if (m_hObjDeletionCB != NULL)
                (*m_hObjDeletionCB)(m_vObjects[piID], piID);
            delete m_vObjects[i];
            m_vObjects[piID] = NULL;
            m_vObjects.erase(m_vObjects.begin() + i);
            i--;
        }
    }
}

WWD::Object::Object() {
    m_szName = new char[1]();
    m_szAnim = new char[1]();
    m_szImageSet = new char[1]();
    m_szLogic = new char[1]();
    for (int i = 0; i < 8; i++)
        m_iUserValues[i] = 0;
    m_iFlagsAdd = Flag_a_Nothing;
    m_iFlagsDynamic = Flag_dy_Nothing;
    m_iFlagsDraw = Flag_dr_Nothing;
    m_iFlagsUser = Flag_u_Nothing;
    m_iFlagsType = Flag_t_Nothing;
    m_iFlagsHitType = Flag_t_Nothing;
    for (int i = 0; i < OBJ_PARAMS_CNT; i++)
        m_iParams[i] = 0;
    m_hUserData = NULL;
    m_stMeta = NULL;
}

WWD::Object::Object(Object *src) {
    m_iFlagsAdd = src->m_iFlagsAdd;
    m_iFlagsDynamic = src->m_iFlagsDynamic;
    m_iFlagsDraw = src->m_iFlagsDraw;
    m_iFlagsUser = src->m_iFlagsUser;
    m_iFlagsType = src->m_iFlagsType;
    m_iFlagsHitType = src->m_iFlagsHitType;
    for (int i = 0; i < OBJ_PARAMS_CNT; i++)
        m_iParams[i] = src->m_iParams[i];
    for (int i = 0; i < 8; i++)
        m_iUserValues[i] = src->m_iUserValues[i];

    m_szName = new char[strlen(src->m_szName) + 1];
    strcpy(m_szName, src->m_szName);
    m_szLogic = new char[strlen(src->m_szLogic) + 1];
    strcpy(m_szLogic, src->m_szLogic);
    m_szImageSet = new char[strlen(src->m_szImageSet) + 1];
    strcpy(m_szImageSet, src->m_szImageSet);
    m_szAnim = new char[strlen(src->m_szAnim) + 1];
    strcpy(m_szAnim, src->m_szAnim);

    m_rMove.Set(src->m_rMove);
    m_rHit.Set(src->m_rHit);
    m_rAttack.Set(src->m_rAttack);
    m_rClip.Set(src->m_rClip);
    m_rUser[0].Set(src->m_rUser[0]);
    m_rUser[1].Set(src->m_rUser[1]);

    m_hUserData = NULL;
    m_stMeta = NULL;
    m_hSource = src->m_hSource;
}

void WWD::Plane::AddObjectAndCalcID(Object *n) {
    int freeID = n->GetParam(Param_ID);
    const int firstFreeID = std::max(m_iFirstFreeID, 1); // 0 is no object where others keep an ID
    if (freeID == 0) freeID = firstFreeID;
    bool initial = 1;
    bool bChange = 1;
    while (bChange) {
        bChange = 0;
        for (size_t i = 0; i < m_vObjects.size(); i++) {
            if (m_vObjects[i]->GetParam(Param_ID) == freeID) {
                if (initial) {
                    freeID = firstFreeID;
                    initial = 0;
                } else
                    freeID++;
                bChange = 1;
                break;
            }
        }
    }
    n->SetParam(Param_ID, freeID);
    m_vObjects.push_back(n);
}

WWD::GAME WWD::GetGameTypeFromFile(const char *pszFilepath, int *piBaseLevel) {
    if (IsJsonMap(pszFilepath)) {
        // The game is named at the beginning of the file, there's no need to read it all.
        std::ifstream file(pszFilepath, std::ios_base::binary | std::ios_base::in);
        if (file.fail()) throw WWD_EXCEPTION(Error_OpenAccess);
        std::string start(4096, '\0');
        file.read(start.data(), start.size());
        start.resize(file.gcount());
        size_t at = start.find("\"game\"");
        if (at != start.npos) at = start.find(':', at);
        if (at != start.npos) at = start.find('"', at);
        if (at == start.npos) return Game_Unknown;
        const size_t end = start.find('"', ++at);
        return end == start.npos ? Game_Unknown : FindGame(std::string_view(start).substr(at, end - at));
    }

    const char* dot = strrchr(pszFilepath, '.');
    if (!dot) {
        throw WWD_EXCEPTION(Error_UnknownMapExtension);
    }

    std::string extension(dot + 1);
    for (char &c : extension) c = static_cast<char>(tolower(static_cast<unsigned char>(c)));
    if (extension != "wwd") {
        int level = 0;
        const GAME game = gameDetector ? gameDetector("", extension, level) : Game_Unknown;
        if (game == Game_Unknown) throw WWD_EXCEPTION(Error_UnknownMapExtension);
        return game;
    }

    std::ifstream str(pszFilepath, std::ios_base::binary | std::ios_base::in);
    if (str.fail()) {
        throw WWD_EXCEPTION(Error_OpenAccess);
    }

    str.seekg(884, std::ios_base::beg);
    for (int i = 0; i < 4; i++) {
        char tmp[128] = {0};
        str.RLEN(&tmp, 128);
        int level = 0;
        const GAME game = DetectGame({tmp, strnlen(tmp, sizeof(tmp))}, level);
        if (game != Game_Unknown) {
            if (piBaseLevel != NULL) *piBaseLevel = level;
            return game;
        }
    }
    return Game_Unknown;
}

void WWD::Object::SetName(const char *nname) {
    delete[] m_szName;
    m_szName = new char[strlen(nname) + 1];
    strcpy(m_szName, nname);
}

void WWD::Object::SetMeta(int locationListIndex) {
    if (m_stMeta == NULL)
        m_stMeta = new ObjectMeta;
    m_stMeta->locationListIndex = locationListIndex;
}

void WWD::Object::SetLogic(const char *nlogic) {
    delete[] m_szLogic;
    m_szLogic = new char[strlen(nlogic) + 1];
    strcpy(m_szLogic, nlogic);
}

void WWD::Object::SetImageSet(const char *niset) {
    delete[] m_szImageSet;
    m_szImageSet = new char[strlen(niset) + 1];
    strcpy(m_szImageSet, niset);
}

void WWD::Object::SetAnim(const char *nanim) {
    delete[] m_szAnim;
    m_szAnim = new char[strlen(nanim) + 1];
    strcpy(m_szAnim, nanim);
}

// The editor keeps the current state of an object in its user data.
#ifdef WAP_MAP
#define USER_DATA_OR(getter, value) (m_hUserData ? GetUserDataFromObj(this)->getter : (value))
#else
#define USER_DATA_OR(getter, value) (value)
#endif // WAP_MAP

int WWD::Object::GetX() {
    return USER_DATA_OR(GetX(), GetParam(Param_LocationX));
}

int WWD::Object::GetY() {
    return USER_DATA_OR(GetY(), GetParam(Param_LocationY));
}

int WWD::Object::GetZ() {
    return USER_DATA_OR(GetZ(), GetParam(Param_LocationZ));
}

int WWD::Object::GetI() {
    return USER_DATA_OR(GetI(), GetParam(Param_LocationI));
}

bool WWD::Object::GetFlipX() {
    return USER_DATA_OR(GetFlipX(), GetDrawFlags() & Flag_dr_Mirror);
}

bool WWD::Object::GetFlipY() {
    return USER_DATA_OR(GetFlipY(), GetDrawFlags() & Flag_dr_Invert);
}

void WWD::Object::SetFlip(bool x, bool y) {
#ifdef WAP_MAP
    if (m_hUserData) {
        GetUserDataFromObj(this)->SetFlip(x, y);
    } else
#endif // WAP_MAP
    {
        int flags = m_iFlagsDraw & (Flag_dr_NoDraw | Flag_dr_Flash);
        if (x) flags |= Flag_dr_Mirror;
        if (y) flags |= Flag_dr_Invert;
        m_iFlagsDraw = (WWD::OBJ_DRAW_FLAGS)flags;
    }
}

void WWD::Parser::SetImageSetPrefix(int id, const char *npref) {
    m_strSetsPrefixes[id] = npref;
}

void WWD::Parser::SetImageSet(int id, const char *npath) {
    m_strImageSets[id] = npath;
}

WWD::TileAttrib::TileAttrib() {
    m_iW = m_iH = 0;
}

bool WWD::Rect::Collide(WWD::Rect b) {
    int w1 = x2 - x1,
            h1 = y2 - y1,
            w2 = b.x2 - b.x1,
            h2 = b.y2 - b.y1;
    bool collide = 0, overlap = 0;
    if ((x1 > b.x1 && x1 < b.x1 + w2 && y1 > b.y1 && y1 < b.y1 + h2) ||
        (x1 + w1 > b.x1 && x1 + w1 < b.x1 + w2 && y1 > b.y1 && y1 < b.y1 + h2) ||
        (x1 + w1 > b.x1 && x1 + w1 < b.x1 + w2 && y1 + h1 > b.y1 && y1 + h1 < b.y1 + h2) ||
        (x1 > b.x1 && x1 < b.x1 + w2 && y1 + h1 > b.y1 && y1 + h1 < b.y1 + h2))
        collide = 1;

    int minx, miny, maxx, maxy;
    if (x1 < b.x1) {
        minx = x1;
        maxx = b.x1 + w2;
    } else {
        minx = b.x1;
        maxx = x1 + w1;
    }
    if (y1 < b.y1) {
        miny = y1;
        maxy = b.y1 + h2;
    } else {
        miny = b.y1;
        maxy = y1 + h1;
    }

    if (!((maxx - minx) > (w1 + w2) || (maxy - miny) > (h1 + h2)))
        overlap = 1;

    return collide || overlap;
}

std::vector<WWD::TILE_ATTRIB> WWD::SingleTileAttrib::getAttribSummary()
{
    return { attrib };
}

bool WWD::SingleTileAttrib::operator!=(TileAttrib& other)
{
    return other.getType() != WWD::AttribType_Single || other.getWidth() != m_iW
        || other.getHeight() != m_iH || ((WWD::SingleTileAttrib&)other).getAttrib() != attrib;
}

std::string WWD::SingleTileAttrib::toString()
{
    std::ostringstream osstream;
    osstream << m_iW << 'x' << m_iH << " Attribute: " << (int)attrib;

    return osstream.str();
}

void WWD::SingleTileAttrib::readFromStream(std::istream *psSource) {
    psSource->seekg(4, std::ios_base::cur);
    psSource->RINT(m_iW);
    psSource->RINT(m_iH);
    int temp;
    psSource->RINT(temp);
    attrib = (WWD::TILE_ATTRIB)temp;
}

void WWD::SingleTileAttrib::compileToStream(std::iostream *psDestination) {
    int temp = WWD::AttribType_Single;
    psDestination->WLEN(&temp, 4);
    temp = 0;
    psDestination->WLEN(&temp, 4);
    psDestination->WLEN(&m_iW, 4);
    psDestination->WLEN(&m_iH, 4);
    temp = attrib;
    psDestination->WLEN(&temp, 4);
}

std::vector<WWD::TILE_ATTRIB> WWD::DoubleTileAttrib::getAttribSummary()
{
    return { m_iAttribOutside, m_iAttribInside };
}

std::vector<WWD::TILE_ATTRIB> WWD::MaskTileAttrib::getAttribSummary()
{
    std::set<WWD::TILE_ATTRIB> set;
    for (int i = 0; i < size; ++i) {
        set.insert(data[i]);
    }
    return std::vector<WWD::TILE_ATTRIB>(set.begin(), set.end());
}

WWD::MaskTileAttrib::~MaskTileAttrib()
{
    delete[] data;
}

bool WWD::MaskTileAttrib::operator!=(TileAttrib& other)
{
    if (other.getType() != WWD::AttribType_Mask || other.getWidth() != m_iW || other.getHeight() != m_iH)
        return true;
    
    MaskTileAttrib& o = (MaskTileAttrib&)other;

    auto otherData = o.getData();
    for (int i = 0; i < size; ++i) {
        if (otherData[i] != data[i])
            return true;
    }
    return false;
}

void WWD::MaskTileAttrib::setArea(int x1, int y1, int x2, int y2, WWD::TILE_ATTRIB attrib)
{
    int i = y1 * m_iW + x1;
    for (int y = y1; y <= y2; ++y, i += m_iW - (x2 - x1 + 1)) {
        for (int x = x1; x <= x2; ++x, ++i) {
            data[i] = attrib;
        }
    }
}

std::string WWD::MaskTileAttrib::toString()
{
    std::ostringstream osstream;
    osstream << m_iW << 'x' << m_iH << '\n';

    for (int i = 0, y = 0; y < m_iH; ++y) {
        osstream << '\t';
        for (int x = 0; x < m_iW; ++x, ++i) {
            osstream << (int)data[i] << ' ';
        }
        osstream << '\n';
    }

    return osstream.str();
}

void WWD::MaskTileAttrib::readFromStream(std::istream *psSource) {
    psSource->seekg(4, std::ios_base::cur);
    psSource->RINT(m_iW);
    psSource->RINT(m_iH);
    size = m_iW * m_iH;
    int sizeFactor = 0;
    for (int h = m_iH; h > 1; ++sizeFactor) h >>= 1;
    if (1 << sizeFactor != m_iW) throw WWD_EXCEPTION(Error_InvalidTileProperty);
    data = new TILE_ATTRIB[size];
    std::vector<unsigned char> bytes(size);
    psSource->RLEN(bytes.data(), size);
    for (unsigned i = 0; i < size; ++i) data[i] = static_cast<TILE_ATTRIB>(bytes[i]);
}

void WWD::MaskTileAttrib::compileToStream(std::iostream *psDestination) {
    int temp = WWD::AttribType_Mask;
    psDestination->WLEN(&temp, 4);
    temp = 0;
    psDestination->WLEN(&temp, 4);
    psDestination->WLEN(&m_iW, 4);
    psDestination->WLEN(&m_iH, 4);
    const std::vector<unsigned char> bytes(data, data + size);
    psDestination->WLEN(bytes.data(), size);
}

bool WWD::DoubleTileAttrib::operator!=(TileAttrib& other)
{
    return other.getType() != WWD::AttribType_Double || other.getWidth() != m_iW
        || other.getHeight() != m_iH || ((WWD::DoubleTileAttrib&)other).getInsideAttrib() != m_iAttribInside
        || ((WWD::DoubleTileAttrib&)other).getOutsideAttrib() != m_iAttribOutside || ((WWD::DoubleTileAttrib&)other).getMask() != m_rMask;
}

std::string WWD::DoubleTileAttrib::toString()
{
    std::ostringstream osstream;
    osstream << m_iW << 'x' << m_iH << " Inside: " << (int)m_iAttribInside << " Outside: " << (int)m_iAttribOutside
             << " Mask: " << m_rMask.x1 << ' ' << m_rMask.y1 << ' ' << m_rMask.x2 << ' ' << m_rMask.y2;

    return osstream.str();
}

void WWD::DoubleTileAttrib::readFromStream(std::istream *psSource) {
    psSource->seekg(4, std::ios_base::cur);
    psSource->RINT(m_iW);
    psSource->RINT(m_iH);
    int temp;
    psSource->RINT(temp);
    m_iAttribOutside = (WWD::TILE_ATTRIB)temp;
    psSource->RINT(temp);
    m_iAttribInside = (WWD::TILE_ATTRIB)temp;
    psSource->RINT(m_rMask.x1);
    psSource->RINT(m_rMask.y1);
    psSource->RINT(m_rMask.x2);
    psSource->RINT(m_rMask.y2);
}

void WWD::DoubleTileAttrib::compileToStream(std::iostream *psDestination) {
    int temp = WWD::AttribType_Double;
    psDestination->WLEN(&temp, 4);
    temp = 0;
    psDestination->WLEN(&temp, 4);
    psDestination->WLEN(&m_iW, 4);
    psDestination->WLEN(&m_iH, 4);
    temp = m_iAttribOutside;
    psDestination->WLEN(&temp, 4);
    temp = m_iAttribInside;
    psDestination->WLEN(&temp, 4);
    psDestination->WLEN(&m_rMask.x1, 16);
}

WWD::Tile &WWD::Tile::operator=(const WWD::Tile &src) {
    if (this == &src) return *this;
    m_iID = src.m_iID;
    m_bInvisible = src.m_bInvisible;
    m_bFilled = src.m_bFilled;
    return *this;
}

bool WWD::Tile::operator==(const WWD::Tile &src) {
    if (this == &src) return 1;
    if (src.m_bInvisible && m_bInvisible) return 1;
    if (src.m_bFilled && m_bFilled) return 1;
    if (src.m_iID == m_iID && m_iID != -1) return 1;
    return 0;
}

bool WWD::Tile::operator!=(const WWD::Tile &src) {
    return !(*this == src);
}

void WWD::Plane::Resize(int nw, int nh, int ox, int oy, bool creating) {
    int s = nw * nh;
    Tile * newt = new Tile[s];

    if (m_hTiles) {
        if ((GetFlags() & Flag_p_MainPlane) && (ox || oy)) {
            int objectsOffsetX = ox * m_Header.m_iTileW,
                objectsOffsetY = oy * m_Header.m_iTileH;

#ifdef WAP_MAP
            for (auto& object : m_vObjects) {
                GetUserDataFromObj(object)->SetPos(object->GetParam(WWD::Param_LocationX) + objectsOffsetX, object->GetParam(WWD::Param_LocationY) + objectsOffsetY);
            }

            if (!GV->editState->UpdateMovedObjectWithRects(m_vObjects)) {
                delete[] newt;
                return;
            }
            int startX = GV->editState->hParser->GetStartX() + objectsOffsetX,
                startY = GV->editState->hParser->GetStartY() + objectsOffsetY;
            GV->editState->hStartingPosObj->SetParam(WWD::Param_LocationX, startX);
            GV->editState->hStartingPosObj->SetParam(WWD::Param_LocationY, startY);
            GetUserDataFromObj(GV->editState->hStartingPosObj)->SyncToObj();
            GV->editState->hParser->SetStartX(startX);
            GV->editState->hParser->SetStartY(startY);
#else
            // the start position belongs to the parser, so without the editor it's up to the caller to move it
            for (auto& object : m_vObjects) {
                object->SetParam(WWD::Param_LocationX, object->GetParam(WWD::Param_LocationX) + objectsOffsetX);
                object->SetParam(WWD::Param_LocationY, object->GetParam(WWD::Param_LocationY) + objectsOffsetY);
            }
#endif // WAP_MAP
        }

        const int tx = std::min(nw, m_Header.m_iW + ox),
            ty = std::min(nh, m_Header.m_iH + oy);

        int i = 0, y = 0;
        while (oy > 0 && y < nh) {
            for (int x = 0; x < nw; ++x, ++i) {
                newt[i].SetInvisible();
            }
            --oy;
            ++y;
        }

        for (int ry = -oy; y < ty; ++ry, ++y) {
            int x = 0;
            int rowOffset = rowOffsets[ry];

            int rx = ox;

            while (rx > 0 && x < nw) {
                newt[i].SetInvisible();
                ++x;
                ++i;
                --rx;
            }

            rx = -rx;

            for (; x < tx; ++rx, ++x, ++i) {
                newt[i] = m_hTiles[rowOffset + rx];
            }

            for (; x < nw; ++x, ++i) {
                newt[i].SetInvisible();
            }
        }

        for (; y < nh; ++y) {
            for (int x = 0; x < nw; ++x, ++i) {
                newt[i].SetInvisible();
            }
        }
    
        delete[] m_hTiles;
        delete[] rowOffsets;
    }
    else {
        for (int i = 0; i < s; ++i) {
            newt[i].SetInvisible();
        }
    }

    m_hTiles = newt;
    rowOffsets = new unsigned[nh];

    for (int i = 0; i < nh; ++i) {
        rowOffsets[i] = i * nw;
    }

    m_Header.m_iW = nw;
    m_Header.m_iH = nh;
    m_Header.m_iWpx = m_Header.m_iW * m_Header.m_iTileW;
    m_Header.m_iHpx = m_Header.m_iH * m_Header.m_iTileH;

#ifdef WAP_MAP
    if (!creating) {
        GV->editState->MarkUnsaved();
        GV->editState->vPort->MarkToRedraw();
    }
#endif // WAP_MAP
}

void WWD::Plane::ResizeAnchor(int nw, int nh, int anchor) {
    int xDiff = nw - m_Header.m_iW, yDiff = nh - m_Header.m_iH;

    int ox = 0, oy = 0;
    div_t a = div(anchor - 1, 3);

    switch (a.rem) {
    case 1: // center anchor
        ox = xDiff / 2;
        break;
    case 2: // right anchor
        ox = xDiff;
        break;
    }

    switch (a.quot) {
    case 1: // center anchor
        oy = yDiff / 2;
        break;
    case 2: // bottom anchor
        oy = yDiff;
        break;
    }

    Resize(nw, nh, ox, oy);
}

void WWD::Plane::ResizeAddTiles(int ax, int ay) {
    int ox = 0, oy = 0;

    if (ax < 0) {
        ax = -ax;
        ox = ax;
    }

    if (ay < 0) {
        ay = -ay;
        oy = ay;
    }

    int nw = m_Header.m_iW + ax, nh = m_Header.m_iH + ay;
    Resize(nw, nh, ox, oy);
}

void WWD::Parser::UpdateDate() {
    const time_t now = time(NULL);
    char date[64];
    strftime(date, sizeof(date), "%H:%M %d.%m.%Y", localtime(&now));
    m_strDate = date;
}

void WWD::Parser::DeletePlane(int piID) {
    if (size_t(piID) < 0 || size_t(piID) >= m_hPlanes.size()) return;
    delete m_hPlanes[piID];
    m_hPlanes.erase(m_hPlanes.begin() + piID);
}

void WWD::Parser::AddPlane(WWD::Plane *np) {
    /*for(int i=0;i<m_hPlanes.size();i++){
     if( np->GetZCoord() < m_hPlanes[i]->GetZCoord() ){
      m_hPlanes.insert(m_hPlanes.begin()+i, np);
      return;
     }
    }*/
    m_hPlanes.push_back(np);
}

void WWD::Parser::SortPlanes() {
    std::sort(m_hPlanes.begin(), m_hPlanes.end(), WWD::SortPlanes);
}

void WWD::Parser::UpdateMainPlane() {
    mainPlane = nullptr;
    for (auto *plane : m_hPlanes)
        if (plane->GetFlag(Flag_p_MainPlane)) mainPlane = plane; // the last one, as in LoadFromStream
}

void WWD::Plane::SetFlag(PLANE_FLAGS piFlag, bool pbValue) {
    if (pbValue && (m_Header.m_iFlags & piFlag) ||
        !pbValue && !(m_Header.m_iFlags & piFlag))
        return;
    if (pbValue) {
        int a = m_Header.m_iFlags;
        a += piFlag;
        m_Header.m_iFlags = (PLANE_FLAGS) a;
    } else {
        int a = m_Header.m_iFlags;
        //a &= piFlag;
        a -= piFlag;
        m_Header.m_iFlags = (PLANE_FLAGS) a;
    }
}

bool WWD::Plane::GetFlag(PLANE_FLAGS piFlag) {
    return m_Header.m_iFlags & piFlag;
}

void WWD::Plane::AddImageSet(const char *n) {
    m_vImageSets.emplace_back(n);
}

void WWD::Plane::ClearImageSets() {
    m_vImageSets.clear();
}

void WWD::Parser::SetTileAttribs(int piTile, TileAttrib* htaAttribs)
{
    if (piTile < 0 || piTile >= (int)m_hTileAttribs.size()) return;
    if (!htaAttribs) {
        if (m_hTileAttribs[piTile]) {
            delete m_hTileAttribs[piTile];
            m_hTileAttribs[piTile] = nullptr;
#ifdef WAP_MAP
            GV->editState->MarkUnsaved(this);
#endif // WAP_MAP
        }
        return;
    }
    if (!m_hTileAttribs[piTile] || *m_hTileAttribs[piTile] != *htaAttribs) {
        delete m_hTileAttribs[piTile];
        switch (htaAttribs->getType()) {
        case WWD::AttribType_Single:
            m_hTileAttribs[piTile] = new WWD::SingleTileAttrib((WWD::SingleTileAttrib*)htaAttribs);
            break;
        case WWD::AttribType_Double:
            m_hTileAttribs[piTile] = new WWD::DoubleTileAttrib((WWD::DoubleTileAttrib*)htaAttribs);
            break;
        case WWD::AttribType_Mask:
            m_hTileAttribs[piTile] = new WWD::MaskTileAttrib((WWD::MaskTileAttrib*)htaAttribs);
            break;
        }
#ifdef WAP_MAP
        GV->editState->MarkUnsaved(this);
#endif // WAP_MAP
    }
}

void WWD::Parser::SetTileAttribsCount(int i) {
    if (i == m_hTileAttribs.size())
        return;
    const bool addsMissing = i > m_hTileAttribs.size();
    if (addsMissing) {
        int num = i - m_hTileAttribs.size();
        for (int x = 0; x < num; x++) {
            int w = mainPlane? mainPlane->GetTileWidth() : 64,
                h = mainPlane? mainPlane->GetTileHeight() : 64;
            m_hTileAttribs.push_back(
                    new WWD::DoubleTileAttrib(w, h, WWD::Attrib_Clear));
        }
    } else {
        int num = m_hTileAttribs.size() - i;
        int start = m_hTileAttribs.size() - num;
        for (int x = start; x < m_hTileAttribs.size(); x++)
            delete m_hTileAttribs[x];
        m_hTileAttribs.erase(m_hTileAttribs.begin() + start, m_hTileAttribs.begin() + start + num);
    }
#ifdef WAP_MAP
    // The common format leaves out tiles without properties, so adding them doesn't change the file.
    if (!m_hFormat || !addsMissing) GV->editState->MarkUnsaved(this);
#endif // WAP_MAP
}
