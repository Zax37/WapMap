#include "../editing_ww.h"
#include "../../globals.h"
#include "../../../shared/commonFunc.h"
#include "../../langID.h"
#include "../../databanks/imageSets.h"
#include "../../databanks/anims.h"
#include "../../databanks/sounds.h"
#include <algorithm>
#include <cwchar>
#include <iterator>

extern HGE *hge;

namespace State {
    EditingWWlModel::EditingWWlModel(EditingWW *owner, int type) {
        m_hOwn = owner;
        m_iType = type;
    }

    std::string EditingWWlModel::getElementAt(int i) {
        if (m_iType == LMODEL_LAYERS) {
            const auto choices = m_hOwn->GetLayerChoices();
            return i >= 0 && i < static_cast<int>(choices.size()) ? choices[i].label : "---";
        } else if (m_iType == LMODEL_PLANES) {
            if (m_hOwn->hParser != NULL && i >= 0 && i < m_hOwn->hParser->GetPlanesCount())
                return m_hOwn->GetPlaneLabel(i);
            else
                return "---";
        } else if (m_iType == LMODEL_PLANESPROP) {
            if (m_hOwn->hParser == NULL) return "---";
            else if (i >= 0 && i < m_hOwn->hParser->GetPlanesCount())
                return m_hOwn->GetPlaneLabel(i);
            else if (i == m_hOwn->hParser->GetPlanesCount())
                return GETL2S("PlaneProperties", "NewPlane");
            else
                return "---";
        } else if (m_iType == LMODEL_SEARCHTERM) {
            if (i < 0 || i > 4) return "";
            wchar_t tmp[32];
            swprintf(tmp, std::size(tmp), L"Term_%d", i);
            return GETL2SV("ObjectSearch", tmp);
        } else if (m_iType == LMODEL_SCALE) {
            switch (i) {
                case 0:
                    return "25%";
                case 1:
                    return "50%";
                case 2:
                    return "75%";
                case 3:
                    return "100%";
            }
        } else if (m_iType == LMODEL_ASSETS)
            if (m_hOwn->hParser == NULL)
                return "";
            else if (i >= m_hOwn->SprBank->getNumberOfElements())
                return "";
            else
                return m_hOwn->SprBank->GetAssetByIterator(i)->GetID();
        else if (m_iType == LMODEL_ASSETFRAMES) {
            if (m_hOwn->hParser == NULL || m_hOwn->dbAssetsImg->getSelected() == -1) return "";
            std::string ret = m_hOwn->SprBank->GetAssetByIterator(m_hOwn->dbAssetsImg->getSelected())->GetIMGByIterator(
                    i)->GetName();
            return ret;
        } else if (m_iType == LMODEL_ANIMATIONS) {
            if (m_hOwn->hParser == NULL || i < 0 || i >= m_hOwn->hAniBank->getNumberOfElements())
                return "";
            return m_hOwn->hAniBank->GetAssetByIterator(i)->GetName();
        } else if (m_iType == LMODEL_ANIMFRAMES) {
            if (m_hOwn->hParser == NULL || m_hOwn->dbAssetsAni->getSelected() == -1 ||
                m_hOwn->dbAssetsAni->getSelected() >= m_hOwn->hAniBank->getNumberOfElements())
                return "";
            ANI::Animation *ani = m_hOwn->hAniBank->GetAssetByIterator(m_hOwn->dbAssetsAni->getSelected())->GetAni();
            if (i < 0 || i >= ani->GetFramesCount()) return "";
            std::string ret = std::string(GETL2("WinDatabase", Lang_Db_Frame)) + " #" + std::to_string(i + 1);
            if (ani->GetFrame(i)->GetKeyFrameName() != NULL)
                ret += std::string(" (") + ani->GetFrame(i)->GetKeyFrameName() + ")";
            return ret;
        } else if (m_iType == LMODEL_IMAGESETS) {
            if (m_hOwn->hParser == NULL) return "";
            std::string ret = m_hOwn->hParser->GetImageSet(i);
            ret.append(" (");
            ret.append(m_hOwn->hParser->GetImageSetPrefix(i));
            ret.append(")");
            return ret;
        } else if (m_iType == LMODEL_TILETYPE) {
            if (i == 0)
                return GETL(Lang_AttribSingle);
            else
                return GETL(Lang_AttribDouble);
        } else if (m_iType == LMODEL_TILEATRIB) {
            switch (i) {
                case 0:
                    return GETL(Lang_PropClear);
                case 1:
                    return GETL(Lang_PropSolid);
                case 2:
                    return GETL(Lang_PropGround);
                case 3:
                    return GETL(Lang_PropClimb);
                case 4:
                    return GETL(Lang_PropDeath);
                default:
                    return "NULL";
            }
        } else if (m_iType == LMODEL_SOUNDS) {
            if (i == 0)
                return "-----";
            else if (m_hOwn->hSndBank->GetAssetByIterator(i - 1) != NULL)
                return m_hOwn->hSndBank->GetAssetByIterator(i - 1)->GetName();
            else
                return "";
        } else if (m_iType == LMODEL_SOUNDS_CLEAR) {
            if (m_hOwn->hParser == NULL)
                return "";
            else if (m_hOwn->hSndBank->GetAssetByIterator(i) != NULL)
                return m_hOwn->hSndBank->GetAssetByIterator(i)->GetName();
            else
                return "";
        } else if (m_iType == LMODEL_ANIMSPEED) {
            char ret[25];
            sprintf(ret, "%d%%", (i + 1) * 25);
            return ret;
        }
    }

    int EditingWWlModel::getNumberOfElements() {
        if (m_iType == LMODEL_LAYERS)
            return std::max<int>(m_hOwn->GetLayerChoices().size(), 1);
        else if (m_iType == LMODEL_PLANES) {
            if (m_hOwn->hParser != NULL)
                return m_hOwn->hParser->GetPlanesCount();
            else
                return 1;
        } else if (m_iType == LMODEL_SEARCHTERM)
            return 5;
        else if (m_iType == LMODEL_PLANESPROP) {
            if (m_hOwn->hParser != NULL)
                return m_hOwn->hParser->GetPlanesCount() + 1;
            else
                return 1;
        } else if (m_iType == LMODEL_SCALE)
            return 4;
        else if (m_iType == LMODEL_ASSETS) {
            if (m_hOwn->hParser == NULL)
                return 0;
            else
                return m_hOwn->SprBank->getNumberOfElements();
        } else if (m_iType == LMODEL_ASSETFRAMES) {
            if (m_hOwn->hParser == NULL || m_hOwn->dbAssetsImg->getSelected() == -1) return 0;
            int ret = m_hOwn->SprBank->GetAssetByIterator(m_hOwn->dbAssetsImg->getSelected())->GetSpritesCount();
            return ret;
        } else if (m_iType == LMODEL_ANIMATIONS) {
            if (m_hOwn->hParser == NULL) return 0;
            return m_hOwn->hAniBank->getNumberOfElements();
        } else if (m_iType == LMODEL_ANIMFRAMES) {
            if (m_hOwn->hParser == NULL || m_hOwn->dbAssetsAni->getSelected() == -1 ||
                m_hOwn->dbAssetsAni->getSelected() >= m_hOwn->hAniBank->getNumberOfElements())
                return 0;
            return m_hOwn->hAniBank->GetAssetByIterator(m_hOwn->dbAssetsAni->getSelected())->GetAni()->GetFramesCount();
        } else if (m_iType == LMODEL_IMAGESETS) {
            if (m_hOwn->hParser == NULL) return 0;
            if (m_hOwn->hParser->GetImageSet(3)[0] != '\0')
                return 4;
            else if (m_hOwn->hParser->GetImageSet(2)[0] != '\0')
                return 3;
            else if (m_hOwn->hParser->GetImageSet(1)[0] != '\0')
                return 2;
            else if (m_hOwn->hParser->GetImageSet(0)[0] != '\0')
                return 1;
            else
                return 0;
        } else if (m_iType == LMODEL_TILETYPE)
            return 2;
        else if (m_iType == LMODEL_TILEATRIB)
            return 5;
        else if (m_iType == LMODEL_SOUNDS)
            if (m_hOwn->hParser == NULL)
                return 1;
            else
                return m_hOwn->hSndBank->getNumberOfElements() + 1;
        else if (m_iType == LMODEL_SOUNDS_CLEAR)
            if (m_hOwn->hParser == NULL)
                return 1;
            else
                return m_hOwn->hSndBank->getNumberOfElements();
        else if (m_iType == LMODEL_ANIMSPEED)
            return 8;
    }

}
