#ifndef H_C_UNDO_MANAGER
#define H_C_UNDO_MANAGER

#include "../shared/cHistory.h"
#include "../shared/locationHistory.h"
#include "games/game.h"
#include <memory>
#include <optional>
#include <set>
#include <utility>
#include <vector>

struct DocumentData;

class cObjectQuadTree;

namespace State {
    struct PlaneData;
}

class cUndoManager;

// Which of the things that the game shows together with the open room are drawn, see cRoomScene.
struct cSceneVisibility {
    std::set<int> hiddenRooms;
    bool loops = true;
};

// A map in the common format gets a new parser when another room is opened or the levels it can use change. The former
// ones wait here with their steps, so that undoing can go back to them; opening each of the further ones is a step too.
class cMapVersions {
public:
    struct Version {
        WWD::Parser *parser = nullptr;
        cUndoManager *history = nullptr;
        std::string label; // of the step that opened it
        bool isRoom = false; // whether that step showed another room
        float cameraX = 0, cameraY = 0, zoom = 1; // when it was left
        int plane = 0;
    };

    static constexpr size_t MaxVersions = 16;

    std::vector<Version> list; // the active one belongs to the document, which also deletes it
    size_t active = 0;

    cLocationHistory places; // where the view was in all rooms

    // Rooms that are layers of the opened one, or of the one that it was opened from. The first number is of the room
    // that they were last checked for.
    std::optional<std::pair<int, std::vector<Games::RoomLayer>>> roomLayers;
    cSceneVisibility sceneVisibility; // in all rooms
    std::optional<cLocationHistory::Place> layerPlace; // where the view was when a background was chosen

    cMapVersions() = default;

    ~cMapVersions() { KeepOnlyActive(); }

    cMapVersions(const cMapVersions &) = delete;

    cMapVersions &operator=(const cMapVersions &) = delete;

    void KeepOnlyActive();

    void DropLater();

    void DropFirst();
};

// The undo history of an open map. Recording and applying steps is in WWD::History; this keeps the editor's own data
// (objects' user data, quad trees, selection, windows) in step with the map. Use it through EditingWW::Undo...().
class cUndoManager : private WWD::History::Host, public WWD::History {
private:
    struct PlaneView {
        std::string name;
        bool draw, drawGrid, drawBoundary, drawObjects;
    };

    DocumentData *m_doc; // null while another version of the map is open
    cMapVersions *m_versions = nullptr;
    std::string m_extra; // the locations at that time
    std::vector<PlaneView> m_planeViews;
    std::string m_activePlane;

    bool IsActive() const;

    // The document's own copies of these are updated only when another one is chosen.
    const std::vector<State::PlaneData *> &GetPlaneData() const;

    WWD::Object *GetStartMarker() const;

    cObjectQuadTree *GetQuadTree(WWD::Plane *plane) const;

    void ObjectInserted(WWD::Object *obj, WWD::Plane *plane, int index) override;

    void ObjectRemoving(WWD::Object *obj, WWD::Plane *plane, int index) override;

    void ObjectModified(WWD::Object *obj, WWD::Plane *plane) override;

    void ObjectsChanged(WWD::Plane *plane, int planeIndex) override;

    void TilesChanged(WWD::Plane *plane, int planeIndex) override;

    void TileAttribsChanged() override;

    void PropertiesChanged() override;

    void PlanesReplacing() override;

    void PlanesReplaced() override;

    // The favourite locations
    std::string SaveExtra() override;

    void LoadExtra(const std::string &data) override;

    void StepAdded() override;

    void Cleared() override;

    // How many steps are in the versions before this one, together with those that opened the versions.
    size_t GetEarlierSteps() const;

public:
    explicit cUndoManager(DocumentData *doc);

    void SetVersions(cMapVersions *versions) { m_versions = versions; }

    void Attach(DocumentData *doc);

    void Detach();

    // These cover all versions of the map; the ones of WWD::History cover only this one.
    bool CanUndo() const { return !IsRecording() && GetPosition() > 0; }

    bool CanRedo() const { return !IsRecording() && GetPosition() < GetStepsCount(); }

    size_t GetPosition() const { return GetEarlierSteps() + History::GetPosition(); }

    size_t GetStepsCount() const;

    // Where a position is: the version and the position in its own history.
    std::pair<size_t, size_t> Locate(size_t position) const;

    void MarkSaved();

    void MarkChanged();

    // Only within this version. False when the history had to be forgotten.
    bool MoveTo(size_t ownPosition);

    // Translated name of the step
    std::string GetLabel(size_t step) const;
};

#endif
