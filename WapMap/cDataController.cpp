#include "../shared/commonFunc.h"
#include "games/editor.h"
#include "cDataController.h"
#include "cMapGraphics.h"
#include "../shared/jsonMap.h"
#include "../shared/cPID.h"
#include "globals.h"
#include "../shared/HashLib/hashlibpp.h"
#include "../shared/parallelFor.h"
#include "cParallelLoop.h"
#include "databanks/imageSets.h"
#include "databanks/logics.h"
#include <filesystem>
#include "states/editing_ww.h"
#include "platform/platform.h"

extern HGE *hge;
cDataController *_ghDataController = 0;

bool _cDC_SortMountEntry(cFile a, cFile b) {
    int pria = _ghDataController->GetFeedPriority(a.hFeed),
        prib = _ghDataController->GetFeedPriority(b.hFeed);
    if (pria != prib)
        return pria > prib;
    return a.strPath < b.strPath;
}

bool _cDC_SortMountEntries(cDC_MountEntry a, cDC_MountEntry b) {
    return (a.strMountPoint < b.strMountPoint);
}

cDataController::cDataController(WWD::Parser* hParser, std::string strGD, std::string strFD, std::string strFN, bool mountFeeds,
                                 cParallelLoop *hLooper) : hLooper(hLooper), hParser(hParser) {
    strGameDir = strGD;
    strFileDir = strFD;
    strFilename = strFN;

    fFeedRefreshTime = hge->Timer_GetTime();

    size_t pos = strFileDir.find('\\');
    while (pos != std::string::npos) {
        strFileDir[pos] = '/';
        pos = strFileDir.find('\\');
    }

    hREZ = nullptr;
    hDisc = hCustom = nullptr;
    hPalette = hDefaultPalette = new PID::Palette();
    if (!mountFeeds) return;
    feedsMounted = true;

    const auto &info = Games::GetInfo(hParser->GetGame());
    const auto &archive = info.archive;
    std::string tmp = SHR::FindPath(strGameDir + '/' + (archive.empty() ? "_UNKNOWN_GAME" : archive));
    FILE *f = info.describesAssets ? nullptr : fopen(tmp.c_str(), "rb");
    if (info.describesAssets) {
        if (auto graphics = cMapGraphics::Load(*hParser, strFileDir)) {
            vMapLogics = graphics->GetLogics();
            hREZ = graphics.release();
        } else {
            GV->Console->Printf("~r~There are no graphics of the game next to the map (~y~%s~r~)!", strFileDir.c_str());
        }
    } else if (!f) {
        hREZ = 0;
        GV->Console->Printf("~r~Error mounting REZ archive (~y~%s~r~)!", tmp.c_str());
    } else {
        fclose(f);
        // reading the list of files takes a while for big archives
        std::unique_ptr<cRezFeed> rez;
        try {
            _RunOnWorkers(1, [&](size_t) { rez = std::make_unique<cRezFeed>(tmp); });
        } catch (...) { // loading may get cancelled in the meantime
            delete hDefaultPalette;
            throw;
        }
        hREZ = rez.release();
    }

    tmp = strGameDir;
    tmp.append("/Assets");
    if (!SHR::PathExists(tmp)) {
        hDisc = 0;
        GV->Console->Printf("~r~Error mounting disc assets directory (~y~%s~r~)!", tmp.c_str());
    } else {
        hDisc = new cDiscFeed(tmp);
    }

    hCustom = 0;
    if (strFileDir.length() > 0) {
        tmp = strFileDir;
        char *tmp2 = SHR::GetFileWithoutExt(strFilename.c_str());
        tmp.push_back('/');
        tmp.append(tmp2);
        delete[] tmp2;
        hCustom = new cDiscFeed(tmp);
    } else {
        GV->Console->Printf("~r~Unable to mount custom assets directory due to virtual document.");
    }

}

cDataController::~cDataController() {
    while (!vhPackages.empty()) {
        delete vhPackages[0];
        vhPackages.erase(vhPackages.begin());
    }
    delete hCustom;
    delete hDisc;
    delete hREZ;
    delete hDefaultPalette;
}

const std::vector<std::string> &cDataController::GetLogics() {
    return vMapLogics.empty() ? Games::GetInfo(GetGame()).logics : vMapLogics;
}

bool cDataController::HasPropertiesOfAllTiles(const char *tileSet) {
    auto *main = hParser->GetMainPlane();
    return hParser->GetFormat() && main && main->GetImageSetsCount() && !strcmp(main->GetImageSet(0), tileSet);
}

cFileFeed *cDataController::GetFeed(int i) {
    if (i == DB_FEED_REZ) {
        return hREZ;
    } else if (i == DB_FEED_DISC) {
        return hDisc;
    } else if (i == DB_FEED_CUSTOM) {
        return hCustom;
    }
    return 0;
}

void cAsset::Reload() {
    Unload();
    Load();
}

void cAsset::SetFile(cFile nFile) {
    _hFile = nFile;
    _strHash.clear();
}

std::string cAsset::GetHash() {
    if (_strHash.empty() && _hFile.hFeed != 0) {
        unsigned int len;
        std::unique_ptr<unsigned char[]> data(_hFile.hFeed->GetFileContent(_hFile.strPath.c_str(), len));
        if (data) _strHash = md5wrapper().getHashFromData(data.get(), len);
    }
    return _strHash;
}

cAssetPackage *cDataController::CreatePackage(std::string strPath, std::string strPref, int iLoadPolicy) {
    auto *ap = new cAssetPackage(this);
    ap->strPrefix = strPref;
    ap->iLoadPolicy = iLoadPolicy;
    ap->hParent = this;
    ap->strPath = strPath;
    //ap->Update();
    vhPackages.push_back(ap);
    return ap;
}

void cDataController::DeletePackage(cAssetPackage *ptr) {
    for (int i = 0; i < vhPackages.size(); i++)
        if (vhPackages[i] == ptr) {
            vhPackages.erase(vhPackages.begin() + i);
            break;
        }
    delete ptr;
}

// bool cDataController::SetPalette(std::string strPath, bool custom) {
//     unsigned char *data;
//     unsigned int len;
//     cFileFeed *feed = 0;
//     if (hDisc != 0 && hDisc->FileExists(strPath.c_str())) {
//         feed = hDisc;
//     } else {
//         if (hREZ == 0)
//             return 0;
//         bool ex = hREZ->FileExists(strPath.c_str());
//         if (!ex) return 0;
//         feed = hREZ;
//     }
//     data = feed->GetFileContent(strPath.c_str(), len);
//     if (len != 768) {
//         delete[] data;
//         return 0;
//     }
//     if (custom) {
//         if (hCustomPalette != 0)
//             delete hCustomPalette;
//         hCustomPalette = new PID::Palette(data, len);
//     } else {
//         if (hPalette != 0)
//             delete hPalette;
//         hPalette = new PID::Palette(data, len);
//     }
//     delete[] data;
//     return 1;
// }

// Neither of the functions below touches any shared state, they're called from many threads.

static std::string GetLowerExtension(const std::string &strPath) {
    size_t dot = strPath.rfind('.'), slash = strPath.rfind('/');
    if (dot == std::string::npos || (slash != std::string::npos && dot < slash)) return "";
    std::string strExt = strPath.substr(dot);
    std::ranges::transform(strExt, strExt.begin(), ::tolower);
    return strExt;
}

static unsigned int GetImageHeaderSize(const std::string &strExt) {
    if (strExt == ".pid") return 32;
    if (strExt == ".bmp") return 34;
    if (strExt == ".pcx") return 16;
    return 0;
}

// buf has to contain at least GetImageHeaderSize bytes
static bool ReadImageInfo(const std::string &strExt, const unsigned char *buf, cImageInfo *inf) {
    if (strExt == ".pid") {
        PID::HeaderInfo pidinf(buf);
        inf->iWidth = pidinf.GetWidth();
        inf->iHeight = pidinf.GetHeight();
        inf->iFlags = pidinf.GetFlags();
        inf->iOffsetX = pidinf.GetOffsetX();
        inf->iOffsetY = pidinf.GetOffsetY();
        inf->iUser1 = pidinf.GetUserValue(2);
        inf->iUser2 = pidinf.GetUserValue(3);
        inf->iType = cImageInfo::PID;
        return true;
    }

    inf->iFlags = (PID::FLAGS) 0;
    inf->iOffsetX = inf->iOffsetY = 0;
    inf->iUser1 = inf->iUser2 = 0;
    if (strExt == ".bmp") {
        int headerlen = *(int *) (buf + 14);
        short colordepth = (headerlen == 12 ? *(short *) (buf + 24)
                                            : *(short *) (buf + 28));
        int compression = 0;
        if (headerlen > 12) compression = (*(int *) (buf + 30));
        if (buf[0] != 'B' || buf[1] != 'M' || colordepth != 8 || compression != 0)
            return false;
        inf->iWidth = *(int *) (buf + 18);
        inf->iHeight = *(int *) (buf + 22);
        inf->iType = cImageInfo::BMP;
        return true;
    }
    if (strExt == ".pcx") {
        if (buf[0] != 10 || buf[2] != 1 || buf[3] != 8)
            return false;
        inf->iWidth = *(unsigned short *) (buf + 8) - *(unsigned short *) (buf + 4) + 1;
        inf->iHeight = *(unsigned short *) (buf + 10) - *(unsigned short *) (buf + 6) + 1;
        inf->iType = cImageInfo::PCX;
        return true;
    }
    return false;
}

static byte *DecodeImage(const std::string &strExt, const unsigned char *ptr, unsigned int len, int *pW, int *pH,
                         PID::Palette **pal) {
    const int MAX_DIMENSION = 1 << 14; // anything bigger is a broken file
    auto validSize = [&](int w, int h) { return w > 0 && h > 0 && w <= MAX_DIMENSION && h <= MAX_DIMENSION; };
    const unsigned char *end = ptr + len;
    *pal = 0;

    if (len >= 34 && ptr[0] == 'B' && ptr[1] == 'M') {
        unsigned int pixeldata = *(unsigned int *) (ptr + 10);
        int width = *(int *) (ptr + 18), height = *(int *) (ptr + 22);
        if (!validSize(width, height)) return 0;
        unsigned int stride = (width + 3) / 4 * 4;
        if (pixeldata > len || len - pixeldata < stride * (height - 1) + width) return 0;

        byte *ret = new byte[width * height];
        for (int y = 0; y < height; y++)
            memcpy(ret + (height - 1 - y) * width, ptr + pixeldata + y * stride, width);
        *pW = width;
        *pH = height;
        return ret;
    }

    if (strExt == ".pcx") {
        if (len < 128 || ptr[3] != 8 || ptr[65] != 1) return 0; // unsupported
        int w = *(unsigned short *) (ptr + 8) - *(unsigned short *) (ptr + 4) + 1,
            h = *(unsigned short *) (ptr + 10) - *(unsigned short *) (ptr + 6) + 1;
        if (!validSize(w, h)) return 0;

        int size = w * h, destpos = 0;
        byte *ret = new byte[size]();
        const unsigned char *src = ptr + 128;
        while (destpos < size && src < end) {
            unsigned char value = *src++;
            int repeat = 1;
            if (value >= 192) {
                if (src == end) break;
                repeat = std::min(value - 192, size - destpos);
                value = *src++;
            }
            memset(ret + destpos, 255 - value, repeat);
            destpos += repeat;
        }
        *pW = w;
        *pH = h;
        return ret;
    }

    if (strExt == ".pid") {
        if (len < 32) return 0;
        PID::HeaderInfo header(ptr);
        int w = header.GetWidth(), h = header.GetHeight();
        if (!validSize(w, h)) return 0;
        if (header.GetFlags() & PID::Flag_OwnPalette) {
            if (len < 32 + 768) return 0;
            *pal = new PID::Palette(end - 768, 768);
        }

        int size = w * h, destpos = 0;
        byte *ret = new byte[size]();
        const unsigned char *src = ptr + 32;
        const bool compressed = header.GetFlags() & PID::Flag_Compression;
        while (destpos < size && src < end) {
            int num = *src++;
            if (compressed) {
                if (num > 128) { // transparent run, already zeroed
                    destpos += num - 128;
                } else {
                    num = std::min({num, size - destpos, int(end - src)});
                    memcpy(ret + destpos, src, num);
                    src += num;
                    destpos += num;
                }
            } else if (num > 192) {
                if (src == end) break;
                num = std::min(num - 192, size - destpos);
                memset(ret + destpos, *src++, num);
                destpos += num;
            } else {
                ret[destpos++] = num;
            }
        }
        *pW = w;
        *pH = h;
        return ret;
    }
    return 0;
}

static std::string GetPreparedImageKey(const cFile &hFile) {
    return std::to_string(reinterpret_cast<uintptr_t>(hFile.hFeed)) + '|' + hFile.strPath;
}

cPreparedImage *cDataController::_GetPreparedImage(const cFile &hFile) {
    if (mapPreparedImages.empty()) return 0;
    auto it = mapPreparedImages.find(GetPreparedImageKey(hFile));
    return it == mapPreparedImages.end() ? 0 : &it->second;
}

void cDataController::_RunOnWorkers(size_t count, const std::function<void(size_t)> &func) {
    if (GetLooper()) SHR::ParallelFor(count, func, [this] { GetLooper()->Tick(); });
    else SHR::ParallelFor(count, func);
}

void cDataController::PrepareImages(const std::vector<cFile> &vFiles) {
    std::vector<cPreparedImage *> vImages;
    for (auto & file : vFiles)
        vImages.push_back(&mapPreparedImages[GetPreparedImageKey(file)]);

    _RunOnWorkers(vFiles.size(), [&](size_t i) {
        const cFile &file = vFiles[i];
        cPreparedImage &image = *vImages[i];
        const std::string strExt = GetLowerExtension(file.strPath);
        const unsigned int headerSize = GetImageHeaderSize(strExt);
        if (headerSize == 0) return;

        unsigned int len;
        std::unique_ptr<unsigned char[]> data(file.hFeed->GetFileContent(file.strPath.c_str(), len));
        if (!data || len < headerSize) return;

        image.bLoadable = ReadImageInfo(strExt, data.get(), &image.info);
        if (!image.bLoadable) return;
        PID::Palette *pal;
        image.pixels.reset(DecodeImage(strExt, data.get(), len, &image.iWidth, &image.iHeight, &pal));
        image.palette.reset(pal);
    });
}

byte *cDataController::GetImageRaw(cFile hFile, int *pW, int *pH, PID::Palette** pal) {
    *pal = 0;
    if (cPreparedImage *prepared = _GetPreparedImage(hFile); prepared && prepared->pixels) {
        *pW = prepared->iWidth;
        *pH = prepared->iHeight;
        *pal = prepared->palette.release();
        return prepared->pixels.release();
    }

    const std::string strExt = GetLowerExtension(hFile.strPath);
    if (GetImageHeaderSize(strExt) == 0) return 0;

    unsigned int len;
    std::unique_ptr<unsigned char[]> data(hFile.hFeed->GetFileContent(hFile.strPath.c_str(), len));
    if (!data) return 0;
    return DecodeImage(strExt, data.get(), len, pW, pH, pal);
}

bool cDataController::RenderImageRaw(byte *hData, HTEXTURE texDest, int iRx, int iRy, int iRowSpan, int w, int h,
                                     PID::Palette *pal) {
    DWORD *td = hge->Texture_Lock(texDest, 0, iRx, iRy, w, h);
    if (!td)
        return 0;
    if (!pal) pal = GetPalette();
    const auto &info = Games::GetInfo(hParser->GetGame());
    if (info.transparentColor) {
        const DWORD transparent = 0xFF000000 | *info.transparentColor;
        for (int y = 0; y < h; y++)
            for (int x = 0; x < w; x++) {
                DWORD color = pal->GetColor(hData[y * w + x]);
                td[y * iRowSpan + x] = (color == transparent ? 0x00FFFFFF : color);
            }
    } else {
        for (int y = 0; y < h; y++)
            for (int x = 0; x < w; x++) {
                td[y * iRowSpan + x] = (hData[y * w + x] == info.transparentIndex ? 0x00FFFFFF : pal->GetColor(hData[y * w + x]));
            }
    }
    hge->Texture_Unlock(texDest);
    return 1;
}

bool cDataController::IsLoadableImage(cFile hFile, cImageInfo *inf, cImageInfo::Level iInfoLevel) {
    if (cPreparedImage *prepared = _GetPreparedImage(hFile)) {
        if (inf != 0 && prepared->bLoadable) *inf = prepared->info;
        return prepared->bLoadable;
    }

    const std::string strExt = GetLowerExtension(hFile.strPath);
    const unsigned int headerSize = GetImageHeaderSize(strExt);
    if (headerSize == 0) return 0;

    unsigned int len;
    std::unique_ptr<unsigned char[]> header(hFile.hFeed->GetFileContent(hFile.strPath.c_str(), len, 0, headerSize));
    if (!header || len != headerSize) return 0;

    cImageInfo info;
    if (!ReadImageInfo(strExt, header.get(), &info)) return 0;
    if (inf != 0) *inf = info;
    return 1;
}

bool cDataController::RenderImage(cFile hFile, HTEXTURE texDest, int iRx, int iRy, int iRowSpan) {
    int w, h;
    PID::Palette* palette = NULL;
    byte *data = GetImageRaw(hFile, &w, &h, &palette);
    if (!data) return false;
    bool ret = RenderImageRaw(data, texDest, iRx, iRy, iRowSpan, w, h, palette ? palette : _GetLevelPalette(hFile));
    if (palette) {
        delete palette;
    }
    delete[] data;
    return ret;
}

void cDataController::RelocateDocument(std::string strDocPath) {
    char *htmp = SHR::GetFileWithoutExt(strFilename.c_str());
    std::string strOldCustomPath = strFileDir + "/" + htmp;
    delete[] htmp;
    htmp = SHR::GetDir(strDocPath.c_str());
    strFileDir = std::string(htmp);
    delete[] htmp;
    htmp = SHR::GetFile(strDocPath.c_str());
    strFilename = std::string(htmp);
    delete[] htmp;
    htmp = SHR::GetFileWithoutExt(strFilename.c_str());
    std::string strNewDiscDir = strFileDir + "/" + htmp;
    delete[] htmp;
    GV->Console->Printf("Relocating document assets to '~y~%s~w~'.", strNewDiscDir.c_str());

    if (!hCustom || SHR::PathExists(strOldCustomPath) || !hParser->GetFormat()) SHR::MakeDirectory(strNewDiscDir);
    else hCustom->Remount(strNewDiscDir); // there's nothing to copy and the game doesn't use the directory
    if (hCustom && hParser->GetFormat() && !SHR::PathExists(strNewDiscDir)) return;
    if (!SHR::PathExists(strNewDiscDir)) {
        if (hCustom != 0) {
            delete hCustom;
            hCustom = 0;
        }
        GV->Console->Printf("~r~Error mounting custom assets directory!");
    } else {
        if (hCustom != 0) {
            GV->Console->Printf("Copying custom assets to new directory.");
            SHR::CopyDirR(strOldCustomPath.c_str(), strNewDiscDir.c_str());
            hCustom->Remount(strNewDiscDir);
        } else {
            hCustom = new cDiscFeed(strNewDiscDir);
        }
        GV->Console->Printf("~g~Remounted custom assets directory properly.");
    }
}

void cDataController::FixCustomDir() {
    if (hCustom != 0) return;
    char *htmp = SHR::GetFileWithoutExt(strFilename.c_str());
    std::string strCustomPath = strFileDir + "/" + htmp;
    delete[] htmp;
    SHR::MakeDirectory(strCustomPath);
    GV->Console->Printf("Fixing custom directory: '%s'.", strCustomPath.c_str());
    std::string tmp = strCustomPath + "/" + "LOGICS";
    SHR::MakeDirectory(tmp);
    tmp = strCustomPath + "/" + "IMAGES";
    SHR::MakeDirectory(tmp);
    tmp = strCustomPath + "/" + "SOUNDS";
    SHR::MakeDirectory(tmp);
    tmp = strCustomPath + "/" + "TILES";
    SHR::MakeDirectory(tmp);
    hCustom = new cDiscFeed(strCustomPath);
}

void cDataController::FixTileProperties(int maxTileID) {
    hParser->SetTileAttribsCount(maxTileID + 1);
}

std::vector<cFile> cDataController::GetFilesList(std::string strPath, int iLoadPolicy) {
    cFileFeed *sourcefeed;
    std::vector<cFile> vR;
    sourcefeed = (iLoadPolicy == cDC_STANDARD ? hDisc : hCustom);
    std::vector<cFileFeed *> vFeeds;
    if (sourcefeed != 0) vFeeds.push_back(sourcefeed);
    if (iLoadPolicy == cDC_STANDARD && hREZ != 0) vFeeds.push_back(hREZ);
    std::vector<std::vector<std::string>> vContents(vFeeds.size());
    _RunOnWorkers(vFeeds.size(), [&](size_t i) {
        vContents[i] = vFeeds[i]->GetDirectoryContents(strPath.c_str(), 1);
    });

    for (size_t i = 0; i < vFeeds.size(); i++)
        for (auto & strFile : vContents[i])
            vR.push_back({vFeeds[i], strFile});
    return vR;
}

void cDataController::UpdateAllPackages() {
    for (auto & vhBank : vhBanks) {
        vhBank->BatchProcessStart();
        if (GetLooper()) GetLooper()->Tick();
        for (auto & vhPackage : vhPackages) {
            vhPackage->Update(vhBank);
        }
        if (vhBank->GetFolderName() == "TILES") _JoinTileSets("/TILES/");
        auto needsAsset = [&](const cDC_MountEntry &entry) {
            return !entry.hAsset && !strncmp(vhBank->GetFolderName().c_str(), entry.strMountPoint.c_str() + 1,
                                             vhBank->GetFolderName().length());
        };
        std::vector<cFile> vNewFiles;
        for (auto & vMountEntry : vMountEntries)
            if (needsAsset(vMountEntry)) vNewFiles.push_back(vMountEntry.vFiles[0]);
        vhBank->PrepareFiles(vNewFiles);
        for (auto & vMountEntry : vMountEntries) {
            if (GetLooper()) GetLooper()->Tick();
            if (needsAsset(vMountEntry)) {
                cAsset *as = vhBank->AllocateAssetForMountPoint(vMountEntry);
                if (!as)
                    GV->Console->Printf("~r~Error loading asset for mount point ~y~%s~r~!",
                                        vMountEntry.strMountPoint.c_str());
                else {
                    GetAssetPackageByFile(as->GetFile())->RegisterAsset(as);
                    vMountEntry.hAsset = as;
                }
            }
        }
        vhBank->BatchProcessEnd();
        if (GetLooper() != 0)
            GetLooper()->Tick();
    }
}

void cDataController::_JoinTileSets(const std::string &strFolder) {
    const auto *info = WWD::GetJsonMapInfo(*hParser);
    if (!info || Games::GetInfo(GetGame()).describesAssets) return;
    std::vector<std::pair<std::string, cFile>> vJoined;
    std::vector<std::string> vReplaced; // sets that are only shown as a part of another one
    for (const auto &[shown, sets] : info->joinedSets) {
        for (size_t set = 0; set < sets.size(); ++set) {
            std::string strSource = strFolder + sets[set] + '/';
            std::ranges::transform(strSource, strSource.begin(), ::toupper);
            const std::string strTarget = strFolder + shown + '/';
            if (strSource == strTarget) continue;
            bool bAny = false;
            for (const auto &entry : vMountEntries) {
                if (!entry.strMountPoint.starts_with(strSource)) continue;
                bAny = true;
                const int id = atoi(entry.strMountPoint.c_str() + strSource.size());
                if (id < 0 || id >= info->numbers.stride) continue;
                const auto strPoint = strTarget + std::to_string(static_cast<int>(set) * info->numbers.stride + id);
                for (const auto &file : entry.vFiles) vJoined.emplace_back(strPoint, file);
            }
            if (bAny && sets[0] == shown) vReplaced.push_back(strSource);
        }
    }
    std::erase_if(vMountEntries, [&](const cDC_MountEntry &entry) {
        return !entry.hAsset && std::ranges::any_of(vReplaced, [&](const auto &set) { return entry.strMountPoint.starts_with(set); });
    });
    _RebuildMountIndex();
    for (const auto &[strPoint, file] : vJoined) MountFile(strPoint, file);
}

bool cDataController::IsOtherLevel(const std::string &strPrefix) {
    return std::ranges::any_of(vhPackages, [&](auto *package) { return package->IsOtherLevel() && package->GetPrefix() == strPrefix; });
}

PID::Palette *cDataController::_GetLevelPalette(const cFile &hFile) {
    std::string strPath = hFile.strPath;
    std::ranges::transform(strPath, strPath.begin(), ::toupper);
    const size_t slash = strPath.find('/');
    if (slash == std::string::npos) return nullptr;
    PID::Palette *found = nullptr;
    for (auto *package : vhPackages) {
        // Files of the map can replace those of a level: TILES/LEVEL5_ACTION/12.pid.
        const bool matches = hFile.hFeed == hCustom ? package->IsOtherLevel() && !strPath.compare(slash + 1, package->GetPrefix().size() + 1, package->GetPrefix() + '_')
                                                    : strPath.substr(0, slash) == package->GetPath();
        if (!matches) continue;
        if (!package->IsOtherLevel()) return nullptr; // the base level
        found = package->GetPalette();
    }
    return found;
}

cAssetPackage *cDataController::GetAssetPackageByFile(const cFile& hFile) {
    if (hFile.hFeed == hCustom) {
        for (auto & vhPackage : vhPackages)
            if (vhPackage->GetLoadPolicy() == cDC_CUSTOM)
                return vhPackage;
    }

    std::string fdir = hFile.strPath.substr(0, hFile.strPath.find('/'));
    std::ranges::transform(fdir, fdir.begin(), ::toupper);
    for (auto & package : vhPackages) {
        if (fdir == package->GetPath())
            return package;
    }
    return 0;
}

void cAssetPackage::Update(cAssetBank<cAsset> *hBank) {
    if (hBank == 0) {
        std::vector<cAssetBank<cAsset> *> vBanks = hParent->GetBanks();
        for (auto & vBank : vBanks) {
            Update(vBank);
        }
        return;
    }

    std::string strSetPath;
    if (!strPath.empty()) {
        strSetPath = strPath;
        strSetPath.append("/");
        strSetPath.append(hBank->GetFolderName());
    } else
        strSetPath = hBank->GetFolderName();

    //std::transform(strSetPath.begin(), strSetPath.end(), strSetPath.begin(), ::tolower);

    if (GetParent()->GetLooper() != 0)
        GetParent()->GetLooper()->Tick();
    std::vector<cFile> vFiles = hParent->GetFilesList(strSetPath, iLoadPolicy);

    for (auto & vFile : vFiles) {
        if (hParent->GetLooper()) hParent->GetLooper()->Tick();
        std::string strmntpath = hBank->GetMountPointForFile(vFile.strPath, GetPrefix());
        if (!strmntpath.empty()) {
            std::string n = strSetPath;
            n.append("/");
            n.append(vFile.strPath);
            vFile.strPath = n;
            hParent->MountFile(strmntpath, vFile);
        }
    }
}

void cAssetPackage::RegisterAsset(cAsset *hPtr) {
    hPtr->SetPackage(this);
}

void cDataController::UnmountFile(std::string strMountPoint, cFile hFile) {
    std::transform(strMountPoint.begin(), strMountPoint.end(), strMountPoint.begin(), ::toupper);
    for (size_t i = 0; i < vMountEntries.size(); i++)
        if (vMountEntries[i].strMountPoint == strMountPoint) {
            for (size_t f = 0; f < vMountEntries[i].vFiles.size(); f++) {
                if (vMountEntries[i].vFiles[f].hFeed == hFile.hFeed &&
                    vMountEntries[i].vFiles[f].strPath == hFile.strPath) {
                    vMountEntries[i].vFiles.erase(vMountEntries[i].vFiles.begin() + f);
                    GV->Console->Printf("Unmounted %s in %s.", hFile.strPath.c_str(), strMountPoint.c_str());
                    if (vMountEntries[i].vFiles.empty()) {
                        if (vMountEntries[i].hAsset != 0) {
                            cAssetPackage *ap = vMountEntries[i].hAsset->GetPackage();
                            ap->UnregisterAsset(vMountEntries[i].hAsset);
                        }
                        vMountEntries.erase(vMountEntries.begin() + i);
                        _RebuildMountIndex();
                    }
                    return;
                }
            }
            return;
        }
}

bool cDataController::MountFile(std::string strMountPoint, cFile f) {
    std::ranges::transform(strMountPoint, strMountPoint.begin(), ::toupper);
    auto [it, bNew] = mapMountEntries.try_emplace(strMountPoint, vMountEntries.size());
    if (!bNew) {
        for (auto & vFile : vMountEntries[it->second].vFiles)
            if (vFile.hFeed == f.hFeed && vFile.strPath == f.strPath)
                return false;

        vMountEntries[it->second].vFiles.push_back(f);
        _SortMountEntry(it->second);
        return false;
    }

    cDC_MountEntry n;
    n.vFiles.push_back(f);
    n.hAsset = 0;
    n.strMountPoint = strMountPoint;
    vMountEntries.push_back(n);
    //GV->Console->Printf("New mount @ %s", strMountPoint.c_str());
    return true;
}

void cDataController::_SortMountEntries() {
    std::ranges::sort(vMountEntries, _cDC_SortMountEntries);
    _RebuildMountIndex();
}

void cDataController::_RebuildMountIndex() {
    mapMountEntries.clear();
    for (size_t i = 0; i < vMountEntries.size(); i++)
        mapMountEntries[vMountEntries[i].strMountPoint] = i;
}

void cDataController::_SortMountEntry(size_t id) {
    _ghDataController = this;
    std::ranges::sort(vMountEntries[id].vFiles, _cDC_SortMountEntry);
    _ghDataController = 0;
}

void cAssetPackage::UnregisterAsset(cAsset *hPtr) {
    cAssetBank<cAsset> *bank = hPtr->GetAssignedBank();
    bank->DeleteAsset(hPtr);
}

cFile cDataController::AssignFileForLogic(const std::string& strLogicName) {
    cFile n;
    n.hFeed = hCustom;
    n.strPath = "logics/";
    n.strPath += strLogicName;
    n.strPath += ".lua";
    return n;
}

int cDataController::GetFeedPriority(cFileFeed *hFeed) {
    if (hCustom != 0 && hFeed == hCustom)
        return 3;
    if (hDisc != 0 && hFeed == hDisc)
        return 2;
    if (hREZ != 0 && hFeed == hREZ)
        return 1;
    return -1;
}

cDC_MountEntry* cDataController::GetMountEntry(const std::string& strMountPoint) {
    auto it = mapMountEntries.find(strMountPoint);
    return it == mapMountEntries.end() ? 0 : &vMountEntries[it->second];
}

int cDataController::GetMountPointID(std::string strMountPoint) {
    std::ranges::transform(strMountPoint, strMountPoint.begin(), ::toupper);
    auto it = mapMountEntries.find(strMountPoint);
    return it == mapMountEntries.end() ? -1 : it->second;
}

void cDataController::Think() {
    if (!feedsMounted) return;
    for (size_t i = 0; i < vhBanks.size(); i++) {
        vhBanks[i]->_bModFlag = 0;
    }
    std::vector<cFileFeed *> vFeeds;
    if (hge->Timer_GetTime() - fFeedRefreshTime > 2.5f) {
        if (hREZ)
            vFeeds.push_back(hREZ);
        if (!hCustom) {
            char *htmp = SHR::GetFileWithoutExt(strFilename.c_str());
            std::string strCustomPath = strFileDir + "/" + htmp;
            delete[] htmp;
            if (SHR::PathExists(strCustomPath)) {
                hCustom = new cDiscFeed(strCustomPath);
            }
        }
    }
    if (hDisc) vFeeds.push_back(hDisc);
    if (hCustom) vFeeds.push_back(hCustom);

    std::vector<cFile> vFiles[3];
    for (int i = vFeeds.size() - 1; i >= 0; i--) {
        vFeeds[i]->UpdateModificationFlag();
        if (vFeeds[i]->GetModificationFlag()) {
            //printf("feed modified\n");
            if (vFeeds[i]->NeedFullReload()) {

            } else {
                for (int f = 0; f < 3; f++) {
                    std::vector<std::string> vstr;
                    if (f == 0) vstr = vFeeds[i]->GetNewFiles();
                    else if (f == 1) vstr = vFeeds[i]->GetModifiedFiles();
                    else if (f == 2) vstr = vFeeds[i]->GetDeletedFiles();
                    while (!vstr.empty()) {
                        cFile n;
                        n.hFeed = vFeeds[i];
                        n.strPath = vstr[0];
                        vFiles[f].push_back(n);
                        vstr.erase(vstr.begin());
                    }
                }
            }
            vFeeds[i]->ResetModificationFlag();
        }
    }
    std::vector<std::string> *strMntPntToUpdate = new std::vector<std::string>[vhBanks.size()];
    int *iBankNew = new int[vhBanks.size()], *iBankChange = new int[vhBanks.size()], *iBankDel = new int[vhBanks.size()];
    for (size_t i = 0; i < vhBanks.size(); i++)
        iBankNew[i] = iBankChange[i] = iBankDel[i] = 0;

    bool bAddedMntPnts = false;
    for (int f = 0; f < 3; f++) {
        for (size_t i = 0; i < vFiles[f].size(); i++) {
            cAssetPackage *ap = GetAssetPackageByFile(vFiles[f].at(i));
            if (ap) {
                std::string strnfp = vFiles[f].at(i).strPath.substr(
                        (ap->GetPath().length() > 0 ? ap->GetPath().length() + 1 : 0));
                size_t slashpos = strnfp.find('/');
                if (slashpos == std::string::npos)
                    continue;
                std::string bankidstr = strnfp.substr(0, slashpos);
                strnfp = strnfp.substr(slashpos + 1);
                std::ranges::transform(bankidstr, bankidstr.begin(), ::toupper);
                cAssetBank<cAsset> *bank = 0;
                size_t bankid = 0;
                for (size_t b = 0; b < vhBanks.size(); b++)
                    if (bankidstr == vhBanks[b]->GetFolderName()) {
                        bank = vhBanks[b];
                        bankid = b;
                        break;
                    }
                if (!bank)
                    continue;

                std::string mntpnt = bank->GetMountPointForFile(strnfp, ap->GetPrefix());
                if (mntpnt.empty())
                    continue;
                int mntid = GetMountPointID(mntpnt);
                if (f == 0 || f == 1 && mntid == -1) {
                    if (MountFile(mntpnt, vFiles[f].at(i))) {
                        bAddedMntPnts = true;
                        cAsset *as = bank->AllocateAssetForMountPoint(vMountEntries[vMountEntries.size() - 1]);
                        if (!as)
                            GV->Console->Printf("~r~Error loading asset for mount point ~y~%s~r~!", mntpnt.c_str());
                        else {
                            ap->RegisterAsset(as);
                            vMountEntries[vMountEntries.size() - 1].hAsset = as;
                        }
                    } else {
                        int mntid = GetMountPointID(mntpnt);
                        vMountEntries[mntid].hAsset->SetForceReload(1);
                    }
                    iBankNew[bankid]++;
                    strMntPntToUpdate[bankid].push_back(mntpnt);
                } else if (f == 1) {
                    if (vMountEntries[mntid].hAsset == 0)
                        continue;
                    if (vMountEntries[mntid].hAsset->GetFile().hFeed == vFiles[f].at(i).hFeed &&
                        vMountEntries[mntid].hAsset->GetFile().strPath == vFiles[f].at(i).strPath) {
                        vMountEntries[mntid].hAsset->SetForceReload(1);
                        iBankChange[bankid]++;
                        strMntPntToUpdate[bankid].push_back(mntpnt);
                    }
                } else if (f == 2) {
                    if (mntid != -1 && vMountEntries[mntid].hAsset->GetFile().hFeed == vFiles[f].at(i).hFeed &&
                        vMountEntries[mntid].hAsset->GetFile().strPath == vFiles[f].at(i).strPath &&
                        vMountEntries[mntid].vFiles.size() > 1) {
                        strMntPntToUpdate[bankid].push_back(mntpnt);
                        vMountEntries[mntid].hAsset->SetForceReload(1);
                    }
                    iBankDel[bankid]++;
                    UnmountFile(mntpnt, vFiles[f].at(i));
                }
            }
        }
    }
    if (bAddedMntPnts) {
        _SortMountEntries();
    }
    for (size_t b = 0; b < vhBanks.size(); b++) {
        if (iBankNew[b] != 0 || iBankChange[b] != 0 || iBankDel[b] != 0) {
            vhBanks[b]->_bModFlag = 1;
            vhBanks[b]->_iModNew = iBankNew[b];
            vhBanks[b]->_iModChange = iBankChange[b];
            vhBanks[b]->_iModDel = iBankDel[b];
        }
        if (!strMntPntToUpdate[b].empty()) {
            vhBanks[b]->BatchProcessStart();
            vhBanks[b]->BatchProcessEnd();
        }
    }

    delete[] iBankNew;
    delete[] iBankChange;
    delete[] iBankDel;
    delete[] strMntPntToUpdate;

    if (hge->Timer_GetTime() - fFeedRefreshTime > 2.5f)
        fFeedRefreshTime = hge->Timer_GetTime();
}

void cDataController::OpenCodeEditor(std::string logicName, bool nonExisting) {
    std::string path = GetFeed(DB_FEED_CUSTOM)->GetAbsoluteLocation() + "/LOGICS/";
    std::string filepath = path + logicName + ".lua";
    if (nonExisting) {
        std::filesystem::create_directories(path);
        std::ofstream file(filepath);
        if (logicName == "main") {
            file << "function OnMapLoad()\n\nend\n";
        }
        else {
            file << "function main(self)\n\nend\n";
        }
    }
    Platform::OpenPath(filepath);
}

void cDataController::OpenCodeEditor(cCustomLogic *logic) {
    Platform::OpenPath(logic->GetPath());
}
