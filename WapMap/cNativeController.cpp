#include "cNativeController.h"

#include <algorithm>
#include <array>
#include <cstdio>
#include <hge.h>
#include "globals.h"
#include "games/editor.h"
#include "platform/platform.h"
#include "../shared/commonFunc.h"
#include "../shared/fileUtils.h"
#include <filesystem>
#include <fstream>
#include <iterator>
#include <optional>
#include <string_view>
#include <utility>

extern HGE *hge;

namespace {
    std::string GetExecutable(WWD::GAME game, const std::string &path) {
        return SHR::FindPath(path + '/' + Games::GetInfo(game).executable);
    }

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
    for (const auto &script : GV->games.GetGames()) {
        const auto &launch = script->GetInfo().launch;
        if (!launch.described) continue;
        const auto id = static_cast<WWD::GAME>(script->GetInfo().wwdGame);
        SetPath(id, GV->gamePaths[id]);
        auto &installation = installations[id];
        const auto read = [&](const std::string &key, const char *fallback) {
            return atoi(GV->ini->GetValue(launch.section.c_str(), key.c_str(), fallback));
        };
        for (const auto &option : launch.options) {
            if (option.kind == Games::LaunchOption::Checkbox) {
                installation.options[option.id] = read(option.key, "0") != 0;
                continue;
            }
            int w = read(option.key + "Width", "-1"), h = read(option.key + "Height", "-1");
            if (w != -1 && h != -1) {
                const auto modes = SHR::GetDisplayModes();
                if (std::none_of(modes.begin(), modes.end(),
                                 [&](const auto &mode) { return mode.iWidth == w && mode.iHeight == h; })) {
                    w = 1024;
                    h = 768;
                }
            }
            SetDisplayResolution(id, w, h);
        }
    }
}

void cNativeController::SaveOptions() {
    for (const auto &[id, installation] : installations) {
        const auto &launch = Games::GetInfo(id).launch;
        const auto write = [&](const std::string &key, int value) {
            GV->ini->SetValue(launch.section.c_str(), key.c_str(), std::to_string(value).c_str());
        };
        for (const auto &option : launch.options) {
            if (option.kind == Games::LaunchOption::Resolution) {
                write(option.key + "Width", installation.width);
                write(option.key + "Height", installation.height);
            } else if (const auto found = installation.options.find(option.id); found != installation.options.end())
                write(option.key, found->second);
        }
    }
}

bool cNativeController::SetPath(WWD::GAME id, const std::string &path) {
    if (!Games::GetInfo(id).launch.described) return false;
    auto &installation = installations[id];
    installation.valid = false;
    installation.path = installation.version = "";
    installation.major = installation.minor = -1;

    const std::string executable = GetExecutable(id, path);
    if (path.empty() || !std::filesystem::is_regular_file(executable)) return false;

    const auto version = ReadFileVersion(executable);
    if (!version) return false;
    installation.major = (*version)[0];
    installation.minor = (*version)[1];
    installation.version = std::to_string((*version)[0]) + '.' + std::to_string((*version)[1]) + '.' + std::to_string((*version)[2]);
    installation.path = path;
    installation.modification = {};
    installation.valid = true;
    return true;
}

bool cNativeController::AreOptionsSupported(WWD::GAME id) {
    const auto &installation = installations[id];
    return installation.valid && Games::GetInfo(id).launch.SupportedBy(installation.major, installation.minor);
}

bool cNativeController::CanStartAnywhere() {
    return Games::GetInfo(game).launch.fromPosition && AreOptionsSupported(game);
}

WWD::GAME cNativeController::GetChangedGame() {
    fExeCheckTimer += hge->Timer_GetDelta();
    if (fExeCheckTimer < 2.5f) return WWD::Game_Unknown;
    fExeCheckTimer = 0;

    for (auto &[id, installation] : installations) {
        if (!installation.valid) continue;
        std::error_code error;
        const auto time = std::filesystem::last_write_time(GetExecutable(id, installation.path), error);
        if (error) continue;
        const auto previous = std::exchange(installation.modification, time);
        if (previous < time || previous == std::filesystem::file_time_type{}) return id;
    }
    return WWD::Game_Unknown;
}

void cNativeController::SetDisplayResolution(WWD::GAME id, int w, int h) {
    installations[id].width = w;
    installations[id].height = h;
}

void cNativeController::GetDisplayResolution(WWD::GAME id, int *w, int *h) {
    *w = installations[id].width;
    *h = installations[id].height;
}

void cNativeController::RunGame(std::string strMap, int iPosX, int iPosY) {
    auto *script = GV->games.FindByWwdGame(game);
    if (!script || script->GetInfo().executable.empty()) return;

    std::vector<std::string> params;
    if (script->GetInfo().launch.described) {
        const auto &installation = installations[game];
        if (!installation.valid) return;
        GV->Console->Printf("Running map '~y~%s~w~'.", strMap.c_str());
        if (AreOptionsSupported(game)) {
            std::map<std::string, Games::Value> options;
            for (const auto &[id, on] : installation.options) options[id] = on;
            if (installation.width != -1 && installation.height != -1) {
                options["width"] = installation.width;
                options["height"] = installation.height;
            }
            if (iPosX != -1 && iPosY != -1) {
                options["x"] = iPosX;
                options["y"] = iPosY;
            }
            params = script->GetLaunchArguments(Platform::GamePath(strMap), options);
        }
        std::string line;
        for (const auto &param : params) (line += line.empty() ? "" : " ") += param;
        GV->Console->Printf("Command line is: '~y~%s~w~'.", line.c_str());
    }

    Platform::RunGame(GetExecutable(game, GV->gamePaths[game]), params);
}

void cNativeController::SyncDocumentSwitched(WWD::Parser* hParser) {
    game = hParser ? hParser->GetGame() : WWD::Game_Unknown;
}
