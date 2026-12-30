// Handles of the selected object that change its numbers when dragged on the map, described by game scripts.
#include "../editing_ww.h"
#include "../../cObjectUserData.h"
#include "../../games/editor.h"

extern HGE *hge;

std::vector<Games::Handle> State::EditingWW::GetScriptHandles(WWD::Object *obj) {
    auto *game = GetGameScript();
    if (!game || obj == hStartingPosObj) return {};
    const auto object = Games::ToScriptAsDrawn(*obj);
    return game->GetHandles(object, GetScriptContext(object.params[Games::ParamX], object.params[Games::ParamY]));
}

const Games::Handle *State::EditingWW::FindScriptHandle(const std::vector<Games::Handle> &handles, float screenX, float screenY) {
    std::vector<HandlePlace> places;
    for (const auto &handle : handles) places.push_back(handle.GetPlace());
    const int found = FindHandle(places, screenX, screenY);
    return found < 0 ? nullptr : &handles[found];
}

void State::EditingWW::RenderScriptHandles(WWD::Object *obj, const std::string &dragged) {
    for (const auto &handle : GetScriptHandles(obj)) {
        const auto place = handle.GetPlace();
        RenderHandle(place);
        if (handle.field != dragged) continue;
        const int x = Wrd2ScrX(GetActivePlane(), place.first), y = Wrd2ScrY(GetActivePlane(), place.second);
        GV->fntMyriad16->printf(x + 13, y - 7, HGETEXT_LEFT, "~l~%d", 0, handle.value);
        GV->fntMyriad16->printf(x + 12, y - 8, HGETEXT_LEFT, "~y~%d", 0, handle.value);
    }
}

bool State::EditingWW::ShowHandleCursor(float screenX, float screenY) {
    if (iMode != EWW_MODE_OBJECT || iActiveTool != EWW_TOOL_NONE || vObjectsPicked.size() != 1) return false;
    const auto handles = GetScriptHandles(vObjectsPicked[0]);
    const auto *handle = FindScriptHandle(handles, screenX, screenY);
    if (handle) SetHandleCursor(handle->stepX, handle->stepY);
    return handle != nullptr;
}

bool State::EditingWW::GrabHandle(float screenX, float screenY) {
    if (hDraggedHandle.object || iMode != EWW_MODE_OBJECT || iActiveTool != EWW_TOOL_NONE || vObjectsPicked.size() != 1) return false;
    auto *object = vObjectsPicked[0];
    const auto handles = GetScriptHandles(object);
    const auto *handle = FindScriptHandle(handles, screenX, screenY);
    if (!handle) return false;
    const auto [x, y] = handle->GetPlace();
    hDraggedHandle = {object, handle->field, x - Scr2WrdX(GetActivePlane(), screenX), y - Scr2WrdY(GetActivePlane(), screenY)};
    UndoBegin("EditObject");
    UndoSnapshotObjects(GetActivePlane());
    vPort->MarkToRedraw();
    return true;
}

bool State::EditingWW::DragHandle(float screenX, float screenY) {
    auto &dragged = hDraggedHandle;
    if (!dragged.object) return false;
    if (vObjectsPicked.size() != 1 || vObjectsPicked[0] != dragged.object) { // deleted meanwhile
        ReleaseHandle(true);
        return true;
    }
    for (const auto &handle : GetScriptHandles(dragged.object)) {
        if (handle.field != dragged.field) continue;
        SetHandleCursor(handle.stepX, handle.stepY);
        const int value = handle.GetValueAt(Scr2WrdX(GetActivePlane(), screenX) + dragged.offsetX,
                                            Scr2WrdY(GetActivePlane(), screenY) + dragged.offsetY);
        if (value == handle.value) break;
        auto object = Games::ToScript(*dragged.object);
        int *number = Games::FindNumberField(object, handle.field);
        if (!number) break;
        *number = value;
        Games::FromScript(object, *dragged.object);
        GetUserDataFromObj(dragged.object)->SyncToObj();
        hPlaneData[GetActivePlaneID()]->ObjectData.hQuadTree->UpdateObject(dragged.object);
        dragged.changed = true;
        vPort->MarkToRedraw();
        break;
    }
    return true;
}

bool State::EditingWW::ReleaseHandle(bool accepted) {
    if (!hDraggedHandle.object) return false;
    const bool changed = hDraggedHandle.changed;
    hDraggedHandle = {};
    if (accepted && changed) {
        MarkUnsaved();
        UndoEnd();
    } else UndoCancel();
    vPort->MarkToRedraw();
    return true;
}
