#include "editor.h"
#include "../globals.h"
#include <algorithm>
#include <string_view>
#include <unordered_map>

namespace {
    const std::unordered_map<std::string_view, int> &GetIcons() {
#define ICON(name) {#name, Icon_##name}
        static const std::unordered_map<std::string_view, int> icons = {
            ICON(New), ICON(Open), ICON(Save), ICON(SaveAs), ICON(Undo), ICON(Redo), ICON(GoUp), ICON(Home), ICON(Cut),
            ICON(Copy), ICON(Paste), ICON(Import), ICON(Export), ICON(NewFile), ICON(NewFolder), ICON(DeleteFile),
            ICON(Stats), ICON(Settings), ICON(InfoCloud), ICON(Info), ICON(Test), ICON(Mapshot), ICON(Pause),
            ICON(Stop), ICON(Play), ICON(World), ICON(Layers), ICON(Move), ICON(Pencil), ICON(Fill), ICON(Eye),
            ICON(Bricks), ICON(Erase), ICON(Brush), ICON(Row), ICON(Grid), ICON(Objects), ICON(Treasure), ICON(Health),
            ICON(Crate), ICON(Exclamation), ICON(ClawHead), ICON(Warp), ICON(Curse), ICON(Flag), ICON(GridLines),
            ICON(Boundary), ICON(Palette), ICON(Database), ICON(Sound), ICON(Lua), ICON(Camera), ICON(Star), ICON(X),
            ICON(Properties), ICON(Text), ICON(Reload), ICON(Apply), ICON(RSS), ICON(Pipette), ICON(Simulation),
            ICON(Select), ICON(AddDown), ICON(AddUp), ICON(AddRight), ICON(AddLeft), ICON(AddUpRight), ICON(AddUpLeft),
            ICON(AddDownRight), ICON(AddDownLeft), ICON(UpRight), ICON(DownRight), ICON(DownLeft), ICON(Right),
            ICON(Left), ICON(Up), ICON(Down), ICON(CrumblinPeg), ICON(Rope), ICON(TogglePeg), ICON(Elevator),
            ICON(ElevatorPath), ICON(CannonWall), ICON(BossWarp), ICON(Statue), ICON(BreakPlank), ICON(SpringBoard),
            ICON(Decoration), ICON(PowderKeg), ICON(Projectile), ICON(PowerUp), ICON(Enemy), ICON(Measure),
            ICON(Search), ICON(Anchor), ICON(UpLeft), ICON(Map), ICON(Spikes), ICON(CrabNest), ICON(Shake),
            ICON(Stalactite), ICON(Laser), ICON(Music), ICON(XTransparent), ICON(TextAlign_Justify),
            ICON(TextAlign_Left), ICON(TextAlign_Right), ICON(Tool), ICON(Point), ICON(Line), ICON(Rect), ICON(Ellipse),
            ICON(Flags), ICON(Trash), ICON(Warning), ICON(WriteID), ICON(Animation), ICON(Code), ICON(Lock),
            ICON(WapMap), ICON(HardDrive), ICON(Package), ICON(Spray), ICON(Zoom), ICON(LavaHand),
        };
#undef ICON
        return icons;
    }

    const std::unordered_map<std::string_view, int> &GetMenuIcons() {
#define ICON(name) {#name, Icon16_##name}
        static const std::unordered_map<std::string_view, int> icons = {
            ICON(Move), ICON(Brush), ICON(Export), ICON(Cut), ICON(Copy), ICON(Paste), ICON(Star), ICON(X),
            ICON(Properties), ICON(Edit), ICON(Treasure), ICON(Health), ICON(Crate), ICON(Exclamation), ICON(ClawHead),
            ICON(Curse), ICON(Flag), ICON(CrumblingPeg), ICON(Rope), ICON(TogglePeg), ICON(Elevator),
            ICON(ElevatorPath), ICON(CannonWall), ICON(BossWarp), ICON(Map), ICON(Spikes), ICON(Enemy), ICON(Flip),
            ICON(FlipY), ICON(FlipX), ICON(ZCoord), ICON(PropertyTree), ICON(Warp), ICON(Add), ICON(AddDouble),
            ICON(AddTriple), ICON(Sub), ICON(Statue), ICON(BreakPlank), ICON(SpringBoard), ICON(Decoration),
            ICON(PowderKeg), ICON(Projectile), ICON(PowerUp), ICON(SubDouble), ICON(SubTriple), ICON(PlaneFront),
            ICON(PlaneAction), ICON(PlaneBack), ICON(Align), ICON(Applied), ICON(Up), ICON(Down), ICON(Text),
            ICON(CrabNest), ICON(Shake), ICON(Stalactite), ICON(Laser), ICON(Music), ICON(XTransparent), ICON(New),
            ICON(Open), ICON(Save), ICON(SaveAs), ICON(Settings), ICON(InfoCloud), ICON(AutoUpdate), ICON(Readme),
            ICON(ModeTile), ICON(ModeObject), ICON(ModeSim), ICON(Pencil), ICON(Fill), ICON(Planes), ICON(View),
            ICON(Tools), ICON(RSS), ICON(Database), ICON(Measure), ICON(Grid), ICON(Boundary), ICON(ViewNo),
            ICON(Camera), ICON(Play), ICON(Search), ICON(Mapshot), ICON(World), ICON(Stats), ICON(Flags), ICON(Info),
            ICON(Trash), ICON(Warning), ICON(WriteID), ICON(CrazyHook), ICON(Sound), ICON(Animation), ICON(Code),
            ICON(HardDrive), ICON(Package), ICON(AppliedPartially), ICON(Lock), ICON(UpRight), ICON(DownRight),
            ICON(DownLeft), ICON(Right), ICON(Left), ICON(UpLeft), ICON(Anchor), ICON(Mirror), ICON(Invert),
            ICON(LavaHand), ICON(Coords), ICON(Location), ICON(Refresh),
        };
#undef ICON
        return icons;
    }

    int Find(const std::unordered_map<std::string_view, int> &icons, const std::string &name, int fallback) {
        const auto found = icons.find(name);
        return found == icons.end() ? fallback : found->second;
    }

    Games::Rect ToScript(const WWD::Rect &r) { return {r.x1, r.y1, r.x2, r.y2}; }
    WWD::Rect FromScript(const Games::Rect &r) { return {r.x1, r.y1, r.x2, r.y2}; }

    bool IsKeyPart(std::string_view text) {
        return !text.empty() && std::all_of(text.begin(), text.end(), [](char c) {
            return (c >= '0' && c <= '9') || (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || c == '_';
        });
    }
}

namespace Games {
    static_assert(static_cast<int>(ParamsCount) == OBJ_PARAMS_CNT);
    static_assert(static_cast<int>(ParamMoveResY) == static_cast<int>(WWD::Param_MoveResY));

    Room ToScript(const WWD::MapFormat::Room &room, int number) {
        return {room.name, number, room.width, room.height, room.logics};
    }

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

    Object ToScriptAsDrawn(WWD::Object &object) {
        auto result = ToScript(object);
        result.params[ParamX] = object.GetX();
        result.params[ParamY] = object.GetY();
        result.params[ParamZ] = object.GetZ();
        result.params[ParamI] = object.GetI();
        const auto setFlag = [&](int flag, bool set) { result.drawFlags = set ? result.drawFlags | flag : result.drawFlags & ~flag; };
        setFlag(WWD::Flag_dr_Mirror, object.GetFlipX());
        setFlag(WWD::Flag_dr_Invert, object.GetFlipY());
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

    const ObjectType *GetType(const Game *game, WWD::Object &object) {
        return game ? game->GetType(object.GetLogic(), object.GetImageSet()) : nullptr;
    }

    std::string GetText(const std::string &text) {
        // Texts put together from more than one: "{Section.Key} (5)".
        if (const auto open = text.find('{'); open != std::string::npos)
            if (const auto close = text.find('}', open); close != std::string::npos)
                return text.substr(0, open) + GetText(text.substr(open + 1, close - open - 1)) + GetText(text.substr(close + 1));
        const auto dot = text.find('.');
        if (dot == std::string::npos) return text;
        const std::string section = text.substr(0, dot), key = text.substr(dot + 1);
        if (!IsKeyPart(section) || !IsKeyPart(key)) return text;
        const std::wstring wideSection(section.begin(), section.end()), wideKey(key.begin(), key.end());
        return GV->Lang->GetStringS(wideSection.c_str(), wideKey.c_str());
    }

    int GetIcon(const std::string &name) { return Find(GetIcons(), name, Icon_Star); }

    hgeSprite *GetMenuIcon(const std::string &name) {
        return GV->sprIcons16[Find(GetMenuIcons(), name, Icon16_Star)];
    }
}
