#include "wwdObject.h"

#include <algorithm>

namespace {
    Games::Rect ToScript(const WWD::Rect &r) { return {r.x1, r.y1, r.x2, r.y2}; }
    WWD::Rect FromScript(const Games::Rect &r) { return {r.x1, r.y1, r.x2, r.y2}; }
}

namespace Games {
    static_assert(static_cast<int>(ParamsCount) == OBJ_PARAMS_CNT);
    static_assert(static_cast<int>(ParamMoveResY) == static_cast<int>(WWD::Param_MoveResY));

    Object ToScript(WWD::Object &object) {
        Object result;
        result.name = object.GetName();
        result.logic = object.GetLogic();
        result.imageSet = object.GetImageSet();
        result.anim = object.GetAnim();
        for (int i = 0; i < ParamsCount; ++i) result.params[i] = object.GetParam(static_cast<WWD::OBJ_PARAMS>(i));
        for (int i = 0; i < 8; ++i) result.userValues[i] = object.GetUserValue(i);
        result.moveRect = ::ToScript(object.GetMoveRect());
        result.hitRect = ::ToScript(object.GetHitRect());
        result.attackRect = ::ToScript(object.GetAttackRect());
        result.clipRect = ::ToScript(object.GetClipRect());
        for (int i = 0; i < 2; ++i) result.userRects[i] = ::ToScript(object.GetUserRect(i));
        result.addFlags = object.GetAddFlags();
        result.dynamicFlags = object.GetDynamicFlags();
        result.drawFlags = object.GetDrawFlags();
        result.userFlags = object.GetUserFlags();
        result.typeFlags = object.GetTypeFlags();
        result.hitTypeFlags = object.GetHitTypeFlags();
        return result;
    }

    void FromScript(const Object &source, WWD::Object &object) {
        object.SetName(source.name.c_str());
        object.SetLogic(source.logic.c_str());
        object.SetImageSet(source.imageSet.c_str());
        object.SetAnim(source.anim.c_str());
        for (int i = 0; i < ParamsCount; ++i) object.SetParam(static_cast<WWD::OBJ_PARAMS>(i), source.params[i]);
        for (int i = 0; i < 8; ++i) object.SetUserValue(i, source.userValues[i]);
        object.SetMoveRect(::FromScript(source.moveRect));
        object.SetHitRect(::FromScript(source.hitRect));
        object.SetAttackRect(::FromScript(source.attackRect));
        object.SetClipRect(::FromScript(source.clipRect));
        for (int i = 0; i < 2; ++i) object.SetUserRect(i, ::FromScript(source.userRects[i]));
        object.SetAddFlags(static_cast<WWD::OBJ_ADD_FLAGS>(source.addFlags));
        object.SetDynamicFlags(static_cast<WWD::OBJ_DYNAMIC_FLAGS>(source.dynamicFlags));
        object.SetDrawFlags(static_cast<WWD::OBJ_DRAW_FLAGS>(source.drawFlags));
        object.SetUserFlags(static_cast<WWD::OBJ_USER_FLAGS>(source.userFlags));
        object.SetTypeFlags(static_cast<WWD::OBJ_TYPE_FLAGS>(source.typeFlags));
        object.SetHitTypeFlags(static_cast<WWD::OBJ_TYPE_FLAGS>(source.hitTypeFlags));
    }

    void MoveArea(WWD::Object &object, int dx, int dy, bool attackRect) {
        const auto move = [](int side, int distance) { return side ? side + distance : 0; };
        if (attackRect) {
            const auto area = object.GetAttackRect();
            object.SetAttackRect({move(area.x1, dx), move(area.y1, dy), move(area.x2, dx), move(area.y2, dy)});
            return;
        }
        for (const auto parameter : {WWD::Param_MinX, WWD::Param_MaxX}) object.SetParam(parameter, move(object.GetParam(parameter), dx));
        for (const auto parameter : {WWD::Param_MinY, WWD::Param_MaxY}) object.SetParam(parameter, move(object.GetParam(parameter), dy));
    }

    int GetNumber(WWD::Object &object, int index) {
        if (index < 0 || index >= NumbersCount) return 0;
        return index < OBJ_PARAMS_CNT ? object.GetParam(static_cast<WWD::OBJ_PARAMS>(index)) : object.GetUserValue(index - OBJ_PARAMS_CNT);
    }

    void SetNumber(WWD::Object &object, int index, int value) {
        if (index < 0 || index >= NumbersCount) return;
        if (index < OBJ_PARAMS_CNT) object.SetParam(static_cast<WWD::OBJ_PARAMS>(index), value);
        else object.SetUserValue(index - OBJ_PARAMS_CNT, value);
    }

    bool CanStandOn(WWD::TileAttrib *attributes) {
        const auto summary = attributes ? attributes->getAttribSummary() : std::vector<WWD::TILE_ATTRIB>();
        return std::any_of(summary.begin(), summary.end(), [](auto attribute) {
            return attribute == WWD::Attrib_Solid || attribute == WWD::Attrib_Ground || attribute == WWD::Attrib_Death;
        });
    }
}
