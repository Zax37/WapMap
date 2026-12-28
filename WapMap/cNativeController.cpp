#include "cNativeController.h"

#include <array>
#include <cstdio>
#include <hge.h>
#include "globals.h"
#include "platform/platform.h"
#include "../shared/fileUtils.h"
#include <filesystem>
#include <fstream>
#include <iterator>
#include <optional>
#include <string_view>

extern HGE *hge;

namespace {
    // The version that Windows shows in the properties of the file, read from its resources.
    std::optional<std::array<int, 3>> ReadFileVersion(const std::string &path) {
        std::ifstream file(path, std::ios::binary);
        const std::string content{std::istreambuf_iterator<char>(file), {}};
        constexpr char header[] = "\xBD\x04\xEF\xFE\0\0\1"; // signature and version of VS_FIXEDFILEINFO
        const size_t position = content.find(std::string_view(header, 8));
        if (position == std::string::npos || position + 16 > content.size()) return {};
        const auto word = [&](size_t offset) {
            return static_cast<unsigned char>(content[position + offset]) |
                   static_cast<unsigned char>(content[position + offset + 1]) << 8;
        };
        return std::array{word(10), word(8), word(14)};
    }
}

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
    const std::string exepath = SHR::FindPath(strPath + "/claw.exe");
    if (strPath.empty() || !std::filesystem::is_regular_file(exepath)) {
        strVersion = "";
        strNativePath = "";
        bValid = 0;
        return 0;
    }

    const auto version = ReadFileVersion(exepath);
    if (!version) {
        strVersion = "";
        strNativePath = "";
        bValid = 0;
        return 0;
    }
    std::copy(version->begin(), version->end(), iVersion);

    strNativePath = strPath;
    char tmp[256];
    sprintf(tmp, "%d.%d.%d", iVersion[0], iVersion[1], iVersion[2]);
    strVersion = tmp;
    bValid = 1;

    ftExeModification = {};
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

    std::error_code ec;
    const auto nTime = std::filesystem::last_write_time(SHR::FindPath(strNativePath + "/claw.exe"), ec);
    if (ec) return 0;
    const bool change = ftExeModification < nTime || ftExeModification == std::filesystem::file_time_type{};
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

    std::string exePath = GV->gamePaths[game];
    switch (game) {
        case WWD::Game_Claw:
            exePath += "/CLAW.EXE";
            break;
        case WWD::Game_GetMedieval:
            exePath += "/MEDIEVAL.EXE";
            break;
        case WWD::Game_Gruntz:
            exePath += "/GRUNTZ.EXE";
            break;
        case WWD::Game_Claw2:
            exePath += "/CLAW2.EXE";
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

    Platform::RunGame(SHR::FindPath(exePath), params);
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
