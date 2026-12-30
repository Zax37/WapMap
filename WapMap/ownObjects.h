#ifndef H_OWN_OBJECTS
#define H_OWN_OBJECTS

#include "games/gameObject.h"
#include <string>
#include <vector>

// An object that the user added to the toolbar of one map, with all its parameters. New ones are copies of it. The list is
// saved inside the map, next to guide lines and favourite places.
struct cOwnObject {
    std::string name;
    Games::Object object; // with the place it was taken from, so that areas set in its parameters can follow a copy
    std::string properties; // JSON; what the game keeps under its own names in a *.map.json
};

std::string WriteOwnObjects(const std::vector<cOwnObject> &objects); // as a JSON list

// Leaves out what can't be understood.
std::vector<cOwnObject> ReadOwnObjects(const std::string &json);

#endif
