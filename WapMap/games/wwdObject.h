#ifndef H_C_GAMES_WWDOBJECT
#define H_C_GAMES_WWDOBJECT

#include "gameObject.h"
#include "../../shared/cWWD.h"

// Objects of maps as game scripts see them. Doesn't need the editor.
namespace Games {
    Object ToScript(WWD::Object &object);
    void FromScript(const Object &source, WWD::Object &object); // leaves the user data and metadata alone

    // Moves the area from an object's parameters, or its attack rectangle. 0 means that there is no limit on that side.
    void MoveArea(WWD::Object &object, int dx, int dy, bool attackRect);

    // Whether something can stand on a tile, at least on a part of it. `attributes` can be null.
    bool CanStandOn(WWD::TileAttrib *attributes);
}

#endif
