#include "cNativeController.h"

#include <cstdio>
#include <windows.h>
#include <hge.h>
#include "globals.h"
#include "platform/platform.h"
#include <filesystem>

extern HGE *hge;

cNativeController::cNativeController() {
    bValid = 0;
    iVersion[0] = iVersion[1] = iVersion[2] = -1;
    iDisplayW = iDisplayH = -1;
    bGod = bArmor = bDebug = 0;
    strVersion = "";
}

cNativeController::cNativeController(std::string strPath) {
    SetPath(strPath);
}

cNativeController::~cNativeController() {

}

bool cNativeController::IsValid() {
    return bValid;
}

bool cNativeController::SetPath(std::string strPath) {
    std::string exepath = strPath + "/claw.exe";
    if (strPath.empty() || !std::filesystem::is_regular_file(exepath)) {
        strVersion = "";
        strNativePath = "";
        bValid = 0;
        return 0;
    }

    bool obtained = 0;

    DWORD verHandle = NULL;
    UINT size = 0;
    LPBYTE lpBuffer = NULL;
    DWORD verSize = GetFileVersionInfoSize(exepath.c_str(), &verHandle);
    if (verSize != NULL) {
        LPSTR verData = new char[verSize];
        if (GetFileVersionInfo(exepath.c_str(), verHandle, verSize, verData)) {
            if (VerQueryValue(verData, "\\", (VOID FAR *FAR *) &lpBuffer, &size)) {
                if (size) {
                    VS_FIXEDFILEINFO *verInfo = (VS_FIXEDFILEINFO *) lpBuffer;
                    if (verInfo->dwSignature == 0xfeef04bd) {
                        iVersion[0] = HIWORD(verInfo->dwFileVersionMS);
                        iVersion[1] = LOWORD(verInfo->dwFileVersionMS);
                        iVersion[2] = HIWORD(verInfo->dwFileVersionLS);
                        obtained = 1;
                    }
                }
            }
        }
        delete[] verData;
    }
    if (!obtained) {
        strVersion = "";
        strNativePath = "";
        bValid = 0;
        return 0;
    }

    strNativePath = strPath;
    char tmp[256];
    sprintf(tmp, "%d.%d.%d", iVersion[0], iVersion[1], iVersion[2]);
    strVersion = tmp;
    bValid = 1;

    //WIN32_FILE_ATTRIBUTE_DATA fileAttrData = {0};
    //if( GetFileAttributesEx(exepath.c_str(), GetFileExInfoStandard, &fileAttrData) == 0 ){
    ftExeModification.dwHighDateTime = ftExeModification.dwLowDateTime = 0;
    //}else
    // ftExeModification = fileAttrData.ftLastWriteTime;
    return 1;
}

int cNativeController::GetVersion(int iPart) {
    if (!bValid || iPart < 0 || iPart > 2) return -1;
    return iVersion[iPart];
}

bool cNativeController::IsCrazyHookAvailable() {
    return (bValid && iVersion[0] >= 1 && iVersion[1] >= 4);
}

bool cNativeController::ExecutableChanged() {
    if (!bValid) return 0;
    fExeCheckTimer += hge->Timer_GetDelta();
    if (fExeCheckTimer < 2.5f)
        return 0;
    fExeCheckTimer -= 2.5f;

    FILETIME nTime;

    std::string exepath = strNativePath + "/claw.exe";

    WIN32_FILE_ATTRIBUTE_DATA fileAttrData = {0};
    if (GetFileAttributesEx(exepath.c_str(), GetFileExInfoStandard, &fileAttrData) == 0)
        return 0;
    nTime = fileAttrData.ftLastWriteTime;
    bool change;
    if (ftExeModification.dwHighDateTime == 0 && ftExeModification.dwLowDateTime == 0)
        change = 1;
    else
        change = (CompareFileTime(&ftExeModification, &nTime) == -1);
    ftExeModification = nTime;
    return change;
}

void cNativeController::SetDisplayResolution(int w, int h) {
    iDisplayW = w;
    iDisplayH = h;
}

void cNativeController::SetGodMode(bool b) {
    bGod = b;
}

void cNativeController::SetArmorMode(bool b) {
    bArmor = b;
}

void cNativeController::SetDebugInfo(bool b) {
    bDebug = b;
}

void cNativeController::RunGame(std::string strMap, int iPosX, int iPosY) {
    if (game == WWD::Game_Unknown) return;

    std::filesystem::path exePath = GV->gamePaths[game];
    switch (game) {
        case WWD::Game_Claw:
            exePath /= "CLAW.EXE";
            break;
        case WWD::Game_GetMedieval:
            exePath /= "MEDIEVAL.EXE";
            break;
        case WWD::Game_Gruntz:
            exePath /= "GRUNTZ.EXE";
            break;
        case WWD::Game_Claw2:
            exePath /= "CLAW2.EXE";
            break;
        default:
            return;
    }

    std::vector<std::string> params;

    if (game == WWD::Game_Claw) {
        if (!bValid) return;
        GV->Console->Printf("Running map '~y~%s~w~'.", strMap.c_str());
        if (IsCrazyHookAvailable()) {
            params.push_back("CL:\"" + Platform::GamePath(strMap) + "\"");
            char tmp[64];
            if (iDisplayW != -1 && iDisplayH != -1) {
                sprintf(tmp, "%dx%d", iDisplayW, iDisplayH);
                params.push_back(std::string("RES:\"") + tmp + "\"");
            }
            if (iPosX != -1 && iPosY != -1) {
                sprintf(tmp, "%dx%d", iPosX, iPosY);
                params.push_back(std::string("POS:\"") + tmp + "\"");
                params.push_back("-NOALIGN");
            }
            if (bDebug) params.push_back("-DEBUGINFOS");
            if (bGod) params.push_back("-GOD");
            if (bArmor) params.push_back("-ARMOR");
        }
        std::string strParams;
        for (const auto &param : params)
            (strParams += strParams.empty() ? "" : " ") += param;
        GV->Console->Printf("Command line is: '~y~%s~w~'.", strParams.c_str());
    }

    Platform::RunGame(exePath, params);
}

void cNativeController::GetDisplayResolution(int *w, int *h) {
    *w = iDisplayW;
    *h = iDisplayH;
}

void cNativeController::SyncDocumentSwitched(WWD::Parser* hParser) {
    if (hParser) {
        game = hParser->GetGame();
    } else {
        game = WWD::Game_Unknown;
    }
}
