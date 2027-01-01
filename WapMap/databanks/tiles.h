#ifndef H_C_TILES
#define H_C_TILES

#include "hgesprite.h"
#include "../../shared/lastTwo.h"
#include "../games/editor.h"
#include "../cDataController.h"

namespace WWD {
    class Parser;
}

class cTilesetTexture;

class cBankTile;

class cTileImageSet;

class cBrush;

class cTile : public cAsset, public cImage {
protected:
    cTileImageSet *hTS;
    int iID;
    cTilesetTexture *myTexture;

    cTile(cImageInfo inf, int id, cTileImageSet *ts, cBankTile *bank);

    ~cTile() override;

    friend class cTileImageSet;

    friend class cBankTile;

public:
    int GetID() const { return iID; }

    void Load() override;

    void Unload() override;

    std::string GetMountPoint();
};

class cTileImageSet : public cAsset {
private:
    char *m_szName;
    int m_iTileMaxID;
    WWD::Parser *m_hParser;
    std::string strHash;
    bool m_bHashValid = false;
    int tileWidth, tileHeight;

    std::vector<cTile *> m_vTiles;
    std::vector<cBrush *> m_vBrushes;
    int m_iPickedBrush = -1;
    cBrush *m_hEraser = NULL;
    cLastTwo<int> m_lastBrushes;

    bool isActionTileset;

    friend class cBankTile;

public:
    cTileImageSet(int tileWidth, int tileHeight, const char *pszName);

    ~cTileImageSet() override;

    void AddTile(cTile *t);

    void DeleteTile(cTile *t);

    void Sort();

    cTile *GetTile(short piID);

    cTile *GetTileByIterator(int piIt) {
        if (piIt < 0 || piIt >= m_vTiles.size()) return NULL;
        return m_vTiles[piIt];
    }

    int GetTilesCount() { return m_vTiles.size(); }

    int GetBrushesCount() { return m_vBrushes.size(); }

    int GetMaxTileID() { return m_iTileMaxID; }

    cBrush *GetBrushByIterator(int it) { return m_vBrushes[it]; }

    // The brush chosen for this tileset, in every map and plane that uses it; -1 or NULL when there is none.
    int GetPickedBrushIndex() { return m_iPickedBrush < GetBrushesCount() ? m_iPickedBrush : -1; }

    cBrush *GetPickedBrush() { return GetPickedBrushIndex() < 0 ? NULL : m_vBrushes[m_iPickedBrush]; }

    void PickBrush(int it) { m_iPickedBrush = it; }

    // Indexes of brushes, and negative numbers for other tools, see FollowDrawingChoice.
    cLastTwo<int> &GetLastBrushes() { return m_lastBrushes; }

    // The brush that removes, and knows structures that others build. It isn't on the list; NULL when the level has none.
    cBrush *GetEraser() { return m_hEraser; }

    const char *GetName() { return m_szName; }
    int GetTileWidth() const { return tileWidth; }
    int GetTileHeight() const { return tileHeight; }

    void SetName(const char* str) { 
        delete [] m_szName;
        m_szName = new char[strlen(str) + 1];
        strcpy(m_szName, str);
    };

    void UpdateHash() { m_bHashValid = false; }

    std::string GetHash();

    void Load() override {}

    void Unload() override {}

    int GetTilesWidth() { return tileWidth; }

    int GetTilesHeight() {return tileHeight; }
};

class cTilesetTexture {
private:
    HTEXTURE hTex;
    hgeSprite **hSlots;
    int iLastSlotX, iLastSlotY;
    int iW, iH, iTW, iTH, iUsedSlots;
public:
    cTilesetTexture(int w, int h, int tw, int th);

    ~cTilesetTexture();

    DWORD *GetFreeSlot();

    void SaveLastSlot(hgeSprite *hSpr);

    void FreeSlot(hgeSprite *hSpr);

    int GetRowSpan();

    int GetFreeSlotsNum();

    bool IsEmpty() { return iUsedSlots == 0; }

    static void CalculateDimension(int iTileNum, int tileW, int tileH, int &iTexW, int &iTexH);

    void GetLastSlotPos(int &x, int &y) {
        x = iLastSlotX;
        y = iLastSlotY;
    }

    HTEXTURE GetTexture() { return hTex; }

    friend class cTile;
};

class cBankTile : public cAssetBank<cTileImageSet> {
private:
    std::vector<cTilesetTexture *> vTexes;
    bool bReloadBrushes = false;

    int m_iMaxTileWidth;
    int m_iMaxTileHeight;

    void SortTilesets();

public:
    explicit cBankTile(cDataController *hDC) : cAssetBank<cTileImageSet>(hDC) {}
    ~cBankTile() override;

    cTile *GetTile(const char *pszSet, short piID);

    cTile *FindTile(short piID);

    cTileImageSet *GetSet(int piID) { return m_vAssets[piID]; }

    cTileImageSet *GetSet(const char *pszSet, bool bCaseSensitive = 1);

    int GetSetsCount() { return m_vAssets.size(); }

    void AddTileset(cTileImageSet *ptr) { m_vAssets.push_back(ptr); }

    void ReloadBrushes();

    void DeleteAsset(cTileImageSet *hAsset) override;

    const std::string& GetFolderName() override {
        return Games::GetInfo(hDC->GetGame()).folders.tiles;
    }

    void BatchProcessStart() override;

    void BatchProcessEnd() override;

    void PrepareFiles(const std::vector<cFile> &vFiles) override { hDC->PrepareImages(vFiles); }

    std::string GetMountPointForFile(std::string strFilePath, std::string strPrefix) override;

    void RedrawAssets();

    cTileImageSet *AllocateAssetForMountPoint(cDC_MountEntry mountEntry) override;

    int GetMaxTileWidth() { return m_iMaxTileWidth; };

    int GetMaxTileHeight() { return m_iMaxTileHeight; };
};

#endif
