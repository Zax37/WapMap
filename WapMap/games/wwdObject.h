#ifndef H_C_GAMES_WWDOBJECT
#define H_C_GAMES_WWDOBJECT

#include "gameObject.h"
#include "../../shared/cWWD.h"

// Objects of maps as game scripts see them. Doesn't need the editor.
namespace Games {
    Object ToScript(WWD::Object &object);
    void FromScript(const Object &source, WWD::Object &object); // leaves the user data and metadata alone
}

#endif
