// Compares the game scripts with what the editor did when support for games was built into it. legacy.txt was printed by
// that code itself (IsEditableObject, CreateObjectWithEasyEdit, LogicInfo and others, taken from commit 9fb9ccf).
#include "game.h"
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <memory>
#include <set>
#include <sstream>

using namespace Games;

namespace {
    int checks = 0, failures = 0;
    std::vector<std::string> messages;

    void Check(bool ok, const std::string &what) {
        ++checks;
        if (ok) return;
        if (++failures <= 40) std::cerr << "FAILED: " << what << '\n';
    }

    template <typename T>
    void Equal(const T &actual, const T &expected, const std::string &what) {
        std::ostringstream text;
        text << what << "\n  expected: " << expected << "\n  actual:   " << actual;
        Check(actual == expected, text.str());
    }

    Context AtLevel(int level) {
        Context context;
        context.level = level;
        return context;
    }

    std::vector<std::string> Split(const std::string &text, char separator) {
        std::vector<std::string> result(1);
        for (char c : text)
            if (c == separator) result.emplace_back();
            else result.back() += c;
        return result;
    }

    // Names used by the old code, where they differ by more than the first letter.
    std::string Id(std::string name) {
        static const std::map<std::string, std::string> names = {
            {"CrumblinPeg", "crumblingPeg"}, {"Catnip", "powerup"}, {"EyeCandy", "decoration"},
            {"Dialog", "soundTrigger"}, {"MapPiece", "levelEnd"}, {"SpringBoard", "springboard"},
            {"ElevPath", "pathElevator"}, {"WallCannon", "cannon"}, {"SpecialPowerup", "powerup"},
            {"Candy", "decoration"}
        };
        if (const auto found = names.find(name); found != names.end()) return found->second;
        if (!name.empty() && name[0] >= 'A' && name[0] <= 'Z') name[0] += 'a' - 'A';
        return name;
    }

    std::string Print(const Object &o) {
        std::ostringstream s;
        const auto rect = [&](const char *name, const Rect &r) {
            s << ' ' << name << ' ' << r.x1 << ' ' << r.y1 << ' ' << r.x2 << ' ' << r.y2;
        };
        s << o.logic << ',' << o.imageSet << ',' << o.anim << " d" << o.drawFlags << " p";
        for (int p : o.params) s << ' ' << p;
        rect("move", o.moveRect);
        rect("attack", o.attackRect);
        rect("user", o.userRects[0]);
        s << " u0 " << o.userValues[0];
        return s.str();
    }

    std::string Join(const std::vector<std::string> &parts, size_t first) {
        std::string result;
        for (size_t i = first; i < parts.size(); ++i) result += (i > first ? " " : "") + parts[i];
        return result;
    }

    void Legacy(const Registry &games, const char *file) {
        std::ifstream stream(file);
        Check(stream.is_open(), "legacy.txt opens");
        Game &claw = *games.Find("claw");
        std::string line;
        std::map<std::pair<std::string, std::string>, std::string> plain; // by game and logic
        std::map<std::string, std::string> special;
        std::map<std::string, int> kinds;

        const auto describe = [&](const std::string &game, const std::string &logic, const std::string &imageSet) {
            const ObjectType *type = games.FindByWwdGame(std::stoi(game))->GetType(logic, imageSet);
            std::string text = type && !type->editor.empty() ? type->editor : "-";
            if (type) for (const char *trait : {"boss", "enemy", "treasure", "soundTrigger", "levelEnd", "checkpoint",
                                                "warp", "container"})
                if (type->Is(trait)) text += std::string(" ") + trait;
            return text;
        };

        while (std::getline(stream, line)) {
            const auto p = Split(line, ' ');
            ++kinds[p[0]];
            if (p[0] == "TYPE") {
                const auto names = Split(p[2], ',');
                // These are also enemies in Get Medieval, which has its own window for them now.
                if ((names[0] == "Rat" || names[0] == "RobberThief") && games.FindByWwdGame(std::stoi(p[1])) == games.Find("getmedieval")) continue;
                // Gruntz has its own windows for these too.
                if (games.FindByWwdGame(std::stoi(p[1])) == games.Find("gruntz") &&
                    std::set<std::string>{"EyeCandy", "EyeCandyAni", "BehindCandy", "BehindCandyAni", "FrontCandy", "FrontCandyAni",
                                          "DoNothing", "GlobalAmbientSound"}.count(names[0])) continue;
                auto expected = p;
                expected[3] = Id(expected[3]);
                if (names[1].empty()) plain[{p[1], names[0]}] = Join(expected, 3);
                else special[p[1] + ' ' + p[2]] = Join(expected, 3);
            } else if (p[0] == "TOOLBAR") {
                std::string expected, actual;
                for (size_t i = 3; i < p.size(); ++i) {
                    if (p[i] == "SearchObject" || p[i] == "NewObjEmpty") continue; // the editor's own buttons
                    if (p[i] == "|") {
                        if (i > 4 && expected.size()) expected += "| ";
                    } else expected += Id(p[i]) + ' ';
                }
                if (games.FindByWwdGame(std::stoi(p[1])) == games.Find("gruntz") ||
                    games.FindByWwdGame(std::stoi(p[1])) == games.Find("getmedieval")) continue; // has its own buttons now
                for (const auto &item : games.FindByWwdGame(std::stoi(p[1]))->GetToolbar(AtLevel(std::stoi(p[2]))))
                    actual += (item.startsGroup && !actual.empty() ? "| " : "") + item.id + ' ';
                Equal(actual, expected, "toolbar " + p[1] + ' ' + p[2]);
            } else if (p[0] == "ITEM") {
                bool found = false;
                for (int level = 1; level <= 14 && !found; ++level)
                    for (const auto &item : claw.GetToolbar(AtLevel(level))) {
                        if (item.id != Id(p[1])) continue;
                        Equal(item.icon + ' ' + item.menuIcon + ' ' + item.caption + ' ' + item.tooltip, Join(p, 2), line);
                        found = true;
                    }
                Check(found, line);
            } else if (p[0] == "CREATE") {
                const auto position = Split(p[3], ',');
                Context context;
                context.level = std::stoi(p[1]);
                context.x = std::stoi(position[0]);
                context.y = std::stoi(position[1]);
                context.planeWidth = 6400;
                context.planeHeight = 3200;
                const auto created = claw.CreateObject(Id(p[2]), context);
                Check(created.has_value(), line);
                if (!created) continue;
                auto expected = p;
                expected.erase(expected.begin() + 6);
                Equal(Print(created->object), Join(expected, 4), "create " + p[2] + " on level " + p[1]);
                Equal(created->openEditor, p[6] == "e1", "editor of " + p[2]);
            } else if (p[0] == "ENEMIES") {
                const auto actual = claw.Evaluate("local s = '' for _, e in ipairs(levelInfo(" + p[1] +
                    ").enemies) do s = s .. ' ' .. e[1] .. ',' .. e[2] end return s");
                Equal(actual.value_or("error"), ' ' + Join(p, 2), "enemies on level " + p[1]);
            } else if (p[0] == "ELEVATOR") {
                Equal(claw.Evaluate("return levelInfo(" + p[1] + ").elevator").value_or("error"), p[2], line);
            } else if (p[0] == "INVENTORY") {
                std::string actual;
                for (const auto &item : claw.GetItems(std::stoi(p[1])))
                    actual += (actual.empty() ? "" : " ") + std::to_string(item.id) + ',' + item.imageSet;
                Equal(actual, Join(p, 2), "items on level " + p[1]);
            } else if (p[0] == "CONTENTS") {
                Object o;
                o.logic = p[1];
                o.params[ParamPowerup] = std::stoi(p[2]);
                const auto r = Split(p[3], ',');
                for (int i = 0; i < 2; ++i)
                    o.userRects[i] = {std::stoi(r[i * 4]), std::stoi(r[i * 4 + 1]), std::stoi(r[i * 4 + 2]), std::stoi(r[i * 4 + 3])};
                o.userValues[0] = std::stoi(p[4]);
                std::string actual;
                for (int id : claw.GetContents(o).items) actual += (actual.empty() ? "" : " ") + std::to_string(id);
                Equal(actual, Join(p, 5), line);
            } else if (p[0] == "SPRITE") {
                Object o;
                const auto names = Split(p[1], ',');
                o.logic = names[0];
                o.imageSet = names[1];
                o.params[ParamI] = 7;
                o.params[ParamSmarts] = std::stoi(p[2]);
                o.userValues[0] = std::stoi(p[3]);
                const auto sprite = claw.GetSprite(o).value_or(Sprite{o.imageSet, 7});
                Equal(sprite.imageSet + '#' + std::to_string(sprite.frame), p[4], line);
            }
        }
        for (const auto &[key, expected] : plain)
            for (const char *imageSet : {"", "GAME_WARP", "GAME_VERTWARP", "GAME_BOSSWARP", "GAME_CATNIPS_NIP1",
                                         "GAME_CATNIPS_NIP2", "GAME_DYNAMITE", "LEVEL_ROPE", "GAME_MAPPIECE", "LEVEL_GEM"}) {
                const auto name = key.first + ' ' + key.second + ',' + imageSet;
                const auto found = special.find(name);
                Equal(describe(key.first, key.second, imageSet), found == special.end() ? expected : found->second, name);
            }
        for (const char *kind : {"TYPE", "TOOLBAR", "ITEM", "CREATE", "ENEMIES", "ELEVATOR", "INVENTORY", "CONTENTS", "SPRITE"})
            Check(kinds[kind] > 0, std::string("legacy.txt has ") + kind);
    }

    void Manifests(const Registry &games) {
        Equal(games.GetGames().size(), size_t(7), "games found");
        std::string order;
        for (const auto &game : games.GetGames()) order += game->GetInfo().name + ", ";
        Equal(order, std::string("Claw, Get Medieval, Gruntz, Claw 2, Gex, Lomax, MicroMan, "), "order of games");

        int level = 0;
        Equal(games.Detect("LEVEL12_TILES", level), games.Find("claw"), "Claw's tiles path");
        Equal(level, 12, "level number");
        Equal(games.Detect("\\AREA2\\TILEZ", level), games.Find("gruntz"), "Gruntz's tiles path");
        Equal(level, 2, "area number");
        Equal(games.Detect("DUNGEON1", level), games.Find("getmedieval"), "Get Medieval's tiles path");
        for (const char *path : {"", "LEVEL", "LEVELX_TILES", "SOMETHING1", "X"})
            Check(!games.Detect(path, level), std::string("unknown tiles path ") + path);

        const Info &claw = games.Find("claw")->GetInfo(), &gruntz = games.Find("gruntz")->GetInfo();
        Equal(claw.packages.size(), size_t(4), "Claw's packages");
        Equal(claw.packages[2].source, std::string("LEVEL%d"), "level package");
        Check(claw.GetPackageOfOtherLevels() == &claw.packages[3] && !gruntz.GetPackageOfOtherLevels(), "package of other levels");
        Equal(claw.transparentIndex, 0, "Claw's transparent color index");
        Check(!claw.transparentColor, "Claw has no transparent color");
        Check(gruntz.transparentIndex == -1 && gruntz.transparentColor == 0xFF0084u, "Gruntz's transparent color");
        Equal(claw.logics.size(), size_t(212), "suggested logics");
        const Info &claw2 = games.Find("claw2")->GetInfo();
        Check(claw2.extension == "wmd" && claw2.levelPrefix.empty() && claw2.packages.size() == 4, "Claw 2 inherits from Claw");
        Check(claw.executable == "CLAW.EXE" && claw2.executable == "CLAW2.EXE", "inheriting doesn't change the base");

        Game &game = *games.Find("claw");
        Equal(Join(game.GetLaunchArguments("C:\\a b.wwd", {}), 0), std::string("CL:\"C:\\a b.wwd\""), "default arguments");
        Equal(Join(game.GetLaunchArguments("C:\\a b.wwd", {{"width", 800}, {"height", 600}, {"x", 10}, {"y", 20},
                                                          {"godMode", true}, {"armor", false}}), 0),
              std::string("CL:\"C:\\a b.wwd\" RES:\"800x600\" POS:\"10x20\" -NOALIGN -GOD"), "CrazyHook's arguments");
        const Launch &launch = claw.launch;
        Check(launch.described && !launch.SupportedBy(1, 3) && launch.SupportedBy(1, 4) && launch.SupportedBy(2, 0),
              "versions with CrazyHook");
        Check(launch.section == "CrazyHook" && launch.options.size() == 4 && launch.fromPosition &&
              launch.options[0].kind == LaunchOption::Resolution && launch.options[1].key == "DebugInfo", "launch options");
        Check(!claw2.launch.described && !gruntz.launch.described, "other games have no launch options");
        Check(games.Find("gruntz")->GetLaunchArguments("a.wwd", {}).empty(), "other games get no arguments");

        const Info &medieval = games.Find("getmedieval")->GetInfo();
        Check(claw.offered && medieval.offered && gruntz.offered && !claw2.offered, "offered games");
        Equal(claw.GetLevelName(12), std::string("NewMap.Claw_12"), "names of Claw's levels");
        Equal(medieval.GetLevelName(3), std::string("{NewMap.Area} 3"), "names of Get Medieval's levels");
        Check(claw.newMap.extraPlanes && gruntz.newMap.file.empty(), "templates of new maps");
        const auto shows = [](const std::optional<std::vector<std::string>> &fields, const std::string &field) {
            return !fields || std::find(fields->begin(), fields->end(), field) != fields->end();
        };
        Check(shows(claw.mapFields, "useZ") && !shows(claw.mapFields, "rezPath") && !claw.planeFields, "properties of Claw's maps");
        Check(shows(claw2.mapFields, "useZ") && !shows(claw2.mapFields, "rezPath"), "properties of Claw 2's maps");
        Check(shows(gruntz.planeFields, "movement") && !shows(gruntz.planeFields, "tileSize"), "properties of Gruntz's planes");
        const Info &lomax = games.Find("lomax")->GetInfo(), &microman = games.Find("microman")->GetInfo();
        Check(shows(lomax.planeFields, "size") && !shows(lomax.planeFields, "wrap") && !shows(lomax.mapFields, "name"), "properties of Lomax's maps");
        Check(microman.planeFields && microman.planeFields->empty() && shows(microman.mapFields, "name"), "no properties of MicroMan's planes");
        for (int level = 1; level <= claw.levelsCount; ++level)
            Check(std::filesystem::is_regular_file(claw.directory / InsertNumber(claw.newMap.file, level)),
                  "template of level " + std::to_string(level));
        for (const auto &one : games.GetGames())
            for (const char *file : {"icon.png", "iconBig.png"})
                Check(std::filesystem::is_regular_file(one->GetInfo().directory / file), one->GetInfo().id + "/" + file);
        Check(claw.folders.images == "IMAGES" && gruntz.folders.images == "IMAGEZ" && gruntz.folders.logics == "LOGICZ" &&
              medieval.folders.anims == "ANIS", "folders");
        Check(claw.packages[2].describesAssets && !claw.packages[0].describesAssets && !gruntz.packages[2].describesAssets,
              "packages described by the custom directory");
        Check(claw.treasures.size() == 10 && claw.treasures[9].value == 25000 && claw2.treasures.size() == 10 &&
              gruntz.treasures.empty(), "treasures");
        Check(claw.installKeys.size() == 1 && claw.installKeys[0].value == "InstallPath" && claw2.installKeys.empty(),
              "registry keys");

        const auto moved = [&](Game &owner, const char *logic) {
            Object object;
            object.logic = logic;
            const auto area = owner.GetMovedArea(object);
            return std::pair(area.mode, area.attackRect);
        };
        Check(moved(game, "Elevator") == std::pair(MovedArea::Always, false), "elevators take their range along");
        Check(moved(game, "SlidingElevator") == std::pair(MovedArea::WithOthers, false), "sliding elevators don't ask");
        Check(moved(game, "Shake") == std::pair(MovedArea::Ask, true), "shaking ground asks about its area");
        Check(moved(game, "Officer") == std::pair(MovedArea::Ask, false), "enemies ask about their range");
        Check(moved(*games.Find("gruntz"), "Grunt") == std::pair(MovedArea::WithOthers, false), "other games don't ask");
    }

    std::string Fields(const Form &form) {
        std::string result;
        for (const auto &field : form.GetFields()) result += (field.id.empty() ? "-" : field.id) + ' ';
        return result;
    }

    Value Get(const Form &form, const std::string &id) {
        for (const auto &field : form.GetFields()) if (field.id == id) return field.value;
        return {};
    }

    // Saving an object right after opening its window can't change it, whatever it has.
    void Unchanged(Game &game, const std::vector<std::pair<std::string, std::string>> &kinds) {
        unsigned seed = 1;
        const auto random = [&seed](unsigned count) { return static_cast<int>((seed = seed * 1103515245 + 12345) / 65536 % count); };
        for (const auto &[logic, imageSet] : kinds) {
            bool same = true;
            for (int i = 0; i < 400 && same; ++i) {
                Object object;
                object.logic = logic;
                object.imageSet = imageSet;
                object.name = random(2) ? "Orc" : "Unknown";
                const int limit = i % 4 == 0 ? 1 : i % 4 == 1 ? 8 : i % 4 == 2 ? 110 : 40000;
                for (auto &value : object.params) value = random(limit);
                object.moveRect = {random(limit), random(limit), random(limit), random(limit)};
                object.userRects[0] = {random(3), random(3), random(3), random(3)};
                if (i % 4 == 0) object.userRects[0] = {};
                if (i % 4 < 2) object.params[ParamX] = 50; // a teleporter to itself would count as a new one
                const auto form = game.OpenEditor(object, Context());
                same = form && form->Save();
                if (!same) break;
                const Object &saved = form->GetObject();
                same = saved.logic == object.logic && saved.imageSet == object.imageSet && saved.name == object.name &&
                    saved.params == object.params && saved.moveRect == object.moveRect && saved.userRects[0] == object.userRects[0];
            }
            Check(same, "saving " + logic + " " + imageSet + " without changes keeps it as it was");
        }
    }

    const Field *FindField(const Form &form, const std::string &id) {
        for (const auto &field : form.GetFields()) if (field.id == id) return &field;
        return nullptr;
    }

    // Lets scripts and links find these objects.
    void Among(Context &context, std::vector<Object> objects) {
        const auto all = std::make_shared<const std::vector<Object>>(std::move(objects));
        context.find = [all](const std::function<bool(const std::string &, const std::string &)> &accepts) {
            std::vector<Object> result;
            for (const auto &object : *all) if (accepts(object.logic, object.imageSet)) result.push_back(object);
            return result;
        };
        context.object = [all](int id) -> std::optional<Object> {
            for (const auto &object : *all) if (object.params[ParamID] == id) return object;
            return {};
        };
    }

    // What the game puts in place of markers.
    void GruntzLooks(Game &gruntz) {
        Check(gruntz.GetInfo().teamColors.folder == "GRUNTZ/PALETTEZ" && gruntz.GetInfo().teamColors.from.size() == 2, "colors of teams");
        Context context;
        context.hasImageSet = [](const std::string &set) { return set != "GRUNTZ_SCROLLGRUNT_SOUTH_IDLE" && set != "GRUNTZ_SCROLLGRUNT_SOUTH"; };
        Object grunt;
        grunt.logic = "GruntStartingPoint";
        grunt.imageSet = "GAME_WAPWORLDONLY_TRIGGER";
        grunt.params[ParamX] = 32 * 3 + 16;
        grunt.params[ParamY] = 32 * 5 + 10;
        grunt.params[ParamPowerup] = 4;
        auto sprite = gruntz.GetSprite(grunt, context);
        Check(sprite && sprite->imageSet == "GRUNTZ_CLUBGRUNT_SOUTH_IDLE" && sprite->colors == "ORANGE" && sprite->front.empty() &&
              sprite->x == 0 && sprite->y == 6, "the player's grunt with a tool");
        grunt.params[ParamSmarts] = 1;
        grunt.params[ParamPoints] = 14;
        grunt.params[ParamDamage] = 23;
        sprite = gruntz.GetSprite(grunt, context);
        Check(sprite && sprite->colors == "WHITE" && sprite->front.size() == 1 && sprite->front[0].imageSet == "GAME_INGAMEICONZ_TOYZ_BABYWALKERZ" &&
              sprite->front[0].y == -26, "an enemy with a toy");
        grunt.params[ParamPoints] = 7;
        sprite = gruntz.GetSprite(grunt, context);
        Check(sprite && sprite->imageSet == "GRUNTZ_BOMBGRUNT_SOUTH_IDLE" && sprite->colors == "RED", "bombers always have a bomb");
        grunt.params[ParamPowerup] = 999;
        grunt.params[ParamPoints] = 0;
        sprite = gruntz.GetSprite(grunt, context);
        Check(sprite && sprite->imageSet == "GRUNTZ_NORMALGRUNT_SOUTH_IDLE" && sprite->colors == "GREEN", "a grunt with an unknown tool");
        Check(!gruntz.GetSprite(grunt, {}), "no images of grunts");

        Object fort;
        fort.logic = "ExitTrigger";
        fort.imageSet = "LEVEL_FORT";
        sprite = gruntz.GetSprite(fort, context);
        Check(sprite && sprite->imageSet == "LEVEL_FORT" && sprite->front.size() == 1 && sprite->front[0].colors == "ORANGE" &&
              sprite->front[0].imageSet == "GRUNTZ_WARLORDZ_KING_IDLE", "the king on a fort");
        fort.params[ParamSmarts] = 3;
        sprite = gruntz.GetSprite(fort, context);
        Check(sprite && sprite->front[0].imageSet == "GRUNTZ_WARLORDZ_VIKING_IDLE" && sprite->front[0].colors == "RED", "another leader");
        fort.params[ParamSmarts] = 4;
        Check(!gruntz.GetSprite(fort, context), "no such team");

        Object trigger, button;
        trigger.logic = "TileTrigger";
        trigger.params[ParamID] = 20;
        trigger.params[ParamX] = 500;
        trigger.moveRect = {7, 8, 0, 9};
        button.logic = "TileTriggerSwitch";
        button.params[ParamID] = 7;
        button.params[ParamX] = 100;
        Object thing; // the same id in a kind of object that has nothing to do with switches
        thing.logic = "InGameText";
        thing.params[ParamID] = 21;
        thing.moveRect = {7, 0, 0, 0};
        Among(context, {trigger, button, thing});
        for (const auto *object : {&trigger, &button}) {
            const auto links = gruntz.GetLinkArrows(*object, context);
            Check(links.size() == 1 && links[0].kind == DrawCommand::Arrow && links[0].rect.x1 == 100 && links[0].rect.x2 == 500,
                  object->logic + ": what works with it");
        }
        Check(gruntz.GetLinkArrows(thing, context).empty() && gruntz.GetOverlay(trigger, context).empty(), "other objects have no links");
        button.params[ParamID] = 9;
        Check(gruntz.GetLinkArrows(button, context).empty(), "the list of switches ends with the first zero");

        Object ufo;
        ufo.logic = "UFO";
        ufo.params[ParamX] = 40;
        ufo.params[ParamY] = 50;
        ufo.moveRect = {1, 1, 4, 1};
        ufo.hitRect = {4, 6, 0, 0};
        ufo.attackRect = {9, 9, 9, 9};
        const auto way = gruntz.GetOverlay(ufo, context);
        Check(way.size() == 5 && way[2].rect.x1 == 144 && way[2].rect.y1 == 208 && way[2].rect.x2 == 48 && way[2].rect.y2 == 48, "the way goes round");
        Check(way[4].imageSet == "LEVEL_SPOTLIGHT" && way[4].rect.x1 == 104, "lights");
    }

    // Gruntz's objects that aren't grunts or items.
    void GruntzWindows(Game &gruntz) {
        Context context;
        context.level = 1;
        int attribute = 0;
        context.tile = [&](int x, int y) { return x == 112 && y == 80 ? std::optional(Tile{5, attribute}) : std::nullopt; };
        const auto make = [&](const char *logic, int id) {
            Object object;
            object.logic = logic;
            object.imageSet = "GAME_X";
            object.params[ParamID] = id;
            object.params[ParamX] = 112;
            object.params[ParamY] = 80;
            return object;
        };

        // Linking from both sides.
        Object trigger = make("TileTrigger", 20), full = make("TileTrigger", 21), secret = make("TileSecretTrigger", 22);
        const Object button = make("TileTriggerSwitch", 7), other = make("TileTriggerSwitch", 8), text = make("InGameText", 9);
        trigger.moveRect.x1 = 7;
        for (auto *rect : {&full.moveRect, &full.hitRect, &full.attackRect, &full.clipRect, &full.userRects[0], &full.userRects[1]})
            *rect = {101, 102, 103, 104};
        full.userRects[1] = {105, 106, 107, 108};
        full.hitRect = {109, 110, 111, 112};
        full.attackRect = {113, 114, 115, 116};
        full.clipRect = {117, 118, 119, 120};
        full.userRects[0] = {121, 122, 123, 124};
        Among(context, {trigger, full, secret, button, other, text});
        auto form = gruntz.OpenEditor(trigger, context);
        const auto *field = form ? FindField(*form, "switches") : nullptr;
        if (!field) return Check(false, "links of a trigger");
        Check(field->kind == Field::Links && field->max == 24 && field->value == Value(std::vector<int>{7}) && !field->label.empty(), "links of a trigger");
        Check(form->CanLink(*field, button) && form->CanLink(*field, other) && !form->CanLink(*field, text) && !form->CanLink(*field, trigger) &&
              !form->CanLink(*field, secret), "only switches can be linked with a trigger");
        Check(form->Set("switches", Value(std::vector<int>{7, 8})) && form->GetLinkArrows().size() == 2 && form->Save() &&
              form->GetObject().moveRect == Rect{7, 8, 0, 0} && form->GetLinkChanges().empty(), "a trigger with another switch");
        Check(form->Set("switches", Value(std::vector<int>{8})) && form->GetObject().moveRect == Rect{8, 0, 0, 0}, "the list has no gaps");
        Check(!form->Set("switches", Value(std::vector<int>{20})), "a trigger can't be linked with itself");

        form = gruntz.OpenEditor(button, context);
        field = form ? FindField(*form, "switchesBy") : nullptr;
        if (!field) return Check(false, "links of a switch");
        Check(field->incoming && field->value == Value(std::vector<int>{20}), "links of a switch");
        Check(form->CanLink(*field, secret) && form->CanLink(*field, trigger) && !form->CanLink(*field, full) && !form->CanLink(*field, other),
              "a full trigger takes no more switches");
        Check(form->Set("switchesBy", Value(std::vector<int>{22})) && form->GetLinkArrows().size() == 1, "a switch with another trigger");
        const auto changes = form->GetLinkChanges();
        Check(changes.size() == 2 && changes[0].holder == 20 && !changes[0].linked && changes[1].holder == 22 && changes[1].linked &&
              changes[0].kind->id == "switches", "triggers to change");

        form = gruntz.OpenEditor(make("TileTriggerSwitch", 0), context);
        Check(form && form->CanLink(*FindField(*form, "switchesBy"), trigger) && !form->CanLink(*FindField(*form, "switchesBy"), full),
              "a new switch, without an id yet");

        // Original maps repeat ids: another object, or the trigger itself, can have the id of a switch.
        Object same = make("TileTrigger", 7);
        same.moveRect.x1 = 7;
        Among(context, {make("CoveredPowerup", 7), same, button});
        Check(gruntz.GetLinkArrows(same, context).size() == 1 && gruntz.GetLinkArrows(button, context).size() == 1, "links with a repeated id");
        form = gruntz.OpenEditor(same, context);
        field = form ? FindField(*form, "switches") : nullptr;
        Check(field && form->CanLink(*field, button) && !form->CanLink(*field, same) && form->Set("switches", Value(std::vector<int>{7})),
              "a trigger with the id of its switch");
        form = gruntz.OpenEditor(button, context);
        field = form ? FindField(*form, "switchesBy") : nullptr;
        Check(field && field->value == Value(std::vector<int>{7}) && form->Set("switchesBy", Value(std::vector<int>())) &&
              form->GetLinkChanges().size() == 1, "a switch with the id of its trigger");

        const LinkKind &kind = *gruntz.GetInfo().GetLinkKind("switches");
        Check(kind.GetPlaces() == 24 && GetLinks(kind, full).size() == 24 && !Link(kind, full, 7) && Link(kind, full, 124), "all places are used");
        Check(Unlink(kind, full, 101) && !Unlink(kind, full, 101) && full.moveRect == Rect{102, 103, 104, 109} && Link(kind, full, 7) &&
              full.userRects[1] == Rect{106, 107, 108, 7}, "one switch less, another one instead");
        Object leftovers = make("TileTrigger", 23);
        leftovers.moveRect = {7, 0, 55, 66};
        Check(Link(kind, leftovers, 8) && leftovers.moveRect == Rect{7, 8, 0, 0}, "what was after the end doesn't become a link");
        ReplaceLinks(kind, leftovers, [](int id) { return id == 7 ? 0 : id + 100; });
        Check(leftovers.moveRect == Rect{108, 0, 0, 0}, "other ids");

        // What stands under a switch and a trigger.
        const auto first = [&](const Object &object, int under) {
            attribute = under;
            const auto opened = gruntz.OpenEditor(object, context);
            return opened ? opened->GetFields()[0].label : "";
        };
        Equal(first(button, 51) + first(button, 52) + first(button, 30) + first(button, 1), std::string("EditObj_Gruntz.SwitchToggleEditObj_Gruntz.SwitchToggle"
              "EditObj_Gruntz.SwitchCoveredEditObj_Gruntz.SwitchMissing"), "kinds of switches");
        Equal(first(trigger, 95) + first(trigger, 115) + first(trigger, 0), std::string("EditObj_Gruntz.TriggerBridgeEditObj_Gruntz.TriggerCycle"
              "EditObj_Gruntz.TriggerMissing"), "kinds of triggers");
        attribute = 65;
        form = gruntz.OpenEditor(button, context);
        Check(form && form->Set("smarts", Value(5)) && form->GetObject().params[ParamSmarts] == 5, "a plate for a tool");

        // The way of a cloud.
        form = gruntz.OpenEditor(make("RainCloud", 30), context);
        Check(form && form->Set("addPlace", {}) && form->Set("addPlace", {}) && form->Set("place2", Value(std::vector<int>{330, 100})) &&
              form->GetObject().moveRect == Rect{5, 2, 10, 3} && Get(*form, "place2") == Value(std::vector<int>{336, 112}), "points of a way");
        Check(form && gruntz.GetOverlay(form->GetObject(), context).size() == 3 && form->Set("removePlace", {}) &&
              form->GetObject().moveRect == Rect{5, 2, 0, 0} && !FindField(*form, "place2"), "a point less");
        for (int i = 0; form && i < 11; ++i) form->Set("addPlace", {});
        Check(form && FindField(*form, "place12") && !FindField(*form, "addPlace")->enabled && form->Save(), "twelve points at most");

        const auto item = gruntz.CreateObject("secretTeleporter", context);
        form = item ? gruntz.OpenEditor(item->object, context) : nullptr;
        Check(form && !form->CanSave() && form->Set("gate", Value(std::vector<int>{40, 70})) && form->Set("destination", Value(std::vector<int>{80, 0})) &&
              !form->CanSave() && form->Set("wayBack", Value(std::vector<int>{0, 0})) && form->Save() && form->GetObject().params[ParamScore] == 1 &&
              form->GetObject().params[ParamPoints] == 2 && form->GetObject().params[ParamSpeedX] == 2, "a secret wormhole");

        form = gruntz.OpenEditor(make("Brickz", 31), context);
        Check(form && form->Set("y1", Value(true)) && form->GetObject().moveRect == Rect{0, 1, 0, 0}, "bricks known to an enemy");

        Object sound = make("GlobalAmbientSound", 32);
        form = gruntz.OpenEditor(sound, context);
        Check(form && !FindField(*form, "area") && form->Set("everywhere", Value(false)) && form->GetObject().params[ParamMaxX] == 432 &&
              form->GetObject().params[ParamMinX] == 0 && form->Set("everywhere", Value(true)) && form->GetObject().params == sound.params, "area of a sound");

        form = gruntz.OpenEditor(make("EyeCandy", 33), context);
        Check(form && form->Set("animated", Value(true)) && form->GetObject().logic == "EyeCandyAni" && form->Set("layer", Value(2)) &&
              form->GetObject().logic == "BehindCandyAni" && !FindField(*form, "z") && form->Set("layer", Value(4)) &&
              form->GetObject().logic == "DoNothing", "layers of a decoration");

        Object guard = make("GruntStartingPoint", 34);
        guard.params[ParamSmarts] = 1;
        form = gruntz.OpenEditor(guard, context);
        Check(form && form->Set("behaviour", Value(6)) && form->Set("guarded", Value(std::vector<int>{330, 100})) && form->Save() &&
              form->GetObject().params[ParamMinX] == 10 && form->GetObject().params[ParamMaxX] == 3 && form->Set("behaviour", Value(1)) &&
              form->GetObject().params[ParamMinX] == 0, "the object that a grunt guards");
    }

    void Gruntz(Game &gruntz) {
        Context context;
        context.level = 1;
        context.x = 100;
        context.y = 70;
        context.planeWidth = context.planeHeight = 3200;
        std::string buttons;
        for (const auto &item : gruntz.GetToolbar(AtLevel(1))) {
            buttons += item.id + ' ';
            const auto created = gruntz.CreateObject(item.id, context);
            Check(created && created->object.params[ParamX] == 112 && created->object.params[ParamY] == 80,
                  item.id + " is placed in the middle of a tile");
            Check(!item.drawing.empty() && item.icon.empty(), item.id + " has its own icon");
            Check(created && gruntz.OpenEditor(created->object, context), item.id + " has a window");
        }
        Equal(buttons, std::string("grunt creationPoint pickup covered giantRock switch trigger secretTrigger checkpoint teleporter "
                                   "secretTeleporter rollingBall hazard cloud text brick decoration flag exit "), "Gruntz's toolbar");

        Object wormhole = gruntz.CreateObject("teleporter", context)->object;
        auto form = gruntz.OpenEditor(wormhole, context);
        Check(form && !form->CanSave() && form->Set("destination", Value(std::vector<int>{330, 100})) && form->CanSave() &&
              form->Set("smarts", Value(1)) && form->Save() && form->GetObject().params[ParamSpeedX] == 10 &&
              form->GetObject().params[ParamSpeedY] == 3 && form->GetObject().params[ParamSmarts] == 1, "a wormhole leads to a tile");
        Equal(gruntz.GetOverlay(form->GetObject(), context).size(), size_t(1), "the destination of a wormhole is shown");
        form = gruntz.OpenEditor(gruntz.CreateObject("rollingBall", context)->object, context);
        Check(form && form->Set("imageSet", Value("LEVEL_ROLLINGBALL_NORTH")) && form->Save() &&
              form->GetObject().imageSet == "LEVEL_ROLLINGBALL_NORTH" && form->GetObject().params[ParamSpeed] == 300, "a rolling ball");

        Object grunt;
        grunt.logic = "GruntStartingPoint";
        form = gruntz.OpenEditor(grunt, context);
        if (!form) return Check(false, "window of a grunt");
        Equal(Fields(*form), std::string("team tool "), "fields of the player's grunt");
        Check(form->Set("tool", Value(5)) && form->Set("team", Value(2)) && form->Set("behaviour", Value(14)) &&
              form->Set("toy", Value(23)) && form->Set("range", Value(6)) && form->Set("left", Value(3)), "an enemy");
        Equal(gruntz.GetOverlay(form->GetObject(), context).size(), size_t(2), "areas of an enemy");
        Check(form->Save(), "save the enemy");
        Object saved = form->GetObject();
        Check(saved.params[ParamSmarts] == 2 && saved.params[ParamPowerup] == 5 && saved.params[ParamPoints] == 14 &&
              saved.params[ParamDamage] == 23 && saved.params[ParamDirection] == 6 && saved.moveRect.x1 == 3, "enemy's parameters");
        Check(form->Set("behaviour", Value(5)) && form->Save() && form->GetObject().params[ParamDirection] == 0 &&
              form->GetObject().moveRect == Rect(), "guards stay in place");
        form = gruntz.OpenEditor(saved, context);
        Check(form && Get(*form, "toy") == Value(23) && Get(*form, "range") == Value(6), "reopened enemy");
        saved.params[ParamPoints] = 6;
        form = gruntz.OpenEditor(saved, context);
        Check(form && form->Set("tool", Value(1)) && form->Save() && form->GetObject().moveRect.x1 == 3 &&
              form->GetObject().params[ParamDirection] == 6, "what a guard already has is kept");
        saved.params[ParamPoints] = 40;
        form = gruntz.OpenEditor(saved, context);
        Check(form && form->Save() && form->GetObject().params[ParamPoints] == 40, "an unknown behaviour is kept");

        Unchanged(gruntz, {{"GruntStartingPoint", "GAME_X"}, {"CoveredPowerup", ""}, {"CoveredPowerUp", ""}, {"GiantRock", "GAME_X"},
                           {"Teleporter", "GAME_X"}, {"RollingBall", "LEVEL_ROLLINGBALL_EAST"}, {"RollingBall", "GAME_X"},
                           {"FortressFlag", "GAME_X"}, {"ExitTrigger", ""}, {"GruntCreationPoint", ""}});
        for (const char *logic : {"TileTriggerSwitch", "TileTrigger", "TileSecretTrigger", "CheckpointTrigger", "SecretTeleporterTrigger",
                                  "SecretLevelTrigger", "VoiceTrigger", "StaticHazard", "UFO", "RainCloud", "PathHazard", "KitchenSlime",
                                  "ObjectDropper", "SpotLight", "Brickz", "InGameText", "GruntPuddle", "GuardPoint", "WayPoint", "LevelTime",
                                  "GlobalAmbientSound", "ToobSpikez", "EyeCandy", "EyeCandyAni", "BehindCandyAni", "FrontCandy", "DoNothing"})
            Unchanged(gruntz, {{logic, "GAME_X"}});
        for (const char *image : {"POWERUPZ_COIN", "POWERUPZ_HEALTH3", "SECRETW", "TOOLZ_BRICKZ", "TOOLZ_WANDZ", "POWERUPZ_ROIDZ",
                                  "POWERUPZ_MEGAPHONEZ", "TOYBOX"})
            Unchanged(gruntz, {{"InGameIcon", std::string("GAME_INGAMEICONZ_") + image}});

        Object icon;
        icon.logic = "InGameIcon";
        icon.imageSet = "GAME_INGAMEICONZ_TOYBOX";
        icon.params[ParamPoints] = 25;
        form = gruntz.OpenEditor(icon, context);
        Check(form && form->Save() && form->GetObject().imageSet == icon.imageSet && form->GetObject().params[ParamPoints] == 25,
              "items that aren't in the list stay as they are");
        icon.imageSet = "GAME_INGAMEICONZ_TOOLZ_WANDZ";
        icon.params[ParamFaceDir] = 3;
        form = gruntz.OpenEditor(icon, context);
        Check(form && Get(*form, "spell") == Value(3), "spell of a wand");

        icon.imageSet = "GAME_INGAMEICONZ_POWERUPZ_MEGAPHONEZ";
        icon.params[ParamFaceDir] = icon.params[ParamScore] = 0;
        icon.params[ParamX] = 101;
        form = gruntz.OpenEditor(icon, context);
        Check(form && form->Save() && form->GetObject().params == icon.params, "a megaphone without an order can be saved");
        Check(form && !form->Set("order", Value(-1)) && Fields(*form) == "order called back item ", "the order is above the images");

        Object covered;
        covered.logic = "CoveredPowerup";
        covered.params[ParamPowerup] = 58;
        covered.params[ParamFaceDir] = 30000;
        covered.params[ParamSmarts] = 7;
        form = gruntz.OpenEditor(covered, context);
        Check(form && Get(*form, "time") == Value(30000) && Get(*form, "tile") == Value(7), "hidden item");
        if (const auto *choice = form ? FindField(*form, "id") : nullptr)
            Check(choice->kind == Field::ImageChoice && choice->options.size() == 55 && choice->options[0].imageSet.empty() &&
                  std::ranges::all_of(choice->options, [](const auto &o) { return o.value == Value(0) || !o.imageSet.empty(); }) &&
                  choice->options.back().imageSet == "GAME_TIMEBOMB", "hidden items are chosen by their images");
        else Check(false, "choice of a hidden item");
        Check(form && FindField(*form, "tile")->pickTile, "the tile can be picked on the map");
        Check(form && form->Set("id", Value(50)) && !form->CanSave() && form->Set("order", Value(1)) && form->Save() &&
              form->GetObject().params[ParamScore] == 1 && form->GetObject().params[ParamFaceDir] == 0, "megaphone");
        covered.params[ParamX] = 70;
        covered.params[ParamY] = 95;
        auto hidden = gruntz.GetSprite(covered, context);
        Check(hidden && hidden->imageSet == covered.imageSet && hidden->front.size() == 1 && hidden->front[0].x == 10 &&
              hidden->front[0].y == -15 && hidden->front[0].imageSet == "GAME_INGAMEICONZ_POWERUPZ_DEATHTOUCH", "a hidden item is shown");
        covered.logic = "GiantRock";
        form = gruntz.OpenEditor(covered, context);
        Check(form && form->Save() && form->GetObject().params[ParamSmarts] == 7, "a giant rock doesn't uncover a tile");
        Equal(gruntz.GetInfo().GetTilesPath(3), std::string("\\AREA3\\TILEZ"), "tiles path of a new map");
        GruntzLooks(gruntz);
        GruntzWindows(gruntz);
    }

    void GetMedieval(Game &game) {
        Unchanged(game, {{"Powerup", "GAME_POWERUPS_TREASURE3C"}, {"Powerup", "GAME_POWERUPS_ARTIFACT3"}, {"Powerup", "GAME_X"},
                         {"TreasureChest", "GAME_POWERUPS_TREASURECHEST"}, {"Orc", "ENEMIES_ORC_NORTH_WALK"}, {"RobberThief", ""}, {"Curse", ""},
                         {"Spawner", "ENEMIES_ORCSPAWNER"}, {"HorzDoor", "GAME_X"}, {"VertDoor", ""}, {"DoorTrigger", "GAME_X"},
                         {"Teleporter", "GAME_X"}});
        Context context;
        context.level = 1;
        context.x = 1500;
        context.y = 1000;
        context.planeWidth = context.planeHeight = 12800;
        std::string buttons;
        const auto &logics = game.GetInfo().logics;
        for (const auto &item : game.GetToolbar(AtLevel(1))) {
            buttons += item.id + ' ';
            const auto created = game.CreateObject(item.id, context);
            Check(created && (!created->openEditor || game.OpenEditor(created->object, context)), item.id + " has a window");
            Check(!item.drawing.empty() && item.icon.empty(), item.id + " has its own icon");
            Check(created && std::ranges::find(logics, created->object.logic) != logics.end(), item.id + " has a known logic");
        }
        Equal(buttons, std::string("item chest enemy spawner curse stunPlate tarPit lavaPit door doorTrigger teleporter exit "), "Get Medieval's toolbar");

        Object chest;
        chest.logic = "TreasureChest";
        chest.params[ParamPowerup] = 9;
        auto form = game.OpenEditor(chest, context);
        if (!form) return Check(false, "window of a chest");
        Equal(Fields(*form), std::string("- item "), "fields of a chest");
        Check(std::ranges::all_of(FindField(*form, "item")->options, [](const auto &o) { return o.value == Value(0) || !o.imageSet.empty(); }),
              "the content of a chest is chosen by its image");
        Check(form->Set("item", Value(30)) && Get(*form, "time") == Value(30000) && form->Set("time", Value(25000)) && form->Save() &&
              form->GetObject().params[ParamPowerup] == 30 && form->GetObject().params[ParamSmarts] == 25000, "an artifact in a chest");
        const auto inside = [&](const char *logic, int content) {
            Object object;
            object.logic = logic;
            object.params[ParamPowerup] = object.params[ParamSmarts] = content;
            const auto sprite = game.GetSprite(object, context);
            return sprite && sprite->front.size() == 1 ? sprite->front[0].imageSet : "";
        };
        Equal(inside("TreasureChest", 30), std::string("GAME_POWERUPS_ARTIFACT1"), "the content is shown");
        Equal(inside("TreasureChest", 50), std::string("ENEMIES_ROBBERTHIEF_SOUTH_WALK"), "a thief in a chest");
        Equal(inside("TreasureChest", 77) + inside("TreasureChest", 0) + inside("Spawner", 9), std::string(), "nothing is shown");
        Equal(inside("Spawner", 104), std::string("GAME_CURSEICONS_CURSE104"), "a curse in a spawner");
        Equal(inside("HorzDoor", 2) + inside("HorzDoor", 5), std::string("GAME_POWERUPS_KEY2"), "keys of doors");
        Check(form->Set("item", Value(1)) && form->Save() && form->GetObject().params[ParamSmarts] == 0, "no time for a treasure");
        chest.params[ParamPowerup] = 77;
        chest.params[ParamSmarts] = 5;
        form = game.OpenEditor(chest, context);
        Check(form && form->Save() && form->GetObject().params == chest.params, "an unknown content is kept");

        Object item;
        item.logic = "Powerup";
        item.imageSet = "GAME_POWERUPS_ITEMBAG";
        form = game.OpenEditor(item, context);
        Check(form && form->Save() && form->GetObject().imageSet == item.imageSet, "an unlisted item is kept");
        Check(form && form->Set("imageSet", Value("GAME_POWERUPS_KEY1")) && form->GetObject().imageSet == "GAME_POWERUPS_KEY1", "a key");

        Object spawner;
        spawner.logic = "Spawner";
        spawner.name = "Orc";
        spawner.userRects[0] = {1, 0, 0, 1};
        form = game.OpenEditor(spawner, context);
        Check(form && Get(*form, "left") == Value(true) && Get(*form, "up") == Value(false) && form->Set("enemy", Value("Bat")) &&
              form->Set("left", Value(false)) && form->Save() && form->GetObject().name == "Bat" &&
              form->GetObject().imageSet == "ENEMIES_BATSPAWNER" && form->GetObject().userRects[0] == Rect{0, 0, 0, 1}, "a spawner");
        Equal(game.GetOverlay(spawner, context).size(), size_t(2), "directions of a spawner");
        Check(form && form->Set("down", Value(false)) && !form->CanSave(), "enemies have to come out somewhere");

        Object door;
        door.logic = "VertDoor";
        door.params[ParamSmarts] = 3;
        form = game.OpenEditor(door, context);
        Check(form && Get(*form, "lock") == Value(3) && form->Set("vertical", Value(false)) && form->Set("lock", Value(5)) && form->Save() &&
              form->GetObject().logic == "HorzDoor" && form->GetObject().params[ParamSmarts] == 5, "a door");
        Object lever;
        lever.logic = "DoorTrigger";
        lever.params[ParamSmarts] = door.params[ParamID] = 12;
        door.params[ParamX] = 400;
        lever.params[ParamID] = 13;
        Object boss;
        boss.logic = "OgreBoss";
        boss.params[ParamID] = 14;
        boss.params[ParamPowerup] = 12;
        Among(context, {door, lever, boss});
        for (const auto &object : {door, lever, boss}) {
            const auto links = game.GetLinkArrows(object, context);
            Check(links.size() == (object.logic == "VertDoor" ? 2 : 1) && links[0].kind == DrawCommand::Arrow && links[0].rect.x2 == 400, object.logic + ": what opens the door");
        }
        const auto fresh = game.CreateObject("doorTrigger", context);
        form = fresh ? game.OpenEditor(fresh->object, context) : nullptr;
        Check(form && !form->CanSave() && form->CanLink(*FindField(*form, "door"), door) && !form->CanLink(*FindField(*form, "door"), boss) &&
              form->Set("door", Value(std::vector<int>{12})) && form->Save() && form->GetObject().params[ParamSmarts] == 12, "a door for a trigger");
        for (const char *logic : {"Orc", "Dragon", "EndOfLevel", "Teleporter"}) {
            Object object;
            object.logic = logic;
            const auto *type = game.GetType(object.logic, object.imageSet);
            Check(type && (type->Is("enemy") || type->Is("levelEnd") || type->Is("warp")), std::string("traits of ") + logic);
        }
        Equal(game.GetInfo().GetTilesPath(3), std::string("\\DUNGEON3\\TILES"), "tiles path of a new map");
    }

    void Editors(Game &claw) {
        Context context;
        context.level = 3;
        context.hasImageSet = [](const std::string &name) { return name == "LEVEL_FLOORSPIKES2" || name == "LEVEL_ROPE"; };

        Object rope;
        rope.logic = "AniRope";
        rope.imageSet = "LEVEL_ROPE";
        auto form = claw.OpenEditor(rope, context);
        Check(form != nullptr, "rope editor opens");
        if (!form) return;
        Equal(form->GetTitle(), std::string("EditObj_Rope.WinCaption"), "title");
        Equal(Fields(*form), std::string("imageSet animated speed delay "), "fields of an animated rope");
        Equal(form->GetObject().params[ParamZ], 3990, "default Z");
        Check(Get(*form, "speed") == Value(3000), "default speed");
        Check(!form->Set("speed", Value(-1)) && !form->Set("speed", Value(true)) && !form->Set("nothing", Value(1)), "wrong values");
        Check(form->Set("speed", Value(1234)) && form->Set("delay", Value(50)) && form->Save(), "save");
        Check(form->GetObject().params[ParamSpeedX] == 1234 && form->GetObject().params[ParamSpeed] == 50, "saved values");
        Check(form->Set("animated", Value(false)), "stop the rope");
        Equal(form->GetObject().logic, std::string("DoNothing"), "a still rope is a decoration right away");
        Equal(Fields(*form), std::string("imageSet animated "), "fields of a still rope");
        Check(!form->Set("speed", Value(5)), "hidden fields can't be set");
        Check(form->Save() && form->GetObject().params[ParamSpeedX] == 0, "a still rope has no speed");

        Object spike;
        spike.logic = "FloorSpike3";
        spike.imageSet = "MISSING";
        form = claw.OpenEditor(spike, context);
        Check(form != nullptr, "spike editor opens");
        if (!form) return;
        Equal(form->GetObject().imageSet, std::string("LEVEL_FLOORSPIKES1"), "a missing image set is replaced");
        Check(Get(*form, "delay") == Value(1500) && Get(*form, "timeOn") == Value(1500) && Get(*form, "damage") == Value(10), "spike's defaults");
        Check(!form->Set("imageSet", Value(std::string("LEVEL_FLOORSAW"))), "saws aren't available on level 3");
        Check(form->Set("imageSet", Value(std::string("LEVEL_FLOORSPIKES2"))), "second image set");
        Equal(form->GetObject().imageSet, std::string("LEVEL_FLOORSPIKES2"), "image set changes right away");
        Check(form->Save() && form->GetObject().logic == "FloorSpike3" && form->GetObject().params[ParamSpeed] == 0 &&
              form->GetObject().params[ParamSpeedX] == 0, "defaults aren't stored");
        Check(form->CanAddNext() && form->PrepareNext() && form->Save(), "next spike");
        Check(form->GetObject().logic == "FloorSpike" && form->GetObject().params[ParamSpeed] == 1750, "delay of the next spike");
        context.level = 9;
        spike.logic = "FloorSaw2";
        Check(!claw.HasEditor(spike), "FloorSaw has no editor");
        spike.logic = "SawBlade4";
        form = claw.OpenEditor(spike, context);
        Check(form && Get(*form, "delay") == Value(2250) && form->Set("delay", Value(10)) && form->Save() &&
              form->GetObject().logic == "SawBlade" && form->GetObject().params[ParamSpeed] == 10, "saw");

        Object warp;
        warp.logic = "SpecialPowerup";
        warp.imageSet = "GAME_WARP";
        form = claw.OpenEditor(warp, context);
        Check(form != nullptr, "warp editor opens");
        if (!form) return;
        Equal(Fields(*form), std::string("imageSet - destination oneTime "), "fields of a warp");
        Check(form->Set("destination", Value(std::vector<int>{100, 200})) && form->GetObject().params[ParamSpeedY] == 200, "destination");
        Check(!form->Set("destination", Value(std::vector<int>{1})), "half of a destination");
        Check(form->Set("oneTime", Value(false)) && form->Save() && form->GetObject().params[ParamSmarts] == 1, "reusable warp");
        Check(form->Set("imageSet", Value(std::string("GAME_BOSSWARP"))) && form->GetObject().logic == "BossWarp", "boss warp");
        Equal(Fields(*form), std::string("imageSet - destination "), "fields of a boss warp");

        Object elevator;
        elevator.logic = "Elevator";
        Check(claw.HasEditor(elevator) && claw.GetType(elevator)->editor == "elevator" && claw.OpenEditor(elevator, context), "elevators have an editor");
    }

    Context OnLevel(int level) {
        Context context;
        context.level = level;
        context.planeWidth = 6400;
        context.planeHeight = 3200;
        context.firstSound = "AMBIENT_1";
        context.hasImageSet = [](const std::string &) { return true; };
        context.hasSound = [](const std::string &name) { return name != "MISSING" && !name.empty(); };
        return context;
    }

    using Numbers = std::vector<int>;

    void Pickups(Game &claw) {
        Object o;
        o.logic = "TreasurePowerup";
        o.imageSet = "GAME_TREASURE_COINS";
        auto form = claw.OpenEditor(o, OnLevel(1));
        Check(form && form->GetFields()[0].options.size() == 32 && Get(*form, "item") == Value(33), "treasures");
        Check(form->Set("item", 1) && form->GetObject().imageSet == "GAME_TREASURE_GOLDBARS" && Get(*form, "glitter") == Value(true) &&
              form->GetObject().logic == "TreasurePowerup" && form->GetObject().params[ParamZ] == 1000, "gold bars glitter");
        Check(form->Set("item", 33) && form->GetObject().logic == "GlitterlessPowerup", "coins don't");
        o.imageSet = "";
        auto withoutAny = OnLevel(1);
        withoutAny.hasImageSet = [](const std::string &) { return false; };
        form = claw.OpenEditor(o, withoutAny);
        Check(form->GetObject().imageSet == "GAME_TREASURE_COINS" && form->GetObject().logic == "TreasurePowerup", "unknown treasure");

        o.logic = "HealthPowerup";
        form = claw.OpenEditor(o, OnLevel(1));
        const auto supply = [&](int id) { Check(form->Set("item", id), "supply"); return form->GetObject().logic; };
        Check(supply(20) == "AmmoPowerup" && supply(34) == "SpecialPowerup" && supply(30) == "MagicPowerup" &&
              supply(25) == "HealthPowerup", "logics of supplies");
        Check(form->GetFields()[0].options[0].hint == "EditObj_Inventory.E_24", "effect of an item");

        o = {};
        o.logic = "SpecialPowerup";
        form = claw.OpenEditor(o, OnLevel(1));
        Check(Get(*form, "item") == Value(55) && !form->Set("time", 5) && !form->Set("dontDisappear", true), "extra life has no time");
        Check(form->Set("item", 57) && form->Set("time", 5000) && form->Set("dontDisappear", true) && form->Save() &&
              form->GetObject().params[ParamSmarts] == 5000 && form->GetObject().params[ParamDamage] == 1, "sword");
        Check(form->Set("item", 22) && form->Save() && form->GetObject().logic == "HealthPowerup" &&
              form->GetObject().params[ParamDamage] == 0, "catnip");

        o.logic = "CursePowerup";
        form = claw.OpenEditor(o, OnLevel(1));
        Check(form->GetObject().imageSet == "GAME_CURSES_FREEZE" && form->Set("imageSet", std::string("GAME_CURSES_MAGIC")) &&
              form->GetObject().imageSet == "GAME_CURSES_MAGIC", "curse");
    }

    void Containers(Game &claw) {
        Object o;
        o.logic = "BehindCrate";
        o.imageSet = "LEVEL_CRATES";
        o.params[ParamHealth] = 500;
        auto form = claw.OpenEditor(o, OnLevel(1));
        const auto object = [&]() -> const Object & { return form->GetObject(); };
        Check(object().params[ParamPowerup] == 33 && object().params[ParamZ] == 1100 && Get(*form, "durability") == Value(2) &&
              Get(*form, "alignment") == Value(std::string("behind")), "crate's defaults");
        Check(form->Set("items", Numbers{33, 1}) && object().logic == "BackStackedCrates" && object().params[ParamZ] == 1000 &&
              object().userRects[0] == Rect{1, 0, 0, 0} && !form->Set("durability", 1), "two crates");
        Check(form->Set("items", Numbers{33, 0, 5}) && object().userRects[0] == Rect{5, 0, 0, 0}, "no gaps in a stack");
        Check(!form->Set("items", Numbers{1, 1, 1, 1, 1, 1, 1, 1, 1, 1}), "too many items");
        const auto fields = [&] {
            std::vector<std::pair<std::string, int>> all;
            for (const auto &field : form->GetFields()) all.emplace_back(field.id, field.max);
            return all;
        };
        const auto before = fields();
        Check(form->Set("special", true), "special items");
        for (int i = 0; i < 20; ++i)
            Check(form->Set("randomize", true) && fields() == before, "random items don't move other fields");
        Check(form->Set("items", Numbers{33, 1}) && form->Save() && object().params[ParamHealth] == 0, "a stack has no durability");
        Check(form->Set("items", Numbers{33}) && object().logic == "BehindCrate" && object().params[ParamZ] == 1100, "one crate again");
        Check(!form->Set("destination", Numbers{5, 6}) && form->Set("items", Numbers{32}) && object().logic == "BackStackedCrates" &&
              form->Set("destination", Numbers{5, 6}) && object().params[ParamSpeedY] == 6, "crate with a warp");
        Check(form->Set("alignment", std::string("custom")) && form->Set("customZ", 4500) && object().logic == "FrontStackedCrates" &&
              object().params[ParamZ] == 4500, "crate with its own Z");
        for (int i = 0; i < 200; ++i) {
            form->Set("special", i % 2 == 0);
            Check(form->Set("randomize", {}), "randomize");
            const auto contents = claw.GetContents(object()).items;
            Check(!contents.empty() && contents.size() <= 9 && std::count(contents.begin(), contents.end(), 31) == 0, "random contents");
        }
        o.imageSet = "LEVEL_BREAKJEM";
        form = claw.OpenEditor(o, OnLevel(11));
        Check(form->Set("items", Numbers{0}) && object().params[ParamPowerup] == 33 && !form->Set("items", Numbers{1, 2}) &&
              object().logic == "BehindCrate", "crates of level 11 don't stack");

        o = {};
        o.logic = "FrontStatue";
        form = claw.OpenEditor(o, OnLevel(2));
        Check(object().params[ParamZ] == 5000 && form->Set("alignment", std::string("behind")) && object().params[ParamZ] == 1010 &&
              object().logic == "BehindStatue", "statue");
        Check(form->Set("items", Numbers{0, 0, 7}) && form->Save() && object().userRects[0] == Rect{0, 7, 0, 0}, "gaps stay in a statue");
        Check(form->Set("durability", 999) && object().params[ParamHealth] == 999, "durability");

        o = {};
        o.logic = "CrabNest";
        o.params[ParamPowerup] = 0;
        o.userRects[0] = {0, 5, 0, 7};
        form = claw.OpenEditor(o, OnLevel(11));
        Check(Get(*form, "count") == Value(3) && form->Set("count", 0) && form->Set("area", Numbers{1, 2, 3, 4}) && form->Save() &&
              object().userValues[0] == -1 && object().params[ParamPowerup] == 5 && object().userRects[0] == Rect{7, 0, 0, 0} &&
              object().params[ParamMaxY] == 4, "crab nest");
        Check(form->Set("area", Numbers{5, 2, 3, 4}) && !form->CanSave() && !form->Save(), "reversed area");
        Check(form->Set("area", Numbers{0, 0, 0, 0}) && form->CanSave(), "no area");
    }

    void Enemies(Game &claw) {
        Object o;
        o.logic = "Officer";
        o.imageSet = "LEVEL_OFFICER";
        o.dynamicFlags = 2 | 4;
        o.params[ParamMinX] = 10;
        o.params[ParamMaxX] = 20;
        auto form = claw.OpenEditor(o, OnLevel(1));
        const auto object = [&]() -> const Object & { return form->GetObject(); };
        Check(Get(*form, "type") == Value(2) && Get(*form, "behaviour") == Value(std::string("safe")) && object().params[ParamZ] == 4010 &&
              form->CanSave(), "officer");
        Check(form->Set("patrol", false) && object().params[ParamMaxX] == 0 && !form->Set("area", Numbers{1, 2, 3, 4}) &&
              form->Set("patrol", true) && object().params[ParamMaxX] == 20, "patrol");
        Check(!form->Set("destination", Numbers{1, 2}) && form->Set("items", Numbers{5, 32}) && !form->CanSave() &&
              form->Set("destination", Numbers{100, 200}) && form->Save() && object().params[ParamPowerup] == 32 &&
              object().userRects[0].x1 == 5 && object().params[ParamSpeedX] == 100, "warp goes first");
        Check(object().dynamicFlags == 6 && form->Set("behaviour", std::string("noHit")) && form->Save() && object().dynamicFlags == 3, "flags");
        Check(form->Set("type", 1) && object().logic == "Rat" && object().params[ParamZ] == 4005 && object().params[ParamPowerup] == 0 &&
              form->Save() && object().params[ParamSpeedX] == 0, "rats carry nothing");
        form = claw.OpenEditor(o, OnLevel(2));
        Check(form->Set("type", 4) && object().logic == "Raux" && !form->CanSave() && form->Set("destination", Numbers{100, 6400}) &&
              !form->CanSave() && form->Set("destination", Numbers{100, 300}) && form->Save(), "boss's gem must land on the map");
        Check(form->Set("type", 1) && Get(*form, "patrol") == Value(false) && !form->Set("patrol", true) && form->Save() &&
              object().userValues[0] == 1, "cannon rats don't move");
    }

    // Lists that depend on the graphics of the map.
    void Resources(Game &claw) {
        const auto onMap = [](int level, const std::vector<std::string> &added) {
            static const std::map<int, std::vector<std::string>> levels = {
                {2, {"CANNON", "CRATES", "ELEVATOR", "OFFICER", "PEGSLIDER", "POWDERKEG", "PUNKRAT", "RAUX", "SOLDIER", "TOWERCANNONLEFT",
                     "TOWERCANNONRIGHT"}},
                {5, {"BREAKPLANK", "CRATES", "ELEVATOR", "SEAGULL", "SLIDAWAYPLANK", "STATUE", "TOWNGUARD1", "TOWNGUARD2"}},
                {9, {"CRATES", "CRAZYHOOK", "ELEVATOR", "FLOORSAW", "PEGLEG", "POWDERKEG", "PUNKRAT", "ROPE", "SEAGULL",
                     "SHOOTERS_PUFFDARTDOWN", "SHOOTERS_PUFFDARTLEFT", "SHOOTERS_PUFFDARTRIGHT", "SHOOTERS_PUFFDARTUP", "SKULLCANNON",
                     "SPRINGBOX1", "SPRINGBOX2"}},
                {14, {"CHAMELEON", "CRUMBLINPEG2", "ELEVATOR", "FLOORSPIKES", "LAVAHAND", "OMAR", "ROPE", "SHOOTERS_LAUNCHLEFT",
                      "SHOOTERS_LAUNCHRIGHT", "SLIDERPEG", "STATUE", "TIGER", "TIGERWHITE"}}
            };
            auto names = std::make_shared<std::set<std::string>>(added.begin(), added.end());
            for (const auto &name : levels.at(level)) names->insert("LEVEL_" + name);
            Context context = OnLevel(level);
            context.imageSets = [names] { return std::vector<std::string>(names->begin(), names->end()); };
            context.hasImageSet = [names](const std::string &name) { return names->count(name) != 0; };
            return context;
        };
        // The buttons that the graphics add to those that the level has anyway.
        const auto added = [&](const Context &context) {
            std::set<std::string> usual, now;
            for (const auto &item : claw.GetToolbar(AtLevel(context.level))) usual.insert(item.id);
            for (const auto &item : claw.GetToolbar(context)) now.insert(item.id);
            Check(std::includes(now.begin(), now.end(), usual.begin(), usual.end()), "no button disappears");
            std::string result;
            for (const auto &id : now) if (!usual.count(id)) result += id + ' ';
            return result;
        };
        const auto sets = [](const Form &form, const std::string &id) {
            std::string result;
            for (const auto &field : form.GetFields())
                if (field.id == id) for (const auto &option : field.options) result += option.imageSet + ' ';
            return result;
        };
        const auto create = [&](const std::string &item, const Context &context) {
            const auto created = claw.CreateObject(item, context);
            Check(created.has_value(), "create " + item);
            return created ? created->object : Object();
        };

        for (int level : {2, 5, 9, 14}) Equal(added(onMap(level, {})), std::string(), "usual buttons of level " + std::to_string(level));

        auto context = onMap(5, {"LEVEL_SOLDIER", "LEVEL_RAT", "LEVEL_CRUMBLINPEG1", "LEVEL_FLOORSAW", "CUSTOM_POWDERKEG",
                                 "LEVEL9_SPRINGBOX1", "LEVEL14_STATUE", "LEVEL9_SKULLCANNON", "LEVEL14_SHOOTERS_LAUNCHLEFT",
                                 "LEVEL14_TIGER", "LEVEL14_TIGERWHITE", "CUSTOM_UNKNOWN"});
        Equal(added(context), std::string("cannon crumblingPeg powderKeg projectile spikes springboard "), "buttons from graphics");
        Equal(create("crumblingPeg", context).imageSet, std::string("LEVEL_CRUMBLINPEG1"), "peg");
        Equal(create("powderKeg", context).imageSet, std::string("CUSTOM_POWDERKEG"), "the map's own keg");
        Equal(create("statue", context).imageSet, std::string("LEVEL_STATUE"), "statue");
        const auto saw = create("spikes", context);
        Check(saw.logic == "SawBlade" && saw.imageSet == "LEVEL_FLOORSAW", "saw");
        const auto spring = create("springboard", context);
        Check(spring.logic == "SpringBoard" && spring.imageSet == "LEVEL9_SPRINGBOX1", "springboard of another level");

        Object enemy = create("enemy", context);
        auto form = claw.OpenEditor(enemy, context);
        const auto object = [&]() -> const Object & { return form->GetObject(); };
        Equal(sets(*form, "type"), std::string("LEVEL_SEAGULL LEVEL_TOWNGUARD1 LEVEL_TOWNGUARD2 LEVEL_RAT LEVEL_SOLDIER LEVEL14_TIGER "
                                               "LEVEL14_TIGERWHITE "), "enemies of the level, then those whose images the map has");
        Check(form->Set("type", 5) && object().logic == "Soldier" && object().imageSet == "LEVEL_SOLDIER", "soldier");
        Check(form->Set("type", 7) && object().logic == "TigerGuard" && object().imageSet == "LEVEL14_TIGERWHITE" &&
              object().params[ParamSmarts] == 1 && form->Save(), "white tiger of another level");
        Equal(claw.GetSprite(object(), context)->imageSet, std::string("LEVEL14_TIGERWHITE"), "sprite of the white tiger");
        const Object tiger = object();
        form = claw.OpenEditor(tiger, context);
        Check(Get(*form, "type") == Value(7), "white tiger opened again");
        enemy.logic = "Officer";
        enemy.imageSet = "CUSTOM_UNKNOWN";
        form = claw.OpenEditor(enemy, context);
        Check(Get(*form, "type") == Value(8) && object().imageSet == "CUSTOM_UNKNOWN" && form->Set("type", 1) && form->Set("type", 8) &&
              object().logic == "Officer" && object().imageSet == "CUSTOM_UNKNOWN", "an enemy that isn't in the lists stays what it is");

        form = claw.OpenEditor(create("crate", context), context);
        Equal(sets(*form, "imageSet"), std::string("LEVEL_CRATES LEVEL14_STATUE "), "crates");
        Check(form->Set("items", Numbers{5, 6}) && object().logic == "FrontStackedCrates" &&
              form->Set("imageSet", std::string("LEVEL14_STATUE")) && object().logic == "FrontCrate" &&
              object().imageSet == "LEVEL14_STATUE" && object().params[ParamPowerup] == 5 && form->Save(), "statues of level 14 don't stack");

        context = onMap(9, {"LEVEL14_SHOOTERS_LAUNCHLEFT", "LEVEL14_SHOOTERS_LAUNCHRIGHT", "LEVEL2_TOWERCANNONLEFT",
                            "LEVEL2_TOWERCANNONRIGHT", "LEVEL3_FLOORSPIKES1"});
        form = claw.OpenEditor(create("projectile", context), context);
        Check(form->Set("direction", 8) && object().imageSet == "LEVEL_SHOOTERS_PUFFDARTUP" &&
              form->Set("imageSet", std::string("LEVEL14_SHOOTERS_LAUNCHLEFT")) && object().params[ParamDirection] == 6 &&
              !form->Set("direction", 8) && form->Set("direction", 4) && object().anim == "LEVEL14_SHOOTERS_LAUNCHRIGHT", "projectiles");
        form = claw.OpenEditor(create("cannon", context), context);
        Equal(sets(*form, "imageSet"), std::string("LEVEL_SKULLCANNON LEVEL2_TOWERCANNONRIGHT "), "cannons");
        Check(form->Set("right", false) && object().drawFlags == 2 && form->Set("imageSet", std::string("LEVEL2_TOWERCANNONRIGHT")) &&
              object().logic == "TowerCannonLeft" && object().imageSet == "LEVEL2_TOWERCANNONLEFT" && object().drawFlags == 0,
              "a cannon of another kind points the same way");
        form = claw.OpenEditor(create("spikes", context), context);
        Check(object().logic == "SawBlade" && form->Set("imageSet", std::string("LEVEL3_FLOORSPIKES1")) && form->Save() &&
              object().logic == "FloorSpike", "a saw changed into spikes");
    }

    // The same graphics under the names of two levels are in a list once.
    void Repetitions(Game &claw) {
        auto context = OnLevel(5);
        const std::vector<std::string> names = {"LEVEL_SEAGULL", "LEVEL9_SEAGULL", "LEVEL_TOWNGUARD1", "LEVEL_TOWNGUARD2", "LEVEL_CRATES",
                                                "LEVEL9_CRATES", "LEVEL1_RAT", "LEVEL3_RAT"};
        context.imageSets = [names] { return names; };
        context.hasImageSet = [names](const std::string &name) { return std::ranges::find(names, name) != names.end(); };
        context.sameLook = [](const std::string &a, const std::string &b) { return a.ends_with("SEAGULL") && b.ends_with("SEAGULL"); };
        const auto options = [](const Form &form, const std::string &id) {
            std::string result;
            for (const auto &field : form.GetFields())
                if (field.id == id) for (const auto &option : field.options) result += option.imageSet + '|' + option.hint + ' ';
            return result;
        };
        const std::string rest = "LEVEL_TOWNGUARD1|EditObj_Enemy.Logic_TownGuard1 LEVEL_TOWNGUARD2|EditObj_Enemy.Logic_TownGuard2 "
                                 "LEVEL1_RAT|{EditObj_Enemy.Logic_Rat} ({EditObj_Various.LookOfLevel} 1) "
                                 "LEVEL3_RAT|{EditObj_Enemy.Logic_Rat} ({EditObj_Various.LookOfLevel} 3) ";
        Object o;
        o.logic = "Seagull";
        o.imageSet = "LEVEL_SEAGULL";
        o.params[ParamID] = 7;
        Equal(options(*claw.OpenEditor(o, context), "type"), "LEVEL_SEAGULL|EditObj_Enemy.Logic_Seagull " + rest, "one seagull");
        o.imageSet = "LEVEL9_SEAGULL";
        auto form = claw.OpenEditor(o, context);
        Equal(options(*form, "type"), "LEVEL9_SEAGULL|EditObj_Enemy.Logic_Seagull " + rest, "the seagull that the object is");
        Check(Get(*form, "type") == Value(1) && form->Set("type", 2) && form->Set("type", 1) &&
              form->GetObject().imageSet == "LEVEL9_SEAGULL", "it stays");
        o.logic = "FrontCrate";
        o.imageSet = "LEVEL_CRATES";
        Equal(options(*claw.OpenEditor(o, context), "imageSet"), std::string("LEVEL_CRATES|{EditObj_Various.LookOfLevel} 5 "
              "LEVEL9_CRATES|{EditObj_Various.LookOfLevel} 9 "), "crates that look different");

        // Ordinary elevators have the same choice as those with a path.
        context.imageSets = [] {
            return std::vector<std::string>{"LEVEL_ELEVATOR", "LEVEL4_STEPPINGSTONE", "CUSTOM_AIRCART", "LEVEL_ROPE", "LEVEL9_ROPE",
                                            "LEVEL_STATUE", "LEVEL14_STATUE", "CUSTOM_STATUE"};
        };
        o.imageSet = "LEVEL_ELEVATOR";
        for (const char *logic : {"Elevator", "PathElevator", "OneWayTriggerElevator"}) {
            o.logic = logic;
            form = claw.OpenEditor(o, context);
            Equal(options(*form, "imageSet"), std::string("LEVEL_ELEVATOR| CUSTOM_AIRCART| LEVEL4_STEPPINGSTONE| "), "looks of elevators");
            Check(form->Set("imageSet", std::string("CUSTOM_AIRCART")) && form->GetObject().imageSet == "CUSTOM_AIRCART" &&
                  form->GetObject().logic == logic, "look of an elevator");
        }
        o.logic = "AniRope";
        o.imageSet = "LEVEL9_ROPE";
        form = claw.OpenEditor(o, context);
        Check(form->Set("imageSet", std::string("LEVEL_ROPE")) && form->GetObject().imageSet == "LEVEL_ROPE", "look of a rope");
        for (const char *logic : {"BreakPlank", "AniRope", "CrumblingPeg", "SpringBoard"}) {
            o.logic = logic;
            Check(!options(*claw.OpenEditor(o, context), "imageSet").empty(), "the look is shown also when there is one");
        }
        auto withFood = context;
        withFood.imageSets = [] { return std::vector<std::string>{"LEVEL_HEALTH", "LEVEL9_HEALTH"}; };
        o.logic = "HealthPowerup";
        o.imageSet = "LEVEL_HEALTH";
        form = claw.OpenEditor(o, withFood);
        Check(form->Set("item", std::string("LEVEL9_HEALTH")) && form->GetObject().imageSet == "LEVEL9_HEALTH" &&
              form->GetObject().logic == "HealthPowerup" && form->Set("item", 24) && form->GetObject().imageSet == "LEVEL_HEALTH", "food");
        o.logic = "FrontStatue";
        o.imageSet = "LEVEL_STATUE";
        Equal(options(*claw.OpenEditor(o, context), "imageSet"), std::string("LEVEL_STATUE|{EditObj_Various.LookOfLevel} 5 "
              "CUSTOM_STATUE|{EditObj_Various.LookOfMap} "), "statues without crates");
    }

    // An object of the map stays what it is when its window is only opened and saved, whatever it has.
    void Untouched(Game &claw) {
        const char *logics[] = {
            "SpecialPowerup", "TreasurePowerup", "GlitterlessPowerup", "HealthPowerup", "AmmoPowerup", "MagicPowerup", "CursePowerup",
            "Elevator", "OneWayElevator", "TriggerElevator", "PathElevator", "TogglePeg", "TogglePeg2", "SlidingElevator", "CrumblingPeg",
            "FloorSpike", "SawBlade", "SpringBoard", "GroundBlower", "Officer", "Seagull", "Rat", "HermitCrab", "Raux", "TigerGuard",
            "TowerCannonLeft", "TowerCannonRight", "SkullCannon", "TProjectile", "BreakPlank", "Rope", "Laser", "LavaHand", "Stalactite",
            "Shake", "CrabNest", "FrontCrate", "BehindCrate", "FrontStackedCrates", "Statue", "PowderKeg", "Checkpoint", "SoundTrigger",
            "ClawDialogSoundTrigger", "GlobalAmbientSound", "AmbientSound", "SpotAmbientSound", "DoNothing", "DoNothingNormal", "AniCycle",
            "AniCycleNormal", "SimpleAnimation", "BehindCandy", "FrontAniCandy", "BossWarp", "Sign", "AniRope"
        };
        int opened = 0;
        for (const char *logic : logics)
            for (const char *imageSet : {"LEVEL_GEM", "GAME_MAPPIECE", "LEVEL9_SEAGULL", "NO_SUCH_THING", ""})
                for (int value : {0, 77})
                    for (bool loaded : {true, false}) {
                        Object o;
                        o.logic = logic;
                        o.imageSet = imageSet;
                        o.anim = value ? "MISSING" : "";
                        o.params.fill(value);
                        o.userValues.fill(value);
                        o.params[ParamID] = 7455;
                        o.userRects[0] = {value, value, value, value};
                        auto context = OnLevel(14);
                        if (!loaded) context.hasImageSet = [](const std::string &) { return false; };
                        auto form = claw.OpenEditor(o, context);
                        if (!form) continue;
                        ++opened;
                        const std::string name = std::string(logic) + ' ' + imageSet;
                        Check(form->GetObject() == o, "opened " + name);
                        Check(form->CanSave() && form->Save() && form->GetObject() == o, "saved without changes " + name);
                    }
        Check(opened > 500, "windows that were opened");

        // The gem at the end of a level.
        Object gem;
        gem.logic = "SpecialPowerup";
        gem.imageSet = "LEVEL_GEM";
        gem.params[ParamID] = 7455;
        gem.params[ParamZ] = 3000;
        auto form = claw.OpenEditor(gem, OnLevel(14));
        const Value own = Get(*form, "item");
        const auto options = form->GetFields()[0].options;
        Check(options.back().value == own && options.back().imageSet == "LEVEL_GEM", "the gem is chosen in its window");
        Check(form->Set("item", options.front().value) && form->GetObject().imageSet != "LEVEL_GEM" && form->Set("item", own) &&
              form->Save() && form->GetObject() == gem, "it can be chosen again");

        // What the window doesn't know stays also when something else is changed.
        Object enemy;
        enemy.logic = "Officer";
        enemy.imageSet = "LEVEL_OFFICER";
        enemy.params[ParamID] = 8;
        enemy.params[ParamZ] = 1234;
        enemy.params[ParamDamage] = 3;
        enemy.params[ParamPowerup] = 999;
        form = claw.OpenEditor(enemy, OnLevel(1));
        Check(form->Set("behaviour", std::string("safe")) && form->Save(), "behaviour");
        const auto &now = form->GetObject();
        Check(now.params[ParamZ] == 1234 && now.params[ParamDamage] == 3 && now.params[ParamPowerup] == 999, "only what was changed");
    }

    void Hazards(Game &claw) {
        Object o;
        o.logic = "TProjectile";
        o.params[ParamDirection] = 6;
        o.params[ParamSpeedX] = -50;
        auto form = claw.OpenEditor(o, OnLevel(5));
        const auto object = [&]() -> const Object & { return form->GetObject(); };
        Check(object().params[ParamDirection] == 4 && object().userValues[0] == 2 && Get(*form, "speed") == Value(50) &&
              !form->CanSave(), "negative speed turns a projectile around");
        Check(form->Set("area", Numbers{1, 1, 5, 5}) && form->Set("direction", 8) && object().anim == "LEVEL_SHOOTERS_PUFFDARTUP" &&
              form->Save() && object().params[ParamSpeedY] == 50 && object().params[ParamSpeedX] == 0 &&
              object().params[ParamSpeed] == 500 && object().params[ParamDamage] == 5, "projectile");
        o.params[ParamDirection] = 0;
        form = claw.OpenEditor(o, OnLevel(14));
        Check(!form->Set("direction", 8) && form->Set("direction", 4) && object().imageSet == "LEVEL_SHOOTERS_LAUNCHRIGHT", "level 14");

        o = {};
        o.logic = "TowerCannonLeft";
        o.imageSet = "LEVEL_TOWERCANNONLEFT";
        o.params[ParamX] = 100;
        o.params[ParamSpeedX] = 300;
        o.params[ParamSpeedY] = 400;
        form = claw.OpenEditor(o, OnLevel(5));
        Check(Get(*form, "linearSpeed") == Value(500) && Get(*form, "angle") == Value(53) && form->GetFields()[2].mirrored, "cannon");
        Check(form->Set("right", true) && object().params[ParamX] == 149 && object().logic == "TowerCannonRight" &&
              form->Set("right", true) && object().params[ParamX] == 149, "cannon turned around");
        Check(form->Set("angle", -90) && Get(*form, "angle") == Value(270) && Get(*form, "speed") == Value(Numbers{0, -500}) &&
              form->Save() && object().params[ParamSpeedY] == -500, "angle");
        Check(form->Set("speed", Numbers{0, 7}) && Get(*form, "speedY") == Value(7) && Get(*form, "angle") == Value(90), "arrow");
        o = {};
        o.logic = "SkullCannon";
        o.drawFlags = 8;
        form = claw.OpenEditor(o, OnLevel(9));
        Check(Get(*form, "right") == Value(true) && form->Set("right", false) && object().drawFlags == 10 && form->Set("right", true) &&
              object().drawFlags == 8 && object().params[ParamX] == 0, "skull cannon");

        o = {};
        o.logic = "LavaHand";
        form = claw.OpenEditor(o, OnLevel(13));
        Check(!form->CanSave() && form->Set("area", Numbers{1, 2, 3, 4}) && form->Save() && object().params[ParamSmarts] == 1, "lava hand");
        o.logic = "Laser";
        form = claw.OpenEditor(o, OnLevel(9));
        Check(form->Set("timeOff", 300) && form->Save() && object().params[ParamCounter] == 300 && object().params[ParamDamage] == 1, "laser");
        o.logic = "Shake";
        form = claw.OpenEditor(o, OnLevel(9));
        Check(!form->CanSave() && form->Set("area", Numbers{1, 2, 3, 4}) && object().attackRect == Rect{1, 2, 3, 4}, "shake");
        o.logic = "Stalactite";
        form = claw.OpenEditor(o, OnLevel(13));
        Check(form->Set("area", Numbers{1, 2, 3, 4}) && object().userRects[0] == Rect{1, 2, 3, 4}, "stalactite");
        o.logic = "GroundBlower";
        form = claw.OpenEditor(o, OnLevel(6));
        Check(object().params[ParamZ] == 1 && Get(*form, "height") == Value(450) && form->Set("height", 0) &&
              object().params[ParamMaxY] == 450, "ground blower");
        o.logic = "CrumblingPeg";
        form = claw.OpenEditor(o, OnLevel(3));
        Check(object().imageSet == "LEVEL_CRUMBLINPEG2" && form->Set("noRespawn", true) && object().logic == "CrumblingPegNoRespawn", "peg");
        Equal(Fields(*claw.OpenEditor(o, OnLevel(1))), std::string("imageSet noRespawn "), "pegs of other levels");
        o.logic = "Checkpoint";
        form = claw.OpenEditor(o, OnLevel(3));
        Check(form->Set("kind", std::string("BossStager")) && object().drawFlags == 1 && object().imageSet == "GAME_SOUNDICON" &&
              form->Set("kind", std::string("SecondSuperCheckpoint")) && object().drawFlags == 0, "checkpoint");
    }

    void Sounds(Game &claw) {
        Object o;
        o.logic = "SoundTrigger";
        auto form = claw.OpenEditor(o, OnLevel(1));
        const auto object = [&]() -> const Object & { return form->GetObject(); };
        Check(object().anim == "LEVEL_TRIGGER_1000" && Get(*form, "useOther") == Value(false), "default voice");
        Check(!form->Set("times", 5) && form->Set("activation", std::string("times")) && form->Set("times", 5) && form->Save() &&
              object().params[ParamSmarts] == 5, "number of times");
        Check(form->Set("size", 4) && form->Set("dialog", true) && object().logic == "ClawDialogBigSoundTrigger" && form->Save() &&
              object().params[ParamSmarts] == 0, "dialog");
        Check(form->Set("useOther", true) && !form->CanSave() && form->Set("other", std::string("MISSING")) && !form->CanSave() &&
              object().anim == "LEVEL_TRIGGER_1000" && form->Set("other", std::string("CLAW_1062")) && form->CanSave() &&
              form->Set("useOther", false) && Get(*form, "voice") == Value(std::string("CLAW_1062")), "other sounds");
        o.anim = "MISSING";
        form = claw.OpenEditor(o, OnLevel(1));
        Check(Get(*form, "useOther") == Value(true) && !form->CanSave(), "missing sound");

        o = {};
        o.logic = "GlobalAmbientSound";
        form = claw.OpenEditor(o, OnLevel(1));
        Check(object().anim == "AMBIENT_1" && Get(*form, "global") == Value(true) && form->CanSave() && form->Save() &&
              object().params[ParamDamage] == 0, "global sound");
        Check(form->Set("global", false) && object().logic == "SpotAmbientSound" && form->Set("useArea1", true) && !form->CanSave() &&
              form->Set("area1", Numbers{1, 2, 3, 4}) && object().logic == "AmbientSound" && object().params[ParamMaxY] == 4 &&
              form->CanSave(), "sound in an area");
        Check(form->Set("useArea2", true) && !form->CanSave() && form->Set("area2", Numbers{5, 6, 7, 8}) &&
              object().attackRect == Rect{5, 6, 7, 8} && form->Set("useArea1", false) && object().attackRect == Rect{} &&
              form->CanSave(), "second area");
        Check(form->Set("interval", true) && !form->CanSave() && form->Set("maxOn", 5) && form->Set("minOff", 2) && form->Set("maxOff", 9) &&
              form->Save() && object().moveRect == Rect{0, 2, 5, 9}, "interval");
    }

    void Elevators(Game &claw) {
        Object o;
        o.logic = "Elevator";
        o.params[ParamX] = 500;
        o.params[ParamY] = 400;
        o.params[ParamMinX] = 500;
        o.params[ParamMaxX] = 700;
        auto form = claw.OpenEditor(o, OnLevel(1));
        const auto object = [&]() -> const Object & { return form->GetObject(); };
        const auto area = [&] {
            const auto &p = object().params;
            return Rect{p[ParamMinX], p[ParamMinY], p[ParamMaxX], p[ParamMaxY]};
        };
        const auto text = [](const char *s) { return std::string(s); };
        Check(Get(*form, "mode") == Value(text("automatic")) && Get(*form, "direction") == Value(6) && Get(*form, "distanceX") == Value(200) &&
              object().params[ParamSpeedX] == 125 && object().params[ParamZ] == 2000 && !form->Set("distanceY", 5), "elevator to the right");
        Check(form->Set("direction", 4) && area() == Rect{300, 0, 500, 0} && object().params[ParamDirection] == 4, "elevator to the left");
        Check(form->Set("distanceX", 50) && area() == Rect{450, 0, 500, 0}, "distance of an elevator");
        Check(form->Set("direction", 8) && area() == Rect{0, 400, 0, 450} && form->Set("direction", 9) && area() == Rect{500, 400, 550, 450} &&
              object().params[ParamDirection] == 3, "elevator down and to the right");
        Check(form->Set("distanceLock", true) && form->Set("distanceY", 80) && area() == Rect{500, 400, 580, 480}, "locked ratio");
        Check(!form->Set("oneWay", true) && form->Set("kind", text("start")) && object().logic == "StartElevator" && form->Set("oneWay", true) &&
              object().logic == "OneWayStartElevator" && area() == Rect{580, 480, 580, 480} && object().params[ParamDirection] == 3, "one way");
        Check(form->Move(510, 390) && area() == Rect{590, 470, 590, 470} && form->Set("kind", text("stop")) && object().logic == "StopElevator" &&
              area() == Rect{510, 390, 590, 470}, "moved elevator");
        Check(form->Set("mode", text("manual")) && form->Set("area", Numbers{1, 0, 5, 0}) && form->CanSave() && area() == Rect{1, 0, 5, 0} &&
              form->Set("area", Numbers{5, 0, 1, 0}) && !form->CanSave(), "area of an elevator");
        o.logic = "StandardElevator";
        o.params[ParamWidth] = 100;
        form = claw.OpenEditor(o, OnLevel(1));
        Check(area() == Rect{450, 0, 550, 0} && object().params[ParamWidth] == 0 && object().logic == "StandardElevator", "width of the area");

        o = {};
        o.logic = "PathElevator";
        o.params[ParamX] = 500;
        o.params[ParamY] = 400;
        o.moveRect = {6, 100, 5, 700};
        form = claw.OpenEditor(o, OnLevel(3));
        const auto steps = [&] {
            std::string result;
            for (const Rect &r : {object().moveRect, object().hitRect, object().attackRect, object().clipRect})
                for (const auto &[direction, amount] : {std::pair(r.x1, r.y1), std::pair(r.x2, r.y2)})
                    if (direction) result += std::to_string(direction) + ":" + std::to_string(amount) + " ";
            return result;
        };
        Check(Get(*form, "speed") == Value(125) && !form->GetQuestion().empty() && !form->Set("invert", {}) && !form->Set("generate", {}), "open path");
        Check(form->Set("close", {}) && form->GetQuestion().empty() && form->HasOverlay() && !form->GetOverlay().empty(), "closed path");
        Equal(steps(), text("6:100 5:700 4:100 "), "closed path");
        form->Set("step", 1);
        form->Set("add", {});
        form->Set("direction", 7);
        form->Set("amount", 30);
        Equal(steps(), text("6:100 7:30 5:700 4:100 "), "added step");
        form->Set("close", {});
        Equal(steps(), text("6:100 7:30 5:700 4:100 3:30 "), "closed again");
        form->Set("invert", {});
        Equal(steps(), text("7:30 6:100 5:700 3:30 4:100 "), "path backwards");
        form->Set("invertY", {});
        Equal(steps(), text("6:100 1:30 5:700 4:100 9:30 "), "mirrored path");
        Check(form->Set("end1", Numbers{505, 300}) && Get(*form, "step") == Value(1), "dragged step");
        Equal(steps(), text("8:100 1:30 5:700 4:100 9:30 "), "dragged step");
        form->Set("end1", Numbers{600, 400});
        Check(form->GetOthers().empty() && form->Set("generate", {}) && form->GetOthers().size() == 3 && form->Save(), "chain");
        Check(form->GetOthers()[0].params[ParamX] == 600 && form->GetOthers()[0].params[ParamY] == 400 &&
              form->GetOthers()[0].moveRect == Rect{1, 30, 5, 700} && form->GetOthers()[2].params[ParamX] == 470 &&
              form->GetOthers()[2].params[ParamY] == 430 && form->GetOthers()[2].logic == "PathElevator" &&
              object().params[ParamX] == 500, "elevators of a chain");
        o = {};
        o.logic = "PathElevator";
        form = claw.OpenEditor(o, OnLevel(3));
        for (int i = 0; i < 7; ++i) form->Set("add", {});
        Check(!form->Set("add", {}), "8 steps at most");
        for (const int direction : {6, 9, 4, 8, 6, 3, 9, 6}) {
            form->Set("direction", direction);
            const int step = std::get<int>(Get(*form, "step"));
            if (step > 1) form->Set("step", step - 1);
        }
        const auto close = std::find_if(form->GetFields().begin(), form->GetFields().end(), [](const Field &f) { return f.id == "close"; });
        Check(!close->confirm.empty() && form->Set("close", {}) && form->GetQuestion().empty(), "closing removes steps");
    }

    void Decorations(Game &claw) {
        auto context = OnLevel(1);
        context.images = [](const std::string &set) { return set == "LEVEL_SIGN1" ? std::vector<int>{1} : std::vector<int>{4, 5, 6}; };
        context.imageWidth = [](const std::string &, int id) { return id; };
        context.text = [](const std::string &) { return std::string("AB\n.C"); };
        const auto text = [](const char *s) { return std::string(s); };
        Object o;
        o.logic = "DoNothing";
        auto form = claw.OpenEditor(o, context);
        const auto object = [&]() -> const Object & { return form->GetObject(); };
        Check(!form->CanSave() && form->Set("image", text("LEVEL_BEACHWAVES")) && object().logic == "AniCycle" && object().anim == "LEVEL_BEACHWAVES" &&
              object().params[ParamI] == -1 && form->CanSave(), "animated decoration");
        Check(form->Set("place", text("front")) && form->Set("highDetail", true) && object().logic == "FrontAniCandy" &&
              form->Set("place", text("custom")) && form->Set("z", 500) && object().logic == "BehindAniCandy", "place of a decoration");
        Check(form->Set("animated", false) && object().logic == "BehindCandy" && object().params[ParamI] == 4 && object().anim.empty() &&
              Get(*form, "image") == Value(text("LEVEL_BEACHWAVES:4")), "single image");
        Check(form->Set("image", text("LEVEL_SIGN1")) && Get(*form, "animated") == Value(false), "one image isn't an animation");

        o = {};
        o.logic = "_WM_TEXT";
        o.params[ParamX] = 100;
        o.params[ParamY] = 200;
        form = claw.OpenEditor(o, context);
        const auto letters = [&] {
            std::string result;
            const auto add = [&](const Object &letter) {
                result += std::to_string(letter.params[ParamI]) + "@" + std::to_string(letter.params[ParamX]) + "," +
                          std::to_string(letter.params[ParamY]) + " ";
            };
            add(object());
            for (const auto &letter : form->GetOthers()) add(letter);
            return result;
        };
        Equal(letters(), text("1@110,210 2@111,210 38@110,223 3@148,220 "), "text");
        Check(form->Set("align", text("right")), "text to the right");
        Equal(letters(), text("1@148,210 2@149,210 38@110,223 3@148,220 "), "text to the right");
        form->Move(158, 220);
        Equal(letters(), text("1@158,220 2@159,220 38@120,233 3@158,230 "), "moved text");
        Check(!form->Set("text", 5) && form->Set("text", text(" i 1")), "changed text");
        Equal(letters(), text("9@123,220 28@139,220 "), "changed text");
        Check(form->Set("text", text("~")) && !form->CanSave() && form->GetOthers().empty(), "text without letters");
    }

    // Opens every editor on every level and tries each field; none of it may end with a script error.
    void EveryEditor(Game &claw) {
        std::set<std::string> opened, missing;
        for (const auto &logic : claw.GetInfo().logics)
            for (const char *imageSet : {"", "GAME_WARP", "GAME_DYNAMITE", "LEVEL_ROPE"})
                for (int level = 0; level <= 15; ++level) {
                    Object o;
                    o.logic = logic;
                    o.imageSet = imageSet;
                    if (!claw.GetType(o) || claw.GetType(o)->editor.empty()) break;
                    const auto &editor = claw.GetType(o)->editor;
                    const auto form = claw.OpenEditor(o, OnLevel(level));
                    if (!form) {
                        missing.insert(editor);
                        break;
                    }
                    opened.insert(editor);
                    const auto fields = form->GetFields();
                    for (const auto &field : fields) {
                        for (const auto &option : field.options) {
                            Check(!option.value.index() || form->GetFields().size(), "layout");
                            form->Set(field.id, option.value);
                        }
                        if (field.kind == Field::Checkbox) form->Set(field.id, !std::get<bool>(field.value));
                        if (field.kind == Field::Items) form->Set(field.id, Numbers{32});
                        if (field.kind == Field::Items) form->Set(field.id, Numbers{});
                        if (field.kind == Field::Number) form->Set(field.id, -7);
                        if (field.kind == Field::Button) form->Set(field.id, {});
                        if (field.kind == Field::Area) form->Set(field.id, Numbers{1, 2, 3, 4});
                        if (field.kind == Field::Image) form->Set(field.id, std::string("LEVEL_WANTED:3"));
                        if (field.kind == Field::Animation) form->Set(field.id, std::string("GAME_CYCLE50"));
                        if (field.kind == Field::Point || field.kind == Field::Vector || field.kind == Field::Handle) form->Set(field.id, Numbers{0, 0});
                    }
                    form->Save();
                    form->PrepareNext();
                }
        std::string left;
        for (const auto &editor : missing) left += editor + ' ';
        Equal(left, std::string(), "editors that are missing ");
        Equal(opened.size(), size_t(27), "scripted editors");
    }

    void Overlays(Game &claw) {
        Context context;
        context.planeWidth = 6400;
        context.planeHeight = 3200;
        Object o;
        o.params[ParamX] = 500;
        o.params[ParamY] = 1000;
        o.logic = "ClawDialogWideSoundTrigger";
        auto commands = claw.GetOverlay(o, context);
        Check(commands.size() == 1 && commands[0].kind == DrawCommand::Area && commands[0].rect == Rect{400, 968, 600, 1032} &&
              !commands[0].color, "area of a wide sound trigger");
        o.logic = "SpotAmbientSound";
        commands = claw.GetOverlay(o, context);
        Check(commands.size() == 1 && commands[0].rect == Rect{0, 360, 1140, 1640}, "area of a spot sound");
        o.logic = "Shake";
        Check(claw.GetOverlay(o, context).empty(), "no area to draw");
        o.logic = "SpringBoard";
        commands = claw.GetOverlay(o, context);
        Check(commands.size() == 3 && commands[0].rect == Rect{0, 550, 0, 0} && !commands[0].fill &&
              commands[2].values == std::vector<int>{450}, "default height of a springboard");
        o.logic = "AmbientSound";
        o.params[ParamMinX] = o.params[ParamMinY] = 1;
        o.params[ParamMaxX] = o.params[ParamMaxY] = 10;
        o.attackRect = {5, 5, 20, 20};
        commands = claw.GetOverlay(o, context);
        Check(commands.size() == 2 && commands[0].color == 0xAAFF0000 && commands[1].color == 0xAA00FF00 &&
              commands[1].text == "EditObj_Dialog.SoundRect_2", "two areas of an ambient sound");
        o.params[ParamMinX] = 0;
        commands = claw.GetOverlay(o, context);
        Check(commands.size() == 1 && commands[0].rect == Rect{5, 5, 20, 20} && commands[0].text.empty(), "one area of an ambient sound");

        Object plank;
        plank.logic = "BreakPlank";
        plank.params[ParamWidth] = 4;
        auto sprite = claw.GetSprite(plank);
        Check(sprite && sprite->copies == 4 && sprite->stepX == 64, "planks");
        plank.params[ParamX] = 1000;
        const auto plankHandles = claw.GetHandles(plank, {});
        Check(plankHandles.size() == 1 && plankHandles[0].GetPlace() == std::pair(1224., 0.) &&
              plankHandles[0].GetValueAt(1224 + 60, 50) == 5, "handle of planks");
        if (auto form = claw.OpenEditor(plank, {}); form && plankHandles.size() == 1) {
            Check(form->Set(plankHandles[0].inputs[0], 5) && form->GetObject().params[ParamWidth] == 5, "handle of planks in the window");
        } else Check(false, "window of planks");
        Object crates;
        crates.logic = "FrontStackedCrates";
        crates.params[ParamPowerup] = 33;
        crates.userRects[0] = {33, 0, 1, 0};
        sprite = claw.GetSprite(crates);
        Check(sprite && sprite->copies == 3 && sprite->stepY == -43, "stacked crates");
        crates = {};
        crates.logic = "FrontStackedCrates";
        Check(claw.GetSprite(crates)->copies == 1, "an empty stack still shows a crate");

        Object rat;
        rat.logic = "PunkRat";
        Context image;
        image.hotX = 5;
        sprite = claw.GetSprite(rat, image);
        Check(sprite && sprite->x == 0 && sprite->behind.size() == 1 && sprite->behind[0].x == -3 && sprite->behind[0].y == 15 &&
              sprite->margin == Rect{-34, 0, 15, 46}, "rat with a cannon");
        rat.drawFlags = 2;
        sprite = claw.GetSprite(rat, image);
        Check(sprite && sprite->x == -120 && sprite->behind[0].x == 12, "mirrored rat with a cannon");

        Object boss;
        boss.logic = "Raux";
        boss.params[ParamSpeedX] = 700;
        boss.params[ParamSpeedY] = 300;
        context.level = 2;
        commands = claw.GetOverlay(boss, context);
        Check(commands.size() == 2 && commands[0].imageSet == "LEVEL_GEM" && commands[1].nextToImage, "gem of a boss");
        boss.params[ParamPowerup] = 32;
        commands = claw.GetOverlay(boss, context);
        Check(commands.size() == 4 && commands[0].imageSet == "CLAW" && commands[0].frame == 401 && commands[3].offsetY == 15,
              "warp and gem of a boss");
        context.editing = true;
        Check(claw.GetOverlay(boss, context).empty(), "the window of a boss shows both");
        context.editing = false;

        Object crate;
        crate.logic = "FrontCrate";
        crate.params[ParamPowerup] = 32;
        Check(claw.GetContents(crate).unusable == std::vector<int>{32}, "warps don't work in crates");
        crate.logic = "CrabNest";
        Check(claw.GetContents(crate).count == 3 && claw.GetContents(crate).unusable.empty(), "crabs in a nest");

        Object elevator;
        elevator.logic = "Elevator";
        elevator.params[ParamX] = 200;
        elevator.params[ParamY] = 50;
        elevator.params[ParamMinX] = 100;
        elevator.params[ParamMaxX] = 300;
        context.movedX = 10;
        commands = claw.GetOverlay(elevator, context);
        Check(commands.size() == 4 && commands[0].rect == Rect{110, 0, 310, 0} && commands[3].twoHeaded &&
              commands[3].rect == Rect{110, 50, 310, 50}, "dragged elevator");
        elevator.logic = "PathElevator";
        elevator.params[ParamMinX] = elevator.params[ParamMaxX] = 0;
        elevator.params[ParamPowerup] = 1;
        commands = claw.GetOverlay(elevator, context);
        Check(!commands.empty() && commands[0].kind == DrawCommand::Arrow && commands[0].rect == Rect{212, 50, 288, 50}, "path of an elevator");
    }

    // Broken scripts mustn't take the editor down with them.
    void Mistakes() {
        namespace fs = std::filesystem;
        const auto root = fs::temp_directory_path() / "wapmap_game_scripts";
        fs::remove_all(root);
        const auto write = [&](const std::string &file, const std::string &code) {
            fs::create_directories((root / file).parent_path());
            std::ofstream(root / file, std::ios::binary) << code;
        };
        const auto load = [&](const std::string &code) {
            write("test/game.lua", code);
            messages.clear();
            return Game::Load(root, "test", [](const std::string &m) { messages.push_back(m); });
        };
        const auto rejects = [&](const std::string &code, const std::string &message) {
            const auto game = load(code);
            Check(!game && !messages.empty() && messages[0].find(message) != std::string::npos,
                  code + " -> " + (messages.empty() ? "nothing logged" : messages[0]));
        };
        rejects("return {", "expected");
        rejects("return 1", "return a table");
        rejects("return { api = 99 }", "version 99");
        rejects("while true do end", "too long");
        rejects("return include('../secret')", "invalid name");
        rejects("return include('missing')", "can't open");
        rejects("return include('game')", "include each other");
        rejects("return inherit('test')", "include each other");
        rejects("io.open('x')", "nil");
        rejects("os.execute('x')", "nil");
        rejects("load('x')", "nil");
        rejects("\x1bLua", "isn't a text file");
        Check(!Game::Load(root, "..", {}) && !Game::Load(root, "nothing", {}), "no such game");

        const auto game = load(R"(
            local kept
            return {
                api = 1, nmae = "typo",
                types = {
                    { id = "a", logics = { "A" }, sprite = function(obj) return { frame = obj.nothing } end },
                    { id = "b", logics = { "B" }, sprite = function(obj) obj.x = 5 end },
                    { id = "c", logics = { "C" }, sprite = function(obj) kept = obj end, contents = function() return { kept.x } end },
                    { id = "d", logics = { "D" }, sprite = function(obj) return setmetatable({}, { __index = error }) end },
                    { id = "e", logics = { "E" }, contents = function() while true do end end, editor = "e",
                      sprite = function(obj) return { frame = 0 / 0, copies = 1e300 } end },
                },
                toolbar = { { "missing" } }, toolbarItems = { broken = { create = function(obj) obj.x = {} end } },
                editors = { e = {
                    open = function(obj, v) v.a = 1 end,
                    layout = function(obj, v) if v.a == 3 then error("layout") end return { nil, { kind = "number", id = "a" }, false, { kind = "?" } } end,
                    changed = function(obj, v) if v.a == 2 then error("changed") end end,
                    save = function(obj) obj.logic = nil end,
                } },
            })");
        Check(game != nullptr, "a game with mistakes loads");
        if (!game) return;
        Check(messages.size() == 1 && messages[0].find("nmae") != std::string::npos, "unknown field is reported");
        const auto object = [](const char *logic) { Object o; o.logic = logic; return o; };
        const auto reported = [&](const char *text) {
            const bool result = !messages.empty() && messages.back().find(text) != std::string::npos;
            Check(result, std::string("reported: ") + text + ", last message: " + (messages.empty() ? "" : messages.back()));
            messages.clear();
        };
        Check(!game->GetSprite(object("A")), "unknown object field"); reported("no field 'nothing'");
        Check(!game->GetSprite(object("B")), "read-only object"); reported("read-only");
        game->GetSprite(object("C"));
        Check(game->GetContents(object("C")).items.empty(), "object kept for later"); reported("during the call");
        Check(game->GetSprite(object("D")).has_value(), "metatables aren't used");
        Check(game->GetContents(object("E")).items.empty(), "endless loop"); reported("too long");
        Check(game->GetSprite(object("E"))->copies == 1000, "numbers out of range");
        Check(game->GetToolbar(AtLevel(1)).empty(), "missing toolbar item"); reported("no item 'missing'");
        Check(!game->CreateObject("broken", {}), "object can't be created"); reported("number expected");
        Check(!game->CreateObject("missing", {}), "no such item"); reported("can't create");
        auto form = game->OpenEditor(object("E"), {});
        Check(form && form->GetFields().size() == 1, "unusable fields are skipped"); reported("unknown field kind");
        if (!form) return;
        Check(!form->Set("a", Value(2)) && form->GetFields().size() == 1, "error in changed");
        Check(!form->Set("a", Value(3)) && form->GetFields().size() == 1, "error in layout");
        Check(!form->Save() && form->GetObject().logic == "E", "error in save");
        Check(!game->Evaluate("return (").has_value() && game->Evaluate("return 1 + 1") == "2", "console");
        for (int i = 0; i < 20000; ++i) game->GetSprite(object("A")); // the Lua stack doesn't grow
        form.reset();
        fs::remove_all(root);
    }
}

namespace {
    // The kinds of objects and their pictures come from files next to the map; these ones are made up.
    void Lomax(Game &game) {
        const auto &info = game.GetInfo();
        Check(info.describesAssets && info.startLogic == "Start" && info.properties.size() == 3, "lomax: manifest");
        Equal(info.properties[1].fields.size(), size_t(8), "lomax: parameters");
        const std::vector<std::tuple<int, int, int>> grounds = {
            {0, 0, 0}, {128, 20, 20}, {184, 100, 100}, {161, 100, 100}, {192, 20, 20}, {201, 20, 20}, {208, 50, 0}, {218, 0, 50},
            {224, 100, 50}, {232, 50, 100}, {240, 100, 0}, {248, 0, 100}
        };
        for (const auto &[value, left, right] : grounds) {
            const auto *ground = info.GetCollision(value);
            Check(ground && ground->left == left && ground->right == right, "lomax: ground " + std::to_string(value));
        }
        Check(!info.GetCollision(1) && !info.GetCollision(127), "lomax: numbers that aren't ground");
        // The game treats these like 193, so only a tile that already has one shows it.
        Check(info.GetCollision(193)->offered && !info.GetCollision(195)->offered, "lomax: ground that isn't offered");
        Check(info.GetCollision(128)->color != info.GetCollision(160)->color, "lomax: a wall that stops nobody");
        Check(!info.GetCollision(192)->group.empty() && !info.GetCollision(192)->hint.empty(), "lomax: texts of the legend");

        MapInfo map;
        map.name = "TEST";
        map.resources = R"({"world": "TEST.json"})";
        map.room = {"2", 2, 10, 5, {"Start"}};
        map.tileSets = {"TEST-tiles-1", "other"};
        map.readFile = [](const std::string &name) -> std::optional<std::string> {
            if (name == "MAIN.json") return R"({"kinds": [
                {"name": "Items", "motions": [{"name": "UP  ", "parts": [[1, 1, 0, 0, 128]]}, {"name": "COIN", "parts": [[1, 1, 2, 0, 128]]}]},
                {"name": "Icons", "motions": [{"name": "ZWEI", "parts": [[1, 1, 3, 0, 128], [1, 1, 4, 0, 128]]}]}
            ], "pictures": {"1": {"palette": 0, "frames": [[1, 2, 3, 4]]}}})";
            if (name != "TEST.json") return {};
            return R"({"kinds": [
                {"name": "Thing", "params": 2, "motions": [{"parts": [[7, 1, -5, 3, 8], [7, 2, 0, 0, 144], [7, 1, 1, 1, 128]]}]},
                {"name": "Thing", "params": 0, "motions": [{"parts": [[7, 9, 0, 0, 128]]}]},
                {"name": "Big thing", "params": 0, "motions": [{"parts": [[7, 1, 0, 0, 128]]}]},
                {"name": "Start", "params": 0, "motions": []}
            ], "pictures": {"7": {"palette": 3, "frames": [[10, 20, 30, 40, 2, 4], [1, 2, 3, 4, 0, 0]]}}})";
        };
        const auto assets = game.GetAssets(map);
        Check(assets.has_value(), "lomax: graphics are listed");
        if (!assets) return;
        Check(assets->logics == std::vector<std::string>{"Thing", "Thing 2", "Big thing", "Start"}, "lomax: kinds");
        Equal(assets->tileSets.size(), size_t(1), "lomax: sheets of tiles");
        if (const auto tiles = assets->tileSets.find("TEST-tiles-1"); tiles != assets->tileSets.end()) {
            Equal(tiles->second.file, std::string("TEST-tiles-1.png"), "lomax: sheet");
            Equal(tiles->second.palette, std::string("TEST-palettes.png"), "lomax: palettes");
            Equal(tiles->second.row, 21, "lomax: palette of the room");
        }
        const auto thing = assets->images.find("THING");
        Check(thing != assets->images.end() && thing->second.size() == 2 && thing->second.at(1).size() == 2, "lomax: frames");
        if (thing != assets->images.end() && thing->second.count(1)) {
            const auto &part = thing->second.at(1)[0];
            Check(part.file == "TEST-pictures-3.png" && part.row == 23 && part.x == 10 && part.y == 20 && part.width == 30 &&
                  part.height == 40 && part.offsetX == -5 && part.offsetY == 3 && part.flipX && !part.flipY, "lomax: part");
            Check(thing->second.at(1)[1].flipY && !thing->second.at(1)[1].flipX, "lomax: turned over");
        }
        const auto inPot = assets->images.find("POT CONTENTS'");
        Check(inPot != assets->images.end() && inPot->second.size() == 3 && inPot->second.count(2) && inPot->second.count(9) &&
              inPot->second.count(4) && inPot->second.at(4)[0].offsetX == 3 && inPot->second.at(4)[0].file == "MAIN-pictures-0.png",
              "lomax: things in pots");
        Check(assets->images.count("BIG THING") && !assets->images.count("THING 2"), "lomax: kinds with pictures");
        Check(game.GetRoomLabel(map.room).find("(10 x 5)") != std::string::npos, "lomax: name of a room");

        Context context;
        context.hasImageSet = [&](const std::string &set) { return set.starts_with("GAME_") && assets->images.count(set.substr(5)) != 0; };
        context.object = [](int id) -> std::optional<Object> {
            if (id != 5) return {};
            Object other;
            other.params[ParamX] = 300;
            return other;
        };
        Object pot;
        pot.logic = "Pots";
        const auto potHolds = [&](int number) {
            pot.userValues[0] = number;
            const auto sprite = game.GetSprite(pot, context);
            return sprite ? sprite->front : std::vector<Sprite::Part>();
        };
        Check(potHolds(3).size() == 1 && potHolds(3)[0].frame == 4 && potHolds(200).empty() && potHolds(-9).empty(), "lomax: a pot");
        Check(potHolds(-3).size() == 3 && potHolds(-3)[0].frame == 9 && potHolds(-3)[0].x == -10 && potHolds(-3)[2].x == 10, "lomax: coins in a pot");

        Object object;
        object.logic = "Thing";
        object.params[ParamSmarts] = 1024 * 6 + 512 + 32768;
        object.params[ParamPowerup] = 5;
        object.userValues[0] = 11;
        auto sprite = game.GetSprite(object, context);
        Check(sprite && sprite->imageSet == "GAME_THING" && sprite->frame == 1, "lomax: picture");
        const auto arrows = game.GetLinkArrows(object, context);
        Check(arrows.size() == 1 && arrows[0].kind == DrawCommand::Arrow && arrows[0].rect.x2 == 300, "lomax: link");
        if (auto form = game.OpenEditor(object, context)) {
            const auto value = [&](const std::string &id) -> const Field * {
                for (const auto &field : form->GetFields()) if (field.id == id) return &field;
                return nullptr;
            };
            Check(value("parameter2") && !value("parameter3"), "lomax: number of parameters");
            Check(value("depth") && value("depth")->value == Value(6), "lomax: depth");
            Check(form->Set("depth", 1) && form->Set("appears", Value("woken")) && form->Set("parameter2", -7) && form->Save(), "lomax: saves");
            const auto &saved = form->GetObject();
            Equal(saved.params[ParamSmarts], 1024 + 512 + 32768 + 8192, "lomax: flags");
            Check(saved.userValues[0] == 11 && saved.userValues[1] == -7 && saved.params[ParamPowerup] == 5, "lomax: parameters are kept");
        } else Check(false, "lomax: window");
        // Numbers that exclude each other are one choice, and another number for the same thing isn't changed by itself.
        const auto chooses = [&](const char *logic, int flags, int option, int expected) {
            Object thing;
            thing.logic = logic;
            thing.params[ParamSmarts] = 512 + flags;
            auto form = game.OpenEditor(thing, context);
            const std::string what = std::string("lomax: choice of ") + logic + " " + std::to_string(flags);
            Check(form && FindField(*form, "choice1") && form->Save() && form->GetObject().params[ParamSmarts] == 512 + flags, what);
            Check(form && form->Set("choice1", option) && form->Save() && form->GetObject().params[ParamSmarts] == 512 + expected,
                  what + " changed");
        };
        chooses("Magic", 6, 4, 4);
        chooses("Magic", 1, 0, 0);
        chooses("Mega", 24 + 2, 6, 24 + 6);
        Object music;
        music.logic = "Music";
        if (auto form = game.OpenEditor(music, context)) {
            const auto repeated = [&](const Field &field) { return field.kind == Field::Label && field.label == form->GetTitle(); };
            Equal(form->GetTitle(), std::string("EditObj_Lomax.Category_control"), "lomax: title");
            Check(std::ranges::none_of(form->GetFields(), repeated), "lomax: the title isn't repeated");
        } else Check(false, "lomax: window of music");

        // Paths of platforms. The places were found by running the formulas of the game.
        const auto ends = [&](const char *logic, const std::vector<int> &numbers, int smarts = 0) {
            Object platform;
            platform.logic = logic;
            platform.params[ParamX] = platform.params[ParamY] = 1000;
            platform.params[ParamSmarts] = smarts;
            std::ranges::copy(numbers, platform.userValues.begin());
            std::set<std::pair<int, int>> result;
            for (const auto &command : game.GetOverlay(platform, context))
                if (command.kind == DrawCommand::Image) result.emplace(command.rect.x1 - 1000, command.rect.y1 - 1000);
            return result;
        };
        using Places = std::set<std::pair<int, int>>;
        Check(ends("Mega platform", {96, 0, 3, 0}) == Places{{-48, 0}, {48, 0}}, "lomax: platform across");
        Check(ends("Mega platform 2", {160, 80, 8, 8}) == Places{{-80, -40}, {80, 40}}, "lomax: platform aslant");
        Check(ends("Mega platform", {200, 120, 6, 3}).size() == 6, "lomax: platform with a curved way");
        Check(ends("Mega platform", {96, 0, 0, 3}).empty() && ends("Mega platform", {96, 0, 3, 50}, 4).empty(), "lomax: platform that stays");
        Check(ends("Swing", {112, 70, 2, 40}) == Places{{-52, -13}, {52, -13}}, "lomax: swing");
        Check(ends("Swing", {112, 70, 0, 40}).empty(), "lomax: swing without a pull");
        Check(ends("Skylift", {-200, 100, 440}, 2) == Places{{-440, 220}}, "lomax: skylift");
        Check(ends("Flower", {96, 40}).contains({23, 3}), "lomax: flower at rest");
        Check(ends("Rotator", {64, 1000000, 3}).size() < 100, "lomax: wheel with too many platforms");
        Object rope;
        rope.logic = "Rope";
        rope.params[ParamX] = 50;
        rope.params[ParamY] = 100;
        rope.userValues[0] = 4;
        const auto ropeLook = game.GetSprite(rope, context);
        Check(ropeLook && ropeLook->copies == 4 && ropeLook->stepY == 32 && ropeLook->front.size() == 1 && ropeLook->front[0].y == 96,
              "lomax: length of a rope");
        auto handles = game.GetHandles(rope, context);
        Check(handles.size() == 1 && handles[0].shown == std::vector{4} && handles[0].inputs[0] == "parameter1", "lomax: handle of a rope");
        if (handles.size() == 1) {
            const auto &handle = handles[0];
            Check(handle.GetPlace() == std::pair(50., 213.), "lomax: the handle is at the end of the rope");
            Check(handle.GetValueAt(50, 213 + 40) == 5 && handle.GetValueAt(999, 213 + 20) == 5 && handle.GetValueAt(50, 213 + 10) == 4 &&
                  handle.GetValueAt(50, -5000) == 1, "lomax: dragged rope");
        }
        rope.logic = "Skylift";
        rope.userValues = {-200, 100, 440};
        handles = game.GetHandles(rope, context);
        Check(handles.size() == 1 && handles[0].GetPlace() == std::pair(-390., 320.), "lomax: handle on an aslant way");
        const auto drag = [&](std::array<int, 4> numbers, double x, double y) { // from the object's place
            for (int i = 0; i < 4; ++i) rope.userValues[i] = numbers[i];
            const auto found = game.GetHandles(rope, context);
            return found.size() == 1 ? game.DragHandle(rope, found[0], 50 + x, 100 + y, context) : std::vector<int>{};
        };
        using Numbers = std::vector<int>;
        Check(drag({-200, 100, 440, 0}, -440, 220) == Numbers{-200, 100, 440, 0}, "lomax: skylift dragged to its own place");
        Check(drag({200, 0, 300, 0}, -300, -300) == Numbers{-141, -141, 300, 0}, "lomax: skylift dragged aslant");
        Check(drag({200, 0, 300, 0}, 0, 400) == Numbers{49, 194, 100, 0}, "lomax: skylift dragged straight down");
        rope.logic = "Mega platform";
        Check(drag({96, 0, 3, 0}, 48, 0) == Numbers{96, 0, 3, 0}, "lomax: platform dragged nowhere");
        Check(drag({96, 0, 3, 0}, 60, 4) == Numbers{120, 0, 3, 0}, "lomax: platform dragged along");
        Check(drag({96, 0, 3, 0}, 60, -40) == Numbers{120, 80, 3, -3}, "lomax: platform dragged aslant");
        Check(drag({96, 0, 3, 0}, 0, 40) == Numbers{0, 80, 3, 3}, "lomax: platform dragged down");
        Check(drag({200, 120, 6, -3}, -50, -60) == Numbers{100, 120, -6, -3}, "lomax: platform with a curved way dragged");
        Check(drag({96, 0, 0, 0}, 60, 0).empty(), "lomax: platform that stays has no handle");
        rope.logic = "Thing";
        Check(game.GetHandles(rope, context).empty(), "lomax: no handles");

        Object edited;
        edited.logic = "Mega platform";
        if (auto form = game.OpenEditor(edited, context)) {
            Check(form->Set("parameter1", 50) && form->GetObject().userValues[0] == 50, "lomax: number shown while editing");
            Check(form->Set("flag8", true) && form->GetObject().params[ParamSmarts] == 8, "lomax: flag shown while editing");
            Check(form->Set("choice1", 4) && form->GetObject().params[ParamSmarts] == 12, "lomax: choice shown while editing");
        } else Check(false, "lomax: window of a platform");

        // How rooms are put together comes from the script.
        map.name = map.room.map = "VILLAGE";
        map.room.number = 2;
        std::vector<int> asked;
        map.objects = [&](int room) {
            asked.push_back(room);
            Object pace;
            pace.logic = "ScrollMap";
            pace.userValues = {0, 100, 0, 50, 7, 8, 0, 0};
            Object ofPart = pace;
            ofPart.params[ParamSmarts] = 1;
            ofPart.userValues[1] = 25;
            ofPart.userValues[6] = 32; // level 3, part 2
            return room == 14 ? std::vector{pace, ofPart} : std::vector{pace};
        };
        auto scene = game.GetScene(map);
        Check(scene && scene->layers.size() == 2 && scene->layers[0].room == 3 && scene->layers[1].room == 14, "lomax: rooms behind");
        if (scene && scene->layers.size() == 2) {
            Check(scene->layers[0].scale < 1 && scene->layers[0].paceX == 1 && scene->layers[0].paceY == 0.5, "lomax: the room behind");
            Check(scene->layers[1].scale == 1 && scene->layers[1].paceX == 0.25 && scene->layers[1].x == 7, "lomax: background of the part");
            Check(!scene->loopX && !scene->loopY && scene->width == 320, "lomax: no loop");
        }
        Check(scene && !scene->front, "lomax: no room in front of the first one");
        map.room.number = 3;
        scene = game.GetScene(map);
        Check(scene && scene->front && scene->front->room == 2 && scene->front->scale < 1, "lomax: the room to go back to");
        map.room.number = 14;
        Check(!game.GetScene(map), "lomax: nothing behind the background");
        const auto roomLayers = [&](const char *name, int room) {
            Room asked;
            asked.map = name;
            asked.number = room;
            std::string all;
            for (const auto &layer : game.GetRoomLayers(asked)) all += std::to_string(layer.room) + (layer.label.find("Backdrop") != std::string::npos ? "b " : " ");
            return all;
        };
        Equal(roomLayers("VILLAGE", 1), std::string("0 1 13 14b "), "lomax: layers of a deep part");
        Equal(roomLayers("MEDIEVAL", 12), std::string("0 11b 12b 13b "), "lomax: layers of a part with backgrounds");
        Equal(roomLayers("MAP", 0), std::string(), "lomax: a room alone has no layers");
        Equal(roomLayers("VILLAGE", 99), std::string(), "lomax: unknown rooms have no layers");
        map.name = map.room.map = "WEST";
        map.room.number = 11;
        map.objects = [](int) {
            Object scrolls;
            scrolls.logic = "ForceScrolling";
            return std::vector{scrolls};
        };
        scene = game.GetScene(map);
        Check(scene && scene->loopX && !scene->loopY && scene->layers.size() == 2, "lomax: loop");

        Object bridge;
        for (const char *logic : {"Bridge", "Bret", "Hangover"}) {
            bridge.logic = logic;
            Context shown;
            shown.hasImageSet = [](const std::string &) { return true; };
            auto look = game.GetSprite(bridge, shown);
            Check(look && look->surfaces.size() > 5, "lomax: bridge to the room behind");
            if (!look || look->surfaces.empty()) continue;
            Check(look->surfaces[0].turned == (bridge.logic == "Bret"), "lomax: end of the bridge");
            Check(std::ranges::all_of(look->surfaces, [](const auto &surface) {
                return !surface.imageSet.empty() && surface.frame > 0 && std::ranges::all_of(surface.corners, [](const auto &corner) {
                    return corner.depth >= 0 && corner.depth <= 1;
                });
            }), "lomax: parts of the bridge");
            shown.hasImageSet = [](const std::string &) { return false; };
            look = game.GetSprite(bridge, shown);
            Check(look && look->surfaces.empty(), "lomax: bridge without images");
        }

        context.room.map = "VILLAGE";
        const auto leadsTo = [&](const char *logic, int room, int flags = 0) {
            context.room.number = room;
            Object door;
            door.logic = logic;
            door.params[ParamX] = 70;
            door.params[ParamSmarts] = flags;
            return game.GetDestination(door, context);
        };
        auto destination = leadsTo("Exit", 0);
        Check(destination && destination->room == 2 && destination->logic == "Start", "lomax: exit");
        Check(!leadsTo("Exit", 2), "lomax: exit of the last part");
        destination = leadsTo("Superpad", 3);
        Check(destination && destination->room == 4 && destination->x == 70, "lomax: pad to the room behind");
        destination = leadsTo("Superpad", 3, 1);
        Check(destination && destination->room == 2, "lomax: pad to the room in front");
        Check(!leadsTo("Superpad", 2, 1) && !leadsTo("Bridge", 13), "lomax: nowhere to go");
        destination = leadsTo("Bridge", 3);
        Check(destination && destination->room == 4, "lomax: bridge");
        Object end;
        end.logic = "Finish";
        Check(game.IsEnd(end), "lomax: finish");
        end.logic = "Exit";
        Check(game.IsEnd(end), "lomax: exit is an end");
        end.logic = "Bridge";
        Check(!game.IsEnd(end), "lomax: bridge isn't an end");

        Object far;
        far.logic = "Parallax 2";
        far.userValues = {160, 0, 0, 50, 0, 100, 128, 5};
        sprite = game.GetSprite(far, context);
        Check(sprite && sprite->onScreen && sprite->everyX == 160 && sprite->paceX == 0.5 && sprite->alpha == 128 && sprite->y == 5,
              "lomax: picture of the background");

        // The window of a category offers the kinds of it that the map has.
        context.logics = [] { return std::vector<std::string>{"Shark", "Skylift", "Zombie", "Doodskist"}; };
        auto enemy = game.CreateObject("enemy", context);
        Check(enemy && enemy->object.logic == "Shark", "lomax: first enemy of the map");
        if (enemy) {
            auto form = game.OpenEditor(enemy->object, context);
            Check(form && form->GetFields()[0].options.size() == 3 && form->Set("kind", Value("Doodskist")) && form->Set("parameter2", 4) &&
                  form->Save() && form->GetObject().logic == "Doodskist" && form->GetObject().userValues[0] == 60 &&
                  form->GetObject().userValues[1] == 4, "lomax: another enemy");
        }
        context.logics = {};

        object.logic = "Generator";
        object.userValues[0] = 0;
        sprite = game.GetSprite(object, context);
        Check(sprite && context.hasImageSet(sprite->imageSet) && assets->images.at(sprite->imageSet.substr(5)).count(sprite->frame), "lomax: marker");
        Equal(game.GetOverlay(object, context).size(), size_t(1), "lomax: reach");
        const std::vector<std::string> kinds = {"Thing", "Pots", "Moneybag", "Magic box", "Shark", "Spitze", "Skylift", "Rope", "Whale",
                                                "Exit", "Generator", "Timer", "Foreground"};
        for (const auto &item : game.GetToolbar(AtLevel(1))) {
            context.logics = [&] { return kinds; };
            const auto made = game.CreateObject(item.id, context);
            Check(made.has_value(), "lomax: button " + item.id);
            if (!made) continue;
            Check(!item.drawing.empty(), "lomax: icon of " + item.id);
            auto form = game.OpenEditor(made->object, context);
            if (item.id == "other") {
                Check(form && !form->CanSave() && form->Set("kind", Value("Thing")) && form->Save() && form->GetObject().logic == "Thing",
                      "lomax: the kind is chosen from those of the map");
                continue;
            }
            Check(form && form->Save(), "lomax: window of " + item.id);
            if (form) Check(Print(form->GetObject()) == Print(made->object), "lomax: saving changes nothing in " + item.id);
            context.logics = [] { return std::vector<std::string>{"Thing"}; };
            const auto none = game.CreateObject(item.id, context);
            Check(none && none->object.logic.empty(), "lomax: no " + item.id + " in this map");
        }
    }

    Context ContextOf(const MapAssets &assets) {
        Context context;
        context.hasImageSet = [&](const std::string &set) { return set.starts_with("GAME_") && assets.images.count(set.substr(5)) != 0; };
        context.object = [](int) -> std::optional<Object> { return {}; };
        context.logics = [&] { return assets.logics; };
        return context;
    }

    void MicroMan(Game &game) {
        const auto &info = game.GetInfo();
        Check(info.describesAssets && info.GetCollision(66) && !info.GetCollision(1), "microman: manifest");
        MapInfo map;
        map.name = "WORLD";
        map.resources = R"({"pictures": "TEST.json"})";
        map.room = {"1", 0, 16, 10, {"SaveDisk"}};
        map.tileSets = {"SET10"};
        map.readFile = [](const std::string &name) -> std::optional<std::string> {
            if (name != "TEST.json") return {};
            return R"({"image": "TEST.png", "frames": [
                {"filename": "SET10_FRAME001", "frame": {"x": 1, "y": 2, "w": 32, "h": 20}},
                {"filename": "SET10_FRAME002", "frame": {"x": 40, "y": 2, "w": 32, "h": 20}},
                {"filename": "SET22_FRAME001", "frame": {"x": 5, "y": 30, "w": 42, "h": 5}}
            ]})";
        };
        const auto assets = game.GetAssets(map);
        Check(assets.has_value(), "microman: graphics are listed");
        if (!assets) return;
        const auto set = assets->tiles.find("SET10");
        Check(set != assets->tiles.end() && set->second.size() == 4, "microman: tiles");
        if (set != assets->tiles.end() && set->second.count(3)) {
            const auto &part = set->second.at(3)[0];
            Check(part.file == "TEST.png" && part.x == 1 && part.width == 32 && part.flipX, "microman: mirrored tile");
        }
        const auto elevator = assets->images.find("SET22");
        Check(elevator != assets->images.end() && elevator->second.at(1)[0].offsetX == -20 && elevator->second.at(1)[0].offsetY == -1,
              "microman: pictures are around the place");
        Check(game.GetRoomLabel(map.room).find("(") != std::string::npos, "microman: name of a room");
        Check(!game.GetRoomLabel({}).empty() && info.roomLinks.left == "left" && info.roomLinks.down == "down", "microman: whole map");
        Object transporter;
        transporter.logic = "Transporter";
        transporter.userValues = {40, 50, 0, 0, 0, 0, 0, 0};
        const auto target = game.GetDestination(transporter, {});
        Check(target && !target->room && target->x == 40 && target->y == 50 && !game.IsEnd(transporter), "microman: transporter");
        transporter.userValues[0] = transporter.userValues[1] = -999;
        Check(!game.GetDestination(transporter, {}) && game.IsEnd(transporter), "microman: the end");
        Check(info.startPlace && info.startPlace->room == 0, "microman: start");

        const auto context = ContextOf(*assets);
        for (const auto &item : game.GetToolbar(AtLevel(1))) {
            const auto made = game.CreateObject(item.id, context);
            Check(made.has_value() && !item.drawing.empty(), "microman: button " + item.id);
            if (!made) continue;
            auto form = game.OpenEditor(made->object, context);
            if (item.id == "enemy") {
                Check(form && !form->CanSave() && form->Set("kind", Value("Tank")) && form->Save(), "microman: the kind is chosen");
                Check(form && form->GetObject().logic == "Tank" && form->GetObject().imageSet == "GAME_SET25", "microman: enemy");
                Check(form && form->GetTitle() == "EditObj_MicroMan.Enemy", "microman: title of a new enemy");
                if (form) form = game.OpenEditor(form->GetObject(), context);
                Check(form && form->GetTitle() == "EditObj_MicroMan.Tank", "microman: title of an enemy");
                continue;
            }
            Check(form && form->Save(), "microman: window of " + item.id);
            if (form) Check(Print(form->GetObject()) == Print(made->object), "microman: saving changes nothing in " + item.id);
        }
        // Every kind has a window that opens and doesn't change what it shows.
        for (const auto &logic : assets->logics) {
            Object object;
            object.logic = logic;
            object.imageSet = "GAME_SET22";
            object.params[ParamFaceDir] = 4;
            auto form = game.OpenEditor(object, context);
            Check(form && form->Save() && Print(form->GetObject()) == Print(object), "microman: window of " + logic);
            Check(game.GetSprite(object, context).has_value() || context.hasImageSet(object.imageSet), "microman: picture of " + logic);
        }
        Object object;
        object.logic = "Transporter";
        object.userValues[0] = 40;
        if (auto form = game.OpenEditor(object, context)) {
            Check(FindField(*form, "target") && form->Set("finishes", true) && !FindField(*form, "target") && form->Save(), "microman: end");
            Check(form->GetObject().userValues[0] == -999 && form->GetObject().userValues[1] == -999, "microman: end of the adventure");
        } else Check(false, "microman: transporter");
    }

    void BrushFiles(const std::string &data) {
        Equal(GetBrushFile("VILLAGE-TILES-1"), std::string("village-tiles-1"), "brushes: file of a tile set");
        for (const char *name : {"", "../secret", "a/b", "a\\b", "a.b", "a b", "it's"})
            Equal(GetBrushFile(name), std::string(), "brushes: a name that can't be a file: " + std::string(name));
        for (const char *world : {"VILLAGE", "ED", "BONUS", "MEDIEVAL", "HAUNTED", "WEST"}) {
            const auto file = GetBrushFile(std::string(world) + "-tiles-1");
            Check(std::ifstream(data + "/lomax/brushes/" + file + ".lua").good(), "brushes: a file for " + file);
        }
        Check(std::ifstream(data + "/microman/brushes/" + GetBrushFile("SET10") + ".lua").good(), "brushes: a file for MicroMan");
        // Scripts include files of the library by the same names as those of the game.
        for (const auto &library : std::filesystem::directory_iterator(data + "/../brush/lib"))
            for (const auto &game : std::filesystem::directory_iterator(data))
                Check(!std::filesystem::exists(game.path() / "brushes" / library.path().filename()),
                      "brushes: one name in two directories: " + library.path().filename().string());
    }

    void OwnBrushFiles(const Info &claw) {
        for (const char *file : {"c1mine.lua", "claw.LUA", "c.lua"}) Check(claw.IsBrushFile(file), std::string("brushes: a file of the user: ") + file);
        for (const char *file : {"c1wall.lua", "c10ladder.lua", "g1wall.lua", "c1mine.txt", "c", "lua", "README.md", ""})
            Check(!claw.IsBrushFile(file), std::string("brushes: not for Claw or from an older version: ") + file);
        for (const auto &file : claw.oldBrushes)
            Check(!std::ifstream(claw.directory / ".." / ".." / "brush" / (file + ".lua")).good(), "brushes: listed as old, but there: " + file);
    }

    void Gex(Game &game) {
        const auto &info = game.GetInfo();
        Check(info.describesAssets && info.collisions.size() == 125 && info.properties.size() == 5, "gex: manifest");
        const auto shaped = [&](auto accepts) { return std::ranges::any_of(info.collisions, [&](const auto &kind) { return accepts(kind); }); };
        Check(shaped([](const auto &kind) { return kind.GetShapes().size() == 2 && kind.parts.size() == 2; }), "gex: ground in two parts");
        Check(shaped([](const auto &kind) {
            const auto shapes = kind.GetShapes();
            return kind.hangs && shapes.size() == 1 && shapes[0].topLeft == 0 && shapes[0].bottomLeft != shapes[0].bottomRight;
        }), "gex: sloped ceiling");
        MapInfo map;
        map.name = "TEST";
        map.resources = R"({"tiles": "TEST_TILES.png", "objects": "TEST_OBJECTS.png", "types": "TEST.json"})";
        map.tileSets = {"TEST_TILES"};
        map.readFile = [](const std::string &name) -> std::optional<std::string> {
            if (name == "TEST.json") return R"({"pictures": [[0, 0, 10, 20], [10, 0, 30, 40]], "scripts": [["set", 1], ["goto", 3], ["show", 0, 0], ["show", 2, 0]],
                "types": [{"animations": []},
                    {"animations": [[{"parts": [[0]]}], [{}], [{}, {"parts": [[1, -5, -6, 0, 3]]}]], "threads": [0]},
                    {"animations": [[{"parts": [[0]]}], [{"parts": [[1]]}]]}]})";
            if (name == "TEST.map.json") return R"({"layers": [{"objects": [
                {"type": "2", "properties": {"value": 16697, "flags": 33280, "registers": [[13, 7]]}},
                {"type": "1", "properties": {"value": 115, "flags": 256, "registers": [[18, 4], [6, -1]]}}]}]})";
            if (name == "../GAME.json") return R"({"levels": [["Map"], ["Caves"]], "values": [
                {"act": "none", "hit": "none", "group": 0}, {}, {"act": "decor", "hit": "none", "group": 0},
                {}, {}, {"act": "script", "hit": "enemy", "group": 10}, {"act": "script", "hit": "enemy", "group": 10}]})";
            if (name == "../HERO.json") return R"({"pictures": [[1, 2, 3, 4]], "animations": [[{"parts": [[0]]}]]})";
            return {};
        };
        const auto assets = game.GetAssets(map);
        Check(assets.has_value(), "gex: graphics are listed");
        if (!assets) return;
        Check(assets->logics == std::vector<std::string>{"0", "1", "2"}, "gex: types");
        const auto tiles = assets->tileSets.find("TEST_TILES");
        Check(tiles != assets->tileSets.end() && tiles->second.file == "TEST_TILES.png", "gex: sheet of tiles");
        Check(assets->images.count("TYPE 1") && !assets->images.count("TYPE 0") && assets->images.count("POWERS"), "gex: pictures");
        if (const auto set = assets->images.find("TYPE 1"); set != assets->images.end() && set->second.count(3)) {
            const auto &part = set->second.at(3)[0];
            Check(part.x == 10 && part.width == 30 && part.offsetX == -5 && part.offsetY == -6 && part.flipX && part.flipY, "gex: part");
        } else Check(false, "gex: animation");

        auto context = ContextOf(*assets);
        context.object = [](int id) -> std::optional<Object> {
            if (id != 5) return {};
            Object other;
            other.params[ParamX] = 300;
            return other;
        };
        Object object;
        object.logic = "1";
        auto sprite = game.GetSprite(object, context);
        Check(sprite && sprite->imageSet == "GAME_TYPE 1" && sprite->frame == 3, "gex: the script tells the picture");
        object.logic = "2";
        object.params[ParamSmarts] = 0x4137;
        sprite = game.GetSprite(object, context);
        Check(sprite && sprite->imageSet == "GAME_TYPE 2" && sprite->frame == 2, "gex: fly");
        object.logic = "0";
        object.params[ParamSmarts] = 0x39;
        sprite = game.GetSprite(object, context);
        Check(sprite && sprite->imageSet == "GAME_POWERS" && sprite->frame == 1, "gex: power");
        Check(!game.IsStart(object), "gex: not the start");
        object.params[ParamSmarts] = 0x4001;
        Check(game.IsStart(object), "gex: start");
        sprite = game.GetSprite(object, context);
        Check(sprite && sprite->imageSet == "GAME_MARKERS'" && sprite->frame == 2, "gex: marker");
        object.userValues[0] = 5;
        const auto arrows = game.GetLinkArrows(object, context);
        Check(arrows.size() == 1 && arrows[0].kind == DrawCommand::Arrow && arrows[0].rect.x2 == 300, "gex: link");
        const auto &with = *game.GetInfo().GetLinkKind("with");
        Object gaps = object;
        gaps.userValues[2] = 6;
        Check(Unlink(with, gaps, 5) && gaps.userValues[0] == 0 && gaps.userValues[2] == 6 && Link(with, gaps, 8) && gaps.userValues[0] == 8 &&
              GetLinks(with, gaps) == std::vector<int>{8, 6}, "gex: places of links stay");
        if (auto form = game.OpenEditor(object, context)) {
            const auto *link = FindField(*form, "with");
            Check(link && link->value == Value(std::vector<int>{5}) && link->max == 8, "gex: links");
            Check(form->Set("fromStart", false) && form->Set("layer", 2) && form->Save(), "gex: saves");
            Check(form->GetObject().params[ParamSmarts] == 1 && form->GetObject().params[ParamZ] == 2, "gex: value and layer");
        } else Check(false, "gex: window");

        // Numbers of the game's program get names, see objects.lua; "kind": what most objects of a type are.
        const auto label = [&](const char *logic, int value, bool kind = false) {
            Object thing;
            thing.logic = logic;
            thing.params[ParamSmarts] = value;
            return game.GetObjectLabel(thing, kind);
        };
        Equal(label("2", 0x4137), std::string("EditObj_Gex.Fly"), "gex: name of a fly");
        Equal(label("2", 5), std::string("EditObj_Gex.Enemy"), "gex: name by the game's table");
        Equal(label("2", 2), std::string("EditObj_Gex.Decoration"), "gex: name of a decoration");
        Equal(label("2", 6), std::string("EditObj_Gex.Axeman"), "gex: name by looks");
        Equal(label("1", 0, true), std::string("EditObj_Gex.Door"), "gex: name of a type");

        const auto window = [&](int value) {
            Object thing;
            thing.logic = "2";
            thing.params[ParamSmarts] = value;
            return game.OpenEditor(thing, context);
        };
        if (auto form = window(0x78)) {
            Check(form->Set("register19flag16", true) && form->Set("register19flag1", true) && form->Set("register13", 30) && form->Save(),
                  "gex: a platform");
            const auto &saved = form->GetObject();
            Check(saved.params[ParamTweakY] == 17 && saved.params[ParamPoints] == 65536, "gex: flags and speed of the path");
        } else Check(false, "gex: window of a platform");
        if (auto form = window(0x73)) {
            const auto *level = FindField(*form, "register6");
            Check(level && level->options.size() == 3 && form->Set("register6", 1) && form->Save(), "gex: levels by name");
            Equal(form->GetTitle(), std::string("EditObj_Gex.Door"), "gex: title");
        } else Check(false, "gex: window of a door");

        for (const auto &item : game.GetToolbar(AtLevel(1))) {
            const auto made = game.CreateObject(item.id, context);
            Check(made.has_value() && !item.drawing.empty(), "gex: button " + item.id);
            if (!made) continue;
            auto form = game.OpenEditor(made->object, context);
            if (item.id == "door") {
                Check(made->object.logic == "1" && made->object.params[ParamSmarts] == 115 && made->object.params[ParamZ] == 1,
                      "gex: a door like those of the level");
                Check(form && FindField(*form, "register18") && FindField(*form, "register18")->value == Value(0), "gex: numbers aren't copied");
            }
            if (made->object.logic.empty()) {
                Check(form && !form->CanSave() && form->Set("kind", Value("2")) && form->Save(), "gex: the type is chosen for " + item.id);
                if (form && item.id == "fly") Equal(form->GetTitle(), std::string("EditObj_Gex.Fly"), "gex: title after the type is chosen");
                if (form && item.id == "fly") Check(form->GetObject().params[ParamSmarts] % 16384 == 0x137, "gex: the value of the button stays");
                if (form && item.id == "other") {
                    Check(form->GetObject().params[ParamSmarts] == 16697, "gex: the value of the level");
                    form = game.OpenEditor(made->object, context);
                    Check(form->Set("kind", Value("1")) && form->Set("kind", Value("2")) && form->Save() &&
                              form->GetObject().params[ParamSmarts] == 16697, "gex: another type changes the value");
                }
                continue;
            }
            Check(form && form->Save(), "gex: window of " + item.id);
            if (form) Check(Print(form->GetObject()) == Print(made->object), "gex: saving changes nothing in " + item.id);
        }
    }
}

int main(int argc, char **argv) {
    if (argc != 3) return 2;
    Registry games;
    games.Load(argv[1], [](const std::string &m) { messages.push_back(m); });
    for (const auto &m : messages) std::cerr << m << '\n';
    Check(messages.empty(), "scripts load without complaints");
    for (const char *id : {"claw", "claw2", "gruntz", "getmedieval", "lomax", "microman", "gex"})
        if (!games.Find(id)) {
            std::cerr << "missing game " << id << '\n';
            return 1;
        }
    Manifests(games);
    BrushFiles(argv[1]);
    OwnBrushFiles(games.Find("claw")->GetInfo());
    Legacy(games, argv[2]);
    Editors(*games.Find("claw"));
    Gruntz(*games.Find("gruntz"));
    GetMedieval(*games.Find("getmedieval"));
    Lomax(*games.Find("lomax"));
    MicroMan(*games.Find("microman"));
    Gex(*games.Find("gex"));
    for (const auto &game : games.GetGames()) {
        if (game->GetInfo().describesAssets) continue; // logics come with the map
        const auto &logics = game->GetInfo().logics;
        Check(logics.size() > 50, game->GetInfo().id + " has its own list of logics");
        Equal(std::set<std::string>(logics.begin(), logics.end()).size(), logics.size(), game->GetInfo().id + " has no logic twice");
    }
    for (auto test : {Pickups, Containers, Enemies, Hazards, Resources, Repetitions, Untouched, Sounds, Elevators, Decorations, EveryEditor, Overlays}) test(*games.Find("claw"));
    for (const auto &m : messages) std::cerr << m << '\n';
    Check(messages.empty(), "scripts run without errors");
    Mistakes();
    std::cout << checks << " checks, " << failures << " failed\n";
    return failures ? 1 : 0;
}
