#include "imageSets.h"
#include "../games/editor.h"
#include "tiles.h"
#include "../../shared/commonFunc.h"
#include "../../shared/cProgressInfo.h"
#include "../cObjectUserData.h"
#include "../states/editing_ww.h"
#include "../../shared/HashLib/hashlibpp.h"
#include "../cParallelLoop.h"
#include "../windows/imgsetBrowser.h"

extern structProgressInfo _ghProgressInfo;
extern HGE *hge;

bool cSprBank_SortAssets(cSprBankAsset *a, cSprBankAsset *b) {
    return (std::string(a->GetID()) < std::string(b->GetID()));
}

bool cSprBank_SortAssetImages(cSprBankAssetIMG *a, cSprBankAssetIMG *b) {
    return (a->GetID() < b->GetID());
}

cBankImageSet::~cBankImageSet() {
    // Sprite destructors unregister from the atlas, so destroy them while the
    // derived bank (and its atlas member) is still alive.
    for (auto* asset : m_vAssets) delete asset;
    m_vAssets.clear();
}

cSprBankAsset::~cSprBankAsset() {
    for (auto & m_vSprite : m_vSprites) {
        delete m_vSprite;
    }
}

cSprBankAsset *cBankImageSet::GetAssetByID(const char *pszID) {
    auto it = mapAssets.find(pszID);
    return it == mapAssets.end() ? NULL : it->second;
}

std::vector<std::string> cBankImageSet::GetNames() const {
    std::vector<std::string> names;
    names.reserve(mapAssets.size());
    for (const auto &[name, asset] : mapAssets) names.push_back(name);
    return names;
}

bool cBankImageSet::HaveSameLook(const std::string &first, const std::string &second) {
    const auto key = std::minmax(first, second);
    if (const auto found = mapSameLook.find(key); found != mapSameLook.end()) return found->second;
    auto *a = GetAssetByID(first.c_str()), *b = GetAssetByID(second.c_str());
    bool same = a && b && a->GetSpritesCount() > 0 && a->GetSpritesCount() == b->GetSpritesCount();
    for (int i = 0; same && i < a->GetSpritesCount(); ++i) same = a->GetIMGByIterator(i)->GetID() == b->GetIMGByIterator(i)->GetID();
    same = same && ImageFile::LookAlike(hDC->GetPixels(a->GetIMGByIterator(0)->GetFile()), hDC->GetPixels(b->GetIMGByIterator(0)->GetFile()));
    return mapSameLook[key] = same;
}

bool cSprBankAssetIMG::CreateSprite() {
    ((cBankImageSet *) _hBank)->mapSameLook.clear();
    size_t lp = GetFile().strPath.find_last_of('/');
    _strName = GetFile().strPath.substr((lp == std::string::npos ? 0 : lp + 1));

    if (!hParent || !hParent->GetParent()->IsLoadableImage(GetFile(), &imgInfo, cImageInfo::Full))
        return false;
    imgSprite = new hgeSprite(0, 0, 0, imgInfo.iWidth, imgInfo.iHeight);
    imgSprite->SetHotSpot(-imgInfo.iOffsetX + imgInfo.iWidth / 2, -imgInfo.iOffsetY + imgInfo.iHeight / 2);

	if (imgInfo.iWidth > hIS->m_iMaxWidth) {
		hIS->m_iMaxWidth = imgInfo.iWidth;
	}

	if (imgInfo.iHeight > hIS->m_iMaxHeight) {
		hIS->m_iMaxHeight = imgInfo.iHeight;
	}

    ((cBankImageSet *) _hBank)->atlaser.AddSprite(imgSprite);
    return true;
}

void cSprBankAssetIMG::Load() {
    if (!CreateSprite()) return;
    ((cBankImageSet *) _hBank)->atlaser.Pack();

    RenderToTexture();

    _bLoaded = true;
}

void cSprBankAssetIMG::Unload() {
    ReleaseTeamSprites();
    if (!_bLoaded) return;
    ((cBankImageSet *) _hBank)->atlaser.DeleteSprite(imgSprite);
    delete imgSprite;
    imgSprite = 0;
    _bLoaded = false;
}

cSprBankAssetIMG::cSprBankAssetIMG(cFile file, int it, cBankImageSet *par, cSprBankAsset *is, int id) {
    _bLoaded = false;
    _bForceReload = false;
    hIS = is;
    m_iID = id;
    m_iIT = it;
    imgSprite = 0;
    //imgSprite = new hgeSprite(0, 0, 0, inf.iWidth, inf.iHeight);
    //imgSprite->SetHotSpot(-inf.iOffsetX+inf.iWidth/2, -inf.iOffsetY+inf.iHeight/2);

    SetFile(file);

    _hBank = (cAssetBank<cAsset>*) par;

    //hAtlaser = par->GetTextureAtlaser();
    //hAtlaser->AddSprite(imgSprite);

    //size_t lp = hFile.strPath.find_last_of('/');
    _strName = GetMountPoint();//hFile.strPath.substr((lp==std::string::npos ? 0 : lp+1));
    //GV->Console->Printf("scanned: name %s frame %d", m_szName, m_iID);
}

cSprBankAssetIMG::~cSprBankAssetIMG() {
    cSprBankAssetIMG::Unload();
}

void cSprBankAssetIMG::RenderToTexture() {
    ReleaseTeamSprites();
    if (!imgSprite || imgSprite->GetTexture() == 0) {
        return;
    }

    float x, y, w, h;
    imgSprite->GetTextureRect(&x, &y, &w, &h);
    hParent->GetParent()->RenderImage(GetFile(), imgSprite->GetTexture(), x, y, 2048);
}

void cSprBankAssetIMG::ReleaseTeamSprites() {
    for (auto &[name, team] : teamSprites)
        if (team.texture) hge->Texture_Free(team.texture);
    teamSprites.clear();
}

hgeSprite *cSprBankAssetIMG::GetSprite(const std::string &colors) {
    if (colors.empty() || !imgSprite) return imgSprite;
    if (const auto found = teamSprites.find(colors); found != teamSprites.end())
        return found->second.sprite ? found->second.sprite.get() : imgSprite;

    auto &team = teamSprites[colors]; // stays empty when it can't be made
    auto *controller = hParent->GetParent();
    if (!controller->HasTeamColors(colors)) return imgSprite;
    team.texture = hge->Texture_Create(imgInfo.iWidth, imgInfo.iHeight);
    if (!team.texture) return imgSprite;
    if (!controller->RenderImage(GetFile(), team.texture, 0, 0, hge->Texture_GetWidth(team.texture), colors)) {
        hge->Texture_Free(team.texture);
        team.texture = 0;
        return imgSprite;
    }
    float x, y;
    imgSprite->SetFlip(false, false, true); // the hot spot is turned over with the image
    imgSprite->GetHotSpot(&x, &y);
    team.sprite = std::make_unique<hgeSprite>(team.texture, 0, 0, imgInfo.iWidth, imgInfo.iHeight);
    team.sprite->SetHotSpot(x, y);
    return team.sprite.get();
}

cImagePlace cSprBankAssetIMG::Fit(float size, bool animated) {
    const auto left = [](const cImageInfo &info) { return info.iOffsetX - info.iWidth / 2; }; // from the hot spot
    const auto top = [](const cImageInfo &info) { return info.iOffsetY - info.iHeight / 2; };
    int x1 = left(imgInfo), y1 = top(imgInfo), x2 = x1 + imgInfo.iWidth, y2 = y1 + imgInfo.iHeight;
    if (animated && hIS)
        for (const auto *image : hIS->m_vSprites) {
            if (!image->imgSprite) continue;
            const auto &info = image->imgInfo;
            x1 = std::min(x1, left(info));
            y1 = std::min(y1, top(info));
            x2 = std::max(x2, left(info) + info.iWidth);
            y2 = std::max(y2, top(info) + info.iHeight);
        }
    cImagePlace place;
    const float width = x2 - x1, height = y2 - y1;
    if (width > 0 && height > 0) place.scale = std::min({1.f, size / width, size / height});
    place.left = (size - width * place.scale) / 2 + (left(imgInfo) - x1) * place.scale;
    place.top = (size - height * place.scale) / 2 + (top(imgInfo) - y1) * place.scale;
    return place;
}

void cSprBankAssetIMG::RenderFitted(float x, float y, float size, bool animated) {
    if (!imgSprite) return;
    const auto place = Fit(size, animated);
    float hotX, hotY;
    imgSprite->SetFlip(false, false, true);
    imgSprite->GetHotSpot(&hotX, &hotY);
    imgSprite->RenderEx(x - size / 2 + place.left + hotX * place.scale, y - size / 2 + place.top + hotY * place.scale, 0, place.scale);
}

std::string cSprBankAssetIMG::GetMountPoint() {
    std::string ret("/");
    ret += _hBank->GetFolderName();
    ret += '/';
    ret += hIS->GetID();
    ret += '/';
    ret += std::to_string(m_iID);
    return ret;
}

void cSprBankAsset::AddIMG(cSprBankAssetIMG *img) {
    auto it = m_vSprites.insert(std::ranges::upper_bound(m_vSprites, img, cSprBank_SortAssetImages), img);
    for (; it != m_vSprites.end(); ++it)
        (*it)->m_iIT = it - m_vSprites.begin();
    m_iMaxID = m_vSprites.back()->m_iID;
    UpdateHash();
}

void cSprBankAsset::DeleteIMG(cSprBankAssetIMG *img) {
	bool checkMaxSize = false;
    auto spr = img->GetSprite();
	if (spr && (spr->GetWidth() == m_iMaxWidth || spr->GetHeight() == m_iMaxHeight)) {
		m_iMaxWidth = 0;
		m_iMaxHeight = 0;
		checkMaxSize = true;
	}

	size_t it = -1;
    for (size_t i = 0; i < m_vSprites.size(); i++) {
        if (m_vSprites[i] == img) {
			it = i;
			if (!checkMaxSize) break;
		}
		else if (checkMaxSize) {
			if (spr->GetWidth() > m_iMaxWidth) {
				m_iMaxWidth = spr->GetWidth();
			}

			if (spr->GetHeight() > m_iMaxHeight) {
				m_iMaxHeight = spr->GetHeight();
			}
		}
    }

	if (it != -1) {
		delete m_vSprites[it];
		m_vSprites.erase(m_vSprites.begin() + it);
		SortAndFixIterators();
		UpdateHash();
	}
}

void cSprBankAsset::SortAndFixIterators() {
    m_iMaxID = -1;
    sort(m_vSprites.begin(), m_vSprites.end(), cSprBank_SortAssetImages);
    for (size_t i = 0; i < m_vSprites.size(); i++) {
        m_vSprites[i]->m_iIT = i;
        if (m_vSprites[i]->m_iID > m_iMaxID)
            m_iMaxID = m_vSprites[i]->m_iID;
    }
    UpdateHash();
}

std::string cSprBankAsset::GetHash() {
    if (m_bHashValid) return strHash;
    std::string acchash;
    for (auto & m_vSprite : m_vSprites)
        acchash.append(m_vSprite->GetHash());
    hashwrapper *hasher = new md5wrapper();
    strHash = hasher->getHashFromString(acchash);
    delete hasher;
    m_bHashValid = true;
    return strHash;
}

cSprBankAssetIMG *cSprBankAsset::GetIMGByID(int id) {
    for (auto & m_vSprite : m_vSprites) {
        if (id == m_vSprite->GetID())
            return m_vSprite;
    }
    return 0;
}

cSprBankAssetIMG *cSprBankAsset::GetIMGByIterator(int it) {
    if (it >= m_vSprites.size()) {
        it = m_vSprites.size() - 1;
    }
    return m_vSprites[it];
}

cSprBankAssetIMG *cSprBankAsset::GetIMGByNoID(int noid) {
    for (int i = 0; i < m_vSprites.size(); i++)
        if (m_vSprites[i]->GetID() == noid)
            return m_vSprites[i];
    return m_vSprites[0];
}

hgeSprite *cBankImageSet::GetObjectSprite(WWD::Object *obj, std::optional<Games::Sprite> *script) {
    int i = obj->GetI();
    if (strstr(obj->GetImageSet(), "FONT") != NULL)
        return GetSpriteFromAsset(obj->GetImageSet(), std::max(i, 0));
    else if (GV->editState->hTileset->GetSet(obj->GetImageSet()) != 0) {
        cTile *t = GV->editState->hTileset->GetSet(obj->GetImageSet())->GetTile(i);
        if (!t) return GV->sprSmiley;
        t->GetImage()->SetHotSpot(t->GetImage()->GetWidth() / 2, t->GetImage()->GetHeight() / 2);
        return t->GetImage();
    }

    auto *sprite = GetSpriteFromAsset(obj->GetImageSet(), i);
    auto *game = GV->editState->GetGameScript();
    if (!game || !game->HasSprite(obj->GetLogic(), obj->GetImageSet())) return sprite;
    Games::Context context;
    context.hasImageSet = [this](const std::string &set) { return GetAssetByID(set.c_str()) != nullptr; };
    if (sprite) {
        float x, y;
        sprite->SetFlip(obj->GetFlipX(), obj->GetFlipY(), true);
        sprite->GetHotSpot(&x, &y);
        context.hotX = x - sprite->GetWidth() / 2;
        context.hotY = y - sprite->GetHeight() / 2;
    }
    auto changed = game->GetSprite(Games::ToScriptAsDrawn(*obj), context);
    if (!changed) return sprite;
    sprite = GetSpriteFromAsset(changed->imageSet.c_str(), changed->frame, changed->colors);
    if (script) *script = std::move(changed);
    return sprite;
}

hgeSprite *cBankImageSet::GetSprite(const char *asset, int id, const std::string &colors) {
    auto *set = GetAssetByID(asset);
    if (!set || set->GetSpritesCount() <= 0) return nullptr;
    auto *image = id < 0 ? set->GetIMGByIterator(0) : set->GetIMGByID(id);
    return image ? image->GetSprite(colors) : nullptr;
}

hgeSprite *cBankImageSet::GetSpriteFromAsset(const char *asset, int frame, const std::string &colors) {
    if (GV->bKijan)
        return GV->sprKijan;
    else if (GV->bZax)
        return GV->sprZax;
    else {
        cSprBankAsset *as = GetAssetByID(asset);
        if (as != NULL)
            return as->GetIMGByNoID(frame)->GetSprite(colors);
    }
    return GV->sprSmiley;
}

WWD::Rect cBankImageSet::GetSpriteRenderRect(hgeSprite *spr) {
    WWD::Rect ret;
    float hsx, hsy;
    spr->GetHotSpot(&hsx, &hsy);
    ret.x1 = -hsx;
    ret.y1 = -hsy;
    ret.x2 = spr->GetWidth() - hsx;
    ret.y2 = spr->GetHeight() - hsy;
    return ret;
}

WWD::Rect cBankImageSet::GetObjectRenderRect(WWD::Object *obj) {
    std::optional<Games::Sprite> script;
    hgeSprite *spr = GetObjectSprite(obj, &script);
    WWD::Rect ret;
    if (!spr) spr = GV->sprSmiley;
    spr->SetFlip(obj->GetFlipX(), obj->GetFlipY(), true); // the image could've been last used for another object
    float hsx, hsy;
    spr->GetHotSpot(&hsx, &hsy);
    ret.x2 = spr->GetWidth();
    ret.y2 = spr->GetHeight();
    float sprw = ret.x2 / 2, sprh = ret.y2 / 2;
    hsx -= sprw;
    hsy -= sprh;
    ret.x1 = (obj->GetX() - sprw - hsx);
    ret.y1 = (obj->GetY() - sprh - hsy);
    if (obj->GetFlipX()) ret.x1 += 2 * hsx;
    if (obj->GetFlipY()) ret.y1 += 2 * hsy;

    if (script) {
        const int width = (script->copies - 1) * script->stepX, height = (script->copies - 1) * script->stepY;
        ret.x1 += std::min(0, width) + script->margin.x1;
        ret.y1 += std::min(0, height) + script->margin.y1;
        ret.x2 += std::abs(width) + script->margin.x2 - script->margin.x1;
        ret.y2 += std::abs(height) + script->margin.y2 - script->margin.y1;
        for (const auto &part : script->front) {
            auto *sprite = GetSprite(part.imageSet.c_str(), part.frame, part.colors);
            if (!sprite) continue;
            sprite->SetFlip(false, false, true);
            const auto place = GetSpriteRenderRect(sprite);
            const int left = std::min<int>(ret.x1, obj->GetX() + part.x + place.x1),
                      top = std::min<int>(ret.y1, obj->GetY() + part.y + place.y1);
            ret.x2 = std::max<int>(ret.x1 + ret.x2, obj->GetX() + part.x + place.x2) - left;
            ret.y2 = std::max<int>(ret.y1 + ret.y2, obj->GetY() + part.y + place.y2) - top;
            ret.x1 = left;
            ret.y1 = top;
        }
    }
    return ret;
}

void cBankImageSet::SortAssets() {
    std::ranges::sort(m_vAssets, cSprBank_SortAssets);
}

void cBankImageSet::BatchProcessStart() {
    GV->Console->Printf("Scanning image sets...");
    _ghProgressInfo.iGlobalProgress = 6;
    _ghProgressInfo.strGlobalCaption = "Scanning image sets...";
    _ghProgressInfo.iDetailedProgress = 0;
    _ghProgressInfo.iDetailedEnd = 100000;
}

void cBankImageSet::BatchProcessEnd() {
    cParallelLoop *looper = hDC->GetLooper();
    _ghProgressInfo.strDetailedCaption = "Packing textures...";
    _ghProgressInfo.iDetailedProgress = 50000;
    _ghProgressInfo.iDetailedEnd = 100000;
    if (looper != 0)
        looper->Tick();
    SortAssets();
    int spritec = 0;
    for (auto & m_vAsset : m_vAssets)
        spritec += m_vAsset->m_vSprites.size();
    GV->Console->Printf("%d images in %zu image sets found. Loading...", spritec, m_vAssets.size());

    std::vector<cSprBankAssetIMG *> vToLoad;
    for (auto & m_vAsset : m_vAssets) {
        size_t affected = vToLoad.size();
        for (auto & img : m_vAsset->m_vSprites)
            if (!img->IsLoaded()) vToLoad.push_back(img);
        if (vToLoad.size() != affected)
            m_vAsset->UpdateHash();
    }

    // decoded images are kept in memory until they're rendered, so do it in parts
    const size_t PART_SIZE = 512;
    for (size_t begin = 0; begin < vToLoad.size(); begin += PART_SIZE) {
        const size_t end = std::min(begin + PART_SIZE, vToLoad.size());
        std::vector<cFile> vFiles;
        for (size_t i = begin; i < end; i++)
            vFiles.push_back(vToLoad[i]->GetFile());
        hDC->PrepareImages(vFiles);

        std::vector<bool> vCreated;
        for (size_t i = begin; i < end; i++)
            vCreated.push_back(vToLoad[i]->CreateSprite());
        atlaser.Pack(); // all at once, so that it can sort them

        for (size_t i = begin; i < end; i++) {
            if (!vCreated[i - begin]) continue;
            char buf[256];
            snprintf(buf, sizeof(buf), "Rendering: %s [%d/%d]", vToLoad[i]->hIS->GetID(), int(i), int(vToLoad.size()));
            _ghProgressInfo.strDetailedCaption = buf;
            _ghProgressInfo.iDetailedProgress = 50000 + (float(i) / float(vToLoad.size())) * 50000.0f;
            if (looper) looper->Tick();
            vToLoad[i]->RenderToTexture();
            vToLoad[i]->_bLoaded = true;
        }
        hDC->ReleasePreparedImages();
    }
}

std::string cBankImageSet::GetMountPointForFile(std::string strFilePath, std::string strPrefix) {
    size_t lslash = strFilePath.rfind('/');
    if (lslash == strFilePath.length() - 1)
        return "";
    std::string strSet(strPrefix);
    if (lslash != std::string::npos) {
        strSet.push_back('_');
        strSet.append(strFilePath.c_str(), lslash);
    }
    std::string strFile(lslash == std::string::npos ? strFilePath : strFilePath.c_str() + lslash);
    const char* fileDot = strrchr(strFile.c_str(), '.');
    if (!fileDot || !canReadExtension(fileDot + 1))
        return "";
    std::ranges::transform(strSet, strSet.begin(), ::toupper);
    do {
        const size_t slash = strSet.find('/');
        if (slash == std::string::npos) break;
        strSet[slash] = '_';
    } while (true);

    size_t numpos = strFile.find_first_of("1234567890");
    int tid = 0;
    if (numpos != std::string::npos) {
        while (1) {
            if (numpos >= strFile.length() || strFile[numpos] < 48 || strFile[numpos] > 57) break;
            tid *= 10;
            tid += int(strFile[numpos]) - 48;
            numpos++;
        }
    }

    return "/" + GetFolderName() + '/' + strSet + '/' + std::to_string(tid);
}

cSprBankAsset *cBankImageSet::AllocateAssetForMountPoint(cDC_MountEntry mountEntry) {
    size_t lslash = mountEntry.strMountPoint.rfind('/');
    std::string strID = mountEntry.strMountPoint.substr(8, lslash - 8),
            strFrame = mountEntry.strMountPoint.substr(lslash + 1);
    int iFrame = atoi(strFrame.c_str());

    cSprBankAsset *as = GetAssetByID(strID.c_str());
    if (!as) {
        as = new cSprBankAsset(strID);
        m_vAssets.push_back(as);
        mapAssets[strID] = as;
        ++iRevision;
        mapSameLook.clear();
    }
    cSprBankAssetIMG *img = new cSprBankAssetIMG(mountEntry.vFiles[0], as->m_vSprites.size(), this, as, iFrame);
    as->AddIMG(img);
    return (cSprBankAsset *)img;
}

void cBankImageSet::DeleteAsset(cSprBankAsset *hAsset) {
    std::string strMount = ((cSprBankAssetIMG*)hAsset)->GetMountPoint();
    strMount = strMount.substr(8);
    size_t pos = strMount.find('/');
    if (pos == std::string::npos) return;
    std::string strSet = strMount.substr(0, pos),
            strID = strMount.substr(pos + 1);
    int iID = atoi(strID.c_str());
    cSprBankAsset *set = GetAssetByID(strSet.c_str());
    if (!set) return;
    cSprBankAssetIMG *img = set->GetIMGByID(iID);
    if (!img) return;
    set->DeleteIMG(img);
    if (set->GetSpritesCount() == 0) {
        mapAssets.erase(strSet);
        ++iRevision;
        mapSameLook.clear();
        for (size_t i = 0; i < m_vAssets.size(); i++)
            if (m_vAssets[i] == set) {
                delete m_vAssets[i];
                m_vAssets.erase(m_vAssets.begin() + i);
                break;
            }
    }
    if (GV->editState->hwinImageSetBrowser->GetWindow()->isVisible()) {
        GV->editState->hwinImageSetBrowser->Synchronize();
    }
}

bool cBankImageSet::canReadExtension(const char *ext) {
    if (ext[0] == 'P' || ext[0] == 'p') {
        if ((ext[1] == 'I' || ext[1] == 'i')) {
            return (ext[2] == 'D' || ext[2] == 'd') && ext[3] == 0;
        } else return (ext[1] == 'C' || ext[1] == 'c')
            && (ext[2] == 'X' || ext[2] == 'x')
            && ext[3] == 0;
    } else return ((ext[0] == 'B' || ext[0] == 'b')
               && (ext[1] == 'M' || ext[1] == 'm')
               && (ext[2] == 'P' || ext[2] == 'p')
               && ext[3] == 0);
}

void cBankImageSet::RedrawAssets() {
    for (auto& as : m_vAssets) {
        for (auto& spr : as->m_vSprites) {
            spr->RenderToTexture();
        }
    }
}
