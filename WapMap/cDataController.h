#ifndef H_C_DATACTRL
#define H_C_DATACTRL

#include "../shared/cWWD.h"
#include "../shared/cPID.h"
#include "../shared/imageFile.h"
#include "cFileSystem.h"
#include <hge.h>
#include <hgesprite.h>
#include <functional>
#include <memory>
#include <unordered_map>
#include "guichan/listmodel.hpp"

namespace PID {
    class Palette;
}

#define DB_FEED_REZ    0
#define DB_FEED_DISC   1
#define DB_FEED_CUSTOM 2
#define DB_FEED_BUNDLES 3 // also files of the map

#define cDC_STANDARD 0
#define cDC_CUSTOM   1

class cAsset;

class cAssetPackage;

class cParallelLoop;

class cMapBundles;

template<typename T>
class cAssetBank;

class cDataController;

struct cFile {
    cFileFeed *hFeed;
    std::string strPath;
};

class cAsset {
private:
    cFile _hFile;
protected:
    std::string _strHash, _strName;
    cAssetPackage *hParent = 0;
    bool _bLoaded = false;
    cAssetBank<cAsset> *_hBank = 0;
    bool _bForceReload = false;

    friend class cBankPalettes;
public:
    virtual ~cAsset() {}

    const std::string& GetName() { return _strName; }

    cFile& GetFile() { return _hFile; }

    void SetFile(cFile nFile);

    bool IsLoaded() { return _bLoaded; }

    // reads the whole file when called for the first time
    std::string GetHash();

    virtual void Load() = 0;

    virtual void Unload() = 0;

    void Reload();

    void SetPackage(cAssetPackage *ptr) { hParent = ptr; }

    cAssetPackage *GetPackage() { return hParent; }

    cAssetBank<cAsset> *GetAssignedBank() { return _hBank; }

    void SetForceReload(bool b) {
        _bForceReload = b;
        if (b) _strHash.clear();
    }

    bool NeedReload() { return _bForceReload; }
};

struct cDC_MountEntry {
    std::vector<cFile> vFiles;
    std::string strMountPoint;
    cAsset *hAsset;
};

template<typename T>
class cAssetBank : public gcn::ListModel {
private:
    bool _bModFlag;
    int _iModNew, _iModChange, _iModDel;

    friend class cDataController;

protected:
    cDataController *hDC;
    std::vector<T *> m_vAssets;

public:
    cAssetBank(cDataController * hDC) : _bModFlag(false), _iModNew(0), _iModChange(0), _iModDel(0), hDC(hDC) {}

    ~cAssetBank() override {
        for (int i = 0; i < m_vAssets.size(); i++) {
            delete m_vAssets[i];
        }
    }

    T *GetAssetByIterator(int iIT) { return m_vAssets[iIT]; }

    virtual void DeleteAsset(T *hAsset) = 0;

    virtual const std::string& GetFolderName() = 0;

    virtual void BatchProcessStart() {};

    virtual void BatchProcessEnd() {};

    // called with all the files that are about to get their assets allocated
    virtual void PrepareFiles(const std::vector<cFile> &vFiles) {};

    virtual std::string GetMountPointForFile(std::string strFilePath, std::string strPrefix) = 0;

    virtual T *AllocateAssetForMountPoint(cDC_MountEntry mountEntry) = 0;

    bool GetModFlag() { return _bModFlag; };

    int GetModCounterNew() { return _iModNew; };

    int GetModCounterChanged() { return _iModChange; };

    int GetModCounterDeleted() { return _iModDel; };

    // inherited from gcn::ListModel:

    std::string getElementAt(int i) override { return (m_vAssets.size() > 0 ? m_vAssets[i]->GetName() : ""); }

    int getNumberOfElements() override { return m_vAssets.size(); }
};

class cAssetPackage {
private:
    int iLoadPolicy = cDC_STANDARD;
    std::string strPrefix, strPath;
    bool bOtherLevel = false;
    PID::Palette *hPalette = nullptr; // for images without their own; only packages of other levels have it
    //std::vector<cAsset*> * hvAssetHeap;
    cDataController *hParent;

    void Update(cAssetBank<cAsset> *hBank);

    cAssetPackage(cDataController *parent) : hParent(parent) {}

    friend class cDataController;

public:
    void RegisterAsset(cAsset *hPtr);

    void UnregisterAsset(cAsset *hPtr);

    std::string GetPrefix() { return strPrefix; };

    std::string GetPath() { return strPath; };

    cDataController *GetParent() { return hParent; };

    int GetLoadPolicy() { return iLoadPolicy; };

    // Files of a level that isn't the base one of the map. Their names begin with the number of the level.
    void SetOtherLevel() { bOtherLevel = true; }

    bool IsOtherLevel() { return bOtherLevel; }

    void SetPalette(PID::Palette *palette) { hPalette = palette; }

    PID::Palette *GetPalette() { return hPalette; }
};

struct cPreparedImage {
    bool bLoadable = false;
    cImageInfo info = {};
    int iWidth = 0, iHeight = 0;
    std::unique_ptr<byte[]> pixels;
    std::unique_ptr<PID::Palette> palette;
};

class cImage {
protected:
    hgeSprite *imgSprite;
    cImageInfo imgInfo;
public:
    hgeSprite *GetImage() { return imgSprite; };

    cImageInfo GetImageInfo() { return imgInfo; };
};

class cDataController {
private:
    std::vector<cAssetPackage *> vhPackages;
    std::vector<cAsset *> vhAllAssets;
    std::string strGameDir, strFileDir, strFilename;
    cFileFeed *hREZ; // the archive of the game, or what stands for one
    cDiscFeed *hDisc, *hCustom;
    std::unique_ptr<cMapBundles> hBundles; // the map's own files for games that don't take the original ones from it
    float fBundlesChangeTime = -1; // when their files were last seen changing, negative when they weren't
    std::vector<cAssetBank<cAsset> *> vhBanks;
    PID::Palette *hPalette;
    using ColorChanges = std::map<DWORD, DWORD>;
    std::map<std::string, std::vector<ColorChanges>> mapTeamColors; // read when needed

    // For each of the game's basic palettes, what its colors become in the team.
    const std::vector<ColorChanges> &_GetTeamColors(const std::string &colors);
    PID::Palette *hDefaultPalette;
    bool feedsMounted = false;
    cParallelLoop *hLooper;
    float fFeedRefreshTime;
    WWD::Parser* hParser;
    std::vector<std::string> vMapLogics;

    std::vector<cDC_MountEntry> vMountEntries;
    std::unordered_map<std::string, size_t> mapMountEntries; // mount point -> position in vMountEntries

    std::unordered_map<std::string, cPreparedImage> mapPreparedImages;

    // Files of the game in the format of its version on RebornEngine, in place of the archive. False when there are none.
    bool _MountBundles();

    void _RebuildMountIndex();

    // Calls func(i) for every i in [0, count) on worker threads, ticking the looper (if there's one) in the meantime.
    void _RunOnWorkers(size_t count, const std::function<void(size_t)> &func);

    cPreparedImage *_GetPreparedImage(const cFile &hFile);

    void _SortMountEntries();

    void _SortMountEntry(size_t id);

    // Puts tiles from many levels in one set, as the parser numbers them.
    void _JoinTileSets(const std::string &strFolder);

    // Null for files that use the palette chosen for the map.
    PID::Palette *_GetLevelPalette(const cFile &hFile);

    static bool _GetPictureInfo(const cFile &hFile, cImageInfo &info);

public:
    cDataController(WWD::Parser* hParser, std::string strGD, std::string strFD, std::string strFN, bool mountFeeds = true,
                    cParallelLoop *hLooper = nullptr);

    ~cDataController();

    void RelocateDocument(std::string strDocPath);

    cFileFeed *GetFeed(int i);

    int GetFeedPriority(cFileFeed *hFeed);

    // From the map's own folder, in any format.
    bool IsOwnFile(const cFile &hFile);

    // Whether the map has files that only the original game can read, and it's made for another one.
    bool HasUnusedOwnFiles();

    // True once after the map's bundles have changed. All assets have to be loaded again then.
    bool HaveBundlesChanged();

    cAssetPackage *CreatePackage(std::string strPath, std::string strPref, int iLoadPolicy = cDC_STANDARD);

    void DeletePackage(cAssetPackage *ptr);

    std::vector<cAssetPackage *> GetPackages() { return vhPackages; };

    bool IsOtherLevel(const std::string &strPrefix);

    void UpdateAllPackages();

    std::vector<cFile> GetFilesList(std::string strPath, int iLoadPolicy);

    template<typename T>
    void RegisterAssetBank(cAssetBank<T> *hPtr) {
        vhBanks.push_back((cAssetBank<cAsset>*) hPtr);
    }

    // Whether every tile of the set can have its own properties, and not only those from the file.
    bool HasPropertiesOfAllTiles(const char *tileSet);

    // Suggested for the objects: those that this very map can have, or all of the game.
    const std::vector<std::string> &GetLogics();

    WWD::GAME GetGame() { return hParser->GetGame(); }
    int GetBaseLevel() { return hParser->GetBaseLevel(); }
    int GetTileAttribsCount() { return hParser->GetTileAttribsCount(); }

    std::vector<cAssetBank<cAsset> *> GetBanks() { return vhBanks; }

    void SetPalette(PID::Palette * palette) { hPalette = palette; }
    PID::Palette *GetPalette() { return hPalette; }

    bool IsLoadableImage(cFile hFile, cImageInfo *inf = 0, cImageInfo::Level iInfoLevel = cImageInfo::Full);

    byte *GetImageRaw(cFile hFile, int *w, int *h, PID::Palette** pal);

    bool RenderImageRaw(byte *hData, HTEXTURE texDest, int iRx, int iRy, int iRowSpan, int w, int h, PID::Palette *pal = 0);

    bool RenderImage(cFile hFile, HTEXTURE texDest, int iRx, int iRy, int iRowSpan, const std::string &colors = {});

    // As it's drawn. Empty when it can't be read.
    ImageFile::Pixels GetPixels(const cFile &hFile);

    // Whether the game has palettes of this team, to give to RenderImage.
    bool HasTeamColors(const std::string &colors) { return !_GetTeamColors(colors).empty(); }

    // Reads and decodes the files on many threads, each opened just once. IsLoadableImage, GetImageRaw and RenderImage
    // use the results until they're released. Everything's kept in memory, so big sets should be split into parts.
    void PrepareImages(const std::vector<cFile> &vFiles);

    void ReleasePreparedImages() { mapPreparedImages.clear(); }

    void SetLooper(cParallelLoop *h) { hLooper = h; };

    cParallelLoop *GetLooper() { return hLooper; };

    void FixCustomDir();

    void FixTileProperties(int maxTileID);

    void OpenCodeEditor(std::string logicName, bool nonExisting = false);

    void OpenCodeEditor(class cCustomLogic *logic);

    cFile AssignFileForLogic(const std::string& strLogicName);

    void Think();

    bool MountFile(std::string strMountPoint, cFile f);

    void UnmountFile(std::string strMountPoint, cFile hFile);

    cAssetPackage *GetAssetPackageByFile(const cFile& hFile);

    int GetMountPointID(std::string strMountPoint);

    cDC_MountEntry* GetMountEntry(const std::string& strMountPoint);

};

#endif // H_C_DATACTRL
