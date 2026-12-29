#include "palettes.h"
#include "../globals.h"
#include "../states/editing_ww.h"

void cBankPalettes::BatchProcessEnd() {
    bool found = false;
    for (int i = m_vAssets.size() - 1; i >= 0; i--) {
        if (!m_vAssets[i]->_strName.ends_with("MAIN.PAL")) continue;
        auto *package = m_vAssets[i]->GetPackage();
        if (package && package->IsOtherLevel()) {
            package->SetPalette(m_vAssets[i]->GetPalette());
        } else if (!found) {
            hDC->SetPalette(m_vAssets[i]->GetPalette());
            found = true;
        }
    }
}

std::string cBankPalettes::GetMountPointForFile(std::string strFilePath, std::string strPrefix) {
    const char* ext = strFilePath.c_str() + strFilePath.length() - 3;
    if (!(
        (ext[0] == 'p' || ext[0] == 'P')
        && (ext[1] == 'a' || ext[1] == 'A')
        && (ext[2] == 'l' || ext[2] == 'L')
    )) {
        return "";
    }

    return "/" + GetFolderName() + "/" + strPrefix + "/" + strFilePath;
}

cPalette * cBankPalettes::AllocateAssetForMountPoint(cDC_MountEntry mountEntry) {
    unsigned char *data;
    unsigned int len;
    data = mountEntry.vFiles[0].hFeed->GetFileContent(mountEntry.vFiles[0].strPath.c_str(), len);
    if (len != 768) {
        delete[] data;
        return 0;
    }
    auto hPalette = new PID::Palette(data, len);
    auto hcPalette = new cPalette(hPalette, mountEntry.strMountPoint);
    hcPalette->SetFile(mountEntry.vFiles[0]); // tells which level the palette comes from
    m_vAssets.push_back(hcPalette);
    delete[] data;
    return hcPalette;
}

void cBankPalettes::DeleteAsset(cPalette *hPalette) {
    for (size_t i = 0; i < m_vAssets.size(); i++) {
        if (m_vAssets[i] == hPalette) {
            m_vAssets.erase(m_vAssets.begin() + i);
            break;
        }
    }

    if (auto *package = hPalette->GetPackage(); package && package->GetPalette() == hPalette->GetPalette())
        package->SetPalette(nullptr);
    if (hPalette->GetPalette() == hDC->GetPalette()) {
        hDC->SetPalette(m_vAssets.back()->GetPalette());
        BatchProcessEnd();
    }

    delete hPalette;
}

int cBankPalettes::getSelectedPaletteIndex() {
    PID::Palette *palette = hDC->GetPalette();
    for (size_t i = 0; i < m_vAssets.size(); i++) {
        if (m_vAssets[i]->GetPalette() == palette) {
            return i;
        }
    }
    return -1;
}

void cBankPalettes::setSelectedPaletteIndex(int i) {
    PID::Palette *palette = m_vAssets[i]->GetPalette();
    if (hDC->GetPalette() == palette) return;

    hDC->SetPalette(palette);
    imagesBank->RedrawAssets();
    tilesBank->RedrawAssets();
    GV->editState->vPort->MarkToRedraw();
}
