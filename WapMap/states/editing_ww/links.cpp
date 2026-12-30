// Links between objects, as the game's script describes them (Games::LinkKind).
#include "../editing_ww.h"
#include "../../cObjectUserData.h"
#include "../../databanks/imageSets.h"
#include "../../games/editor.h"
#include "../../games/wwdObject.h"
#include "guichan/focushandler.hpp"
#include <algorithm>

extern HGE *hge;

namespace {
    constexpr DWORD CANDIDATE_COLOR = 0xAA60C8FF, LINKED_COLOR = 0xFFFFA000, HOVERED_COLOR = 0xFFFFFFFF;

    int GetID(WWD::Object *object) { return object->GetParam(WWD::Param_ID); }

    bool Has(const std::vector<int> &ids, int id) { return std::ranges::find(ids, id) != ids.end(); }

    // Changes one object that keeps ids. Returns whether it's different now.
    template <typename F>
    bool Change(WWD::Object *holder, F &&change) {
        const auto before = Games::ToScript(*holder);
        auto after = before;
        change(after);
        if (after == before) return false;
        Games::FromScript(after, *holder);
        return true;
    }
}

WWD::Object *State::EditingWW::FindLinkedObject(const Games::LinkKind &kind, bool holder, int id) {
    auto *game = GetGameScript();
    auto *plane = GetActivePlane();
    for (int i = 0; i < plane->GetObjectsCount(); ++i)
        if (auto *object = plane->GetObjectByIterator(i); game && GetID(object) == id && object != hStartingPosObj &&
            game->IsOtherEnd(kind, holder, object->GetLogic(), object->GetImageSet())) return object;
    return nullptr;
}

bool State::EditingWW::CanBeLinked(WWD::Object *object) {
    auto *game = GetGameScript();
    // Links are only between objects of the main plane; the others have ids of their own.
    if (!game || !object || object == hStartingPosObj || GetActivePlane() != hParser->GetMainPlane()) return false;
    const std::string logic = object->GetLogic(), imageSet = object->GetImageSet();
    return std::ranges::any_of(game->GetInfo().links, [&](const auto &kind) {
        return game->CanHold(kind, logic, imageSet) || game->CanBeHeld(kind, logic, imageSet);
    });
}

State::EditingWW::LinkState State::EditingWW::GetLinkState(WWD::Object *source, WWD::Object *other) {
    auto *game = GetGameScript();
    if (!game || source == other || other == hStartingPosObj || GetID(other) <= 0) return LinkState::Impossible;
    const std::string logic = source->GetLogic(), imageSet = source->GetImageSet(), otherLogic = other->GetLogic(),
            otherImageSet = other->GetImageSet();
    auto result = LinkState::Impossible;
    for (const auto &kind : game->GetInfo().links) {
        for (const bool held : {false, true}) {
            auto *holder = held ? other : source, *target = held ? source : other;
            if (!game->CanHold(kind, held ? otherLogic : logic, held ? otherImageSet : imageSet) ||
                !game->CanBeHeld(kind, held ? logic : otherLogic, held ? imageSet : otherImageSet)) continue;
            auto object = Games::ToScript(*holder);
            if (Has(Games::GetLinks(kind, object), GetID(target))) return LinkState::Linked;
            if (Games::Link(kind, object, GetID(target))) result = LinkState::Possible;
        }
    }
    return result;
}

void State::EditingWW::ToggleLink(WWD::Object *source, WWD::Object *other) {
    auto *game = GetGameScript();
    const auto state = GetLinkState(source, other);
    if (state == LinkState::Impossible) return;
    UndoBegin(state == LinkState::Linked ? "UnlinkObjects" : "LinkObjects");
    UndoSnapshotObjects(GetActivePlane());
    bool done = false;
    for (const auto &kind : game->GetInfo().links) {
        for (const bool held : {false, true}) {
            auto *holder = held ? other : source, *target = held ? source : other;
            if (!game->CanHold(kind, holder->GetLogic(), holder->GetImageSet()) ||
                !game->CanBeHeld(kind, target->GetLogic(), target->GetImageSet())) continue;
            if (state == LinkState::Linked) Change(holder, [&](auto &object) { Games::Unlink(kind, object, GetID(target)); });
            else if (!done) done = Change(holder, [&](auto &object) { Games::Link(kind, object, GetID(target)); });
        }
    }
    MarkUnsaved();
    UndoEnd();
    vPort->MarkToRedraw();
}

void State::EditingWW::UnlinkDeletedObjects(const std::vector<int> &ids) {
    auto *game = GetGameScript();
    auto *plane = GetActivePlane();
    if (!game || plane != hParser->GetMainPlane()) return;
    for (const auto &kind : game->GetInfo().links) {
        // Another object with the same id can still be there, and be the one that is linked.
        std::vector<int> gone;
        for (const int id : ids) if (!FindLinkedObject(kind, false, id)) gone.push_back(id);
        if (gone.empty()) continue;
        for (int i = 0; i < plane->GetObjectsCount(); ++i) {
            auto *holder = plane->GetObjectByIterator(i);
            if (holder == hStartingPosObj || !game->CanHold(kind, holder->GetLogic(), holder->GetImageSet())) continue;
            Change(holder, [&](auto &object) {
                for (const int id : Games::GetLinks(kind, object)) if (Has(gone, id)) Games::Unlink(kind, object, id);
            });
        }
    }
}

void State::EditingWW::RelinkCopies(const std::vector<std::pair<int, WWD::Object *>> &copies, bool sameMap) {
    auto *game = GetGameScript();
    if (!game || GetActivePlane() != hParser->GetMainPlane()) return;
    for (const auto &kind : game->GetInfo().links)
        for (const auto &[original, copy] : copies) {
            if (!game->CanHold(kind, copy->GetLogic(), copy->GetImageSet())) continue;
            Change(copy, [&](auto &object) {
                Games::ReplaceLinks(kind, object, [&](int id) {
                    const auto found = std::ranges::find_if(copies, [&](const auto &pair) {
                        return pair.first == id && game->CanBeHeld(kind, pair.second->GetLogic(), pair.second->GetImageSet());
                    });
                    return found != copies.end() ? GetID(found->second) : sameMap ? id : 0;
                });
            });
        }
}

std::vector<Games::DrawCommand> State::EditingWW::GetLinkArrows(WWD::Object *obj) {
    auto *game = GetGameScript();
    if (!game || game->GetInfo().links.empty() || !CanBeLinked(obj)) return {};
    return game->GetLinkArrows(Games::ToScriptAsDrawn(*obj), GetScriptContext(obj->GetX(), obj->GetY()));
}

WWD::Object *State::EditingWW::GetLinkableObjectAt(int x, int y, const LinkStateGetter &getState) {
    WWD::Object *result = nullptr;
    for (auto *object : hPlaneData[GetActivePlaneID()]->ObjectData.hQuadTree->GetObjectsByArea(x, y, 1, 1))
        if (getState(object) != LinkState::Impossible && (!result || object->GetZ() >= result->GetZ())) result = object;
    return result;
}

void State::EditingWW::RenderLinkableObjects(const LinkStateGetter &getState, WWD::Object *hovered) {
    auto *plane = GetActivePlane();
    vPort->ClipScreen();
    for (int i = 0; i < plane->GetObjectsCount(); ++i) {
        auto *object = plane->GetObjectByIterator(i);
        const auto area = SprBank->GetObjectRenderRect(object);
        const float left = Wrd2ScrX(plane, area.x1), top = Wrd2ScrY(plane, area.y1);
        const float right = Wrd2ScrX(plane, area.x1 + area.x2), bottom = Wrd2ScrY(plane, area.y1 + area.y2);
        if (right < vPort->GetX() || bottom < vPort->GetY() || left > vPort->GetX() + vPort->GetWidth() ||
            top > vPort->GetY() + vPort->GetHeight()) continue;
        const auto state = getState(object);
        if (state == LinkState::Impossible) continue;
        const DWORD color = object == hovered ? HOVERED_COLOR : state == LinkState::Linked ? LINKED_COLOR : CANDIDATE_COLOR;
        for (int margin = 0; margin < (state == LinkState::Linked || object == hovered ? 2 : 1); ++margin) {
            hge->Gfx_RenderLine(left - margin, top - margin, right + margin, top - margin, color);
            hge->Gfx_RenderLine(right + margin, top - margin, right + margin, bottom + margin, color);
            hge->Gfx_RenderLine(right + margin, bottom + margin, left - margin, bottom + margin, color);
            hge->Gfx_RenderLine(left - margin, bottom + margin, left - margin, top - margin, color);
        }
    }
}

void State::EditingWW::HoverLinkableObject(WWD::Object *object) {
    if (hLinkHovered == object) return;
    hLinkHovered = object;
    vPort->MarkToRedraw();
}
