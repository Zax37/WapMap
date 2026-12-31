// Selecting what stands on the map as one thing, a ladder, a house or an edge of a rock, to move it, stretch it or remove it.
// What it is and how to draw it anew is known by the scripts of brushes, see res/copy/brush/lib/structures.lua.
#include "../editing_ww.h"
#include "../../globals.h"
#include "../../langID.h"
#include "../../../shared/commonFunc.h"
#include "../../cBrush.h"
#include "../../databanks/tiles.h"
#include "../../windows/brushPicker.h"

#include <algorithm>
#include <array>
#include <cmath>

extern HGE *hge;

namespace {
    constexpr int HANDLE_AWAY = 7; // from the frame to the middle of a handle, on the screen
    constexpr int MOST_LEVELS = 16; // things in one place
    constexpr DWORD BLOCKED_COLOR = 0xFFe03030;

    // Which side of the structure a handle drags: -1, 0 or 1 in both directions.
    struct Side {
        int x, y;
    };

    struct Frame {
        float x1, y1, x2, y2;
    };

    void Fill(DWORD color, float x1, float y1, float x2, float y2) {
        hgeQuad quad;
        quad.tex = 0;
        quad.blend = BLEND_DEFAULT;
        quad.v[0].z = quad.v[1].z = quad.v[2].z = quad.v[3].z = 1.0f;
        SHR::SetQuad(&quad, color, x1, y1, x2, y2);
        hge->Gfx_RenderQuad(&quad);
    }

    // An outline that is visible on every background.
    void Outline(const Frame &frame, DWORD color, int thickness) {
        const auto box = [](const Frame &f, DWORD boxColor, float size) {
            Fill(boxColor, f.x1 - size, f.y1 - size, f.x2 + size, f.y1);
            Fill(boxColor, f.x1 - size, f.y2, f.x2 + size, f.y2 + size);
            Fill(boxColor, f.x1 - size, f.y1, f.x1, f.y2);
            Fill(boxColor, f.x2, f.y1, f.x2 + size, f.y2);
        };
        box(frame, 0xA0000000, thickness + 1);
        box(frame, color, thickness);
    }

    // Corners first, because on something small they are close to the middle of a side.
    std::vector<Side> GetSides(const cBrushStructure &structure) {
        std::vector<Side> sides;
        for (const int x : {-1, 1})
            for (const int y : {-1, 1})
                if ((x < 0 ? structure.left : structure.right) && (y < 0 ? structure.top : structure.bottom)) sides.push_back({x, y});
        if (structure.left) sides.push_back({-1, 0});
        if (structure.right) sides.push_back({1, 0});
        if (structure.top) sides.push_back({0, -1});
        if (structure.bottom) sides.push_back({0, 1});
        return sides;
    }

    // Places of handles on the plane, in the order of GetSides.
    std::vector<std::pair<double, double>> GetHandles(const cBrushStructure &structure, WWD::Plane *plane, float zoom) {
        std::vector<std::pair<double, double>> places;
        const auto place = [&](int side, int first, int last, int size) {
            const double from = first * size, to = (last + 1) * size, away = HANDLE_AWAY / zoom;
            return side < 0 ? from - away : side > 0 ? to + away : (from + to) / 2;
        };
        for (const auto &side : GetSides(structure))
            places.emplace_back(place(side.x, structure.x1, structure.x2, plane->GetTileWidth()),
                                place(side.y, structure.y1, structure.y2, plane->GetTileHeight()));
        return places;
    }

    Frame GetFrame(State::EditingWW &editor, WWD::Plane *plane, const cBrushStructure &structure) {
        const int width = plane->GetTileWidth(), height = plane->GetTileHeight();
        return {float(editor.Wrd2ScrX(plane, structure.x1 * width)), float(editor.Wrd2ScrY(plane, structure.y1 * height)),
                float(editor.Wrd2ScrX(plane, (structure.x2 + 1) * width)), float(editor.Wrd2ScrY(plane, (structure.y2 + 1) * height))};
    }

    // Which way all of it moves, 0 in both directions when it moves freely.
    Side GetWay(const cBrushStructure &structure) {
        return structure.movesX && structure.movesY ? Side{0, 0} : Side{structure.movesX, structure.movesY};
    }

    bool IsSamePlace(const cBrushStructure &one, const cBrushStructure &other) {
        return one.x1 == other.x1 && one.y1 == other.y1 && one.x2 == other.x2 && one.y2 == other.y2;
    }

    // Any of its tiles can be the one where it was found.
    bool IsSameThing(const cBrushStructure &one, const cBrushStructure &other) {
        return IsSamePlace(one, other) && one.isEdge == other.isEdge && one.name == other.name;
    }

    std::optional<cBrushStructure> FindAt(cBrush *script, WWD::Plane *plane, int x, int y, const std::optional<cBrushStructure> &picked) {
        if (x < 0 || y < 0) return std::nullopt;
        // What was picked from behind something else goes before it as long as it's picked, or it couldn't be dragged.
        if (picked && picked->level > 0 && x >= picked->x1 && x <= picked->x2 && y >= picked->y1 && y <= picked->y2) {
            for (int level = 0; level < MOST_LEVELS; ++level) {
                const auto found = script->FindStructure(plane, x, y, level);
                if (!found || found->level != level) break;
                if (IsSameThing(*found, *picked)) return found;
            }
        }
        return script->FindStructure(plane, x, y);
    }
}

void State::EditingWW::ForgetStructures() {
    if (structureDragged) vTileGhosting.clear();
    vObjectGhosting.clear();
    structureHovered.reset();
    structurePicked.reset();
    structureDragged.reset();
    structureTarget.reset();
    iStructureHoverX = iStructureHoverY = -1;
    bGhostsAreFinal = false;
    if (vPort) vPort->MarkToRedraw();
}

bool State::EditingWW::CancelStructure() {
    if (structureDragged) {
        structurePicked = structureDragged;
        structureDragged.reset();
        structureTarget.reset();
        vTileGhosting.clear();
        vObjectGhosting.clear();
        bGhostsAreFinal = false;
        vPort->MarkToRedraw();
        return true;
    }
    if (!structurePicked) return false;
    ForgetStructures();
    return true;
}

void State::EditingWW::DeletePickedStructure() {
    auto *plane = GetActivePlane();
    auto *set = plane ? hTileset->GetSet(plane->GetImageSet(0)) : nullptr;
    if (!structurePicked || structureDragged || structurePlane != plane || !set || !set->GetEraser()) return;
    const auto structure = *structurePicked;
    ForgetStructures();
    UndoBeginStroke("Brush");
    if (set->GetEraser()->RemoveStructure(plane, structure)) MarkUnsaved();
    UndoEnd();
}

void State::EditingWW::StructureThink(int hx, int hy) {
    auto *plane = GetActivePlane();
    auto *set = hTileset->GetSet(plane->GetImageSet(0));
    auto *script = set ? set->GetEraser() : nullptr;
    if (!script || !script->HasStructures()) return;
    if (structurePlane != plane) ForgetStructures();
    structurePlane = plane;
    float mx, my;
    hge->Input_GetMousePos(&mx, &my);

    if (structureDragged) {
        // Beyond the map it stops at the border.
        const int tileX = std::clamp(int(std::floor(Scr2WrdX(plane, mx) / float(plane->GetTileWidth()))), 0, plane->GetPlaneWidth() - 1);
        const int tileY = std::clamp(int(std::floor(Scr2WrdY(plane, my) / float(plane->GetTileHeight()))), 0, plane->GetPlaneHeight() - 1);
        int dx = tileX - iStructureGrabX, dy = tileY - iStructureGrabY;
        cBrushStructure target = *structureDragged;
        if (iStructureSideX || iStructureSideY) {
            SetHandleCursor(iStructureSideX, iStructureSideY);
            if (iStructureSideX < 0) target.x1 = std::min(target.x1 + dx, target.x2);
            if (iStructureSideX > 0) target.x2 = std::max(target.x2 + dx, target.x1);
            if (iStructureSideY < 0) target.y1 = std::min(target.y1 + dy, target.y2);
            if (iStructureSideY > 0) target.y2 = std::max(target.y2 + dy, target.y1);
        } else {
            SetHandleCursor(GetWay(*structureDragged).x, GetWay(*structureDragged).y);
            if (!structureDragged->movesX) dx = 0;
            if (!structureDragged->movesY) dy = 0;
            target.x1 += dx;
            target.x2 += dx;
            target.y1 += dy;
            target.y2 += dy;
        }
        if (!structureTarget || !IsSamePlace(*structureTarget, target)) {
            // Where there's no room for it, it stays in the last place where there was.
            cBrushPreview preview;
            const bool same = IsSamePlace(*structureDragged, target);
            if (!same) bStructureAgain = false;
            const auto result = same ? structureDragged : script->ReshapeStructure(plane, *structureDragged, target, &preview);
            bStructureFits = result.has_value();
            if (result) {
                structurePicked = result;
                structureTarget = target;
                vTileGhosting = std::move(preview.tiles);
                vObjectGhosting = std::move(preview.objects);
                bGhostsAreFinal = true;
            }
            vPort->MarkToRedraw();
        }
        if (hge->Input_GetKeyState(HGEK_LBUTTON)) return;
        const auto from = *structureDragged;
        const auto to = structureTarget;
        structureDragged.reset();
        structureTarget.reset();
        vTileGhosting.clear();
        vObjectGhosting.clear();
        bGhostsAreFinal = false;
        bStructureFits = true;
        iStructureHoverX = iStructureHoverY = -1;
        if (to && !IsSamePlace(from, *to)) {
            UndoBeginStroke("Brush");
            structurePicked = script->ReshapeStructure(plane, from, *to);
            MarkUnsaved();
            UndoEnd();
        } else if (bStructureAgain) {
            structurePicked = script->FindStructure(plane, iStructureGrabX, iStructureGrabY, from.level + 1);
        }
        vPort->MarkToRedraw();
        return;
    }

    // Handles of what is selected go before anything else.
    if (structurePicked) {
        if (const int handle = FindHandle(GetHandles(*structurePicked, plane, fZoom), mx, my); handle >= 0) {
            const auto side = GetSides(*structurePicked)[handle];
            SetHandleCursor(side.x, side.y);
            if (structureHovered) vPort->MarkToRedraw();
            structureHovered.reset();
            iStructureHoverX = iStructureHoverY = -1;
            if (hge->Input_KeyDown(HGEK_LBUTTON)) {
                structureDragged = structurePicked;
                structureTarget.reset();
                bStructureAgain = false;
                iStructureSideX = side.x;
                iStructureSideY = side.y;
                iStructureGrabX = side.x < 0 ? structurePicked->x1 : structurePicked->x2;
                iStructureGrabY = side.y < 0 ? structurePicked->y1 : structurePicked->y2;
            }
            return;
        }
    }

    if (hx != iStructureHoverX || hy != iStructureHoverY) {
        iStructureHoverX = hx;
        iStructureHoverY = hy;
        structureHovered = FindAt(script, plane, hx, hy, structurePicked);
        vPort->MarkToRedraw();
    }
    const bool canMove = structureHovered && (structureHovered->movesX || structureHovered->movesY);
    if (canMove) SetHandleCursor(GetWay(*structureHovered).x, GetWay(*structureHovered).y);
    else GV->SetCursor(structureHovered ? HAND : DEFAULT);
    if (!hge->Input_KeyDown(HGEK_LBUTTON)) return;
    // Clicking the same thing again takes its edge or what's behind it, but only once it's certain that it isn't being dragged.
    bStructureAgain = structurePicked && structureHovered && IsSameThing(*structurePicked, *structureHovered);
    structurePicked = structureHovered;
    if (canMove) {
        structureDragged = structurePicked;
        structureTarget.reset();
        iStructureSideX = iStructureSideY = 0;
        iStructureGrabX = hx;
        iStructureGrabY = hy;
    } else if (bStructureAgain) {
        structurePicked = script->FindStructure(plane, hx, hy, structurePicked->level + 1);
        iStructureHoverX = iStructureHoverY = -1;
    }
    vPort->MarkToRedraw();
}

void State::EditingWW::DrawStructures() {
    auto *plane = GetActivePlane();
    if (iActiveTool != EWW_TOOL_BRUSH || !plane || structurePlane != plane) return;
    if (structureHovered && !structureDragged && !(structurePicked && IsSamePlace(*structureHovered, *structurePicked))) {
        const auto frame = GetFrame(*this, plane, *structureHovered);
        Fill(0x28FFFFFF, frame.x1, frame.y1, frame.x2, frame.y2);
        Outline(frame, 0xC0FFFFFF, 1);
    }
    if (!structurePicked) return;
    const auto frame = GetFrame(*this, plane, *structurePicked);
    const DWORD color = bStructureFits ? GV->colActive : BLOCKED_COLOR;
    if (structurePicked->isEdge) Fill(SETA(color, 70), frame.x1, frame.y1, frame.x2, frame.y2);
    Outline(frame, color, 2);
    for (const auto &place : GetHandles(*structurePicked, plane, fZoom)) RenderHandle(place);
    // What it is, and its size in tiles.
    const std::string edge = structurePicked->isEdge ? std::string(", ") + GETL2S("BrushPicker", "Edge") : "";
    const std::string text = structurePicked->name + edge + "  " + std::to_string(structurePicked->x2 - structurePicked->x1 + 1) + " x "
                             + std::to_string(structurePicked->y2 - structurePicked->y1 + 1);
    const float width = GV->fntMyriad16->GetStringWidth(text.c_str());
    const float textX = std::max(std::min(frame.x1, vPort->GetX() + vPort->GetWidth() - width - 6), vPort->GetX() + 5.f);
    const float textY = std::max(std::min(frame.y1 - 34.f, vPort->GetY() + vPort->GetHeight() - 20.f), vPort->GetY() + 2.f);
    Fill(0xB0000000, textX - 4, textY - 1, textX + width + 5, textY + 17);
    GV->fntMyriad16->SetColor(0xFFFFFFFF);
    GV->fntMyriad16->Render(textX, textY, HGETEXT_LEFT, text.c_str(), 0);
}
