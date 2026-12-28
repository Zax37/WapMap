#ifndef H_C_GAMES_EDITOR
#define H_C_GAMES_EDITOR

#include "game.h"
#include "../../shared/cWWD.h"

class hgeSprite;

// Translates between game scripts and the editor.
namespace Games {
    Object ToScript(WWD::Object &object);
    Object ToScriptAsDrawn(WWD::Object &object); // with the position, image and flip shown on the map right now
    void FromScript(const Object &source, WWD::Object &object); // leaves the user data and metadata alone

    const ObjectType *GetType(const Game *game, WWD::Object &object); // null without a script too

    // "Section.Key" is looked up in the language file, also in braces inside of a longer text. Anything else is shown as
    // it is.
    std::string GetText(const std::string &text);

    // Icons go by the names of their constants. Unknown ones are shown as a star.
    int GetIcon(const std::string &name);
    hgeSprite *GetMenuIcon(const std::string &name);
}

#endif
