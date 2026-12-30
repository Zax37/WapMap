// What game scripts want to be drawn on the map for a selected object.
#include "../editing_ww.h"
#include "../../cInventoryController.h"
#include "../../cObjectUserData.h"
#include "../../databanks/imageSets.h"
#include "../../games/editor.h"
#include "../../../shared/commonFunc.h"
#include <cmath>
#include <numbers>

extern HGE *hge;

std::vector<Games::DrawCommand> State::EditingWW::GetScriptOverlay(WWD::Object *obj) {
    using Games::DrawCommand;
    auto *game = GetGameScript();
    const auto object = Games::ToScriptAsDrawn(*obj);
    if (!game || !game->HasOverlay(object)) {
        const auto edge = [&](Games::Param from, Games::Param to, Games::Param edge) {
            return object.params[from] == object.params[to] ? 0 : object.params[edge]; // unbounded
        };
        using namespace Games;
        DrawCommand area;
        area.rect = {edge(ParamMinX, ParamMaxX, ParamMinX), edge(ParamMinY, ParamMaxY, ParamMinY),
                     edge(ParamMinX, ParamMaxX, ParamMaxX), edge(ParamMinY, ParamMaxY, ParamMaxY)};
        if (area.rect == Games::Rect()) return {};
        return {area};
    }

    auto context = GetScriptContext(object.params[Games::ParamX], object.params[Games::ParamY]);
    context.editing = iActiveTool == EWW_TOOL_EDITOBJ;
    if (iActiveTool == EWW_TOOL_MOVEOBJECT) {
        context.movedX = object.params[Games::ParamX] - obj->GetParam(WWD::Param_LocationX);
        context.movedY = object.params[Games::ParamY] - obj->GetParam(WWD::Param_LocationY);
    }
    const auto bounds = SprBank->GetObjectRenderRect(obj);
    context.bounds = {bounds.x1, bounds.y1, bounds.x1 + bounds.x2, bounds.y1 + bounds.y2};
    return game->GetOverlay(object, context);
}

void State::EditingWW::RenderScriptOverlay(WWD::Object *obj, const std::vector<Games::DrawCommand> &commands) {
    using Games::DrawCommand;
    auto *plane = GetActivePlane();
    const auto toScreenX = [&](int x) { return Wrd2ScrX(plane, x); };
    const auto toScreenY = [&](int y) { return Wrd2ScrY(plane, y); };
    float lastWidth = 0; // of the last image

    for (const auto &c : commands) {
        const int x = toScreenX(c.rect.x1), y = toScreenY(c.rect.y1);
        switch (c.kind) {
            case DrawCommand::Area: {
                if (iActiveTool == EWW_TOOL_OBJSELAREA) break;
                const DWORD color = c.color.value_or(0xFFFFFFFF);
                const WWD::Rect area(c.rect.x1 ? x : 0, c.rect.y1 ? y : 0, c.rect.x2 ? toScreenX(c.rect.x2) : 0,
                                     c.rect.y2 ? toScreenY(c.rect.y2) : 0);
                RenderAreaRect(area, c.fill, color);
                vPort->ClipScreen();
                if (c.text.empty()) break;
                const int left = std::max(vPort->GetX(), area.x1), top = std::max(vPort->GetY(), area.y1);
                const auto text = Games::GetText(c.text);
                GV->fntMyriad16->printf(left + 11, top + 11, HGETEXT_LEFT, "~l~%s", 0, text.c_str());
                GV->fntMyriad16->SetColor(SETA(color, 255));
                GV->fntMyriad16->printf(left + 10, top + 10, HGETEXT_LEFT, "%s", 0, text.c_str());
                break;
            }
            case DrawCommand::Arrow:
                for (auto *sprite : {GV->sprArrowVerticalM, GV->sprArrowVerticalU, GV->sprArrowVerticalD})
                    sprite->SetColor(c.color.value_or(0x77FFFFFF));
                RenderArrow(x, y, toScreenX(c.rect.x2), toScreenY(c.rect.y2), true, false, c.twoHeaded);
                break;
            case DrawCommand::Line: {
                const float x2 = toScreenX(c.rect.x2), y2 = toScreenY(c.rect.y2), length = std::hypot(x2 - x, y2 - y);
                if (length == 0) break;
                const float half = std::max(1.f, fZoom) / length, dx = (y - y2) * half, dy = (x2 - x) * half;
                hgeQuad quad{};
                quad.blend = BLEND_DEFAULT;
                SHR::SetQuad(&quad, c.color.value_or(0x77FFFFFF), 0, 0, 0, 0);
                const float corners[][2] = {{x + dx, y + dy}, {x2 + dx, y2 + dy}, {x2 - dx, y2 - dy}, {x - dx, y - dy}};
                for (int i = 0; i < 4; ++i) {
                    quad.v[i].x = corners[i][0];
                    quad.v[i].y = corners[i][1];
                }
                hge->Gfx_RenderQuad(&quad);
                break;
            }
            case DrawCommand::Image: {
                auto *sprite = c.imageSet.empty() ? SprBank->GetObjectSprite(obj) : SprBank->GetSprite(c.imageSet.c_str(), c.frame);
                if (!sprite) sprite = GV->sprSmiley;
                sprite->SetColor(c.color.value_or(0xFFFFFFFF));
                sprite->SetFlip(c.imageSet.empty() && obj->GetFlipX(), c.imageSet.empty() && obj->GetFlipY(), true);
                sprite->RenderEx(x, y, c.angle * std::numbers::pi_v<float> / 180, fZoom);
                lastWidth = sprite->GetWidth() * fZoom;
                break;
            }
            case DrawCommand::Text: {
                auto *font = c.large ? GV->fntMyriad20 : GV->fntMyriad16;
                const int align = c.centered ? HGETEXT_CENTER : HGETEXT_LEFT;
                auto text = Games::GetText(c.text);
                std::string values;
                for (const int value : c.values) values += (values.empty() ? "" : ", ") + std::to_string(value);
                if (!text.empty() && !values.empty()) text += text.back() == ':' ? " " : ": ";
                const float left = x + c.offsetX + (c.nextToImage ? lastWidth / 2 : 0), top = y + c.offsetY;
                const int shadow = c.large ? 2 : 1;
                font->SetColor(0xFF000000);
                font->Render(left + shadow, top + shadow, align, (text + values).c_str(), false);
                // The two parts have different colors.
                font->SetColor(0xFFFFFFFF);
                const float start = c.centered ? left - font->GetStringWidth((text + values).c_str()) / 2 : left;
                font->Render(start, top, HGETEXT_LEFT, text.c_str(), false);
                if (!text.empty()) font->SetColor(0xFFFFFF00);
                font->Render(start + font->GetStringWidth(text.c_str()), top, HGETEXT_LEFT, values.c_str(), false);
                font->SetColor(0xFFFFFFFF);
                break;
            }
        }
    }
}

void State::EditingWW::RenderContents(WWD::Object *obj, float left, float top) {
    auto *game = GetGameScript();
    if (!game) return;
    constexpr int columns = 3, cells = 12, cellWidth = 52, cellHeight = 54, imageSize = 48;
    const auto contents = game->GetContents(Games::ToScript(*obj));
    const auto render = [&](cSprBankAssetIMG *image, int cell, DWORD color, bool animated) {
        if (image && !image->GetSprite()) image = nullptr;
        const float x = left + cell % columns * cellWidth + imageSize / 2, y = top + cell / columns * cellHeight + imageSize / 2;
        auto *sprite = image ? image->GetSprite() : GV->sprSmiley;
        sprite->SetColor(color);
        if (image) image->RenderFitted(x, y, imageSize, animated);
        else sprite->RenderEx(x, y, 0);
    };
    auto *container = SprBank->GetAssetByID(contents.imageSet.c_str());
    for (int i = 0; i < std::min(contents.count, cells); ++i)
        render(container && container->GetSpritesCount() > 0 ? container->GetIMGByIterator(0) : nullptr, i, 0xBBFFFFFF, false);
    for (int i = 0; i < std::min<int>(contents.items.size(), cells); ++i) {
        auto *set = SprBank->GetAssetByID(GetInventoryItemImageSet(hInvCtrl->GetItemByID(contents.items[i])));
        const int count = set ? set->GetSpritesCount() : 0;
        const bool unusable = std::ranges::find(contents.unusable, contents.items[i]) != contents.unusable.end();
        render(count > 0 ? set->GetIMGByIterator(hInvCtrl->GetAnimFrame() % count) : nullptr, i, unusable ? 0xBBFF5555 : 0xBBFFFFFF, true);
    }
}
