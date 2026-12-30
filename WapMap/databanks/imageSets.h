#ifndef H_C_SPRBANK
#define H_C_SPRBANK

#include <optional>
#include "../games/game.h"
#include "../games/editor.h"
#include <map>
#include <memory>
#include <vector>
#include "hgesprite.h"
#include "../shared/cWWD.h"

#include "../cDataController.h"
#include "../cTextureAtlas.h"

#define SPRBANK_TEXJUMPVIOLATION 0
#define SPRBANK_TEXLOCKVIOLATION 1

class cBankImageSet;

class cSprBankAsset;

// Where the upper left corner of an image goes in a square cell, and how much smaller it is there.
struct cImagePlace {
    float left = 0, top = 0, scale = 1;
};

class cSprBankAssetIMG : public cAsset, public cImage {
private:
    cSprBankAsset *hIS;
    int m_iID;
    int m_iIT;

    cSprBankAssetIMG(cFile file, int it, cBankImageSet *par, cSprBankAsset *is, int id);

    ~cSprBankAssetIMG() override;

    struct TeamSprite {
        HTEXTURE texture = 0;
        std::unique_ptr<hgeSprite> sprite;
    };
    std::map<std::string, TeamSprite, std::less<>> teamSprites; // made when they're needed

    void ReleaseTeamSprites();

public:
    hgeSprite *GetSprite() { return imgSprite; }

    // In the colors of a team; the usual one when the name is empty or the game has no such colors.
    hgeSprite *GetSprite(const std::string &colors);

    // Centers the image in a cell, making it smaller when it doesn't fit. Images of an animation are centered together, so that they
    // move only as much as in the game: each has its own size and hot spot.
    cImagePlace Fit(float size, bool animated);

    // The same around a point, for windows that aren't drawn with ImGui.
    void RenderFitted(float x, float y, float size, bool animated);

    void RenderToTexture();

    // creates the sprite and queues it for packing into a texture
    bool CreateSprite();

    int GetID() { return m_iID; };

    int GetIt() { return m_iIT; };

    void Load() override;

    void Unload() override;

    std::string GetMountPoint();

    friend class cBankImageSet;

    friend class cSprBankAsset;
};

class cSprBankAsset : public cAsset {
protected:
    std::string strHash;
    bool m_bHashValid = false;
    std::vector<cSprBankAssetIMG *> m_vSprites;
    int m_iSize = 0;
    int m_iMaxID = 0;
    int m_iMaxWidth = 0, m_iMaxHeight = 0;

    cSprBankAsset(std::string id) { _strName = id; }

    void DeleteIMG(cSprBankAssetIMG *img);

    void AddIMG(cSprBankAssetIMG *img);

    friend class cBankImageSet;
	friend class cSprBankAssetIMG;

public:
    ~cSprBankAsset() override;

    cSprBankAssetIMG *GetIMGByIterator(int it);

    cSprBankAssetIMG *GetIMGByID(int id);

    cSprBankAssetIMG *GetIMGByNoID(int noid);

    int GetMaxIMGID() { return m_iMaxID; };

    int GetMaxIMGWidth() { return m_iMaxWidth; };

    int GetMaxIMGHeight() { return m_iMaxHeight; };

    int GetSpritesCount() { return m_vSprites.size(); };

    const char *GetID() { return _strName.c_str(); };

    int GetSize() { return m_iSize; };

    int GetIndexOf(cSprBankAssetIMG* img) {
        for (int i = 0; i < m_vSprites.size(); i++) { if (img == m_vSprites[i]) return i; }
        return -1;
    };

    std::string GetHash();

    void SortAndFixIterators();

    void UpdateHash() { m_bHashValid = false; }

    void Load() override {}

    void Unload() override {}
};

class cBankImageSet : public cAssetBank<cSprBankAsset> {
private:
    cTextureAtlaser atlaser;
    std::map<std::string, cSprBankAsset *, std::less<>> mapAssets;
    int iRevision = 0;
    std::map<std::pair<std::string, std::string>, bool> mapSameLook; // already compared, until any image changes
    friend class cSprBankAssetIMG;
public:
    explicit cBankImageSet(cDataController *hDC) : cAssetBank<cSprBankAsset>(hDC) {}
    ~cBankImageSet() override;

    cSprBankAsset *GetAssetByID(const char *pszID);

    std::vector<std::string> GetNames() const;

    // Changes whenever an image set appears or goes away.
    int GetRevision() const { return iRevision; }

    // Whether the sets have the same images, as far as people can see. Compares numbers of all and pixels of the first one.
    bool HaveSameLook(const std::string &first, const std::string &second);

    void SortAssets();

    // Game scripts can change the image and add to it; "script" is filled in then.
    hgeSprite *GetObjectSprite(WWD::Object *obj, std::optional<Games::Sprite> *script = nullptr);

    // Null when there is no such image; the first one for an id of -1.
    hgeSprite *GetSprite(const char *asset, int id, const std::string &colors = {});

    hgeSprite *GetSpriteFromAsset(const char *asset, int frame, const std::string &colors = {});

    WWD::Rect GetObjectRenderRect(WWD::Object *obj);

    WWD::Rect GetSpriteRenderRect(hgeSprite *spr);

    static bool canReadExtension(const char* ext);

    void RedrawAssets();

    void BatchProcessStart() override;

    void BatchProcessEnd() override;

    const std::string& GetFolderName() override {
        return Games::GetInfo(hDC->GetGame()).folders.images;
    };

    std::string GetMountPointForFile(std::string strFilePath, std::string strPrefix) override;

    cSprBankAsset *AllocateAssetForMountPoint(cDC_MountEntry mountEntry) override;

    void DeleteAsset(cSprBankAsset *hAsset) override;
};

#endif
