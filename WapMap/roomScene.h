#ifndef H_C_ROOMSCENE
#define H_C_ROOMSCENE

#include "cUndoManager.h"
#include "games/game.h"
#include "../shared/cWWD.h"
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

class hgeSprite;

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
    bool CanLoop() const { return info.loopX || info.loopY; }
    bool LoopsX() const { return info.loopX && visibility.loops; }
    bool LoopsY() const { return info.loopY && visibility.loops; }

    // Rooms of which something is drawn, the nearest first.
    std::vector<int> GetRooms() const;
    bool IsFront(int room) const { return info.front && info.front->room == room; }
    bool IsShown(int room) const { return !visibility.hiddenRooms.contains(room); }
    const cSceneVisibility &GetVisibility() const { return visibility; }
    void SetVisibility(const cSceneVisibility &value) { visibility = value; }

    // Draws the rooms behind in the area of the edited one, as they look when the game's screen is in the middle of
    // the view.
    void DrawBehind(State::EditingWW &state) const;

    // Draws what leads from here to the room in front.
    void DrawFront(State::EditingWW &state) const;

    // Where a layer that is this room has what is seen at a place of the edited map, when the game's screen is around it.
    std::optional<std::pair<double, double>> GetPlaceInLayer(int room, double x, double y) const;

    // Something drawn by DrawFront.
    struct Passage {
        Games::Destination destination;
        float x1 = 0, y1 = 0, x2 = 0, y2 = 0; // on the view
    };

    // The one at a place of the view.
    std::optional<Passage> FindPassage(State::EditingWW &state, float x, float y) const;

private:
    class Projection;

    // What of the edited map is seen, without what is beyond its edges.
    struct Area {
        double x1 = 0, y1 = 0, x2 = 0, y2 = 0;
        int left = 0, top = 0, right = 0, bottom = 0; // in pixels of the view

        bool IsEmpty() const { return right <= left || bottom <= top; }
    };

    Area GetArea(State::EditingWW &state) const;

    // The left upper corner of the game's screen.
    std::pair<double, double> GetCamera(State::EditingWW &state) const;

    // Whether what leads from the room in front is drawn.
    bool ShowsWaysBack() const { return !waysBack.empty() && IsShown(info.front->room); }

    Games::Scene info;
    cSceneVisibility visibility;
    std::shared_ptr<WWD::Parser> front;
    std::vector<WWD::Object *> waysBack; // objects of the room in front that lead here

    struct Layer {
        Games::SceneLayer info;
        std::shared_ptr<WWD::Parser> map;
    };

    std::vector<Layer> layers;

    const std::vector<DWORD> &GetRowColors(const std::vector<std::pair<std::string, hgeSprite *>> &parts) const;
    mutable std::map<std::string, std::vector<DWORD>> rowColors; // by the names of the pictures
};

#endif
