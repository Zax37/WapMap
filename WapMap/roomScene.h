#ifndef H_C_ROOMSCENE
#define H_C_ROOMSCENE

#include "games/game.h"
#include "../shared/cWWD.h"
#include <map>
#include <memory>
#include <vector>

namespace State {
    class EditingWW;
}

// What the game shows together with the edited room: rooms behind it, and the room itself again where it loops. It's only
// a picture, nothing of it gets to the map.
class cRoomScene {
public:
    // Never null.
    static std::shared_ptr<cRoomScene> Load(WWD::Parser &map, Games::Game *game);

    bool HasLayers() const { return !layers.empty(); }
    bool LoopsX() const { return info.loopX; }
    bool LoopsY() const { return info.loopY; }

    // Draws the rooms behind in the area of the edited one, as they look when the game's screen is in the middle of
    // the view.
    void DrawBehind(State::EditingWW &state) const;

private:
    // Things between the edited room and the one behind it. The center is the place of the map that they get closer to.
    void DrawSurfaces(State::EditingWW &state, double centerX, double centerY) const;

    struct Layer {
        Games::SceneLayer info;
        std::shared_ptr<WWD::Parser> map;
    };

    Games::Scene info;
    std::vector<Layer> layers;
};

#endif
