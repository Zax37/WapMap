#include "cUndoManager.h"
#include "cMDI.h"
#include "cObjectUserData.h"
#include "globals.h"
#include "langID.h"
#include "states/editing_ww.h"
#include "windows/goToLocation.h"
#include "windows/tilePicker.h"
#include <algorithm>
#include <sstream>

cUndoManager::cUndoManager(DocumentData *doc) : History(doc->hParser, this), m_doc(doc) {}

static void Delete(const cMapVersions::Version &version) {
    delete version.history;
    delete version.parser;
}

void cMapVersions::DropLater() {
    while (list.size() > active + 1) {
        Delete(list.back());
        list.pop_back();
    }
}

void cMapVersions::DropFirst() {
    if (!active) return;
    Delete(list.front());
    list.erase(list.begin());
    --active;
}

void cMapVersions::KeepOnlyActive() {
    DropLater();
    while (active) DropFirst();
}

void cUndoManager::StepAdded() {
    if (m_doc && m_versions) m_versions->DropLater();
}

void cUndoManager::Cleared() {
    if (m_doc && m_versions) m_versions->KeepOnlyActive();
}

void cUndoManager::Attach(DocumentData *doc) {
    m_doc = doc;
    LoadExtra(m_extra);
}

void cUndoManager::Detach() {
    End();
    m_extra = SaveExtra();
    m_doc = nullptr;
}

size_t cUndoManager::GetEarlierSteps() const {
    size_t steps = 0;
    if (m_versions)
        for (size_t i = 0; i < m_versions->active; ++i)
            steps += m_versions->list[i].history->History::GetStepsCount() + 1;
    return steps;
}

size_t cUndoManager::GetStepsCount() const {
    size_t steps = GetEarlierSteps() + History::GetStepsCount();
    if (m_versions)
        for (size_t i = m_versions->active + 1; i < m_versions->list.size(); ++i)
            steps += m_versions->list[i].history->History::GetStepsCount() + 1;
    return steps;
}

std::pair<size_t, size_t> cUndoManager::Locate(size_t position) const {
    if (!m_versions) return {0, position};
    size_t version = 0;
    for (; version + 1 < m_versions->list.size(); ++version) {
        const size_t steps = m_versions->list[version].history->History::GetStepsCount();
        if (position <= steps) break;
        position -= steps + 1;
    }
    return {version, position};
}

void cUndoManager::MarkSaved() {
    History::MarkSaved();
    if (!m_versions) return;
    // The end of a version and the beginning of the next one are the same map.
    auto &list = m_versions->list;
    const size_t active = m_versions->active;
    for (size_t i = 0; i < list.size(); ++i)
        if (i != active) list[i].history->History::MarkChanged();
    for (size_t i = active; i > 0 && list[i].history->IsSavedAt(0); --i)
        list[i - 1].history->MarkSavedAt(list[i - 1].history->History::GetStepsCount());
    for (size_t i = active; i + 1 < list.size() && list[i].history->IsSavedAt(list[i].history->History::GetStepsCount()); ++i)
        list[i + 1].history->MarkSavedAt(0);
}

void cUndoManager::MarkChanged() {
    History::MarkChanged();
    if (m_versions)
        for (auto &version : m_versions->list) version.history->History::MarkChanged();
}

bool cUndoManager::MoveTo(size_t ownPosition) {
    while (History::GetPosition() > ownPosition) if (!Undo()) return false;
    while (History::GetPosition() < ownPosition) if (!Redo()) return false;
    return true;
}

std::string cUndoManager::GetLabel(size_t step) const {
    const auto [version, own] = Locate(step);
    const auto *history = m_versions ? m_versions->list[version].history : this;
    if (own == history->History::GetStepsCount()) return m_versions->list[version + 1].label;
    const auto &key = history->GetDescription(own);
    return GV->Lang->GetStringS(L"History", std::wstring(key.begin(), key.end()).c_str());
}

bool cUndoManager::IsActive() const {
    return GV->editState->MDI && GV->editState->MDI->GetActiveDoc() == m_doc;
}

const std::vector<State::PlaneData *> &cUndoManager::GetPlaneData() const {
    return IsActive() ? GV->editState->hPlaneData : m_doc->hPlaneData;
}

WWD::Object *cUndoManager::GetStartMarker() const {
    return IsActive() ? GV->editState->hStartingPosObj : m_doc->hStartingPosObj;
}

void cUndoManager::ObjectRemoving(WWD::Object *obj, WWD::Plane *, int index) {
    if (!m_doc) return; // the document will make its data when it gets this version
    if (IsActive()) {
        GV->editState->NotifyObjectDeletion(obj, index);
        return;
    }
    std::erase(m_doc->vObjectsPicked, obj);
    GetUserDataFromObj(obj)->ClearCellReferences();
    delete GetUserDataFromObj(obj);
}

cObjectQuadTree *cUndoManager::GetQuadTree(WWD::Plane *plane) const {
    for (int i = 0; i < m_doc->hParser->GetPlanesCount(); ++i)
        if (m_doc->hParser->GetPlane(i) == plane) return GetPlaneData()[i]->ObjectData.hQuadTree;
    return nullptr;
}

void cUndoManager::ObjectInserted(WWD::Object *obj, WWD::Plane *plane, int) {
    if (!m_doc) return;
    obj->SetUserData(new cObjUserData(obj));
    if (auto *tree = GetQuadTree(plane)) tree->UpdateObject(obj);
}

void cUndoManager::ObjectModified(WWD::Object *obj, WWD::Plane *plane) {
    if (!obj->GetUserData()) return;
    GetUserDataFromObj(obj)->SyncToObj();
    // a different image can take different cells of the tree
    if (auto *tree = GetQuadTree(plane)) tree->UpdateObject(obj);
}

void cUndoManager::ObjectsChanged(WWD::Plane *, int) {
    if (!m_doc || !IsActive()) return;
    GV->editState->UpdateSearchResults();
    if (GV->editState->hwinLocationsBrowser->isOpened()) GV->editState->hwinLocationsBrowser->RefreshLists();
}

void cUndoManager::TilesChanged(WWD::Plane *, int planeIndex) {
    if (m_doc) GetPlaneData()[planeIndex]->bUpdateBuffer = true;
}

void cUndoManager::TileAttribsChanged() {
    if (m_doc && IsActive() && GV->editState->itpSelectedTile >= 0) GV->editState->SyncAttribMenuWithTile();
}

void cUndoManager::PropertiesChanged() {
    if (!m_doc) return;
    auto *marker = GetStartMarker();
    marker->SetParam(WWD::Param_LocationX, m_doc->hParser->GetStartX());
    marker->SetParam(WWD::Param_LocationY, m_doc->hParser->GetStartY());
    GetUserDataFromObj(marker)->SyncToObj();
    if (IsActive()) GV->editState->SyncWorldOptionsWithParser();
}

void cUndoManager::PlanesReplacing() {
    if (!m_doc) return;
    auto *editor = GV->editState;
    if (IsActive()) {
        editor->hwinTilePicker->HandleBrushSwitch(m_doc->iBrushPicked, EWW_TILE_NONE);
        m_doc->iBrushPicked = EWW_TILE_NONE;
        editor->vObjectsPicked.clear();
        editor->vObjectsHL.clear();
        editor->vObjectsBrushCB.clear();
        editor->vObjSearchResults.clear();
        editor->vTileGhosting.clear();
        editor->selectionKeyObject = nullptr;
        m_doc->iSelectedPlane = editor->GetActivePlaneID();
        // the order of the planes may be changed only in the editor
        m_doc->hPlaneData = editor->hPlaneData;
        m_doc->hStartingPosObj = editor->hStartingPosObj;
    }
    m_doc->vObjectsPicked.clear();
    m_planeViews.clear();
    auto *active = m_doc->hParser->GetPlane(m_doc->iSelectedPlane);
    m_activePlane = active ? active->GetName() : "";

    GetUserDataFromObj(m_doc->hStartingPosObj)->ClearCellReferences();
    for (int i = 0; i < m_doc->hParser->GetPlanesCount(); ++i) {
        auto *plane = m_doc->hParser->GetPlane(i);
        auto *data = m_doc->hPlaneData[i];
        m_planeViews.push_back({plane->GetName(), data->bDraw, data->bDrawGrid, data->bDrawBoundary, data->bDrawObjects});
        for (int j = 0; j < plane->GetObjectsCount(); ++j) {
            auto *obj = plane->GetObjectByIterator(j);
            if (!obj->GetUserData()) continue;
            GetUserDataFromObj(obj)->ClearCellReferences();
            delete GetUserDataFromObj(obj);
            obj->SetUserData(nullptr);
        }
        if (!data->ObjectData.bEmpty) delete data->ObjectData.hQuadTree;
        delete data->hRB;
        delete data;
    }
    m_doc->hPlaneData.clear();
}

void cUndoManager::PlanesReplaced() {
    if (!m_doc) return;
    auto *parser = m_doc->hParser;
    m_doc->iSelectedPlane = -1;
    for (int i = 0; i < parser->GetPlanesCount(); ++i) {
        auto *plane = parser->GetPlane(i);
        const bool main = plane == parser->GetMainPlane();
        if (plane->GetName() == m_activePlane) m_doc->iSelectedPlane = i;

        auto *data = new State::PlaneData();
        data->bDraw = data->bDrawObjects = true;
        data->bDrawGrid = data->bDrawBoundary = false;
        for (const auto &view : m_planeViews)
            if (view.name == plane->GetName()) {
                data->bDraw = view.draw;
                data->bDrawGrid = view.drawGrid;
                data->bDrawBoundary = view.drawBoundary;
                data->bDrawObjects = view.drawObjects;
            }
        data->hRB = nullptr;
        data->ObjectData.bEmpty = !main && !plane->GetObjectsCount();
        data->ObjectData.hQuadTree = nullptr;
        for (int j = 0; j < plane->GetObjectsCount(); ++j) {
            auto *obj = plane->GetObjectByIterator(j);
            obj->SetUserData(new cObjUserData(obj));
        }
        if (!data->ObjectData.bEmpty) data->ObjectData.hQuadTree = new cObjectQuadTree(plane, m_doc->hSprBank);
        if (main) data->ObjectData.hQuadTree->UpdateObject(m_doc->hStartingPosObj);
        m_doc->hPlaneData.push_back(data);
    }
    if (m_doc->iSelectedPlane < 0)
        for (int i = 0; i < parser->GetPlanesCount(); ++i)
            if (parser->GetPlane(i) == parser->GetMainPlane()) m_doc->iSelectedPlane = i;
    m_planeViews.clear();
    if (IsActive()) GV->editState->PlanesReplaced();
}

std::string cUndoManager::SaveExtra() {
    if (!m_doc) return m_extra;
    std::ostringstream data;
    for (const auto &location : m_doc->vFavLocations)
        data << location.X << ' ' << location.Y << ' ' << location.Name.size() << ' ' << location.Name;
    return data.str();
}

void cUndoManager::LoadExtra(const std::string &data) {
    if (!m_doc) {
        m_extra = data;
        return;
    }
    std::istringstream stream(data);
    m_doc->vFavLocations.clear();
    stLocation location;
    size_t length;
    while (stream >> location.X >> location.Y >> length) {
        stream.get();
        location.Name.resize(length);
        stream.read(location.Name.data(), std::streamsize(length));
        m_doc->vFavLocations.push_back(location);
    }
    if (IsActive()) GV->editState->hwinLocationsBrowser->RefreshLists();
}
