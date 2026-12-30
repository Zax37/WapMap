#ifndef H_C_GAMES_EDITOR
#define H_C_GAMES_EDITOR

#include "game.h"
#include "wwdObject.h"
#include "../../shared/cWWD.h"

class hgeSprite;

// Translates between game scripts and the editor.
namespace Games {
    Object ToScriptAsDrawn(WWD::Object &object); // with the position, image and flip shown on the map right now

    Room ToScript(const WWD::MapFormat::Room &room, int number, WWD::Parser &map);

    // What scripts get about a map: everything but its files.
    MapInfo DescribeMap(WWD::Parser &map);

    // An empty description for games without a script.
    const Info &GetInfo(WWD::GAME game);

    // Whether windows with properties of the map and of its planes show a field: the game has to use it, and the file has to
    // have a place for it. Names are those of "mapFields" and "planeFields" in game.lua.
    bool HasMapField(WWD::Parser &map, const std::string &field);
    bool HasPlaneField(WWD::Parser &map, const std::string &field);
    bool HasPlaneFields(WWD::Parser &map); // any of them

    // Makes maps recognized by the scripts, and finds where the games are installed.
    void Attach(const Registry &registry);
    void FindInstallations();

    // The first of the games offered to the user.
    WWD::GAME GetDefaultGame();

    // The object that shows the starting position of the player.
    WWD::Object *MakeStartMarker(WWD::Parser *map);

    // icon.png, iconBig.png and levels.png (icons of the levels next to each other) from the game's directory.
    hgeSprite *GetGameIcon(WWD::GAME game, int level = 0);

    // The one from the files of the game when they are around the map, see GameInfo::icons.
    hgeSprite *GetMapIcon(WWD::GAME game, int level, const std::string &map);
    hgeSprite *GetBigGameIcon(WWD::GAME game);

    // From a file with the icon of a toolbar button and, to the right of it, the one for menus. Null when it can't be read.
    hgeSprite *GetToolbarIcon(const std::string &drawing, bool forMenu);

    // One of the menu icons in the icons directory, for things that games have in common.
    hgeSprite *GetEditorIcon(const std::string &name);

    // Reads the header of the map. "known" tells whether it's a map of a supported game.
    hgeSprite *GetFileIcon(const char *path, bool *known = nullptr);

    const ObjectType *GetType(const Game *game, WWD::Object &object); // null without a script too

    // "Section.Key" is looked up in the language file, also in braces inside of a longer text. Anything else is shown as
    // it is.
    std::string GetText(const std::string &text);

    // Icons go by the names of their constants. Unknown ones are shown as a star.
    int GetIcon(const std::string &name);
    hgeSprite *GetMenuIcon(const std::string &name);
}

#endif
