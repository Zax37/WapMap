#include "cBrush.h"
#include "legacyText.h"
#include "globals.h"
#include "globlua.h"
#include "langID.h"
#include "cDataController.h"
#include <algorithm>
#include <cmath>
#include <map>
#include <tuple>

#include "states/editing_ww.h"

#include "databanks/tiles.h"
#include "games/wwdObject.h"

extern HGE *hge;

bool GV_BRUSH_bSettingsInit;
cBrush *GV_BRUSH_ptr = NULL;
std::vector<TileGhost> *hGhostingBank = 0;
std::vector<ObjectGhost> *hGhostingObjects = 0;
bool GV_BRUSH_bChanges;

typedef std::tuple<WWD::Plane *, int, int> cBrushPlace;
static std::map<cBrushPlace, int> mPreviewTiles; // changes of the preview
static std::map<cBrushPlace, int> mTilesBefore; // what the current stroke has changed, as it was before
static enBrushPaintOn enPaintOn = BrushPaintEverywhere;
static int iUsesLeft = 0; // how many uses follow the current one at once
static int iStroke = 0; // the number of the current stroke, a preview has its own one

static int GetTileForScript(WWD::Plane *plane, int x, int y) {
    // Brushes look for edges of a plane, also of one that repeats behind them.
    if (x < 0 || y < 0 || x >= plane->GetPlaneWidth() || y >= plane->GetPlaneHeight()) return BRUSH_OUTOFBOUND;
    WWD::Tile *tile = plane->GetTile(x, y);
    if (!tile) return BRUSH_OUTOFBOUND;
    return tile->IsInvisible() ? BRUSH_EMPTY : tile->IsFilled() ? BRUSH_FILLED : tile->GetID();
}

int wmAddDropDownOption(lua_State *L) {
    int argc = lua_gettop(L);
    if (argc < 2) {
        GV->Console->Printf("~r~Brush lua: not enough arguments to wmAddDropDownOption (require 2, given %d)", argc);
        return 0;
    }

    luaL_checktype(L, 1, LUA_TLIGHTUSERDATA);
    cBrushSetting *ptr = static_cast<cBrushSetting *>(lua_touserdata(L, 1));
    const char *opt = lua_tostring(L, 2);

    ((cDynamicListModel *) ((SHR::DropDown *) ptr->hWidg)->getListModel())->Add(opt);
    if (((SHR::DropDown *) ptr->hWidg)->getSelected() < 0)
        ((SHR::DropDown *) ptr->hWidg)->setSelected(0);
    return 0;
}

int wmGetSettingValue(lua_State *L) {
    int argc = lua_gettop(L);
    if (argc == 0) {
        lua_pushinteger(L, 0);
        return 1;
    }

    luaL_checktype(L, 1, LUA_TLIGHTUSERDATA);
    cBrushSetting *ptr = static_cast<cBrushSetting *>(lua_touserdata(L, 1));
    if (!ptr) {
        lua_pushinteger(L, 0);
        return 1;
    }
    if (ptr->iType == BrushSetCheckbox) {
        lua_pushinteger(L, ((SHR::CBox *) ptr->hWidg)->isSelected());
    } else if (ptr->iType == BrushSetDropdown) {
        lua_pushinteger(L, ((SHR::DropDown *) ptr->hWidg)->getSelected());
    } else if (ptr->iType == BrushSetSlider) {
        lua_pushinteger(L, std::lround(((SHR::Slider *) ptr->hWidg)->getValue()));
    } else if (ptr->iType == BrushSetInput) {
        const char *tmp = ((SHR::TextField *) ptr->hWidg)->getText().c_str();
        lua_pushstring(L, tmp);
    }
    return 1;
}

int wmAddSetting(lua_State *L) {
    if (GV_BRUSH_ptr == NULL) {
        lua_pushinteger(L, 0);
        return 1;
    }
    if (!GV_BRUSH_bSettingsInit) {
        GV->Console->Printf("~r~Brush lua: call to ~y~wmAddSetting ~r~out of ~y~cbInitSettings~r~!~w~");
        lua_pushinteger(L, 0);
        return 1;
    }
    int argc = lua_gettop(L);
    if (argc < 2) {
        GV->Console->Printf("~r~Brush lua: not enough arguments to wmAddSetting (require 2, given %d)", argc);
        lua_pushinteger(L, 0);
        return 1;
    }
    enBrushSettingType iType = (enBrushSettingType) (int) lua_tonumber(L, 1);
    const char *desc = lua_tostring(L, 2);

    gcn::Widget *widg = NULL;

    if (iType == BrushSetCheckbox) {
        SHR::CBox *cb = new SHR::CBox(GV->hGfxInterface, "");
        cb->adjustSize();
        widg = cb;
        if (argc == 3)
            if (lua_tonumber(L, 3) == 1)
                cb->setSelected(1);
    } else if (iType == BrushSetInput) {
        SHR::TextField *tf = NULL;
        if (argc >= 3)
            tf = new SHR::TextField(lua_tostring(L, 3));
        else
            tf = new SHR::TextField();
        tf->adjustHeight();
        tf->setWidth(100);
        widg = tf;
        if (argc == 4)
            if (lua_tonumber(L, 4) == 1)
                tf->SetNumerical(1);
    } else if (iType == BrushSetSlider) {
        const int from = argc >= 3 ? lua_tonumber(L, 3) : 1;
        SHR::Slider *slider = new SHR::Slider(from, argc >= 4 ? std::max<int>(from + 1, lua_tonumber(L, 4)) : from + 9);
        slider->setOrientation(SHR::Slider::HORIZONTAL);
        slider->setStyle(SHR::Slider::POINTER);
        slider->setDimension(gcn::Rectangle(0, 0, 270, 14));
        slider->setValue(from);
        widg = slider;
    } else if (iType == BrushSetDropdown) {
        SHR::DropDown *dd = new SHR::DropDown();
        dd->SetGfx(&GV->gcnParts);
        dd->adjustHeight();
        dd->setWidth(100);
        dd->setListModel(new cDynamicListModel());
        widg = dd;
    } else {
        GV->Console->Printf("~r~Brush lua: unknown widget type: ~y~%d", int(iType));
        lua_pushinteger(L, 0);
        return 1;
    }

    cBrushSetting *set = new cBrushSetting;
    set->iType = iType;
    set->hWidg = widg;
    set->strName = desc ? desc : "";
    set->labDesc = new SHR::Lab(desc);
    set->labDesc->adjustSize();

    GV_BRUSH_ptr->AddSetting(set);

#ifdef BUILD_DEBUG
    GV->Console->Printf("~g~Brush Lua: generated setting widget (0x%p).", set);
#endif
    lua_pushlightuserdata(L, set);
    return 1;
}

int wmGetLangCode(lua_State *L) {
    lua_pushstring(L, GETL2S("Info", "Code"));
    return 1;
}

int wmGetTile(lua_State *L) {
    int argc = lua_gettop(L);
    if (argc < 3) {
        GV->Console->Printf("~r~Brush lua: not enough arguments to wmGetTile (require 4, given %d)", argc);
        return 0;
    }

    luaL_checktype(L, 1, LUA_TLIGHTUSERDATA);
    WWD::Plane *plane = static_cast<WWD::Plane *>(lua_touserdata(L, 1));
    int x = lua_tonumber(L, 2);
    int y = lua_tonumber(L, 3);

    if (hGhostingBank != NULL)
        if (const auto found = mPreviewTiles.find({plane, x, y}); found != mPreviewTiles.end()) {
            lua_pushinteger(L, found->second);
            return 1;
        }
    lua_pushinteger(L, GetTileForScript(plane, x, y));
    return 1;
}

static int wmCanStandOn(lua_State *L) {
    lua_pushboolean(L, Games::CanStandOn(GV->editState->hParser->GetTileAttribs(luaL_checknumber(L, 1))));
    return 1;
}

static int wmGetTileBefore(lua_State *L) {
    luaL_checktype(L, 1, LUA_TLIGHTUSERDATA);
    WWD::Plane *plane = static_cast<WWD::Plane *>(lua_touserdata(L, 1));
    int x = luaL_checknumber(L, 2);
    int y = luaL_checknumber(L, 3);
    const auto found = mTilesBefore.find({plane, x, y});
    lua_pushinteger(L, found != mTilesBefore.end() ? found->second : GetTileForScript(plane, x, y));
    return 1;
}

static int wmGetPaintOn(lua_State *L) {
    lua_pushinteger(L, enPaintOn);
    return 1;
}

static int wmGetUsesLeft(lua_State *L) {
    lua_pushinteger(L, iUsesLeft);
    return 1;
}

static int wmGetStroke(lua_State *L) {
    lua_pushinteger(L, iStroke);
    return 1;
}

int wmPlaceTile(lua_State *L) {
    int argc = lua_gettop(L);
    if (argc < 4) {
        GV->Console->Printf("~r~Brush lua: not enough arguments to wmPlaceTile (require 4, given %d)", argc);
        return 0;
    }


    luaL_checktype(L, 1, LUA_TLIGHTUSERDATA);
    WWD::Plane *plane = static_cast<WWD::Plane *>(lua_touserdata(L, 1));
    int x = lua_tonumber(L, 2);
    int y = lua_tonumber(L, 3);
    int tile = lua_tonumber(L, 4);

    if (x < 0 || y < 0 || x >= plane->GetPlaneWidth() || y >= plane->GetPlaneHeight()) {
        GV->Console->Printf("~r~Brush lua: invalid coords called in wmPlaceTile(%d, %d, %d) [valid range X:0-%d Y:0-%d",
                            x, y, tile,
                            plane->GetPlaneWidth() - 1,
                            plane->GetPlaneHeight() - 1);
        return 0;
    }

    if (tile == BRUSH_OUTOFBOUND ||
        tile < 0 && tile != BRUSH_EMPTY && tile != BRUSH_FILLED ||
        GV->editState->hTileset->GetSet(plane->GetImageSet(0))->GetTile(tile) == NULL && tile != BRUSH_EMPTY &&
        tile != BRUSH_FILLED) {
        GV->Console->Printf("~r~Brush lua: invalid ID called in wmPlaceTile(%d, %d, %d)", x, y, tile);
        return 0;
    }

    WWD::Tile* t = plane->GetTile(x, y);
    if (hGhostingBank != 0) {
        mPreviewTiles[{plane, x, y}] = tile;
        return 0;
    }
    mTilesBefore.emplace(cBrushPlace{plane, x, y}, GetTileForScript(plane, x, y));

    // Brushes can change other planes than the active one. It's captured only once in a stroke.
    GV->editState->UndoSnapshotTiles(plane);
    for (int i = 0; i < GV->editState->hParser->GetPlanesCount(); ++i)
        if (GV->editState->hParser->GetPlane(i) == plane)
            GV->editState->hPlaneData[i]->bUpdateBuffer = true;
    if (tile == BRUSH_EMPTY)
        t->SetInvisible();
    else if (tile == BRUSH_FILLED)
        t->SetFilled();
    else
        t->SetID(tile);
    GV_BRUSH_bChanges = 1;

    return 0;
}

int Brush_Panic(lua_State *L) {
    GV->Console->Printf("~r~Brush LUA: %s~w~", lua_tostring(L, -1));
    lua_pop(L, 1);
    longjmp(GV->jmp_env, 1);
    return 0;
}

// include("name") runs name.lua once and returns its result. The library goes first: a file that an update left in the game's
// directory can have the name of one that is only there now.
static const char *const includeSource = R"(
local directory, loaded = ..., {}
function include(name)
    if loaded[name] == nil then
        local path = "brush/lib/" .. name .. ".lua"
        local file = io.open(path, "rb")
        if file then file:close() else path = directory .. "/" .. name .. ".lua" end
        loaded[name] = dofile(path)
    end
    return loaded[name]
end
)";

cBrush::cBrush(const char *pszName, cDataController *hDC, std::vector<std::string> vstrLayers, const char *ptr,
               const std::string &directory) {
    static int created = 0;
    m_iID = ++created;
    m_enStatus = BrushOK;
    m_L = NULL;
    m_szName = NULL;
    m_szFilename = NULL;
    m_szErrorInfo = NULL;
    m_szLayerName = NULL;

    m_L = luaL_newstate();

    luaL_openlibs(m_L);
    lua_atpanic(m_L, Brush_Panic);

    lua_pushinteger(m_L, BRUSH_EMPTY);
    lua_setglobal(m_L, "wmEMPTY");

    lua_pushinteger(m_L, BRUSH_FILLED);
    lua_setglobal(m_L, "wmFILLED");

    lua_pushinteger(m_L, BRUSH_OUTOFBOUND);
    lua_setglobal(m_L, "wmOUTOFBOUND");

    lua_pushinteger(m_L, WWD::Game_Unknown);
    lua_setglobal(m_L, "wmUNKNOWNGAME");
    for (const auto &game : GV->games.GetGames()) {
        const auto &info = game->GetInfo();
        if (info.brushConstant.empty()) continue;
        lua_pushinteger(m_L, info.wwdGame);
        lua_setglobal(m_L, info.brushConstant.c_str());
    }

    lua_pushinteger(m_L, 0);
    lua_setglobal(m_L, "wmERROR");

    lua_register(m_L, "wmPlaceTile", wmPlaceTile);
    lua_register(m_L, "wmGetTile", wmGetTile);
    lua_register(m_L, "wmGetTileBefore", wmGetTileBefore);
    lua_register(m_L, "wmCanStandOn", wmCanStandOn);
    lua_register(m_L, "wmGetPaintOn", wmGetPaintOn);
    lua_register(m_L, "wmGetUsesLeft", wmGetUsesLeft);
    lua_register(m_L, "wmGetStroke", wmGetStroke);
    lua_register(m_L, "wmRandInt", gv_wmRandInt);
    lua_register(m_L, "wmAddSetting", wmAddSetting);
    lua_register(m_L, "wmGetSettingValue", wmGetSettingValue);
    lua_register(m_L, "wmAddDropDownOption", wmAddDropDownOption);
    lua_register(m_L, "wmGetLangCode", wmGetLangCode);
    lua_register(m_L, "wmLog", gv_wmLog);

    lua_register(m_L, "wmIsPlaneMain", gv_wmIsPlaneMain);

    lua_register(m_L, "wmCreateObject", gv_wmCreateObject);
    lua_register(m_L, "wmDeleteObject", gv_wmDeleteObject);
    lua_register(m_L, "wmMoveObject", gv_wmMoveObject);
    lua_register(m_L, "wmGetObjectsInArea", gv_wmGetObjectsInArea);
    lua_register(m_L, "wmGetObjectName", gv_wmGetObjectName);
    lua_register(m_L, "wmGetObjectImageSet", gv_wmGetObjectImageSet);
    lua_register(m_L, "wmGetObjectLogic", gv_wmGetObjectLogic);
    lua_register(m_L, "wmGetObjectAnim", gv_wmGetObjectAnim);
    lua_register(m_L, "wmGetObjectParam", gv_wmGetObjectParam);

    lua_pushinteger(m_L, BrushSetCheckbox);
    lua_setglobal(m_L, "wmCheckbox");
    lua_pushinteger(m_L, BrushSetInput);
    lua_setglobal(m_L, "wmInput");
    lua_pushinteger(m_L, BrushSetDropdown);
    lua_setglobal(m_L, "wmDropDown");
    lua_pushinteger(m_L, BrushSetSlider);
    lua_setglobal(m_L, "wmSlider");

    lua_pushinteger(m_L, 0);
    lua_setglobal(m_L, "wmobjID");
    lua_pushinteger(m_L, 1);
    lua_setglobal(m_L, "wmobjPosX");
    lua_pushinteger(m_L, 2);
    lua_setglobal(m_L, "wmobjPosY");
    lua_pushinteger(m_L, 3);
    lua_setglobal(m_L, "wmobjPosZ");
    lua_pushinteger(m_L, 4);
    lua_setglobal(m_L, "wmobjPosI");
    lua_pushinteger(m_L, 5);
    lua_setglobal(m_L, "wmobjScore");
    lua_pushinteger(m_L, 6);
    lua_setglobal(m_L, "wmobjPoints");
    lua_pushinteger(m_L, 7);
    lua_setglobal(m_L, "wmobjPowerup");
    lua_pushinteger(m_L, 8);
    lua_setglobal(m_L, "wmobjDamage");
    lua_pushinteger(m_L, 9);
    lua_setglobal(m_L, "wmobjSmarts");
    lua_pushinteger(m_L, 10);
    lua_setglobal(m_L, "wmobjHealth");
    lua_pushinteger(m_L, 11);
    lua_setglobal(m_L, "wmobjMinX");
    lua_pushinteger(m_L, 12);
    lua_setglobal(m_L, "wmobjMinY");
    lua_pushinteger(m_L, 13);
    lua_setglobal(m_L, "wmobjMaxX");
    lua_pushinteger(m_L, 14);
    lua_setglobal(m_L, "wmobjMaxY");
    lua_pushinteger(m_L, 15);
    lua_setglobal(m_L, "wmobjSpeedX");
    lua_pushinteger(m_L, 16);
    lua_setglobal(m_L, "wmobjSpeedY");
    lua_pushinteger(m_L, 17);
    lua_setglobal(m_L, "wmobjTweakX");
    lua_pushinteger(m_L, 18);
    lua_setglobal(m_L, "wmobjTweakY");
    lua_pushinteger(m_L, 19);
    lua_setglobal(m_L, "wmobjCounter");
    lua_pushinteger(m_L, 20);
    lua_setglobal(m_L, "wmobjSpeed");
    lua_pushinteger(m_L, 21);
    lua_setglobal(m_L, "wmobjWidth");
    lua_pushinteger(m_L, 22);
    lua_setglobal(m_L, "wmobjHeight");
    lua_pushinteger(m_L, 23);
    lua_setglobal(m_L, "wmobjDirection");
    lua_pushinteger(m_L, 24);
    lua_setglobal(m_L, "wmobjFaceDir");
    lua_pushinteger(m_L, 25);
    lua_setglobal(m_L, "wmobjTimeDelay");
    lua_pushinteger(m_L, 26);
    lua_setglobal(m_L, "wmobjFrameDelay");
    lua_pushinteger(m_L, 27);
    lua_setglobal(m_L, "wmobjMoveResX");
    lua_pushinteger(m_L, 28);
    lua_setglobal(m_L, "wmobjMoveResY");
    for (int i = 0; i < Games::UserValuesCount; ++i) {
        lua_pushinteger(m_L, OBJ_PARAMS_CNT + i);
        lua_setglobal(m_L, ("wmobjUser" + std::to_string(i + 1)).c_str());
    }

    luaL_loadstring(m_L, includeSource);
    lua_pushstring(m_L, directory.c_str());
    lua_call(m_L, 1, 0);

    if (ptr == NULL) {
        char tmp[256];
        sprintf(tmp, "brush/%s", pszName);
        if (luaL_dofile(m_L, tmp) != 0) {
            m_enStatus = BrushLuaError;
            m_szErrorInfo = new char[strlen(lua_tostring(m_L, -1)) + 1];
            m_szErrorInfo[strlen(lua_tostring(m_L, -1))] = '\0';
            strcpy(m_szErrorInfo, lua_tostring(m_L, -1));
            return;
        }
    } else {
        if (luaL_dostring(m_L, ptr) != 0) {
            m_enStatus = BrushLuaError;
            m_szErrorInfo = new char[strlen(lua_tostring(m_L, -1)) + 1];
            m_szErrorInfo[strlen(lua_tostring(m_L, -1))] = '\0';
            strcpy(m_szErrorInfo, lua_tostring(m_L, -1));
            return;
        }
    }
    lua_getglobal(m_L, "gameID");
    if (lua_tointeger(m_L, 1) != hDC->GetGame()) {
        m_enStatus = BrushWrongGame;
        return;
    }
    lua_pop(m_L, 1);

    lua_getglobal(m_L, "levelID");
    if (lua_tointeger(m_L, 1) != hDC->GetBaseLevel()) {
        m_enStatus = BrushWrongLevel;
        return;
    }
    lua_pop(m_L, 1);

    lua_getglobal(m_L, "layerName");
    bool fnd = 0;
    for (int i = 0; i < vstrLayers.size(); i++)
        if (!strcmp(lua_tostring(m_L, 1), vstrLayers[i].c_str())) {
            fnd = 1;
            break;
        }
    if (!fnd) {
        m_enStatus = BrushWrongLayer;
        return;
    }
    m_szLayerName = new char[strlen(lua_tostring(m_L, 1)) + 1];
    strcpy(m_szLayerName, lua_tostring(m_L, 1));
    lua_pop(m_L, 1);

    lua_getglobal(m_L, "brushIcon");
    m_iIconTile = lua_tointeger(m_L, 1);
    lua_pop(m_L, 1);

    lua_getglobal(m_L, "brushPicture");
    if (lua_istable(m_L, 1)) {
        constexpr int most = 4096;
        lua_getfield(m_L, 1, "width");
        picture.width = std::clamp(static_cast<int>(lua_tointeger(m_L, 2)), 0, most);
        lua_pop(m_L, 1);
        for (int i = 1; picture.width > 0 && i <= most; ++i) {
            lua_rawgeti(m_L, 1, i);
            const bool isTile = lua_isnumber(m_L, 2);
            if (isTile) picture.tiles.push_back(static_cast<int>(lua_tointeger(m_L, 2)));
            lua_pop(m_L, 1);
            if (!isTile) break;
        }
    }
    lua_pop(m_L, 1);

    lua_getglobal(m_L, "brushTools");
    m_bTools = lua_toboolean(m_L, 1);
    lua_pop(m_L, 1);

    lua_getglobal(m_L, "brushEraser");
    m_bEraser = lua_toboolean(m_L, 1);
    lua_pop(m_L, 1);
    lua_getglobal(m_L, "cbPick");
    m_bStructures = lua_isfunction(m_L, 1);
    lua_pop(m_L, 1);

    lua_getglobal(m_L, "brushStepX");
    m_iStepX = std::max(1, int(lua_tointeger(m_L, 1)));
    lua_pop(m_L, 1);
    lua_getglobal(m_L, "brushStepY");
    m_iStepY = std::max(1, int(lua_tointeger(m_L, 1)));
    lua_pop(m_L, 1);

    char tmp[64];
    sprintf(tmp, "brushName_%s", GETL2S("Info", "Code"));
    lua_getglobal(m_L, tmp);
    if (!lua_isstring(m_L, 1)) {
        lua_pop(m_L, 1);
        lua_getglobal(m_L, "brushName");
    }

    std::string name = lua_tostring(m_L, 1);
    lua_pop(m_L, 1);
    // brushes made for the older versions have names in the code page of their language
    if (!LegacyText::IsUtf8(name))
        name = LegacyText::ToUtf8(name, LegacyText::CodePage(GV->Lang->GetCode()));
    m_szName = new char[name.length() + 2];
    strcpy(m_szName, name.c_str());

    bool bSettingsFail = 0;
    lua_getglobal(m_L, "enableSettings");
    int enset = lua_tonumber(m_L, 1);
    lua_pop(m_L, 1);
    if (enset) {
        GV->jmp_val = setjmp(GV->jmp_env);
        if (!GV->jmp_val) {
            lua_getglobal(m_L, "cbInitSettings");
            GV_BRUSH_ptr = this;
            GV_BRUSH_bSettingsInit = 1;
            lua_call(m_L, 0, 0);
            GV_BRUSH_bSettingsInit = 0;
        } else
            bSettingsFail = 1;
    }

    if (bSettingsFail) {
        GV->Console->Printf("~y~Warning ~w~calling (~y~%s ~w~[~y~%s~w~]): unable to call cbInitSettings", m_szName,
                            pszName);
    } else if (enset)
        GV->Console->Printf("~g~OK~w~ (~y~%s ~w~[~y~%s~w~] with settings)", m_szName, pszName);
    else
        GV->Console->Printf("~g~OK~w~ (~y~%s ~w~[~y~%s~w~])", m_szName, pszName);
}

cBrush::~cBrush() {
    if (vSettings.size() != NULL) {
        for (int i = 0; i < vSettings.size(); i++) {
            delete vSettings[i]->labDesc;
            delete vSettings[i]->hWidg;
            delete vSettings[i];
            vSettings[i] = NULL;
        }
    }
    if (m_szName != NULL)
        delete[] m_szName;
    if (m_szFilename != NULL)
        delete[] m_szFilename;
    if (m_L != NULL)
        lua_close(m_L);
    if (m_szErrorInfo != NULL)
        delete[] m_szErrorInfo;
    delete[] m_szLayerName;
}

void cBrush::StartStroke() {
    mTilesBefore.clear();
    ++iStroke;
}

void cBrush::Place(WWD::Plane *phPlane, const cBrushUse &use, bool remove) {
    const auto call = [&](const cBrushUse &place) {
        lua_getglobal(m_L, "cbBrushPlaced");
        lua_pushlightuserdata(m_L, phPlane);
        lua_pushnumber(m_L, place.x);
        lua_pushnumber(m_L, place.y);
        if (place.x2 < 0) {
            lua_pushnil(m_L);
            lua_pushnil(m_L);
        } else {
            lua_pushnumber(m_L, place.x2);
            lua_pushnumber(m_L, place.y2);
        }
        lua_pushboolean(m_L, remove);
        lua_call(m_L, 6, 0);
    };
    if (m_bTools) {
        call(use);
        return;
    }
    if (remove) return;
    for (int y = use.y; y <= std::max(use.y, use.y2); y += m_iStepY)
        for (int x = use.x; x <= std::max(use.x, use.x2); x += m_iStepX) {
            const auto found = mTilesBefore.find({phPlane, x, y});
            const int before = found != mTilesBefore.end() ? found->second : GetTileForScript(phPlane, x, y);
            if (enPaintOn == BrushPaintEverywhere || (enPaintOn == BrushPaintOnEmpty) == (before == BRUSH_EMPTY))
                call({x, y});
        }
}

bool cBrush::Apply(WWD::Plane *phPlane, const std::vector<cBrushUse> &uses, bool remove, enBrushPaintOn paintOn,
                   std::vector<TileGhost> *preview) {
    GV_BRUSH_bChanges = 0;
    if (m_enStatus != BrushOK) return 0;
    enPaintOn = paintOn;
    mPreviewTiles.clear();
    hGhostingBank = preview;
    if (preview) ++iStroke;
    GV->jmp_val = setjmp(GV->jmp_env);
    if (!GV->jmp_val) {
        for (size_t i = 0; i < uses.size(); ++i) {
            iUsesLeft = int(uses.size() - i) - 1;
            Place(phPlane, uses[i], remove);
        }
    }
    iUsesLeft = 0;
    hGhostingBank = 0;
    CollectPreview(preview);
    return GV_BRUSH_bChanges;
}

void cBrush::CollectPreview(std::vector<TileGhost> *preview) {
    if (!preview) return;
    preview->clear();
    for (const auto &[place, tile] : mPreviewTiles) {
        const auto &[plane, x, y] = place;
        if (GetTileForScript(plane, x, y) == tile) continue;
        TileGhost ghost;
        ghost.x = x;
        ghost.y = y;
        ghost.pl = plane;
        ghost.id = tile == BRUSH_EMPTY ? EWW_TILE_ERASE : tile == BRUSH_FILLED ? EWW_TILE_FILL : tile;
        preview->push_back(ghost);
    }
}

std::optional<cBrushStructure> cBrush::CallForStructure(const char *function, WWD::Plane *plane,
                                                        const std::vector<std::optional<int>> &arguments, cBrushPreview *preview) {
    GV_BRUSH_bChanges = 0;
    if (m_enStatus != BrushOK || !m_bStructures) return std::nullopt;
    enPaintOn = BrushPaintEverywhere;
    mPreviewTiles.clear();
    if (preview) preview->objects.clear();
    hGhostingBank = preview ? &preview->tiles : nullptr;
    hGhostingObjects = preview ? &preview->objects : nullptr;
    const int top = lua_gettop(m_L);
    lua_getglobal(m_L, function);
    lua_pushlightuserdata(m_L, plane);
    for (const auto &argument : arguments) {
        if (argument) lua_pushinteger(m_L, *argument);
        else lua_pushnil(m_L);
    }
    const bool failed = lua_pcall(m_L, 1 + int(arguments.size()), LUA_MULTRET, 0) != 0;
    hGhostingBank = 0;
    hGhostingObjects = 0;
    if (preview) CollectPreview(&preview->tiles);
    std::optional<cBrushStructure> result;
    if (failed) {
        GV->Console->Printf("~r~Brush LUA: %s~w~", lua_tostring(m_L, -1));
    } else if (lua_isnumber(m_L, top + 1)) {
        // In the order in which brush/lib/selecting.lua returns them.
        const auto number = [&](int index) { return int(lua_tointeger(m_L, top + index)); };
        const auto text = [&](int index) { return std::string(lua_isstring(m_L, top + index) ? lua_tostring(m_L, top + index) : ""); };
        cBrushStructure found;
        found.x1 = number(1);
        found.y1 = number(2);
        found.x2 = number(3);
        found.y2 = number(4);
        const std::string sides = text(5), moves = text(6);
        found.left = sides.find('l') != std::string::npos;
        found.right = sides.find('r') != std::string::npos;
        found.top = sides.find('t') != std::string::npos;
        found.bottom = sides.find('b') != std::string::npos;
        found.movesX = moves.find('x') != std::string::npos;
        found.movesY = moves.find('y') != std::string::npos;
        found.name = text(7);
        found.isEdge = lua_toboolean(m_L, top + 8);
        found.x = number(9);
        found.y = number(10);
        found.level = number(11);
        result = found;
    }
    lua_settop(m_L, top);
    return result;
}

std::optional<cBrushStructure> cBrush::FindStructure(WWD::Plane *plane, int x, int y, int level) {
    return CallForStructure("cbPick", plane, {x, y, level});
}

std::optional<cBrushStructure> cBrush::ReshapeStructure(WWD::Plane *plane, const cBrushStructure &from, const cBrushStructure &to,
                                                        cBrushPreview *preview) {
    return CallForStructure("cbReshape", plane, {from.x, from.y, to.x1, to.y1, to.x2, to.y2, from.level}, preview);
}

bool cBrush::RemoveStructure(WWD::Plane *plane, const cBrushStructure &structure) {
    CallForStructure("cbReshape", plane, {structure.x, structure.y, {}, {}, {}, {}, structure.level});
    return GV_BRUSH_bChanges;
}

void cBrush::AddSetting(cBrushSetting *n) {
    vSettings.push_back(n);
}
