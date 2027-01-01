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

#define BRUSH_SLOTS 8

// One of the numbered places in the window with brushes.
struct cBrushSlot {
    int choice = -2; // index of a brush, or a negated enBrushTool; the eraser at first, like in the tile picker
    int brush = -1; // the last brush that was here, for going back to it from the eraser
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
    cBrushSlot m_brushSlots[BRUSH_SLOTS];
    int m_iBrushSlot = 0;
    cBrush *m_hEraser = NULL;
    cLastTwo<std::pair<int, int>> m_lastBrushes;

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

    // Brushes and tools put in slots for this tileset, in every map and plane that uses it.
    const cBrushSlot &GetBrushSlot(int slot) { return m_brushSlots[slot]; }

    int GetBrushSlotIndex() { return m_iBrushSlot; }

    void SetBrushSlot(int slot) { m_iBrushSlot = slot; }

    // What the current slot has; -1 or NULL when it isn't a brush.
    int GetPickedBrushIndex() {
        const int choice = m_brushSlots[m_iBrushSlot].choice;
        return choice >= 0 && choice < GetBrushesCount() ? choice : -1;
    }

    cBrush *GetPickedBrush() { return GetPickedBrushIndex() < 0 ? NULL : m_vBrushes[GetPickedBrushIndex()]; }

    // Puts it in the current slot.
    void PickBrush(int choice) {
        m_brushSlots[m_iBrushSlot].choice = choice;
        if (choice >= 0) m_brushSlots[m_iBrushSlot].brush = choice;
    }

    // Slots and what was in them, see FollowDrawingChoice.
    cLastTwo<std::pair<int, int>> &GetLastBrushes() { return m_lastBrushes; }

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
