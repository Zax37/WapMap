#include "tiles.h"
#include "../games/editor.h"
#include <algorithm>
#include <array>
#include <sys/stat.h>
#include "../globals.h"
#include "../langID.h"
#include "../../shared/commonFunc.h"
#include "../cParallelLoop.h"
#include "../../shared/cProgressInfo.h"
#include "../../shared/HashLib/hashlibpp.h"
#include "../cBrush.h"
#include "../states/editing_ww.h"
#include "../states/dialog.h"
#include "../version.h"
#include "../windows/tileBrowser.h"

extern structProgressInfo _ghProgressInfo;
extern HGE *hge;

bool cTileBank_SortTilesets(cTileImageSet *a, cTileImageSet *b) {
    return (std::string(a->GetName()) < std::string(b->GetName()));
}

bool cTileBank_SortTiles(cTile *a, cTile *b) {
    return (a->GetID() < b->GetID());
}

cTileImageSet::cTileImageSet(int tileWidth, int tileHeight, const char *pszName) : tileWidth(tileWidth), tileHeight(tileHeight) {
    m_iTileMaxID = -1;
    m_szName = new char[strlen(pszName) + 1];
    strcpy(m_szName, pszName);
    isActionTileset = strcmp(pszName, "ACTION") == 0;
}

void cTilesetTexture::CalculateDimension(int iTileNum, int tileW, int tileH, int &iTexW, int &iTexH) {
    int txw = 512, txh = 512; //SHR::RoundTo2Power(ovtcount/8);
    while (txw * txh < iTileNum * (tileW * tileH)) {
        if (txw < txh) txw += txw;
        else txh += txh;
    }
    txw = SHR::RoundTo2Power(txw);
    txh = SHR::RoundTo2Power(txh);
    iTexW = txw;
    iTexH = txh;
}

cBankTile::~cBankTile() {
    for (auto* asset : m_vAssets) delete asset;
    m_vAssets.clear();
    for (auto* texture : vTexes) delete texture;
}

void cBankTile::BatchProcessStart() {
    GV->Console->Printf("Loading tiles...");
    _ghProgressInfo.iGlobalProgress = 5;
    _ghProgressInfo.strGlobalCaption = "Loading tiles...";
    _ghProgressInfo.iDetailedEnd = 100000;
    bReloadBrushes = false;
}

void cBankTile::BatchProcessEnd() {
    for (auto & m_vhSet : m_vAssets) {
        m_vhSet->Sort();
        if (!m_vhSet->isActionTileset && !hDC->HasPropertiesOfAllTiles(m_vhSet->m_szName))
            continue;
        int tileAttribsCount = hDC->GetTileAttribsCount();
        if (tileAttribsCount <= m_vhSet->m_iTileMaxID)
            hDC->FixTileProperties(m_vhSet->m_iTileMaxID);
    }
    if (bReloadBrushes) {
        ReloadBrushes();
    }

    int toloadc = 0;
    int sets = 0;
    for (auto & m_vhSet : m_vAssets) {
        bool f = false;
        for (int x = 0; x < m_vhSet->GetTilesCount(); x++) {
            cTile *t = m_vhSet->GetTileByIterator(x);
            if (t->NeedReload()) {
                t->Unload();
                t->SetForceReload(false);
            }
            if (!t->IsLoaded()) {
                toloadc++;
                f = true;
            }
        }
        if (f) {
            sets++;
            m_vhSet->UpdateHash();
        }
    }

    GV->Console->Printf("~g~Found %d tiles in %d tile sets.", toloadc, sets);
    if (!m_vAssets.empty()) {
        m_iMaxTileWidth = m_vAssets[0]->tileWidth;
        m_iMaxTileHeight = m_vAssets[0]->tileHeight;
        for (auto & m_vhSet : m_vAssets) {
            m_iMaxTileWidth = std::max(m_vhSet->tileWidth, m_iMaxTileWidth);
            m_iMaxTileHeight = std::max(m_vhSet->tileHeight, m_iMaxTileHeight);
        }
    } else {
        m_iMaxTileWidth = 64;
        m_iMaxTileHeight = 64;
    }
    int texidx = 0;
    if (vTexes.empty() && toloadc) {
        int txw, txh;
        cTilesetTexture::CalculateDimension(toloadc, m_iMaxTileWidth, m_iMaxTileHeight, txw, txh);
        auto ntex = new cTilesetTexture(txw / m_iMaxTileWidth, txh / m_iMaxTileHeight, m_iMaxTileWidth, m_iMaxTileHeight);
        vTexes.push_back(ntex);
        GV->Console->Printf("~w~Registered %dx%d tile texture to store %d tiles.", txw, txh, toloadc);
    }
    if (hDC->GetLooper() != 0)
        hDC->GetLooper()->Tick();

    int caret = 0;
    for (auto & m_vhSet : m_vAssets) {
        for (int y = 0; y < m_vhSet->GetTilesCount(); y++) {
            cTile *tile = m_vhSet->GetTileByIterator(y);
            if (tile->IsLoaded())
                continue;
            _ghProgressInfo.iDetailedProgress = 50000 + 50000 * (float(toloadc - caret) / float(toloadc));
            char buf[256];
            sprintf(buf, "Rendering: %s [#%d]", m_vhSet->GetName(), tile->GetID());
            _ghProgressInfo.strDetailedCaption = buf;
            if (hDC->GetLooper() != 0)
                hDC->GetLooper()->Tick();

            while (vTexes[texidx]->GetFreeSlotsNum() == 0) {
                if (texidx == vTexes.size() - 1) {
                    int txw, txh;
                    cTilesetTexture::CalculateDimension(toloadc - caret, m_vhSet->tileWidth, m_vhSet->tileHeight, txw, txh);
                    auto ntex = new cTilesetTexture(txw / m_vhSet->tileWidth, txh / m_vhSet->tileHeight, m_vhSet->tileWidth, m_vhSet->tileHeight);
                    vTexes.push_back(ntex);
                    GV->Console->Printf("~w~Registered %dx%d tile texture to store %d tiles.", txw, txh,
                                        toloadc - caret);
                }
                texidx++;
            }
            tile->myTexture = vTexes[texidx];
            tile->Load();
            if (hDC->GetLooper() != 0)
                hDC->GetLooper()->Tick();
            caret++;
        }
    }
    hDC->ReleasePreparedImages();
    if (bReloadBrushes) {
        SortTilesets();
    }
}

void cBankTile::SortTilesets() {
    sort(m_vAssets.begin(), m_vAssets.end(), cTileBank_SortTilesets);
}

void cBankTile::DeleteAsset(cTileImageSet *hAsset) {
    std::string strMount = ((cTile*) hAsset)->GetMountPoint();
    strMount = strMount.substr(7);
    size_t pos = strMount.find('/');
    if (pos == std::string::npos) return;
    std::string strTileset = strMount.substr(0, pos),
            strTileID = strMount.substr(pos + 1);
    int iTileID = atoi(strTileID.c_str());
    cTileImageSet *set = GetSet(strTileset.c_str());
    if (!set) return;
    cTile *tile = set->GetTile(iTileID);
    if (!tile) return;
    set->DeleteTile(tile);
    delete tile;
    if (set->GetTilesCount() == 0) {
        for (size_t i = 0; i < m_vAssets.size(); i++)
            if (m_vAssets[i] == set) {
                delete set;
                m_vAssets.erase(m_vAssets.begin() + i);
                break;
            }
    }
    if (GV->editState->hwinTileBrowser->GetWindow()->isVisible()) {
        GV->editState->hwinTileBrowser->Synchronize();
    }
}

void cTileImageSet::AddTile(cTile *t) {
    m_vTiles.push_back(t);
    if (t->GetID() > m_iTileMaxID)
        m_iTileMaxID = t->GetID();
    else
        Sort();
    UpdateHash();
}

void cTileImageSet::DeleteTile(cTile *t) {
    for (size_t i = 0; i < m_vTiles.size(); i++) {
        if (m_vTiles[i] == t) {
            m_vTiles.erase(m_vTiles.begin() + i);
            break;
        }
    }
    if (m_iTileMaxID == t->GetID()) {
        m_iTileMaxID = -1;
        for (auto & m_vTile : m_vTiles)
            if (m_vTile->GetID() > m_iTileMaxID)
                m_iTileMaxID = m_vTile->GetID();
    }
    UpdateHash();
}

void cBankTile::ReloadBrushes() {
    GV->Console->Printf("~w~Reloading brushes...");
    if (m_vAssets.empty())
        return;

    // The same brushes stay in slots when they're still there.
    struct SlotNames {
        std::string choice, brush;
    };
    std::vector<std::array<SlotNames, BRUSH_SLOTS>> slots;
    for (auto & m_vhSet : m_vAssets) {
        auto &names = slots.emplace_back();
        for (int i = 0; i < BRUSH_SLOTS; ++i) {
            const auto name = [&](int brush) {
                return brush >= 0 && brush < m_vhSet->GetBrushesCount() ? m_vhSet->GetBrushByIterator(brush)->GetName() : "";
            };
            names[i] = {name(m_vhSet->m_brushSlots[i].choice), name(m_vhSet->m_brushSlots[i].brush)};
        }
        for (auto *old : m_vhSet->m_vBrushes) delete old;
        m_vhSet->m_vBrushes.clear();
        m_vhSet->m_lastBrushes = {};
        delete m_vhSet->m_hEraser;
        m_vhSet->m_hEraser = NULL;
    }

    const auto &game = Games::GetInfo(hDC->GetGame());
    std::vector<std::string> vszLayers;
    for (auto & m_vhSet : m_vAssets) {
        vszLayers.emplace_back(m_vhSet->m_szName);
    }

    // Brushes of the game come first, all brushes of a level or of a set of tiles are in one file.
    const std::string directory = "games/" + game.directory.filename().string() + "/brushes";
    std::vector<std::string> levels{"level" + std::to_string(hDC->GetBaseLevel())};
    for (const auto &layer : vszLayers) {
        const auto file = Games::GetBrushFile(layer);
        if (!file.empty() && std::find(levels.begin(), levels.end(), file) == levels.end()) levels.push_back(file);
    }
    for (const auto &level : levels) {
        const std::string name = directory + "/" + level + ".lua";
        std::error_code error;
        if (game.directory.empty() || !std::filesystem::exists(name, error)) continue;
        for (int i = 1;; i++) {
            const std::string source = "include('editor')('" + level + "', " + std::to_string(i) + ", "
                                       + std::to_string(hDC->GetGame()) + ", " + std::to_string(hDC->GetBaseLevel()) + ")";
            auto *brush = new cBrush(name.c_str(), hDC, vszLayers, source.c_str(), directory);
            if (brush->GetStatus() == BrushOK) {
                cTileImageSet *set = GetSet(brush->GetLayerName());
                brush->SetOwner(set);
                if (brush->IsEraser() && !set->m_hEraser) set->m_hEraser = brush;
                else set->m_vBrushes.push_back(brush);
                continue;
            }
            // After the last brush the script leaves the game unset.
            const auto status = brush->GetStatus();
            const std::string info = brush->GetErrorInfo() ? brush->GetErrorInfo() : "";
            delete brush;
            if (status == BrushWrongLayer) continue;
            if (status != BrushWrongGame) {
                const std::string text = std::string(GETL(Lang_BrushLuaError)) + "\n" + info;
                if (State::MessageBox(PRODUCT_NAME, text.c_str(), ST_DIALOG_ICON_ERROR, ST_DIALOG_BUT_RETRYSKIP) == RETURN_RETRY) {
                    i--;
                    continue;
                }
                GV->Console->Printf("~r~Error loading brush; skipping~w~ (~y~%s~w~)", name.c_str());
            }
            break;
        }
    }

    const auto files = SHR::ListDirectory("brush");
    if (files.empty()) {
        GV->Console->Printf("~r~No brushes found (unable to access 'brush' directory).");
        return;
    }

    for (const auto &file : files) {
        const char *fileName = file.strName.c_str();
        if (fileName[0] == '.' || file.bDirectory)
            continue;

        struct stat StatBuffer;
        char temp[256];
        sprintf(temp, "brush/%s", fileName);
        stat(temp, &StatBuffer);
        if (!(StatBuffer.st_mode & S_IFDIR)) {
            char *ext = SHR::GetExtension(fileName);
            char *lext = SHR::ToLower(ext);
            delete[] ext;
            if (game.IsBrushFile(file.strName) || !strcmp("wbp", lext)) {
                cBrush *tmp = NULL;
                if (!strcmp("lua", lext))
                    while (true) {
                        tmp = new cBrush(fileName, hDC, vszLayers);
                        if (tmp->GetStatus() == BrushLuaError || tmp->GetStatus() == BrushOtherError) {
                            const std::string desc = std::string(GETL(tmp->GetStatus() == BrushLuaError ? Lang_BrushLuaError
                                                                              : Lang_BrushOtherError)) + '\n' + tmp->GetErrorInfo();
                            delete tmp;
                            int r = State::MessageBox(PRODUCT_NAME, desc.c_str(), ST_DIALOG_ICON_ERROR, ST_DIALOG_BUT_RETRYSKIP);
                            if (r == RETURN_SKIP) {
                                GV->Console->Printf("~r~Error loading brush; skipping~w~ (~y~%s~w~)", fileName);
                                break;
                            } else if (r == RETURN_RETRY) {
                                GV->Console->Printf("~r~Error loading brush; retrying~w~ (~y~%s~w~)", fileName);
                                continue;
                            }
                        } else if (tmp->GetStatus() == BrushOK) {
                            cTileImageSet *set = GetSet(tmp->GetLayerName());
                            tmp->SetOwner(set);
                            set->m_vBrushes.push_back(tmp);
                            break;
                        } else {
                            GV->Console->Printf("~r~Rejected brush ~y~%s~r~.", fileName);
                            delete tmp;
                            break;
                        }
                    }
                else {
                    char tmpch[128];
                    sprintf(tmpch, "brush/%s", fileName);
                    FILE *f = fopen(tmpch, "rb");
                    if (!f) continue;
                    fread(&tmpch, 4, 1, f);
                    if (tmpch[0] != 'W' || tmpch[1] != 'B' || tmpch[2] != 'P' || tmpch[3] != '0') continue;
                    int filesc = 0;
                    fread(&filesc, 4, 1, f);

                    if (filesc == 0) continue;
                    GV->Console->Printf("Parsing ~y~%s ~w~package...", fileName);

                    for (int i = 0; i < filesc; i++) {
                        fread(&tmpch, 64, 1, f);
                        int pos, len;
                        fread(&pos, 4, 1, f);
                        fread(&len, 4, 1, f);
                        int actpos = ftell(f);
                        fseek(f, pos, SEEK_SET);
                        char *buf = new char[len + 1];
                        fread(buf, len, 1, f);
                        fseek(f, actpos, SEEK_SET);
                        buf[len] = '\0';

                        tmp = new cBrush(tmpch, hDC, vszLayers, buf);
                        delete[] buf;
                        if (tmp->GetStatus() == BrushLuaError || tmp->GetStatus() == BrushOtherError) {
                            GV->Console->Printf("~r~Error loading brush; forced skipping~w~ (~y~%s~w~)", tmpch);
                            delete tmp;
                        } else if (tmp->GetStatus() == BrushOK) {
                            cTileImageSet *set = GetSet(tmp->GetLayerName());
                            tmp->SetOwner(set);
                            set->m_vBrushes.push_back(tmp);
                        }
                    }
                    GV->Console->Printf("End of ~y~%s ~w~package.", fileName);

                    fclose(f);
                }
            }
            delete[] lext;
        }
    }
    for (size_t set = 0; set < m_vAssets.size(); ++set) {
        const auto find = [&](const std::string &name) {
            for (int i = 0; !name.empty() && i < m_vAssets[set]->GetBrushesCount(); ++i)
                if (name == m_vAssets[set]->GetBrushByIterator(i)->GetName()) return i;
            return -1;
        };
        for (int i = 0; i < BRUSH_SLOTS; ++i) {
            auto &slot = m_vAssets[set]->m_brushSlots[i];
            slot.brush = find(slots[set][i].brush);
            if (slot.choice < 0) continue;
            const int brush = find(slots[set][i].choice);
            slot.choice = brush >= 0 ? brush : cBrushSlot().choice;
        }
    }
    GV->Console->Printf("~g~Brushes reloaded for ~y~%d ~g~image sets.", int(m_vAssets.size()));
}

void cTileImageSet::Sort() {
    std::sort(m_vTiles.begin(), m_vTiles.end(), cTileBank_SortTiles);
}

cTileImageSet::~cTileImageSet() {
    delete[] m_szName;
    for (auto & m_vTile : m_vTiles)
        delete m_vTile;
    for (auto & m_vBrush : m_vBrushes)
        delete m_vBrush;
    delete m_hEraser;
}

cTile *cBankTile::FindTile(short piID) {
    for (auto & m_vhSet : m_vAssets) {
        cTile *r = m_vhSet->GetTile(piID);
        if (r != NULL)
            return r;
    }
    return NULL;
}

cTile *cTileImageSet::GetTile(short piID) {
    const auto tile = std::lower_bound(m_vTiles.begin(), m_vTiles.end(), piID,
                                       [](cTile* candidate, short id) {
                                           return candidate->GetID() < id;
                                       });
    return tile != m_vTiles.end() && (*tile)->GetID() == piID ? *tile : NULL;
}

cTile *cBankTile::GetTile(const char *pszSet, short piID) {
    if (pszSet == NULL) return NULL;
    for (auto & m_vhSet : m_vAssets) {
        if (!strcmp(pszSet, m_vhSet->m_szName)) {
            return m_vhSet->GetTile(piID);
        }
    }
    return NULL;
}

cTileImageSet *cBankTile::GetSet(const char *pszSet, bool bCaseSensitive) {
    if (pszSet == NULL) return NULL;
    for (auto & m_vhSet : m_vAssets) {
        if (bCaseSensitive ? !strcmp(pszSet, m_vhSet->m_szName) : !SHR::CompareNoCase(pszSet, m_vhSet->m_szName)) {
            return m_vhSet;
        }
    }
    return NULL;
}

cTilesetTexture::cTilesetTexture(int w, int h, int tw, int th) {
    hTex = hge->Texture_Create(w * (tw + 2), h * (th + 2));
    iLastSlotX = iLastSlotY = -1;
    iW = w;
    iH = h;
    iTW = tw;
    iTH = th;
    iUsedSlots = 0;
    hSlots = new hgeSprite *[w * h];
    for (int i = 0; i < w * h; i++)
        hSlots[i] = 0;
    DWORD *tdatatmp = hge->Texture_Lock(hTex, false);
    for (int i = 0; i < (w * tw) * (h * th); i++)
        tdatatmp[i] = 0x00FFFFFF;
    hge->Texture_Unlock(hTex);
}

cTilesetTexture::~cTilesetTexture() {
    delete[] hSlots;
    hge->Texture_Free(hTex);
}

DWORD *cTilesetTexture::GetFreeSlot() {
    if (GetFreeSlotsNum() == 0) return 0;
    int sx = -1, sy = -1;
    bool stop = false;
    for (int y = 0; y < iH; y++) {
        for (int x = 0; x < iW; x++)
            if (hSlots[y * iW + x] == 0) {
                sx = x;
                sy = y;
                stop = true;
                break;
            }
        if (stop) break;
    }
    if (!stop) return 0;
    iLastSlotX = sx;
    iLastSlotY = sy;
    return 0;
}

void cTilesetTexture::SaveLastSlot(hgeSprite *hSpr) {
    if (iLastSlotX != -1 && iLastSlotY != -1) {
        hSlots[iLastSlotX + iLastSlotY * iW] = hSpr;
        hge->Texture_Unlock(hTex);
    }
    iUsedSlots++;
    iLastSlotX = iLastSlotY = -1;
}

void cTilesetTexture::FreeSlot(hgeSprite *hSpr) {
    for (int y = 0; y < iH; y++)
        for (int x = 0; x < iW; x++) {
            if (hSlots[y * iW + x] == hSpr) {
                hSlots[y * iW + x] = 0;
                iUsedSlots--;
                return;
            }
        }
}

int cTilesetTexture::GetRowSpan() {
    return iW * (iTW + 2);
}

int cTilesetTexture::GetFreeSlotsNum() {
    return (iW * iH) - iUsedSlots;
}

cTile::cTile(cImageInfo inf, int id, cTileImageSet *ts, cBankTile *bank) {
    imgInfo = inf;
    iID = id;
    myTexture = 0;
    imgSprite = 0;
    _bLoaded = 0;
    _bForceReload = 0;
    hTS = ts;
    _hBank = (cAssetBank<cAsset>*)bank;
    cFile f;
    f.hFeed = 0;
    SetFile(f);
    _strName = GetMountPoint();
}

cTile::~cTile() {
    cTile::Unload();
}

std::string cTile::GetMountPoint() {
    char tmp[16];
    sprintf(tmp, "%d", iID);
    return std::string("/") + _hBank->GetFolderName() + '/' + hTS->GetName() + "/" + tmp;
}

cTileImageSet *cBankTile::AllocateAssetForMountPoint(cDC_MountEntry mountEntry) {
    cFile f;
    cImageInfo imginf;
    bool bfnd = false;
    for (auto & vFile : mountEntry.vFiles) {
        if (!hDC->IsLoadableImage(vFile, &imginf)) {
            const char *src;
            if (vFile.hFeed == hDC->GetFeed(DB_FEED_REZ))
                src = "REZ";
            else if (vFile.hFeed == hDC->GetFeed(DB_FEED_DISC))
                src = "HDD";
            else if (vFile.hFeed == hDC->GetFeed(DB_FEED_CUSTOM))
                src = "CUS";
            GV->Console->Printf("~r~'~y~[%s]/%s~r~' is not a supported image file.", src,
                                vFile.strPath.c_str());
            continue;
        } else {
            bfnd = true;
            f = vFile;
            break;
        }
    }
    if (!bfnd) return 0;

    size_t lslash = mountEntry.strMountPoint.rfind('/');
    std::string imgset = mountEntry.strMountPoint.substr(7, lslash - 7),
                strid = mountEntry.strMountPoint.substr(lslash + 1);

    int id;
    sscanf(strid.c_str(), "%d", &id);

    std::transform(imgset.begin(), imgset.end(), imgset.begin(), ::toupper);

    cTileImageSet *is = GetSet(imgset.c_str());
    if (!is) {
        is = new cTileImageSet(imginf.iWidth, imginf.iHeight, imgset.c_str());
        AddTileset(is);
        GV->Console->Printf("~g~Registered tileset '~y~%s~g~'.", imgset.c_str());
        bReloadBrushes = true;
    }
    auto *n = new cTile(imginf, id, is, this);
    is->AddTile(n);
    return (cTileImageSet * )n;
}

void cTile::Load() {
    if (!myTexture) return;

    if (!hParent) {
        GV->Console->Printf("~r~Trying to load unregistered asset MP:~y~%s~r~.", GetMountPoint().c_str());
        return;
    }

    cDC_MountEntry* entry = hParent->GetParent()->GetMountEntry(GetMountPoint());
    if (!entry) {
        GV->Console->Print("~r~Entry not found! (cTile::Load)~w~");
        return;
    }

    int iSlotX, iSlotY;
    myTexture->GetFreeSlot();
    myTexture->GetLastSlotPos(iSlotX, iSlotY);

    imgSprite = new hgeSprite(myTexture->GetTexture(), iSlotX * (myTexture->iTW + 2) + 1,
            iSlotY * (myTexture->iTH + 2) + 1, myTexture->iTW, myTexture->iTH);

    for (const auto& file : entry->vFiles) {
        cFeedPicture picture;
        if (file.hFeed->GetPicture(file.strPath.c_str(), picture) &&
            (picture.width != myTexture->iTW || picture.height != myTexture->iTH)) {
            GV->Console->Printf("~r~The tile ~y~%s~r~ has another size than its set.", file.strPath.c_str());
            continue;
        }
        if (file.hFeed != GetFile().hFeed ||
            file.strPath != GetFile().strPath)
            SetFile(file);

        if (hParent->GetParent()->RenderImage(GetFile(), myTexture->GetTexture(),
                iSlotX * (myTexture->iTW + 2) + 1, iSlotY * (myTexture->iTH + 2) + 1,
                                              myTexture->GetRowSpan())) {
            myTexture->SaveLastSlot(imgSprite);
            _bLoaded = true;
            return;
        }
    }
}

void cTile::Unload() {
    if (!_bLoaded)
        return;
    myTexture->FreeSlot(imgSprite);
    delete imgSprite;
    _bLoaded = false;
}

std::string cTileImageSet::GetHash() {
    if (m_bHashValid) return strHash;
    std::string acchash;
    for (auto & m_vTile : m_vTiles)
        acchash.append(m_vTile->GetHash());
    hashwrapper *hasher = new md5wrapper();
    strHash = hasher->getHashFromString(acchash);
    delete hasher;
    m_bHashValid = true;
    return strHash;
}

std::string cBankTile::GetMountPointForFile(std::string strFilePath, std::string strPrefix) {
    size_t cutpos = strFilePath.find('/');
    if (cutpos == std::string::npos || cutpos == strFilePath.length() - 1)
        return "";
    std::string strTileSet = strFilePath.substr(0, cutpos),
            strFileName = strFilePath.substr(cutpos + 1);
    if (hDC->IsOtherLevel(strPrefix)) strTileSet = strPrefix + '_' + strTileSet;

    size_t numpos = strFileName.find_first_of("1234567890");
    if (numpos == std::string::npos) return "";
    int tid = 0;
    while (true) {
        if (numpos >= strFileName.length() || strFileName[numpos] < 48 || strFileName[numpos] > 57) break;
        tid *= 10;
        tid += int(strFileName[numpos]) - 48;
        numpos++;
    }
    char buf[16];
    sprintf(buf, "%d", tid);
    return std::string("/") + GetFolderName() + '/' + strTileSet + "/" + buf;
}

void cBankTile::RedrawAssets() {
    for (auto& as : m_vAssets) {
        for (auto& spr : as->m_vTiles) {
            spr->Reload();
        }
    }
}
