#include "brushes.h"
#include "render.h"
#include "../WapMap/games/wwdObject.h"
#include "../WapMap/legacyText.h"
#include "../shared/fileUtils.h"
#include <algorithm>
#include <fstream>
#include <iterator>
#include <map>
#include <random>
#include <set>
#include <tuple>

extern "C" {
#include <lua.h>
#include <lauxlib.h>
#include <lualib.h>
}

namespace Mcp {
namespace {
    constexpr int emptyTile = -2, filledTile = -1, outOfBounds = -3;
    constexpr int instructionLimit = 200'000'000; // for one use of a brush

    std::string ToText(lua_State *L, int index) {
        size_t length = 0;
        if (lua_type(L, index) != LUA_TSTRING && lua_type(L, index) != LUA_TNUMBER) return "";
        const char *text = lua_tolstring(L, index, &length);
        return {text, length};
    }

    std::string ReadScript(const std::string &path) {
        std::ifstream file(std::filesystem::path(std::u8string(path.begin(), path.end())), std::ios::binary);
        std::string source{std::istreambuf_iterator<char>(file), {}};
        if (source.starts_with("\xEF\xBB\xBF")) source.erase(0, 3);
        return source;
    }
}

// Lua errors are longjmps in C, so they are only raised by Call(), after everything in the function has been destroyed.
struct Script {
    lua_State *L;
    Brushes *owner;
    std::string directory;
    Brushes::Brush *configured = nullptr; // whose settings are being added
    std::string error;
    int instructions = 0;
    int stroke = 0, usesLeft = 0; // the number of the current stroke, and how many uses follow the current one
    std::map<std::tuple<WWD::Plane *, int, int>, int> tilesBefore; // those that the stroke has changed

    Script(Brushes *owner, std::string directory) : L(luaL_newstate()), owner(owner), directory(std::move(directory)) {
        if (!L) throw std::bad_alloc();
        const std::pair<const char *, lua_CFunction> libraries[] = {
            {"_G", luaopen_base}, {LUA_TABLIBNAME, luaopen_table}, {LUA_STRLIBNAME, luaopen_string}, {LUA_MATHLIBNAME, luaopen_math}};
        for (const auto &[name, open] : libraries) {
            lua_pushcfunction(L, open);
            lua_pushstring(L, name);
            lua_call(L, 1, 1);
            if (std::string_view(name) != "_G") {
                lua_pushvalue(L, -1);
                lua_setglobal(L, name);
            }
            lua_settop(L, 0);
        }
        for (const char *name : {"dofile", "loadfile", "load", "loadstring", "print"}) {
            lua_pushnil(L);
            lua_setglobal(L, name);
        }
        lua_newtable(L);
        lua_setfield(L, LUA_REGISTRYINDEX, "included");
        lua_pushlightuserdata(L, this);
        lua_setfield(L, LUA_REGISTRYINDEX, "script");
        lua_sethook(L, [](lua_State *state, lua_Debug *) {
            auto *script = Get(state);
            if ((script->instructions += 1'000'000) > instructionLimit) luaL_error(state, "the brush doesn't end");
        }, LUA_MASKCOUNT, 1'000'000);
        Register();
    }
    Script(const Script &) = delete;
    ~Script() { lua_close(L); }

    static Script *Get(lua_State *state) {
        lua_getfield(state, LUA_REGISTRYINDEX, "script");
        auto *script = static_cast<Script *>(lua_touserdata(state, -1));
        lua_pop(state, 1);
        return script;
    }

    void SetNumber(const char *name, int value) {
        lua_pushinteger(L, value);
        lua_setglobal(L, name);
    }

    // Runs what is on the stack, a function with its arguments.
    bool Run(int arguments, int results) {
        instructions = 0;
        if (lua_pcall(L, arguments, results, 0) == 0) return true;
        error = ToText(L, -1);
        lua_pop(L, 1);
        return false;
    }

    // The function returns how many results it has pushed. What it throws becomes an error of the script.
    template <int (*Function)(Script &, lua_State *)>
    static int Call(lua_State *state) {
        auto *script = Get(state);
        int results = -1;
        try {
            results = Function(*script, state);
        } catch (const std::exception &exception) {
            script->error = exception.what();
        }
        if (results >= 0) return results;
        lua_pushlstring(state, script->error.data(), script->error.size());
        return lua_error(state);
    }

    int GetInteger(int index) const { return static_cast<int>(std::clamp<double>(lua_tonumber(L, index), INT_MIN, INT_MAX)); }

    WWD::Parser &GetParser() const { return owner->document.GetParser(); }

    WWD::Plane *GetPlane(int index) const {
        auto *pointer = lua_touserdata(L, index);
        for (int i = 0; i < GetParser().GetPlanesCount(); ++i)
            if (GetParser().GetPlane(i) == pointer) return GetParser().GetPlane(i);
        throw std::runtime_error("expected a plane");
    }

    int FindObject(int index) const {
        auto *pointer = lua_touserdata(L, index);
        auto *plane = GetParser().GetMainPlane();
        for (int i = 0; i < plane->GetObjectsCount(); ++i)
            if (plane->GetObjectByIterator(i) == pointer) return i;
        throw std::runtime_error("expected an object");
    }

    Brushes::Setting &GetSetting(int index) const {
        auto *pointer = lua_touserdata(L, index);
        for (const auto &brush : owner->brushes)
            for (const auto &setting : brush.settings)
                if (setting.get() == pointer) return *setting;
        throw std::runtime_error("expected a setting");
    }

    // Brushes look for edges of a plane, also of one that repeats behind them.
    static int GetId(WWD::Plane *plane, int x, int y) {
        const bool isInside = x >= 0 && y >= 0 && x < plane->GetPlaneWidth() && y < plane->GetPlaneHeight();
        auto *tile = isInside ? plane->GetTile(x, y) : nullptr;
        return !tile ? outOfBounds : tile->IsInvisible() ? emptyTile : tile->IsFilled() ? filledTile : tile->GetID();
    }

    static int GetTile(Script &script, lua_State *L) {
        lua_pushinteger(L, GetId(script.GetPlane(1), script.GetInteger(2), script.GetInteger(3)));
        return 1;
    }

    static int GetTileBefore(Script &script, lua_State *L) {
        auto *plane = script.GetPlane(1);
        const int x = script.GetInteger(2), y = script.GetInteger(3);
        const auto found = script.tilesBefore.find({plane, x, y});
        lua_pushinteger(L, found != script.tilesBefore.end() ? found->second : GetId(plane, x, y));
        return 1;
    }

    static int GetStroke(Script &script, lua_State *L) {
        lua_pushinteger(L, script.stroke);
        return 1;
    }

    static int GetUsesLeft(Script &script, lua_State *L) {
        lua_pushinteger(L, script.usesLeft);
        return 1;
    }

    // Everywhere, not only on empty tiles or only on others.
    static int GetPaintOn(Script &, lua_State *L) {
        lua_pushinteger(L, 0);
        return 1;
    }

    static int CanStandOn(Script &script, lua_State *L) {
        lua_pushboolean(L, Games::CanStandOn(script.GetParser().GetTileAttribs(script.GetInteger(1))));
        return 1;
    }

    static int PlaceTile(Script &script, lua_State *) {
        auto *plane = script.GetPlane(1);
        const int x = script.GetInteger(2), y = script.GetInteger(3), id = script.GetInteger(4);
        if (x < 0 || y < 0 || x >= plane->GetPlaneWidth() || y >= plane->GetPlaneHeight()) return 0; // brushes paint over the edges
        auto *tile = plane->GetTile(x, y);
        script.tilesBefore.try_emplace({plane, x, y}, GetId(plane, x, y));
        if (id == emptyTile) tile->SetInvisible();
        else if (id == filledTile) tile->SetFilled();
        else if (id >= 0 && id <= SHRT_MAX) tile->SetID(static_cast<short>(id));
        return 0;
    }

    static int GetRandom(Script &, lua_State *L) {
        static std::mt19937 generator{std::random_device{}()};
        const int low = static_cast<int>(lua_tonumber(L, 1)), high = static_cast<int>(lua_tonumber(L, 2));
        lua_pushinteger(L, std::uniform_int_distribution<int>(std::min(low, high), std::max(low, high))(generator));
        return 1;
    }

    static int Log(Script &script, lua_State *L) {
        if (script.owner->log.size() < 100) script.owner->log.push_back(ToText(L, 1));
        return 0;
    }

    static int AddSetting(Script &script, lua_State *L) {
        if (!script.configured) throw std::runtime_error("settings can only be added in cbInitSettings");
        auto setting = std::make_unique<Brushes::Setting>();
        const int kind = script.GetInteger(1);
        if (kind < Brushes::Setting::Checkbox || kind > Brushes::Setting::Slider) throw std::runtime_error("unknown kind of a setting");
        setting->kind = static_cast<Brushes::Setting::Kind>(kind);
        setting->label = ToText(L, 2);
        if (!LegacyText::IsUtf8(setting->label)) setting->label = LegacyText::ToUtf8(setting->label, 1250); // old brushes are Polish
        setting->value = kind == Brushes::Setting::Text ? ToText(L, 3) : kind == Brushes::Setting::Checkbox && lua_tonumber(L, 3) == 1 ? "1" : "0";
        if (kind == Brushes::Setting::Slider) {
            setting->from = script.GetInteger(3);
            setting->to = script.GetInteger(4);
            setting->value = std::to_string(setting->from);
        }
        script.configured->settings.push_back(std::move(setting));
        lua_pushlightuserdata(L, script.configured->settings.back().get());
        return 1;
    }

    static int AddOption(Script &script, lua_State *L) {
        script.GetSetting(1).options.push_back(ToText(L, 2));
        return 0;
    }

    static int GetSettingValue(Script &script, lua_State *L) {
        if (!lua_touserdata(L, 1)) {
            lua_pushinteger(L, 0);
            return 1;
        }
        const auto &setting = script.GetSetting(1);
        if (setting.kind == Brushes::Setting::Text) lua_pushlstring(L, setting.value.data(), setting.value.size());
        else lua_pushinteger(L, atoi(setting.value.c_str()));
        return 1;
    }

    static int GetLanguage(Script &, lua_State *L) {
        lua_pushstring(L, "EN");
        return 1;
    }

    static int IsMain(Script &script, lua_State *L) {
        lua_pushinteger(L, script.GetPlane(1) == script.GetParser().GetMainPlane());
        return 1;
    }

    static int CreateObject(Script &script, lua_State *L) {
        auto *plane = script.GetParser().GetMainPlane();
        const int x = script.GetInteger(3), y = script.GetInteger(4);
        if (x < 0 || y < 0 || x >= plane->GetPlaneWidthPx() || y >= plane->GetPlaneHeightPx()) {
            lua_pushinteger(L, 0);
            return 1;
        }
        // The last argument is an object to copy or a table: { [parameter] = value }.
        auto *object = lua_islightuserdata(L, 7) ? new WWD::Object(plane->GetObjectByIterator(script.FindObject(7))) : new WWD::Object();
        object->SetLogic(ToText(L, 1).c_str());
        object->SetImageSet(ToText(L, 2).c_str());
        object->SetParam(WWD::Param_LocationX, x);
        object->SetParam(WWD::Param_LocationY, y);
        object->SetParam(WWD::Param_LocationZ, script.GetInteger(5));
        object->SetParam(WWD::Param_LocationI, lua_gettop(L) >= 6 ? script.GetInteger(6) : -1);
        if (lua_istable(L, 7))
            for (lua_pushnil(L); lua_next(L, 7); lua_pop(L, 1)) {
                const int parameter = lua_type(L, -2) == LUA_TNUMBER ? script.GetInteger(-2) : -1;
                Games::SetNumber(*object, parameter, script.GetInteger(-1));
            }
        plane->AddObjectAndCalcID(object);
        lua_pushlightuserdata(L, object);
        return 1;
    }

    static int DeleteObject(Script &script, lua_State *) {
        script.GetParser().GetMainPlane()->DeleteObjectByIterator(script.FindObject(1));
        return 0;
    }

    static int MoveObject(Script &script, lua_State *) {
        auto *plane = script.GetParser().GetMainPlane();
        auto *object = plane->GetObjectByIterator(script.FindObject(1));
        const int x = script.GetInteger(2), y = script.GetInteger(3);
        if (x < 0 || y < 0 || x >= plane->GetPlaneWidthPx() || y >= plane->GetPlaneHeightPx()) return 0;
        auto *game = script.owner->document.GetGame();
        const auto area = game ? game->GetMovedArea(Games::ToScript(*object)) : Games::MovedArea();
        if (area.mode != Games::MovedArea::WithOthers)
            Games::MoveArea(*object, x - object->GetParam(WWD::Param_LocationX), y - object->GetParam(WWD::Param_LocationY), area.attackRect);
        object->SetParam(WWD::Param_LocationX, x);
        object->SetParam(WWD::Param_LocationY, y);
        return 0;
    }

    static int GetObjects(Script &script, lua_State *L) {
        const int x1 = script.GetInteger(1), y1 = script.GetInteger(2), x2 = lua_gettop(L) >= 3 ? script.GetInteger(3) : x1,
                  y2 = lua_gettop(L) >= 4 ? script.GetInteger(4) : y1;
        auto *plane = script.GetParser().GetMainPlane();
        int count = 0;
        for (int i = 0; i < plane->GetObjectsCount(); ++i) {
            auto *object = plane->GetObjectByIterator(i);
            const auto bounds = GetBounds(script.owner->document, Games::ToScript(*object));
            if (bounds.x2 < x1 || bounds.x1 > x2 || bounds.y2 < y1 || bounds.y1 > y2) continue;
            if (!count) lua_newtable(L);
            lua_pushlightuserdata(L, object);
            lua_rawseti(L, -2, count++);
        }
        return count ? 1 : 0;
    }

    template <const char *(WWD::Object::*Getter)()>
    static int GetObjectText(Script &script, lua_State *L) {
        auto *object = script.GetParser().GetMainPlane()->GetObjectByIterator(script.FindObject(1));
        lua_pushstring(L, (object->*Getter)());
        return 1;
    }

    static int GetObjectParam(Script &script, lua_State *L) {
        auto *object = script.GetParser().GetMainPlane()->GetObjectByIterator(script.FindObject(1));
        const int parameter = script.GetInteger(2);
        if (parameter < 0 || parameter >= Games::NumbersCount) throw std::runtime_error("unknown parameter of an object");
        lua_pushinteger(L, Games::GetNumber(*object, parameter));
        return 1;
    }

    // include("name") runs name.lua once and returns its result.
    static int Include(Script &script, lua_State *L) {
        const std::string name = ToText(L, 1);
        lua_settop(L, 1);
        lua_getfield(L, LUA_REGISTRYINDEX, "included");
        lua_getfield(L, 2, name.c_str());
        if (!lua_isnil(L, -1)) return 1;
        lua_pop(L, 1);
        if (name.empty() || name.find_first_of("/\\:.") != std::string::npos) throw std::runtime_error("wrong name to include: " + name);
        if (!lua_checkstack(L, 10)) throw std::runtime_error("too many files include each other");
        const std::string library = script.owner->workspace.GetDataDirectory() + "/brush/lib";
        // The library goes first: a file that an update left in the game's directory can have the name of one that is only there now.
        for (const auto &directory : {library, script.directory}) {
            const std::string path = directory + '/' + name + ".lua";
            if (!SHR::PathExists(path)) continue;
            const std::string source = ReadScript(path);
            if (luaL_loadbuffer(L, source.data(), source.size(), ("@" + name + ".lua").c_str()) || lua_pcall(L, 0, 1, 0))
                throw std::runtime_error(ToText(L, -1));
            lua_pushvalue(L, -1);
            lua_setfield(L, 2, name.c_str());
            return 1;
        }
        throw std::runtime_error("there is no " + name + ".lua to include");
    }

    void Register() {
        const std::pair<const char *, lua_CFunction> functions[] = {
            {"wmGetTile", Call<GetTile>}, {"wmCanStandOn", Call<CanStandOn>}, {"wmPlaceTile", Call<PlaceTile>},
            {"wmGetTileBefore", Call<GetTileBefore>}, {"wmGetStroke", Call<GetStroke>}, {"wmGetUsesLeft", Call<GetUsesLeft>},
            {"wmGetPaintOn", Call<GetPaintOn>},
            {"wmRandInt", Call<GetRandom>}, {"wmLog", Call<Log>},
            {"wmAddSetting", Call<AddSetting>}, {"wmAddDropDownOption", Call<AddOption>}, {"wmGetSettingValue", Call<GetSettingValue>},
            {"wmGetLangCode", Call<GetLanguage>}, {"wmIsPlaneMain", Call<IsMain>}, {"wmCreateObject", Call<CreateObject>},
            {"wmDeleteObject", Call<DeleteObject>}, {"wmMoveObject", Call<MoveObject>}, {"wmGetObjectsInArea", Call<GetObjects>},
            {"wmGetObjectName", Call<GetObjectText<&WWD::Object::GetName>>}, {"wmGetObjectLogic", Call<GetObjectText<&WWD::Object::GetLogic>>},
            {"wmGetObjectImageSet", Call<GetObjectText<&WWD::Object::GetImageSet>>}, {"wmGetObjectAnim", Call<GetObjectText<&WWD::Object::GetAnim>>},
            {"wmGetObjectParam", Call<GetObjectParam>}, {"include", Call<Include>}};
        for (const auto &[name, function] : functions) lua_register(L, name, function);
        const std::pair<const char *, int> numbers[] = {
            {"wmEMPTY", emptyTile}, {"wmFILLED", filledTile}, {"wmOUTOFBOUND", outOfBounds}, {"wmUNKNOWNGAME", 0}, {"wmERROR", 0},
            {"wmCheckbox", Brushes::Setting::Checkbox}, {"wmInput", Brushes::Setting::Text}, {"wmDropDown", Brushes::Setting::Choice}, {"wmSlider", Brushes::Setting::Slider}};
        for (const auto &[name, value] : numbers) SetNumber(name, value);
        for (const auto &game : owner->workspace.GetGames().GetGames())
            if (const auto &info = game->GetInfo(); !info.brushConstant.empty()) SetNumber(info.brushConstant.c_str(), info.wwdGame);
        const char *const parameters[OBJ_PARAMS_CNT] = {
            "ID", "PosX", "PosY", "PosZ", "PosI", "Score", "Points", "Powerup", "Damage", "Smarts", "Health", "MinX", "MinY", "MaxX", "MaxY",
            "SpeedX", "SpeedY", "TweakX", "TweakY", "Counter", "Speed", "Width", "Height", "Direction", "FaceDir", "TimeDelay", "FrameDelay",
            "MoveResX", "MoveResY"};
        for (int i = 0; i < OBJ_PARAMS_CNT; ++i) SetNumber((std::string("wmobj") + parameters[i]).c_str(), i);
        for (int i = 0; i < Games::UserValuesCount; ++i) SetNumber(("wmobjUser" + std::to_string(i + 1)).c_str(), OBJ_PARAMS_CNT + i);
    }

    // A field of the table at the top of the stack, or a global.
    std::string GetText(const char *name, bool global) {
        global ? (void) lua_getglobal(L, name) : (void) lua_getfield(L, -1, name);
        std::string text = ToText(L, -1);
        lua_pop(L, 1);
        return LegacyText::IsUtf8(text) ? text : LegacyText::ToUtf8(text, 1250);
    }

    int GetNumber(const char *name, bool global, int fallback) {
        global ? (void) lua_getglobal(L, name) : (void) lua_getfield(L, -1, name);
        const int number = lua_isnumber(L, -1) ? static_cast<int>(lua_tonumber(L, -1)) : fallback;
        lua_pop(L, 1);
        return number;
    }

    int GetFunction(const char *name, bool global) {
        global ? (void) lua_getglobal(L, name) : (void) lua_getfield(L, -1, name);
        if (lua_isfunction(L, -1)) return luaL_ref(L, LUA_REGISTRYINDEX);
        lua_pop(L, 1);
        return -1;
    }

    void Configure(Brushes::Brush &brush, int function) {
        if (function < 0) return;
        configured = &brush;
        lua_rawgeti(L, LUA_REGISTRYINDEX, function);
        if (!Run(0, 0)) owner->log.push_back(brush.name + ": " + error);
        configured = nullptr;
    }
};

Brushes::Brushes(Workspace &workspace, Document &document) : workspace(workspace), document(document) {
    const auto *game = document.GetGame();
    if (!game) return;
    const auto &info = game->GetInfo();
    brushes.reserve(256);
    const auto name = info.directory.filename().u8string();
    const std::string gameDirectory = workspace.GetDataDirectory() + "/games/" + std::string(name.begin(), name.end()) + "/brushes";
    LoadLevel(gameDirectory, "level" + std::to_string(document.GetLevel()) + ".lua");
    std::set<std::string> files;
    auto &parser = document.GetParser();
    for (int i = 0; i < parser.GetPlanesCount(); ++i)
        if (parser.GetPlane(i)->GetImageSetsCount()) files.insert(Games::GetBrushFile(parser.GetPlane(i)->GetImageSet(0)));
    files.erase("");
    for (const auto &file : files) LoadLevel(gameDirectory, file + ".lua");
    const std::string directory = workspace.GetDataDirectory() + "/brush";
    for (const auto &entry : SHR::ListDirectory(directory))
        if (!entry.bDirectory && info.IsBrushFile(entry.strName)) LoadFile(directory, entry.strName);
}

Brushes::~Brushes() = default;

Script *Brushes::Load(const std::string &file, const std::string &directory) {
    auto script = std::make_unique<Script>(this, directory);
    const std::string source = ReadScript(directory + '/' + file);
    if (luaL_loadbuffer(script->L, source.data(), source.size(), ("@" + file).c_str())) log.push_back(ToText(script->L, -1));
    else if (!script->Run(0, 1)) log.push_back(script->error);
    else {
        scripts.push_back(std::move(script));
        return scripts.back().get();
    }
    return nullptr;
}

// All brushes of a level or of a set of tiles are in one file, which returns their list.
void Brushes::LoadLevel(const std::string &directory, const std::string &file) {
    if (!SHR::PathExists(directory + '/' + file)) return;
    auto *script = Load(file, directory);
    if (!script || !lua_istable(script->L, -1)) return;
    lua_State *L = script->L;
    for (int i = 1; brushes.size() < brushes.capacity(); ++i) {
        lua_rawgeti(L, -1, i);
        if (!lua_istable(L, -1)) break;
        Brush brush;
        brush.name = script->GetText("name", false);
        brush.tileSet = script->GetText("layer", false);
        brush.icon = script->GetNumber("icon", false, -1);
        brush.file = file;
        brush.script = script;
        brush.hasTools = true;
        brush.placed = script->GetFunction("placed", false);
        const int settings = script->GetFunction("settings", false);
        lua_pop(L, 1);
        if (brush.placed < 0 || !GetPlane(brush)) continue;
        brushes.push_back(std::move(brush));
        script->Configure(brushes.back(), settings);
    }
    lua_settop(L, 0);
}

// Other files have one brush each, described by globals.
void Brushes::LoadFile(const std::string &directory, const std::string &file) {
    if (brushes.size() >= brushes.capacity()) return;
    auto *script = Load(file, directory);
    if (!script) return;
    lua_settop(script->L, 0);
    Brush brush;
    brush.name = script->GetText("brushName", true);
    brush.tileSet = script->GetText("layerName", true);
    brush.icon = script->GetNumber("brushIcon", true, -1);
    brush.file = file;
    brush.script = script;
    if (script->GetNumber("gameID", true, 0) != document.GetGame()->GetInfo().wwdGame ||
        script->GetNumber("levelID", true, -1) != document.GetLevel() || !GetPlane(brush)) return;
    brush.placed = script->GetFunction("cbBrushPlaced", true);
    if (brush.placed < 0) return;
    lua_getglobal(script->L, "brushTools");
    brush.hasTools = lua_toboolean(script->L, -1);
    lua_pop(script->L, 1);
    brush.stepX = std::max(1, script->GetNumber("brushStepX", true, 1));
    brush.stepY = std::max(1, script->GetNumber("brushStepY", true, 1));
    const int settings = script->GetNumber("enableSettings", true, 0) ? script->GetFunction("cbInitSettings", true) : -1;
    brushes.push_back(std::move(brush));
    script->Configure(brushes.back(), settings);
}

WWD::Plane *Brushes::GetPlane(const Brush &brush) {
    auto &parser = document.GetParser();
    const auto fits = [&](WWD::Plane *plane) { return plane->GetImageSetsCount() && brush.tileSet == plane->GetImageSet(0); };
    if (fits(parser.GetMainPlane())) return parser.GetMainPlane();
    for (int i = 0; i < parser.GetPlanesCount(); ++i)
        if (fits(parser.GetPlane(i))) return parser.GetPlane(i);
    return nullptr;
}

Brushes::Brush &Brushes::Find(const std::string &name) {
    Brush *found = nullptr;
    for (auto &brush : brushes) {
        if (brush.file == name) return brush;
        if (brush.name == name && !found) found = &brush;
    }
    if (found) return *found;
    std::string names;
    for (const auto &brush : brushes) names += (names.empty() ? "" : ", ") + brush.name;
    throw ToolError("there is no brush \"" + name + "\" for this map; " + (names.empty() ? "there are none" : "there are: " + names));
}

void Brushes::Set(Brush &brush, const Json &values) {
    for (const auto &[label, value] : values.items()) {
        const auto setting = std::find_if(brush.settings.begin(), brush.settings.end(), [&](const auto &candidate) { return candidate->label == label; });
        if (setting == brush.settings.end()) {
            std::string labels;
            for (const auto &known : brush.settings) labels += (labels.empty() ? "" : ", ") + known->label;
            throw ToolError("the brush has no setting \"" + label + "\"; " + (labels.empty() ? "it has none" : "it has: " + labels));
        }
        auto &options = (*setting)->options;
        const auto option = value.is_string() ? std::find(options.begin(), options.end(), value.get<std::string>()) : options.end();
        if (option != options.end()) (*setting)->value = std::to_string(option - options.begin());
        else if (value.is_boolean()) (*setting)->value = value.get<bool>() ? "1" : "0";
        else if ((*setting)->kind == Setting::Slider) {
            const auto &slider = **setting;
            if (!value.is_number_integer() || value.get<int>() < slider.from || value.get<int>() > slider.to)
                throw ToolError("the setting \"" + label + "\" has to be a number from " + std::to_string(slider.from) + " to " + std::to_string(slider.to));
            (*setting)->value = std::to_string(value.get<int>());
        } else if (value.is_number_integer() && ((*setting)->kind != Setting::Choice || (value.get<int>() >= 0 && value.get<int>() < static_cast<int>(options.size()))))
            (*setting)->value = std::to_string(value.get<int>());
        else if (value.is_string() && (*setting)->kind == Setting::Text) (*setting)->value = value.get<std::string>();
        else throw ToolError("wrong value of the setting \"" + label + "\"" + (options.empty() ? "" : "; it can be: " + Json(options).dump()));
    }
}

void Brushes::Apply(Brush &brush, const std::vector<Use> &uses) {
    auto *plane = GetPlane(brush);
    auto &script = *brush.script;
    lua_State *L = script.L;
    const auto call = [&](const Use &use) {
        lua_rawgeti(L, LUA_REGISTRYINDEX, brush.placed);
        lua_pushlightuserdata(L, plane);
        lua_pushinteger(L, use.x);
        lua_pushinteger(L, use.y);
        if (use.x2 >= 0) {
            lua_pushinteger(L, use.x2);
            lua_pushinteger(L, use.y2);
        }
        if (!script.Run(use.x2 >= 0 ? 5 : 3, 0)) throw ToolError("the brush failed: " + script.error);
    };
    script.tilesBefore.clear();
    ++script.stroke;
    script.usesLeft = static_cast<int>(uses.size());
    for (const auto &use : uses) {
        --script.usesLeft;
        if (brush.hasTools) call(use);
        else
            for (int y = use.y; y <= std::max(use.y, use.y2); y += brush.stepY)
                for (int x = use.x; x <= std::max(use.x, use.x2); x += brush.stepX) call({x, y});
    }
}
}
