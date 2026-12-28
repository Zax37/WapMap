#ifndef H_C_GAMEOBJECT
#define H_C_GAMEOBJECT

#include <array>
#include <string>

// A map object as game scripts see it. It doesn't depend on the WWD parser, so scripts can be loaded and tested
// without the editor.
namespace Games {
    // Same order as WWD::OBJ_PARAMS.
    enum Param {
        ParamID, ParamX, ParamY, ParamZ, ParamI, ParamScore, ParamPoints, ParamPowerup, ParamDamage, ParamSmarts,
        ParamHealth, ParamMinX, ParamMinY, ParamMaxX, ParamMaxY, ParamSpeedX, ParamSpeedY, ParamTweakX, ParamTweakY,
        ParamCounter, ParamSpeed, ParamWidth, ParamHeight, ParamDirection, ParamFaceDir, ParamTimeDelay,
        ParamFrameDelay, ParamMoveResX, ParamMoveResY, ParamsCount
    };

    struct Rect {
        int x1 = 0, y1 = 0, x2 = 0, y2 = 0;

        bool operator==(const Rect &) const = default;
    };

    struct Object {
        std::string name, logic, imageSet, anim;
        std::array<int, ParamsCount> params{};
        std::array<int, 8> userValues{};
        Rect moveRect, hitRect, attackRect, clipRect;
        std::array<Rect, 2> userRects{};
        int addFlags = 0, dynamicFlags = 0, drawFlags = 0, userFlags = 0, typeFlags = 0, hitTypeFlags = 0;

        bool operator==(const Object &) const = default;
    };
}

#endif
