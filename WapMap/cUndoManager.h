#ifndef H_C_UNDO_MANAGER
#define H_C_UNDO_MANAGER

#include "../shared/cHistory.h"

struct DocumentData;

class cObjectQuadTree;

namespace State {
    struct PlaneData;
}

// The undo history of an open map. Recording and applying steps is in WWD::History; this keeps the editor's own data
// (objects' user data, quad trees, selection, windows) in step with the map. Use it through EditingWW::Undo...().
class cUndoManager : private WWD::History::Host, public WWD::History {
private:
    struct PlaneView {
        std::string name;
        bool draw, drawGrid, drawBoundary, drawObjects;
    };

    DocumentData *m_doc;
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

public:
    explicit cUndoManager(DocumentData *doc);

    // Translated name of the step
    const char *GetLabel(size_t step) const;
};

#endif
