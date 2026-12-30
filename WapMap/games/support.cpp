// What the editor needs to know about whole games: recognizing them, their icons and installations.
#include "editor.h"
#include "../globals.h"
#include "../cObjectUserData.h"
#include "../platform/platform.h"
#include "../../shared/commonFunc.h"
#include "../../shared/fileUtils.h"
#include "../../shared/iconFile.h"
#include "../../shared/jsonMap.h"
#include <algorithm>
#include <array>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <map>
#include <memory>

extern HGE *hge;

namespace {
    struct Icons {
        std::unique_ptr<hgeSprite> normal, big;
        std::vector<std::unique_ptr<hgeSprite>> levels;
    };

    HTEXTURE LoadTexture(const std::filesystem::path &path) {
        std::error_code error;
        if (!std::filesystem::is_regular_file(path, error)) return 0;
        return hge->Texture_Load(Platform::NarrowPath(path).c_str());
    }

    std::unique_ptr<hgeSprite> LoadIconFile(const std::filesystem::path &path, const int size = 16) {
        std::ifstream file(path, std::ios::binary);
        if (!file) return nullptr;
        try {
            const auto pixels = IconFile::Read({std::istreambuf_iterator<char>(file), {}}, size);
            const auto texture = hge->Texture_Create(size, size);
            auto *target = texture ? hge->Texture_Lock(texture, false) : nullptr;
            if (!target) return nullptr;
            const int stride = hge->Texture_GetWidth(texture);
            for (int y = 0; y < size; ++y) std::copy_n(&pixels[y * size], size, target + y * stride);
            hge->Texture_Unlock(texture);
            return std::make_unique<hgeSprite>(texture, 0.f, 0.f, static_cast<float>(size), static_cast<float>(size));
        } catch (const std::exception &) {
            return nullptr;
        }
    }

    // The textures are needed until the editor is closed.
    const Icons &GetIcons(WWD::GAME game) {
        static std::map<WWD::GAME, Icons> all;
        const auto [found, added] = all.try_emplace(game);
        Icons &icons = found->second;
        const auto &info = Games::GetInfo(game);
        if (!added || info.directory.empty()) return icons;
        if (const auto texture = LoadTexture(info.directory / "icon.png"))
            icons.normal = std::make_unique<hgeSprite>(texture, 0.f, 0.f, 16.f, 16.f);
        if (const auto texture = LoadTexture(info.directory / "iconBig.png"))
            icons.big = std::make_unique<hgeSprite>(texture, 0.f, 0.f, 32.f, 32.f);
        if (const auto texture = LoadTexture(info.directory / "levels.png"))
            for (int x = 0; x + 16 <= hge->Texture_GetWidth(texture, true); x += 16)
                icons.levels.push_back(std::make_unique<hgeSprite>(texture, static_cast<float>(x), 0.f, 16.f, 16.f));
        return icons;
    }

    // Icons that come with the maps of a game are kept for its maps that are somewhere else.
    std::filesystem::path KeptIconPath(const Games::Info &info) {
        return Platform::UserFile("gameIcons/" + info.id + ".ico");
    }

    std::string ReadFile(const std::filesystem::path &path) {
        std::ifstream file(path, std::ios::binary);
        return {std::istreambuf_iterator<char>(file), {}};
    }

    std::map<WWD::GAME, Icons> keptIcons;

    void KeepIcon(const WWD::GAME game, const std::filesystem::path &file) {
        const auto path = KeptIconPath(Games::GetInfo(game));
        const auto content = ReadFile(file);
        if (content.empty() || content == ReadFile(path)) return;
        std::error_code error;
        std::filesystem::create_directories(path.parent_path(), error);
        std::ofstream(path, std::ios::binary) << content;
        // One that is already shown may be used by windows, so it's replaced at the next start.
        if (const auto found = keptIcons.find(game); found != keptIcons.end() && !found->second.normal) keptIcons.erase(found);
    }

    const Icons &GetKeptIcons(const WWD::GAME game) {
        const auto [found, added] = keptIcons.try_emplace(game);
        if (const auto &info = Games::GetInfo(game); added && !info.icons.empty()) {
            found->second.normal = LoadIconFile(KeptIconPath(info));
            found->second.big = LoadIconFile(KeptIconPath(info), 32);
        }
        return found->second;
    }

#ifdef _WIN32
    std::string WithoutSlash(std::string path) {
        while (!path.empty() && (path.back() == '/' || path.back() == '\\')) path.pop_back();
        return path;
    }

    std::string ReadInstallKey(const Games::InstallKey &install) {
        std::string result, name = install.key;
        HKEY key;
        if (!install.prefix.empty()) {
            if (RegOpenKey(HKEY_LOCAL_MACHINE, name.c_str(), &key) != ERROR_SUCCESS) return result;
            std::string found;
            char subkey[256];
            for (DWORD i = 0, length = sizeof(subkey);
                 found.empty() && RegEnumKeyEx(key, i, subkey, &length, NULL, NULL, NULL, NULL) == ERROR_SUCCESS;
                 ++i, length = sizeof(subkey))
                if (!strncmp(subkey, install.prefix.c_str(), install.prefix.size())) found = subkey;
            RegCloseKey(key);
            if (found.empty()) return result;
            name += '\\' + found;
        }
        if (!install.subkey.empty()) name += '\\' + install.subkey;
        if (RegOpenKey(HKEY_LOCAL_MACHINE, name.c_str(), &key) != ERROR_SUCCESS) return result;
        char value[MAX_PATH + 1] = "";
        DWORD size = MAX_PATH, type = 0;
        if (RegQueryValueEx(key, install.value.c_str(), NULL, &type, reinterpret_cast<BYTE *>(value), &size) == ERROR_SUCCESS &&
            (type == REG_SZ || type == REG_EXPAND_SZ))
            result = WithoutSlash(value);
        RegCloseKey(key);
        return result;
    }
#endif

    std::string FindInstallation(const Games::Info &info) {
#ifdef _WIN32
        for (const auto &key : info.installKeys)
            if (auto path = ReadInstallKey(key); !path.empty()) return path;
#endif

        std::error_code error;
        const auto directory = Platform::ApplicationDirectory().parent_path(); // it ends with a separator
        if (directory.empty() || info.executable.empty()) return {};
        for (const auto &candidate : {directory, directory.parent_path()})
            if (std::filesystem::is_regular_file(SHR::FindPath(Platform::NarrowPath(candidate / info.executable)), error))
                return Platform::NarrowPath(candidate);
        return {};
    }
}

namespace Games {
    const Info &GetInfo(WWD::GAME game) {
        static const Info unknown = [] {
            Info info;
            info.transparentColor = 0xFF0084; // the usual one
            info.startMarker.imageSet = "_WM_STARTPOS";
            return info;
        }();
        const Game *found = GV->games.FindByWwdGame(game);
        return found ? found->GetInfo() : unknown;
    }

    void Attach(const Registry &registry) {
        WWD::SetGameDetector([&registry](std::string_view tilesPath, std::string_view extension, int &level) {
            const Game *game = extension.empty() ? registry.Detect(tilesPath, level) : registry.DetectByExtension(extension);
            return static_cast<WWD::GAME>(game ? game->GetInfo().wwdGame : 0);
        });
        WWD::SetGameFinder([&registry](std::string_view id) {
            const Game *game = registry.Find(id);
            return static_cast<WWD::GAME>(game ? game->GetInfo().wwdGame : 0);
        });
        WWD::SetObjectProperties([&registry](WWD::GAME id) {
            std::vector<WWD::ObjectProperty> result;
            if (const Game *game = registry.FindByWwdGame(id))
                for (const auto &p : game->GetInfo().properties)
                    result.push_back({p.name, p.fields, p.list, p.reference, p.flagProperty, p.flag, p.types, p.optional, p.numbers, p.text,
                                      p.mirror, p.invert, p.layer, p.layers, p.axis, p.special});
            return result;
        });
        WWD::SetImagePrefix([&registry](WWD::GAME id) {
            const Game *game = registry.FindByWwdGame(id);
            return std::string(game && game->GetInfo().describesAssets ? "GAME_" : "");
        });
        WWD::SetRoomLinks([&registry](WWD::GAME id) {
            WWD::RoomLinks result;
            if (const Game *game = registry.FindByWwdGame(id)) {
                const auto &links = game->GetInfo().roomLinks;
                result = {links.left, links.right, links.up, links.down};
            }
            return result;
        });
        WWD::SetLevelRules([&registry](WWD::GAME id) {
            LevelSets::Rules rules;
            const Game *game = registry.FindByWwdGame(id);
            if (!game) return rules;
            const auto &info = game->GetInfo();
            rules.count = info.levelsCount;
            if (const auto *package = info.GetPackageOfOtherLevels()) rules.prefix = package->mount + '_';
            if (!info.newMap.file.empty())
                rules.readMap = [&info](int level) {
                    std::ifstream file(info.directory / InsertNumber(info.newMap.file, level), std::ios::binary);
                    return std::string(std::istreambuf_iterator<char>(file), {});
                };
            return rules;
        });
    }

    void FindInstallations() {
        bool changed = false;
        for (const auto &game : GV->games.GetGames()) {
            const auto &info = game->GetInfo();
            auto &path = GV->gamePaths[static_cast<WWD::GAME>(info.wwdGame)];
            path = GV->ini->GetValue("Paths", info.name.c_str(), "");
            if (!info.offered || (!path.empty() && SHR::PathExists(path))) continue;
            if (!path.empty()) GV->Console->Printf("~r~Setting's %s path invalid: '~y~%s~r~'!", info.name.c_str(), path.c_str());
            const auto found = FindInstallation(info);
            if (found.empty()) {
                GV->Console->Printf("~r~Unable to find %s installation.~w~", info.name.c_str());
                continue;
            }
            GV->Console->Printf("~g~Found %s in ~y~%s~g~.~w~", info.name.c_str(), found.c_str());
            path = found;
            GV->ini->SetValue("Paths", info.name.c_str(), path.c_str());
            changed = true;
        }
        if (changed) GV->SaveSettings();
    }

    WWD::GAME GetDefaultGame() {
        for (const auto &game : GV->games.GetGames())
            if (game->GetInfo().offered) return static_cast<WWD::GAME>(game->GetInfo().wwdGame);
        return WWD::Game_Unknown;
    }

    WWD::Object *MakeStartMarker(WWD::Parser *map) {
        const auto &marker = GetInfo(map->GetGame()).startMarker;
        auto *object = new WWD::Object();
        object->SetLogic("_WM_STARTPOS");
        object->SetImageSet(marker.imageSet.c_str());
        object->SetParam(WWD::Param_LocationI, marker.frame);
        object->SetParam(WWD::Param_LocationZ, marker.z);
        object->SetParam(WWD::Param_LocationX, map->GetStartX());
        object->SetParam(WWD::Param_LocationY, map->GetStartY());
        if (!GetInfo(map->GetGame()).startLogic.empty()) { // out of sight, an object stands for it
            object->SetParam(WWD::Param_LocationX, -1000000);
            object->SetParam(WWD::Param_LocationY, -1000000);
        }
        object->SetUserData(new cObjUserData(object));
        return object;
    }

    hgeSprite *GetGameIcon(WWD::GAME game, int level) {
        const auto &icons = GetIcons(game);
        if (level > 0 && level <= static_cast<int>(icons.levels.size())) return icons.levels[level - 1].get();
        if (const auto &kept = GetKeptIcons(game); kept.normal) return kept.normal.get();
        return icons.normal ? icons.normal.get() : GV->sprUnknownGame;
    }

    hgeSprite *GetMapIcon(WWD::GAME game, int level, const std::string &map) {
        static std::map<std::pair<WWD::GAME, std::string>, std::unique_ptr<hgeSprite>> all; // by directories of maps
        const auto &files = GetInfo(game).icons;
        if (files.empty() || map.empty()) return GetGameIcon(game, level);
        const auto directory = std::filesystem::path(map).parent_path();
        const auto [found, added] = all.try_emplace({game, Platform::NarrowPath(directory)});
        if (added)
            for (const auto &file : files)
                if ((found->second = LoadIconFile(directory / file))) {
                    KeepIcon(game, directory / file);
                    break;
                }
        return found->second ? found->second.get() : GetGameIcon(game, level);
    }

    hgeSprite *GetBigGameIcon(WWD::GAME game) {
        if (const auto &kept = GetKeptIcons(game); kept.big) return kept.big.get();
        const auto &icons = GetIcons(game);
        return icons.big ? icons.big.get() : GV->sprUnknownGameBig;
    }

    // Kept until the editor is closed, like the other icons.
    hgeSprite *GetToolbarIcon(const std::string &drawing, bool forMenu) {
        static std::map<std::string, std::array<std::unique_ptr<hgeSprite>, 2>> all;
        const auto [found, added] = all.try_emplace(drawing);
        if (added)
            if (const auto texture = LoadTexture(std::u8string(drawing.begin(), drawing.end()))) {
                found->second[0] = std::make_unique<hgeSprite>(texture, 0.f, 0.f, 32.f, 32.f);
                found->second[1] = std::make_unique<hgeSprite>(texture, 32.f, 0.f, 16.f, 16.f);
            }
        return found->second[forMenu].get();
    }

    hgeSprite *GetEditorIcon(const std::string &name) {
        auto *icon = GetToolbarIcon("icons/" + name + ".png", true);
        return icon ? icon : GV->sprIcons16[Icon16_Star];
    }

    hgeSprite *GetFileIcon(const char *path, bool *known) {
        int level = 0;
        WWD::GAME game = WWD::Game_Unknown;
        try {
            game = WWD::GetGameTypeFromFile(path, &level);
        }
        catch (...) {
        }
        if (known) *known = game != WWD::Game_Unknown;
        return GetMapIcon(game, level, path);
    }
}
