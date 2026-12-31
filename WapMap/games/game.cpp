#include "game.h"
#include "../../incl/json.hpp"
#include <algorithm>
#include <cctype>
#include <climits>
#include <cmath>
#include <cstring>
#include <fstream>
#include <random>
#include <iterator>
#include <system_error>

extern "C" {
#include <lua.h>
#include <lauxlib.h>
#include <lualib.h>
}

// Lua errors are longjmps: functions called from scripts must not raise one while a C++ object with a destructor is
// alive. Values returned by scripts are only read with raw access, which can't raise errors.
namespace Games {
    namespace {
        constexpr int ApiVersion = 1;
        constexpr int InstructionLimit = 10'000'000; // per call; stops scripts stuck in a loop
        constexpr int MaxIncludeDepth = 16;
        constexpr const char *ObjectMeta = "WapMap.Object";

        constexpr const char *ParamNames[ParamsCount] = {
            "id", "x", "y", "z", "i", "score", "points", "powerup", "damage", "smarts", "health", "minX", "minY",
            "maxX", "maxY", "speedX", "speedY", "tweakX", "tweakY", "counter", "speed", "width", "height",
            "direction", "faceDir", "timeDelay", "frameDelay", "moveResX", "moveResY"
        };

        struct ObjectRef {
            Object *object; // null once the call it was made for has ended
            bool writable;
        };

        std::string *StringField(Object &o, const char *key) {
            if (!strcmp(key, "logic")) return &o.logic;
            if (!strcmp(key, "imageSet")) return &o.imageSet;
            if (!strcmp(key, "anim")) return &o.anim;
            if (!strcmp(key, "name")) return &o.name;
            return nullptr;
        }

        int *IntField(Object &o, const char *key) {
            for (int i = 0; i < ParamsCount; ++i)
                if (!strcmp(key, ParamNames[i])) return &o.params[i];
            if (!strncmp(key, "user", 4) && key[4] >= '1' && key[4] <= '8' && !key[5]) return &o.userValues[key[4] - '1'];
            if (!strcmp(key, "drawFlags")) return &o.drawFlags;
            if (!strcmp(key, "dynamicFlags")) return &o.dynamicFlags;
            if (!strcmp(key, "addFlags")) return &o.addFlags;
            if (!strcmp(key, "userFlags")) return &o.userFlags;
            if (!strcmp(key, "typeFlags")) return &o.typeFlags;
            if (!strcmp(key, "hitTypeFlags")) return &o.hitTypeFlags;
            return nullptr;
        }

        Rect *RectField(Object &o, const char *key) {
            if (!strcmp(key, "moveRect")) return &o.moveRect;
            if (!strcmp(key, "hitRect")) return &o.hitRect;
            if (!strcmp(key, "attackRect")) return &o.attackRect;
            if (!strcmp(key, "clipRect")) return &o.clipRect;
            if (!strcmp(key, "userRect1")) return &o.userRects[0];
            if (!strcmp(key, "userRect2")) return &o.userRects[1];
            return nullptr;
        }

        // Numbers from scripts may be fractional (divisions) or out of range; the map stores 32-bit integers.
        int ToInt(lua_Number n) {
            if (!(n > INT_MIN)) return INT_MIN; // also NaN
            return n >= INT_MAX ? INT_MAX : static_cast<int>(n);
        }

        Object *CheckObject(lua_State *L, bool write) {
            auto *ref = static_cast<ObjectRef *>(luaL_checkudata(L, 1, ObjectMeta));
            if (!ref->object) luaL_error(L, "the object can only be used during the call it was passed to");
            if (write && !ref->writable) luaL_error(L, "the object is read-only here");
            return ref->object;
        }

        void PushRect(lua_State *L, const Rect &r) {
            lua_createtable(L, 0, 4);
            lua_pushinteger(L, r.x1); lua_setfield(L, -2, "x1");
            lua_pushinteger(L, r.y1); lua_setfield(L, -2, "y1");
            lua_pushinteger(L, r.x2); lua_setfield(L, -2, "x2");
            lua_pushinteger(L, r.y2); lua_setfield(L, -2, "y2");
        }

        int ObjectIndex(lua_State *L) {
            Object *o = CheckObject(L, false);
            const char *key = luaL_checkstring(L, 2);
            if (const auto *s = StringField(*o, key)) lua_pushlstring(L, s->data(), s->size());
            else if (const int *i = IntField(*o, key)) lua_pushinteger(L, *i);
            else if (const Rect *r = RectField(*o, key)) PushRect(L, *r);
            else return luaL_error(L, "objects have no field '%s'", key);
            return 1;
        }

        int ObjectNewIndex(lua_State *L) {
            Object *o = CheckObject(L, true);
            const char *key = luaL_checkstring(L, 2);
            if (std::string *s = StringField(*o, key)) {
                const char *value = luaL_checkstring(L, 3);
                s->assign(value);
            } else if (int *i = IntField(*o, key)) {
                *i = ToInt(luaL_checknumber(L, 3));
            } else if (Rect *r = RectField(*o, key)) {
                luaL_checktype(L, 3, LUA_TTABLE);
                int v[4];
                static const char *const names[] = {"x1", "y1", "x2", "y2"};
                for (int n = 0; n < 4; ++n) {
                    lua_getfield(L, 3, names[n]);
                    v[n] = ToInt(luaL_optnumber(L, -1, 0));
                    lua_pop(L, 1);
                }
                *r = {v[0], v[1], v[2], v[3]};
            } else return luaL_error(L, "objects have no field '%s'", key);
            return 0;
        }

        void InstructionHook(lua_State *L, lua_Debug *) {
            luaL_error(L, "the script takes too long");
        }

        int AbsIndex(lua_State *L, int index) { return index > 0 ? index : lua_gettop(L) + index + 1; }

        // Leaves the value on the stack.
        int GetRaw(lua_State *L, int table, const char *key) {
            table = AbsIndex(L, table);
            lua_pushstring(L, key);
            lua_rawget(L, table);
            return lua_type(L, -1);
        }

        std::string ToString(lua_State *L, int index) {
            size_t length = 0;
            if (lua_type(L, index) != LUA_TSTRING) return {};
            const char *s = lua_tolstring(L, index, &length);
            return {s, length};
        }

        std::string GetString(lua_State *L, int table, const char *key) {
            GetRaw(L, table, key);
            auto result = ToString(L, -1);
            lua_pop(L, 1);
            return result;
        }

        int GetInt(lua_State *L, int table, const char *key, int def = 0) {
            const int result = GetRaw(L, table, key) == LUA_TNUMBER ? ToInt(lua_tonumber(L, -1)) : def;
            lua_pop(L, 1);
            return result;
        }

        double GetNumber(lua_State *L, int table, const char *key, double fallback) {
        const double result = GetRaw(L, table, key) == LUA_TNUMBER ? lua_tonumber(L, -1) : fallback;
        lua_pop(L, 1);
        return std::isfinite(result) ? result : fallback;
    }

    bool GetBool(lua_State *L, int table, const char *key, bool def) {
            const bool result = GetRaw(L, table, key) == LUA_TNIL ? def : lua_toboolean(L, -1) != 0;
            lua_pop(L, 1);
            return result;
        }

        // A reference to a function, or -1.
        int GetFunction(lua_State *L, int table, const char *key) {
            if (GetRaw(L, table, key) == LUA_TFUNCTION) return luaL_ref(L, LUA_REGISTRYINDEX);
            lua_pop(L, 1);
            return -1;
        }

        Rect GetRect(lua_State *L, int table) {
            return {GetInt(L, table, "x1"), GetInt(L, table, "y1"), GetInt(L, table, "x2"), GetInt(L, table, "y2")};
        }

        // Calls f with every element of a list on top of the stack, in order. Skips nil and false, so scripts can
        // write "condition and {...}" for optional elements.
        template <typename F>
        void ForEach(lua_State *L, int table, F &&f) {
            if (!lua_istable(L, table)) return;
            table = AbsIndex(L, table);
            std::vector<int> keys;
            for (lua_pushnil(L); lua_next(L, table); lua_pop(L, 1))
                if (lua_type(L, -2) == LUA_TNUMBER && lua_toboolean(L, -1)) keys.push_back(ToInt(lua_tonumber(L, -2)));
            std::sort(keys.begin(), keys.end());
            for (int key : keys) {
                lua_rawgeti(L, table, key);
                f();
                lua_pop(L, 1);
            }
        }

        std::vector<std::string> GetStrings(lua_State *L, int table, const char *key) {
            std::vector<std::string> result;
            GetRaw(L, table, key);
            ForEach(L, -1, [&] { result.push_back(ToString(L, -1)); });
            lua_pop(L, 1);
            return result;
        }

        std::vector<int> GetInts(lua_State *L, int table, const char *key) {
            std::vector<int> result;
            GetRaw(L, table, key);
            ForEach(L, -1, [&] { result.push_back(ToInt(lua_tonumber(L, -1))); });
            lua_pop(L, 1);
            return result;
        }

        Value ToValue(lua_State *L, int index) {
            switch (lua_type(L, index)) {
                case LUA_TBOOLEAN: return lua_toboolean(L, index) != 0;
                case LUA_TNUMBER: return ToInt(lua_tonumber(L, index));
                case LUA_TSTRING: return ToString(L, index);
                case LUA_TTABLE: {
                    std::vector<int> list;
                    ForEach(L, index, [&] { list.push_back(ToInt(lua_tonumber(L, -1))); });
                    return list;
                }
                default: return {};
            }
        }

        void PushValue(lua_State *L, const Value &value) {
            if (const auto *b = std::get_if<bool>(&value)) lua_pushboolean(L, *b);
            else if (const auto *i = std::get_if<int>(&value)) lua_pushinteger(L, *i);
            else if (const auto *s = std::get_if<std::string>(&value)) lua_pushlstring(L, s->data(), s->size());
            else if (const auto *list = std::get_if<std::vector<int>>(&value)) {
                lua_createtable(L, static_cast<int>(list->size()), 0);
                for (size_t n = 0; n < list->size(); ++n) {
                    lua_pushinteger(L, (*list)[n]);
                    lua_rawseti(L, -2, static_cast<int>(n) + 1);
                }
            } else lua_pushnil(L);
        }

        bool IsPlainName(const std::string &name) {
            return !name.empty() && std::all_of(name.begin(), name.end(), [](unsigned char c) {
                return std::isalnum(c) || c == '_' || c == '-';
            });
        }

        bool Contains(const std::vector<std::string> &list, const std::string &value) {
            return std::find(list.begin(), list.end(), value) != list.end();
        }

        // Places for ids. A place holds a number, so an id of 0 or less is no link.
        std::vector<int *> GetLinkPlaces(const LinkKind &kind, Object &object) {
            std::vector<int *> places;
            for (const auto &field : kind.fields) {
                if (int *number = IntField(object, field.c_str())) places.push_back(number);
                else if (Rect *r = RectField(object, field.c_str())) places.insert(places.end(), {&r->x1, &r->y1, &r->x2, &r->y2});
            }
            return places;
        }

        // Those that the game reads, and the first one after them.
        size_t CountUsedPlaces(const LinkKind &kind, const std::vector<int *> &places) {
            if (kind.keepPlaces) return places.size();
            return std::find_if(places.begin(), places.end(), [](const int *id) { return *id <= 0; }) - places.begin();
        }

        bool IsLinked(const std::vector<int> &ids, int id) { return std::find(ids.begin(), ids.end(), id) != ids.end(); }
    }

    size_t LinkKind::GetPlaces() const {
        Object sample;
        return GetLinkPlaces(*this, sample).size();
    }

    std::vector<int> GetLinks(const LinkKind &kind, const Object &object) {
        Object copy = object;
        const auto places = GetLinkPlaces(kind, copy);
        std::vector<int> result;
        for (size_t i = 0, count = CountUsedPlaces(kind, places); i < count; ++i)
            if (*places[i] > 0 && !IsLinked(result, *places[i])) result.push_back(*places[i]);
        return result;
    }

    bool Link(const LinkKind &kind, Object &object, int id) {
        if (id <= 0) return false;
        if (IsLinked(GetLinks(kind, object), id)) return true;
        const auto places = GetLinkPlaces(kind, object);
        if (places.size() == 1) {
            *places[0] = id;
            return true;
        }
        const auto place = std::find_if(places.begin(), places.end(), [](const int *other) { return *other <= 0; });
        if (place == places.end()) return false;
        **place = id;
        // What was after the end of the list must not become a part of it.
        if (!kind.keepPlaces) for (auto next = place + 1; next != places.end(); ++next) **next = 0;
        return true;
    }

    void ReplaceLinks(const LinkKind &kind, Object &object, const std::function<int(int)> &replace) {
        const auto places = GetLinkPlaces(kind, object);
        const size_t count = CountUsedPlaces(kind, places);
        size_t used = 0;
        for (size_t i = 0; i < count; ++i) {
            const int id = *places[i] > 0 ? replace(*places[i]) : *places[i];
            if (kind.keepPlaces) *places[i] = id > 0 || *places[i] <= 0 ? id : 0;
            else if (id > 0) *places[used++] = id;
        }
        if (!kind.keepPlaces) for (; used < count; ++used) *places[used] = 0;
    }

    bool Unlink(const LinkKind &kind, Object &object, int id) {
        if (!IsLinked(GetLinks(kind, object), id)) return false;
        const auto places = GetLinkPlaces(kind, object);
        if (kind.keepPlaces) {
            for (int *place : places) if (*place == id) *place = 0;
            return true;
        }
        std::vector<int> left;
        for (size_t i = 0, count = CountUsedPlaces(kind, places); i < count; ++i) if (*places[i] != id) left.push_back(*places[i]);
        for (size_t i = 0; i < places.size(); ++i) *places[i] = i < left.size() ? left[i] : 0;
        return true;
    }

    struct Game::Host {
        lua_State *L = nullptr;
        Log log;
        std::filesystem::path gamesDir;
        std::string id; // of the game being loaded, for messages
        std::vector<std::string> directories; // of the scripts being loaded, innermost last
        const Context *context = nullptr;     // only during a call
        const MapInfo *map = nullptr;         // only during a call that has one
        int toolbarItems = -1, toolbar = -1, items = -1, launch = -1, editors = -1, movedArea = -1,
            assets = -1, roomName = -1, objectName = -1, isStart = -1, isEnd = -1, scene = -1, roomLayers = -1;

        ~Host() { if (L) lua_close(L); }

        void Error(const std::string &message) const { if (log) log("Game '" + id + "': " + message); }

        // Calls the function below its arguments. On failure logs the error and leaves nothing on the stack.
        bool Call(int arguments, int results) {
            lua_sethook(L, InstructionHook, LUA_MASKCOUNT, InstructionLimit);
            const int status = lua_pcall(L, arguments, results, 0);
            lua_sethook(L, nullptr, 0, 0);
            if (status == 0) return true;
            const char *message = lua_tostring(L, -1);
            Error(message ? message : "unknown error");
            lua_pop(L, 1);
            return false;
        }

        static Host *From(lua_State *L) { return static_cast<Host *>(lua_touserdata(L, lua_upvalueindex(1))); }

        static int LuaLog(lua_State *L) {
            Host *host = From(L);
            const char *message = luaL_checkstring(L, 1);
            host->Error(message);
            return 0;
        }

        static int LuaHasImageSet(lua_State *L) {
            Host *host = From(L);
            const char *name = luaL_checkstring(L, 1);
            if (!host->context) return luaL_error(L, "hasImageSet can only be used during the call it was passed to");
            lua_pushboolean(L, host->context->hasImageSet && host->context->hasImageSet(name));
            return 1;
        }

        static int LuaHasSound(lua_State *L) {
            Host *host = From(L);
            const char *name = luaL_checkstring(L, 1);
            if (!host->context) return luaL_error(L, "hasSound can only be used during the call it was passed to");
            lua_pushboolean(L, host->context->hasSound && host->context->hasSound(name));
            return 1;
        }

        static int LuaImageSets(lua_State *L) {
            Host *host = From(L);
            if (!host->context) return luaL_error(L, "imageSets can only be used during the call it was passed to");
            host->PushStrings(host->context->imageSets ? host->context->imageSets() : std::vector<std::string>());
            return 1;
        }

        static int LuaImages(lua_State *L) {
            Host *host = From(L);
            const char *name = luaL_checkstring(L, 1);
            if (!host->context) return luaL_error(L, "images can only be used during the call it was passed to");
            host->PushImages(name);
            return 1;
        }

        void PushImages(const char *name) { PushValue(L, context->images ? context->images(name) : std::vector<int>()); }

        static int LuaLogics(lua_State *L) {
            Host *host = From(L);
            if (!host->context) return luaL_error(L, "logics can only be used during the call it was passed to");
            host->PushStrings(host->context->logics ? host->context->logics() : std::vector<std::string>());
            return 1;
        }

        static int LuaImageWidth(lua_State *L) {
            Host *host = From(L);
            const char *name = luaL_checkstring(L, 1);
            const lua_Number id = luaL_checknumber(L, 2);
            if (!host->context) return luaL_error(L, "imageWidth can only be used during the call it was passed to");
            lua_pushinteger(L, host->context->imageWidth ? host->context->imageWidth(name, ToInt(id)) : 0);
            return 1;
        }

        static int LuaSameLook(lua_State *L) {
            Host *host = From(L);
            const char *first = luaL_checkstring(L, 1), *second = luaL_checkstring(L, 2);
            if (!host->context) return luaL_error(L, "sameLook can only be used during the call it was passed to");
            lua_pushboolean(L, !strcmp(first, second) || (host->context->sameLook && host->context->sameLook(first, second)));
            return 1;
        }

        static int LuaText(lua_State *L) {
            Host *host = From(L);
            const char *key = luaL_checkstring(L, 1);
            if (!host->context) return luaL_error(L, "text can only be used during the call it was passed to");
            host->PushText(key);
            return 1;
        }

        static int LuaObject(lua_State *L) {
            Host *host = From(L);
            const int id = ToInt(luaL_checknumber(L, 1));
            if (!host->context) return luaL_error(L, "object can only be used during the call it was passed to");
            host->PushMapObject(id);
            return 1;
        }

        // A copy of what other objects usually need; nil when there is no such object.
        void PushMapObject(int id) {
            const auto object = context->object ? context->object(id) : std::nullopt;
            if (object) PushMapObject(*object, id);
            else lua_pushnil(L);
        }

        // objects("Logic", { "smarts", "moveRect" }) gives a list of copies like above, with these fields too.
        static int LuaObjects(lua_State *L) {
            Host *host = From(L);
            const char *logic = luaL_checkstring(L, 1);
            if (!host->context) return luaL_error(L, "objects can only be used during the call it was passed to");
            if (!lua_isnoneornil(L, 2)) luaL_checktype(L, 2, LUA_TTABLE);
            lua_settop(L, 2);
            if (const char *unknown = host->PushMapObjects(logic)) return luaL_error(L, "objects have no field '%s'", unknown);
            return 1;
        }

        // Fields are listed in the table at 2. Returns the name of one that doesn't exist, which the table keeps alive.
        const char *PushMapObjects(const char *logic) {
            std::vector<const char *> fields;
            Object sample;
            bool isText = true;
            ForEach(L, 2, [&] {
                if (lua_type(L, -1) == LUA_TSTRING) fields.push_back(lua_tostring(L, -1));
                else isText = false;
            });
            if (!isText) return "?";
            for (const char *field : fields)
                if (!StringField(sample, field) && !IntField(sample, field) && !RectField(sample, field)) return field;
            auto objects = context->objects ? context->objects(logic) : std::vector<Object>();
            lua_createtable(L, static_cast<int>(objects.size()), 0);
            int i = 0;
            for (auto &object : objects) {
                PushMapObject(object, object.params[ParamID]);
                for (const char *field : fields) {
                    if (const auto *text = StringField(object, field)) lua_pushlstring(L, text->data(), text->size());
                    else if (const int *number = IntField(object, field)) lua_pushinteger(L, *number);
                    else PushRect(L, *RectField(object, field));
                    lua_setfield(L, -2, field);
                }
                lua_rawseti(L, -2, ++i);
            }
            return nullptr;
        }

        // tile(x, y) gives the number and the attribute of the tile at a place, nil when there's none.
        static int LuaTile(lua_State *L) {
            Host *host = From(L);
            const int x = ToInt(luaL_checknumber(L, 1)), y = ToInt(luaL_checknumber(L, 2));
            if (!host->context) return luaL_error(L, "tile can only be used during the call it was passed to");
            const auto tile = host->context->tile ? host->context->tile(x, y) : std::nullopt;
            if (!tile) {
                lua_pushnil(L);
                return 1;
            }
            lua_createtable(L, 0, 2);
            lua_pushinteger(L, tile->id);
            lua_setfield(L, -2, "id");
            lua_pushinteger(L, tile->attribute);
            lua_setfield(L, -2, "attribute");
            return 1;
        }

        void PushMapObject(const Object &found, int id) {
            const auto *object = &found;
            lua_createtable(L, 0, 5);
            lua_pushinteger(L, id);
            lua_setfield(L, -2, "id");
            lua_pushinteger(L, object->params[ParamX]);
            lua_setfield(L, -2, "x");
            lua_pushinteger(L, object->params[ParamY]);
            lua_setfield(L, -2, "y");
            lua_pushlstring(L, object->logic.data(), object->logic.size());
            lua_setfield(L, -2, "logic");
            lua_pushlstring(L, object->imageSet.data(), object->imageSet.size());
            lua_setfield(L, -2, "imageSet");
        }

        // readJson("file.json") gives the contents of a file next to the map, nil when there isn't one.
        static int LuaReadJson(lua_State *L) {
            Host *host = From(L);
            const char *name = luaL_checkstring(L, 1);
            if (!host->map) return luaL_error(L, "readJson can only be used during the call it was passed to");
            if (!host->PushFileJson(name)) return lua_error(L); // with nothing left to destroy on the stack
            return 1;
        }

        bool PushFileJson(const char *name) {
            const auto text = map->readFile ? map->readFile(name) : std::nullopt;
            if (!text) {
                lua_pushnil(L);
                return true;
            }
            if (PushJson(*text)) return true;
            lua_pushfstring(L, "%s isn't a JSON file", name);
            return false;
        }

        bool PushJson(const std::string &text) {
            const auto json = nlohmann::json::parse(text, nullptr, false);
            if (json.is_discarded()) return false;
            PushJsonValue(json, 0);
            return true;
        }

        void PushJsonValue(const nlohmann::json &json, int depth) {
            if (depth > 64 || !lua_checkstack(L, 4)) lua_pushnil(L);
            else if (json.is_boolean()) lua_pushboolean(L, json.get<bool>());
            else if (json.is_number_integer() && json >= INT_MIN && json <= INT_MAX) lua_pushinteger(L, json.get<int>());
            else if (json.is_number()) lua_pushnumber(L, json.get<double>());
            else if (json.is_string()) {
                const auto &s = json.get_ref<const std::string &>();
                lua_pushlstring(L, s.data(), s.size());
            } else if (json.is_array()) {
                lua_createtable(L, static_cast<int>(json.size()), 0);
                int n = 0;
                for (const auto &element : json) {
                    PushJsonValue(element, depth + 1);
                    lua_rawseti(L, -2, ++n);
                }
            } else if (json.is_object()) {
                lua_createtable(L, 0, static_cast<int>(json.size()));
                for (const auto &[key, value] : json.items()) {
                    lua_pushlstring(L, key.data(), key.size());
                    PushJsonValue(value, depth + 1);
                    lua_rawset(L, -3);
                }
            } else lua_pushnil(L);
        }

        void PushStrings(const std::vector<std::string> &list) {
            lua_createtable(L, static_cast<int>(list.size()), 0);
            for (size_t n = 0; n < list.size(); ++n) {
                lua_pushlstring(L, list[n].data(), list[n].size());
                lua_rawseti(L, -2, static_cast<int>(n) + 1);
            }
        }

        void PushRoom(const Room &room) {
            lua_createtable(L, 0, 5);
            lua_pushlstring(L, room.name.data(), room.name.size());
            lua_setfield(L, -2, "name");
            lua_pushinteger(L, room.number);
            lua_setfield(L, -2, "number");
            lua_pushinteger(L, room.width);
            lua_setfield(L, -2, "width");
            lua_pushinteger(L, room.height);
            lua_setfield(L, -2, "height");
            PushStrings(room.logics);
            lua_setfield(L, -2, "logics");
            lua_pushlstring(L, room.map.data(), room.map.size());
            lua_setfield(L, -2, "map");
        }

        void PushMap(const MapInfo &map) {
            lua_createtable(L, 0, 6);
            lua_pushlstring(L, map.name.data(), map.name.size());
            lua_setfield(L, -2, "name");
            if (!PushJson(map.resources)) lua_createtable(L, 0, 0);
            lua_setfield(L, -2, "resources");
            PushRoom(map.room);
            lua_setfield(L, -2, "room");
            PushStrings(map.tileSets);
            lua_setfield(L, -2, "tileSets");
            for (const auto &[name, function] : {std::pair<const char *, lua_CFunction>{"readJson", LuaReadJson}, {"objects", LuaRoomObjects}}) {
                lua_pushlightuserdata(L, this);
                lua_pushcclosure(L, function, 1);
                lua_setfield(L, -2, name);
            }
        }

        // objects(number) gives copies of all objects of a room.
        static int LuaRoomObjects(lua_State *L) {
            Host *host = From(L);
            const int room = ToInt(luaL_checknumber(L, 1));
            if (!host->map) return luaL_error(L, "objects can only be used during the call it was passed to");
            host->PushObjects(room);
            return 1;
        }

        void PushObjects(int room) {
            lua_createtable(L, 0, 0);
            if (!map->objects) return;
            int n = 0;
            for (auto &object : map->objects(room)) {
                lua_createtable(L, 0, 64);
                for (const char *name : {"logic", "imageSet", "anim", "name"}) {
                    const auto *text = FindTextField(object, name);
                    if (!text) continue;
                    lua_pushlstring(L, text->data(), text->size());
                    lua_setfield(L, -2, name);
                }
                for (const auto &name : GetNumberFields()) {
                    lua_pushinteger(L, *FindNumberField(object, name));
                    lua_setfield(L, -2, name.c_str());
                }
                lua_rawseti(L, -2, ++n);
            }
        }

        ImagePart GetImagePart(int table) {
            table = AbsIndex(L, table);
            ImagePart part;
            part.file = GetString(L, table, "file");
            part.palette = GetString(L, table, "palette");
            part.row = GetInt(L, table, "row");
            part.own = GetBool(L, table, "own", false);
            part.x = GetInt(L, table, "x");
            part.y = GetInt(L, table, "y");
            part.width = GetInt(L, table, "width");
            part.height = GetInt(L, table, "height");
            part.offsetX = GetInt(L, table, "offsetX");
            part.offsetY = GetInt(L, table, "offsetY");
            part.flipX = GetBool(L, table, "flipX", false);
            part.flipY = GetBool(L, table, "flipY", false);
            return part;
        }

        void PushText(const char *key) { PushValue(L, context->text ? context->text(key) : std::string(key)); }

        // Pushes the compiled file, or an error message.
        bool PushFile(const std::string &directory, const char *file) {
            const auto name = directory + "/" + file;
            std::ifstream stream(gamesDir / directory / file, std::ios::binary);
            if (!stream) {
                lua_pushfstring(L, "can't open '%s'", name.c_str());
                return false;
            }
            const std::string code{std::istreambuf_iterator<char>(stream), std::istreambuf_iterator<char>()};
            if (!code.empty() && code[0] == LUA_SIGNATURE[0]) { // bytecode isn't verified by Lua
                lua_pushfstring(L, "'%s' isn't a text file", name.c_str());
                return false;
            }
            return luaL_loadbuffer(L, code.data(), code.size(), ("@" + name).c_str()) == 0;
        }

        // include("levels") runs levels.lua from the same directory, inherit("claw") runs claw/game.lua.
        static int LuaInclude(lua_State *L) { return Include(L, false); }
        static int LuaInherit(lua_State *L) { return Include(L, true); }

        bool PushIncluded(const char *name, bool otherGame) {
            if (directories.empty()) {
                lua_pushliteral(L, "files can only be included while the game is being loaded");
                return false;
            }
            if (!IsPlainName(name)) {
                lua_pushfstring(L, "invalid name '%s'", name);
                return false;
            }
            if (directories.size() >= MaxIncludeDepth) {
                lua_pushliteral(L, "files include each other");
                return false;
            }
            const std::string directory = otherGame ? name : directories.back();
            if (!PushFile(directory, otherGame ? "game.lua" : (std::string(name) + ".lua").c_str())) return false;
            directories.push_back(directory);
            return true;
        }

        static int Include(lua_State *L, bool otherGame) {
            Host *host = From(L);
            const char *name = luaL_checkstring(L, 1);
            if (!host->PushIncluded(name, otherGame)) return lua_error(L);
            const int status = lua_pcall(L, 0, 1, 0);
            host->directories.pop_back();
            return status == 0 ? 1 : lua_error(L);
        }

        void RegisterFunction(const char *name, lua_CFunction function) {
            lua_pushlightuserdata(L, this);
            lua_pushcclosure(L, function, 1);
            lua_setglobal(L, name);
        }

        bool OpenState() {
            L = luaL_newstate();
            if (!L) return false;
            const luaL_Reg libraries[] = {
                {"", luaopen_base}, {LUA_TABLIBNAME, luaopen_table}, {LUA_STRLIBNAME, luaopen_string},
                {LUA_MATHLIBNAME, luaopen_math}
            };
            for (const auto &library : libraries) {
                lua_pushcfunction(L, library.func);
                lua_pushstring(L, library.name);
                lua_call(L, 1, 1);
                if (library.name[0]) lua_setglobal(L, library.name); // Lua 5.1 does it itself, newer versions don't
                else lua_pop(L, 1);
            }
            // Scripts only describe the game: no access to files or to other code. Without pcall they can't catch the
            // error that stops an endless loop.
            for (const char *name : {"pcall", "xpcall", "dofile", "loadfile", "load", "loadstring", "require", "module", "collectgarbage"}) {
                lua_pushnil(L);
                lua_setglobal(L, name);
            }
            lua_getglobal(L, LUA_MATHLIBNAME); // the same numbers every time in Lua 5.1
            lua_getfield(L, -1, "randomseed");
            lua_pushinteger(L, static_cast<int>(std::random_device{}() & 0x7FFFFFFF));
            lua_call(L, 1, 0);
            lua_pop(L, 1);
            RegisterFunction("print", LuaLog);
            RegisterFunction("include", LuaInclude);
            RegisterFunction("inherit", LuaInherit);

            luaL_newmetatable(L, ObjectMeta);
            lua_pushcfunction(L, ObjectIndex);
            lua_setfield(L, -2, "__index");
            lua_pushcfunction(L, ObjectNewIndex);
            lua_setfield(L, -2, "__newindex");
            lua_pushliteral(L, "object");
            lua_setfield(L, -2, "__metatable");
            lua_settop(L, 0);
            return true;
        }

        ObjectRef *PushObject(Object &object, bool writable) {
            auto *ref = static_cast<ObjectRef *>(lua_newuserdata(L, sizeof(ObjectRef)));
            *ref = {&object, writable};
            luaL_getmetatable(L, ObjectMeta);
            lua_setmetatable(L, -2);
            return ref;
        }

        void PushContext(const Context &c) {
            lua_createtable(L, 0, 19);
            const std::pair<const char *, int> numbers[] = {
                {"level", c.level}, {"x", c.x}, {"y", c.y}, {"planeWidth", c.planeWidth}, {"planeHeight", c.planeHeight},
                {"movedX", c.movedX}, {"movedY", c.movedY}
            };
            for (const auto &[name, value] : numbers) {
                lua_pushinteger(L, value);
                lua_setfield(L, -2, name);
            }
            lua_pushnumber(L, c.hotX);
            lua_setfield(L, -2, "hotX");
            lua_pushnumber(L, c.hotY);
            lua_setfield(L, -2, "hotY");
            lua_pushboolean(L, c.editing);
            lua_setfield(L, -2, "editing");
            lua_pushboolean(L, c.isNew);
            lua_setfield(L, -2, "isNew");
            PushRect(L, c.bounds);
            lua_setfield(L, -2, "bounds");
            PushRoom(c.room);
            lua_setfield(L, -2, "room");
            lua_pushlightuserdata(L, this);
            lua_pushcclosure(L, LuaHasImageSet, 1);
            lua_setfield(L, -2, "hasImageSet");
            lua_pushlightuserdata(L, this);
            lua_pushcclosure(L, LuaHasSound, 1);
            lua_setfield(L, -2, "hasSound");
            const std::pair<const char *, lua_CFunction> functions[] = {
                {"imageSets", LuaImageSets}, {"images", LuaImages}, {"imageWidth", LuaImageWidth}, {"sameLook", LuaSameLook},
                {"text", LuaText},
                {"object", LuaObject}, {"objects", LuaObjects}, {"logics", LuaLogics}, {"tile", LuaTile}
            };
            for (const auto &[name, function] : functions) {
                lua_pushlightuserdata(L, this);
                lua_pushcclosure(L, function, 1);
                lua_setfield(L, -2, name);
            }
            lua_pushlstring(L, c.firstSound.data(), c.firstSound.size());
            lua_setfield(L, -2, "firstSound");
        }

        // function(object, context), or function(object, values, context) with a reference to values.
        bool CallWithObject(int function, Object &object, bool writable, const Context &c, int results, int values = -1,
                            const char *extra = nullptr, std::initializer_list<double> numbers = {}) {
            lua_rawgeti(L, LUA_REGISTRYINDEX, function);
            ObjectRef *ref = PushObject(object, writable);
            // keeps the userdata alive until it's invalidated below
            lua_pushvalue(L, -1);
            const int keep = luaL_ref(L, LUA_REGISTRYINDEX);
            int arguments = 2;
            if (values >= 0) {
                lua_rawgeti(L, LUA_REGISTRYINDEX, values);
                ++arguments;
            }
            for (double number : numbers) lua_pushinteger(L, static_cast<lua_Integer>(number));
            arguments += static_cast<int>(numbers.size());
            PushContext(c);
            if (extra) {
                lua_pushstring(L, extra);
                ++arguments;
            }
            const Context *previous = context;
            context = &c;
            const bool ok = Call(arguments, results);
            context = previous;
            ref->object = nullptr;
            luaL_unref(L, LUA_REGISTRYINDEX, keep);
            return ok;
        }

        void Unref(int &reference) {
            if (reference >= 0) luaL_unref(L, LUA_REGISTRYINDEX, reference);
            reference = -1;
        }

        // A reference to a table or function in the table on top of the stack, or -1.
        int GetReference(const char *key) {
            if (GetRaw(L, -1, key) != LUA_TNIL) return luaL_ref(L, LUA_REGISTRYINDEX);
            lua_pop(L, 1);
            return -1;
        }

        // Catches typos, which would otherwise silently do nothing.
        void CheckKeys(const std::string &where, std::initializer_list<const char *> known) {
            const int table = lua_gettop(L);
            for (lua_pushnil(L); lua_next(L, table); lua_pop(L, 1)) {
                if (lua_type(L, -2) != LUA_TSTRING) continue;
                const auto key = ToString(L, -2);
                if (std::none_of(known.begin(), known.end(), [&](const char *k) { return key == k; }))
                    Error(where + ": unknown field '" + key + "'");
            }
        }

        // Reads the list of things to draw left by a function and clears the stack.
        std::vector<DrawCommand> PopDrawing(const std::string &where) {
            std::vector<DrawCommand> result;
            ForEach(L, -1, [&] {
                if (!lua_istable(L, -1)) return;
                DrawCommand c;
                const auto kind = GetString(L, -1, "kind");
                if (kind == "area") c.kind = DrawCommand::Area;
                else if (kind == "arrow") c.kind = DrawCommand::Arrow;
                else if (kind == "line") c.kind = DrawCommand::Line;
                else if (kind == "image") c.kind = DrawCommand::Image;
                else if (kind == "text") c.kind = DrawCommand::Text;
                else {
                    Error(where + ": can't draw '" + kind + "'");
                    return;
                }
                CheckKeys(where + ": overlay", {
                    "kind", "x1", "y1", "x2", "y2", "fill", "color", "text", "values", "imageSet", "frame", "angle",
                    "twoHeaded", "centered", "large", "nextToImage", "offsetX", "offsetY"
                });
                c.rect = GetRect(L, -1);
                c.fill = GetBool(L, -1, "fill", true);
                if (GetRaw(L, -1, "color") == LUA_TNUMBER) { // above INT_MAX when opaque
                    const lua_Number color = lua_tonumber(L, -1);
                    if (color >= 0 && color <= 0xFFFFFFFFu) c.color = static_cast<std::uint32_t>(color);
                }
                lua_pop(L, 1);
                c.text = GetString(L, -1, "text");
                c.values = GetInts(L, -1, "values");
                c.imageSet = GetString(L, -1, "imageSet");
                c.frame = GetInt(L, -1, "frame", -1);
                c.angle = GetInt(L, -1, "angle");
                c.twoHeaded = GetBool(L, -1, "twoHeaded", false);
                c.centered = GetBool(L, -1, "centered", false);
                c.large = GetBool(L, -1, "large", false);
                c.nextToImage = GetBool(L, -1, "nextToImage", false);
                c.offsetX = GetInt(L, -1, "offsetX");
                c.offsetY = GetInt(L, -1, "offsetY");
                result.push_back(std::move(c));
            });
            lua_settop(L, 0);
            return result;
        }

        // Replaces a function on top of the stack with its result for the level.
        bool Resolve(int level) {
            if (!lua_isfunction(L, -1)) return true;
            lua_pushinteger(L, level);
            return Call(1, 1);
        }
    };

    Game::Game() : host(std::make_unique<Host>()) {}
    Game::~Game() = default;

    std::unique_ptr<Game> Game::Load(const std::filesystem::path &gamesDir, const std::string &id, const Log &log) {
        std::unique_ptr<Game> game(new Game());
        Host &h = *game->host;
        h.log = log;
        h.gamesDir = gamesDir;
        h.id = id;
        if (!IsPlainName(id)) {
            h.Error("invalid directory name");
            return nullptr;
        }
        if (!h.OpenState()) {
            h.Error("can't start Lua");
            return nullptr;
        }
        lua_State *L = h.L;
        if (!h.PushFile(id, "game.lua")) {
            h.Error(ToString(L, -1));
            return nullptr;
        }
        h.directories.push_back(id);
        const bool loaded = h.Call(0, 1);
        h.directories.clear();
        if (!loaded) return nullptr;
        if (!lua_istable(L, -1)) {
            h.Error("game.lua has to return a table");
            return nullptr;
        }
        if (const int version = GetInt(L, -1, "api"); version != ApiVersion) {
            h.Error("written for version " + std::to_string(version) + " of the interface, this WapMap supports " +
                    std::to_string(ApiVersion));
            return nullptr;
        }
        h.CheckKeys("game.lua", {
            "api", "name", "wwdGame", "levelPrefix", "archive", "executable", "extension", "levels", "packages",
            "transparent", "teamColors", "startMarker", "logics", "types", "toolbar", "toolbarItems", "items", "launch", "editors",
            "offered", "levelName", "newMap", "brushPrefix", "oldBrushes", "brushConstant", "folders", "defaultDirection", "treasures",
            "installKeys", "movedArea", "properties", "collisions", "assets", "roomName", "objectName", "roomLinks", "startLogic", "startPlace", "icons", "isStart", "isEnd", "scene",
            "mapBundles", "links", "roomLayers", "mapFields", "planeFields"
        });

        Info &info = game->info;
        info.id = id;
        info.directory = gamesDir / id;
        info.name = GetString(L, -1, "name");
        if (info.name.empty()) info.name = id;
        info.wwdGame = GetInt(L, -1, "wwdGame");
        info.levelPrefix = GetString(L, -1, "levelPrefix");
        info.archive = GetString(L, -1, "archive");
        info.executable = GetString(L, -1, "executable");
        info.extension = GetString(L, -1, "extension");
        if (info.extension.empty()) info.extension = "wwd";
        info.levelsCount = GetInt(L, -1, "levels");
        info.logics = GetStrings(L, -1, "logics");
        GetRaw(L, -1, "packages");
        ForEach(L, -1, [&] {
            if (lua_istable(L, -1)) info.packages.push_back({GetString(L, -1, "source"), GetString(L, -1, "mount"),
                                                             GetBool(L, -1, "describesAssets", false),
                                                             GetBool(L, -1, "otherLevels", false)});
        });
        lua_pop(L, 1);
        if (GetRaw(L, -1, "mapBundles") == LUA_TTABLE) {
            h.CheckKeys("mapBundles", {"withoutImages"});
            info.mapBundles = true;
            info.bundlesWithoutImages = GetStrings(L, -1, "withoutImages");
        }
        lua_pop(L, 1);
        if (GetRaw(L, -1, "transparent") == LUA_TTABLE) {
            info.transparentIndex = GetInt(L, -1, "index", -1);
            const int color = GetInt(L, -1, "color", -1);
            if (color >= 0) info.transparentColor = static_cast<std::uint32_t>(color);
        }
        lua_pop(L, 1);
        if (GetRaw(L, -1, "startMarker") == LUA_TTABLE)
            info.startMarker = {GetString(L, -1, "imageSet"), GetInt(L, -1, "frame"), GetInt(L, -1, "z")};
        lua_pop(L, 1);

        info.startLogic = GetString(L, -1, "startLogic");
        info.icons = GetStrings(L, -1, "icons");
        const auto readShown = [&](const char *key, std::initializer_list<const char *> known) {
            std::optional<std::vector<std::string>> shown;
            const bool given = GetRaw(L, -1, key) == LUA_TTABLE;
            lua_pop(L, 1);
            if (!given) return shown;
            shown = GetStrings(L, -1, key);
            for (const auto &field : *shown)
                if (std::find(known.begin(), known.end(), field) == known.end()) h.Error(std::string(key) + ": unknown field '" + field + "'");
            return shown;
        };
        info.mapFields = readShown("mapFields", {"name", "author", "date", "rezPath", "tilesPath", "palettePath", "exePath", "compression", "useZ"});
        info.planeFields = readShown("planeFields", {"planes", "name", "tileSet", "size", "tileSize", "movement", "z", "noDraw", "wrap", "autoTileSize"});
        if (GetRaw(L, -1, "startPlace") == LUA_TTABLE)
            info.startPlace = Destination{GetInt(L, -1, "room"), GetInt(L, -1, "x"), GetInt(L, -1, "y"), {}};
        lua_pop(L, 1);
        GetRaw(L, -1, "roomLinks");
        if (lua_istable(L, -1)) {
            h.CheckKeys("roomLinks", {"left", "right", "up", "down"});
            info.roomLinks = {GetString(L, -1, "left"), GetString(L, -1, "right"), GetString(L, -1, "up"), GetString(L, -1, "down")};
        }
        lua_pop(L, 1);
        info.offered = GetBool(L, -1, "offered", true);
        info.levelName = GetString(L, -1, "levelName");
        info.brushPrefix = GetString(L, -1, "brushPrefix");
        info.oldBrushes = GetStrings(L, -1, "oldBrushes");
        info.brushConstant = GetString(L, -1, "brushConstant");
        info.defaultDirection = GetString(L, -1, "defaultDirection");
        if (GetRaw(L, -1, "newMap") == LUA_TTABLE) {
            h.CheckKeys("newMap", {"file", "tilesPath", "extraPlanes"});
            info.newMap = {GetString(L, -1, "file"), GetString(L, -1, "tilesPath"), GetBool(L, -1, "extraPlanes", false)};
        }
        lua_pop(L, 1);
        if (GetRaw(L, -1, "folders") == LUA_TTABLE) {
            h.CheckKeys("folders", {"images", "sounds", "anims", "tiles", "logics"});
            const auto read = [&](const char *key, std::string &folder) {
                if (auto name = GetString(L, -1, key); !name.empty()) folder = std::move(name);
            };
            read("images", info.folders.images);
            read("sounds", info.folders.sounds);
            read("anims", info.folders.anims);
            read("tiles", info.folders.tiles);
            read("logics", info.folders.logics);
        }
        lua_pop(L, 1);
        GetRaw(L, -1, "treasures");
        ForEach(L, -1, [&] {
            if (!lua_istable(L, -1)) return;
            h.CheckKeys("treasures", {"imageSet", "label", "value"});
            Treasure treasure{GetString(L, -1, "imageSet"), GetString(L, -1, "label"), GetInt(L, -1, "value")};
            if (treasure.imageSet.empty()) h.Error("a treasure has no image set");
            else info.treasures.push_back(std::move(treasure));
        });
        lua_pop(L, 1);
        GetRaw(L, -1, "installKeys");
        ForEach(L, -1, [&] {
            if (!lua_istable(L, -1)) return;
            h.CheckKeys("installKeys", {"key", "prefix", "subkey", "value"});
            info.installKeys.push_back({GetString(L, -1, "key"), GetString(L, -1, "prefix"), GetString(L, -1, "subkey"),
                                        GetString(L, -1, "value")});
        });
        lua_pop(L, 1);
        GetRaw(L, -1, "properties");
        ForEach(L, -1, [&] {
            if (!lua_istable(L, -1)) return;
            h.CheckKeys("properties", {"name", "field", "fields", "reference", "flagProperty", "flag", "types", "optional", "numbers",
                                        "text", "mirror", "invert", "layer", "layers", "axis", "special"});
            Property property{GetString(L, -1, "name"), GetStrings(L, -1, "fields")};
            property.list = !property.fields.empty();
            if (auto field = GetString(L, -1, "field"); !field.empty()) property.fields.push_back(std::move(field));
            property.reference = GetBool(L, -1, "reference", false);
            property.flagProperty = GetString(L, -1, "flagProperty");
            property.flag = GetInt(L, -1, "flag");
            property.types = GetStrings(L, -1, "types");
            property.optional = GetBool(L, -1, "optional", false);
            property.numbers = GetInts(L, -1, "numbers");
            property.text = GetBool(L, -1, "text", false);
            property.mirror = GetInt(L, -1, "mirror");
            property.invert = GetInt(L, -1, "invert");
            property.layer = GetInt(L, -1, "layer");
            property.layers = GetInt(L, -1, "layers");
            property.axis = GetString(L, -1, "axis");
            if (const auto special = GetInts(L, -1, "special"); special.size() == 2) property.special = {special[0], special[1]};
            Object object;
            const bool known = std::all_of(property.fields.begin(), property.fields.end(), [&](const auto &field) {
                return property.text ? field == "name" : IntField(object, field.c_str()) != nullptr;
            });
            if (property.name.empty() || property.fields.empty() || !known)
                h.Error("property '" + property.name + "' has no field of an object to show it");
            else if (!property.numbers.empty() && property.numbers.size() != property.fields.size())
                h.Error("property '" + property.name + "' needs one field for each number");
            else info.properties.push_back(std::move(property));
        });
        lua_pop(L, 1);
        GetRaw(L, -1, "collisions");
        ForEach(L, -1, [&] {
            if (!lua_istable(L, -1)) return;
            h.CheckKeys("collisions", {"value", "label", "color", "left", "right", "hangs", "parts", "group", "hint", "offered"});
            Collision collision{GetInt(L, -1, "value"), GetString(L, -1, "label")};
            if (GetRaw(L, -1, "color") == LUA_TNUMBER) {
                const lua_Number color = lua_tonumber(L, -1);
                if (color >= 0 && color <= 0xFFFFFFFFu) collision.color = static_cast<std::uint32_t>(color);
            }
            lua_pop(L, 1);
            collision.left = std::clamp(GetInt(L, -1, "left"), 0, 100);
            collision.right = std::clamp(GetInt(L, -1, "right"), 0, 100);
            collision.hangs = GetBool(L, -1, "hangs", false);
            collision.group = GetString(L, -1, "group");
            collision.hint = GetString(L, -1, "hint");
            collision.offered = GetBool(L, -1, "offered", true);
            GetRaw(L, -1, "parts");
            ForEach(L, -1, [&] {
                if (!lua_istable(L, -1)) return;
                const auto place = [&](const char *key) { return std::clamp(GetInt(L, -1, key), 0, 100); };
                collision.parts.push_back({place("x1"), place("y1"), place("x2"), place("y2")});
            });
            lua_pop(L, 1);
            info.collisions.push_back(std::move(collision));
        });
        lua_pop(L, 1);
        GetRaw(L, -1, "links");
        ForEach(L, -1, [&] {
            if (!lua_istable(L, -1)) return;
            h.CheckKeys("links", {"id", "label", "from", "to", "fields", "reversed", "keepPlaces", "color"});
            LinkKind link{GetString(L, -1, "id"), GetString(L, -1, "label"), GetStrings(L, -1, "from"), GetStrings(L, -1, "to"),
                          GetStrings(L, -1, "fields"), GetBool(L, -1, "reversed", false),
                          GetBool(L, -1, "keepPlaces", false)};
            if (GetRaw(L, -1, "color") == LUA_TNUMBER) {
                const lua_Number color = lua_tonumber(L, -1);
                if (color >= 0 && color <= 0xFFFFFFFFu) link.color = static_cast<std::uint32_t>(color);
            }
            lua_pop(L, 1);
            Object object;
            const bool known = std::all_of(link.fields.begin(), link.fields.end(), [&](const auto &field) {
                return IntField(object, field.c_str()) || RectField(object, field.c_str());
            });
            if (link.id.empty() || link.fields.empty() || !known || info.GetLinkKind(link.id))
                h.Error("link '" + link.id + "' needs its own id and fields of an object to keep other ids");
            else info.links.push_back(std::move(link));
        });
        lua_pop(L, 1);
        if (GetRaw(L, -1, "launch") == LUA_TTABLE) {
            h.CheckKeys("launch", {
                "version", "section", "title", "missing", "fromPosition", "options", "arguments"
            });
            Launch &launch = info.launch;
            launch.described = true;
            if (const auto version = GetInts(L, -1, "version"); version.size() == 2) {
                launch.major = version[0];
                launch.minor = version[1];
            }
            launch.section = GetString(L, -1, "section");
            launch.title = GetString(L, -1, "title");
            launch.missing = GetString(L, -1, "missing");
            launch.fromPosition = GetBool(L, -1, "fromPosition", false);
            GetRaw(L, -1, "options");
            ForEach(L, -1, [&] {
                if (!lua_istable(L, -1)) return;
                h.CheckKeys("launch option", {"kind", "id", "key", "label"});
                const auto kind = GetString(L, -1, "kind");
                LaunchOption option{LaunchOption::Checkbox, GetString(L, -1, "id"), GetString(L, -1, "key"),
                                    GetString(L, -1, "label")};
                if (kind == "resolution") option.kind = LaunchOption::Resolution;
                else if (kind != "checkbox") {
                    h.Error("unknown kind of launch option '" + kind + "'");
                    return;
                }
                launch.options.push_back(std::move(option));
            });
            lua_pop(L, 1);
            h.launch = GetFunction(L, -1, "arguments");
        }
        lua_pop(L, 1);

        if (GetRaw(L, -1, "teamColors") == LUA_TTABLE) {
            h.CheckKeys("teamColors", {"folder", "from"});
            info.teamColors = {GetString(L, -1, "folder"), GetStrings(L, -1, "from")};
        }
        lua_pop(L, 1);

        GetRaw(L, -1, "types");
        ForEach(L, -1, [&] {
            if (!lua_istable(L, -1)) return;
            ObjectType type;
            type.id = GetString(L, -1, "id");
            h.CheckKeys("type '" + type.id + "'", {
                "id", "logics", "logicContains", "anyLogic", "imageSets", "exceptImageSets", "editor", "traits", "sprite",
                "contents", "overlay", "handles", "destination"
            });
            type.editor = GetString(L, -1, "editor");
            type.logics = GetStrings(L, -1, "logics");
            type.logicContains = GetString(L, -1, "logicContains");
            type.anyLogic = GetBool(L, -1, "anyLogic", false);
            type.imageSets = GetStrings(L, -1, "imageSets");
            type.exceptImageSets = GetStrings(L, -1, "exceptImageSets");
            for (auto &trait : GetStrings(L, -1, "traits")) type.traits.insert(std::move(trait));
            type.sprite = GetFunction(L, -1, "sprite");
            type.contents = GetFunction(L, -1, "contents");
            type.overlay = GetFunction(L, -1, "overlay");
            type.handles = GetFunction(L, -1, "handles");
            type.destination = GetFunction(L, -1, "destination");
            if (type.logics.empty() && type.logicContains.empty() && !type.anyLogic)
                h.Error("type '" + type.id + "' matches no logic");
            game->types.push_back(std::move(type));
        });
        lua_pop(L, 1);
        for (const auto &link : info.links)
            for (const auto *ids : {&link.from, &link.to})
                for (const auto &type : *ids)
                    if (std::none_of(game->types.begin(), game->types.end(), [&](const ObjectType &t) { return t.id == type; }))
                        h.Error("link '" + link.id + "': there's no type '" + type + "'");

        h.toolbar = h.GetReference("toolbar");
        h.toolbarItems = h.GetReference("toolbarItems");
        h.items = h.GetReference("items");
        h.movedArea = GetFunction(L, -1, "movedArea");
        h.editors = h.GetReference("editors");
        h.assets = GetFunction(L, -1, "assets");
        h.roomName = GetFunction(L, -1, "roomName");
        h.objectName = GetFunction(L, -1, "objectName");
        h.isStart = GetFunction(L, -1, "isStart");
        h.isEnd = GetFunction(L, -1, "isEnd");
        h.scene = GetFunction(L, -1, "scene");
        h.roomLayers = GetFunction(L, -1, "roomLayers");
        info.describesAssets = h.assets >= 0;
        lua_settop(L, 0);
        return game;
    }

    std::vector<Collision::Shape> Collision::GetShapes() const {
        std::vector<Shape> result;
        for (const auto &part : parts)
            result.push_back({part.x1 / 100.f, part.x2 / 100.f, part.y1 / 100.f, part.y1 / 100.f, part.y2 / 100.f, part.y2 / 100.f});
        if (!parts.empty() || (!left && !right)) return result;
        if (hangs) result.push_back({0, 1, 0, 0, right / 100.f, left / 100.f});
        else result.push_back({0, 1, 1 - left / 100.f, 1 - right / 100.f, 1, 1});
        return result;
    }

    const Collision *Info::GetCollision(int value) const {
        for (const auto &collision : collisions)
            if (collision.value == value) return &collision;
        return nullptr;
    }

    const LinkKind *Info::GetLinkKind(const std::string &id) const {
        for (const auto &link : links)
            if (link.id == id) return &link;
        return nullptr;
    }

    bool Game::CanHold(const LinkKind &kind, const std::string &logic, const std::string &imageSet) const {
        if (kind.from.empty()) return true;
        const auto *type = GetType(logic, imageSet);
        return type && Contains(kind.from, type->id);
    }

    bool Game::CanBeHeld(const LinkKind &kind, const std::string &logic, const std::string &imageSet) const {
        if (kind.to.empty()) return true;
        const auto *type = GetType(logic, imageSet);
        return type && Contains(kind.to, type->id);
    }

    bool Game::IsOtherEnd(const LinkKind &kind, bool holder, const std::string &logic, const std::string &imageSet) const {
        return holder ? CanHold(kind, logic, imageSet) : CanBeHeld(kind, logic, imageSet);
    }

    LinkMap Game::GetHolders(const Object &object, int id, const Context &context) const {
        LinkMap result;
        if (!context.find || id <= 0) return result;
        for (const auto &kind : info.links) {
            if (!CanBeHeld(kind, object.logic, object.imageSet)) continue;
            auto &ids = result[kind.id];
            const bool self = CanHold(kind, object.logic, object.imageSet); // otherwise the same id is a repeated one
            for (const auto &other : context.find([&](const std::string &logic, const std::string &imageSet) {
                return CanHold(kind, logic, imageSet);
            }))
                if ((other.params[ParamID] != id || !self) && IsLinked(GetLinks(kind, other), id)) ids.push_back(other.params[ParamID]);
        }
        return result;
    }

    std::vector<DrawCommand> Game::GetLinkArrows(const Object &object, const Context &context) const {
        return GetLinkArrows(object, context, GetHolders(object, object.params[ParamID], context));
    }

    std::vector<DrawCommand> Game::GetLinkArrows(const Object &object, const Context &context, const LinkMap &holders) const {
        std::vector<DrawCommand> result;
        const auto add = [&](const LinkKind &kind, int id, bool held, const std::vector<Object> &others) {
            // An id that is left after something else isn't a link in the game either.
            const auto other = std::find_if(others.begin(), others.end(), [&](const Object &o) { return o.params[ParamID] == id; });
            if (other == others.end()) return;
            const auto &from = held == kind.reversed ? object : *other, &to = held == kind.reversed ? *other : object;
            DrawCommand arrow;
            arrow.kind = DrawCommand::Arrow;
            arrow.rect = {from.params[ParamX], from.params[ParamY], to.params[ParamX], to.params[ParamY]};
            arrow.color = kind.color;
            result.push_back(std::move(arrow));
        };
        for (const auto &kind : info.links) {
            const auto draw = [&](const std::vector<int> &ids, bool held) {
                if (ids.empty()) return;
                std::vector<Object> others;
                if (context.find)
                    others = context.find([&](const std::string &logic, const std::string &imageSet) {
                        return IsOtherEnd(kind, held, logic, imageSet);
                    });
                else if (context.object)
                    for (const int id : ids)
                        if (const auto other = context.object(id); other && IsOtherEnd(kind, held, other->logic, other->imageSet)) {
                            others.push_back(*other);
                            others.back().params[ParamID] = id;
                        }
                for (const int id : ids) add(kind, id, held, others);
            };
            if (CanHold(kind, object.logic, object.imageSet)) draw(GetLinks(kind, object), false);
            if (const auto ids = holders.find(kind.id); ids != holders.end()) draw(ids->second, true);
        }
        return result;
    }

    std::optional<MapAssets> Game::GetAssets(const MapInfo &map) {
        Host &h = *host;
        lua_State *L = h.L;
        if (h.assets < 0) return {};
        lua_rawgeti(L, LUA_REGISTRYINDEX, h.assets);
        h.map = &map;
        h.PushMap(map);
        const bool ok = h.Call(1, 1);
        h.map = nullptr;
        if (!ok) return {};
        std::optional<MapAssets> result;
        if (lua_istable(L, -1)) {
            result.emplace();
            // The keys are names, so there's no order to keep.
            const auto each = [&](const char *key, auto &&f) {
                if (GetRaw(L, -1, key) == LUA_TTABLE)
                    for (lua_pushnil(L); lua_next(L, -2); lua_pop(L, 1))
                        if (lua_type(L, -2) == LUA_TSTRING && lua_istable(L, -1)) f(ToString(L, -2));
                lua_pop(L, 1);
            };
            const auto readImages = [&](std::map<int, std::vector<ImagePart>> &set) {
                for (lua_pushnil(L); lua_next(L, -2); lua_pop(L, 1)) {
                    if (lua_type(L, -2) != LUA_TNUMBER) continue;
                    auto &parts = set[ToInt(lua_tonumber(L, -2))];
                    ForEach(L, -1, [&] { if (lua_istable(L, -1)) parts.push_back(h.GetImagePart(-1)); });
                }
            };
            each("tileSets", [&](const std::string &name) {
                const bool listed = GetRaw(L, -1, "tiles") == LUA_TTABLE;
                if (listed) readImages(result->tiles[name]);
                lua_pop(L, 1);
                if (!listed) result->tileSets[name] = h.GetImagePart(-1);
            });
            each("images", [&](const std::string &name) { readImages(result->images[name]); });
            result->logics = GetStrings(L, -1, "logics");
        }
        lua_settop(L, 0);
        return result;
    }

    bool Game::IsStart(const Object &object) {
        Host &h = *host;
        if (h.isStart < 0) return !info.startLogic.empty() && object.logic == info.startLogic;
        Object copy = object;
        lua_State *L = h.L;
        const bool result = h.CallWithObject(h.isStart, copy, false, {}, 1) && lua_toboolean(L, -1);
        lua_settop(L, 0);
        return result;
    }

    bool Game::IsEnd(const Object &object) {
        Host &h = *host;
        const auto *type = GetType(object);
        if (!type || !type->Is("levelEnd")) return false;
        if (h.isEnd < 0) return true;
        Object copy = object;
        lua_State *L = h.L;
        const bool result = h.CallWithObject(h.isEnd, copy, false, {}, 1) && lua_toboolean(L, -1);
        lua_settop(L, 0);
        return result;
    }

    std::optional<Destination> Game::GetDestination(const Object &object, const Context &context) {
        const auto *type = GetType(object);
        if (!type || type->destination < 0) return {};
        lua_State *L = host->L;
        Object copy = object;
        std::optional<Destination> result;
        if (!host->CallWithObject(type->destination, copy, false, context, 1)) return {};
        if (lua_istable(L, -1)) {
            const auto number = [&](const char *key) -> std::optional<int> {
                std::optional<int> value;
                if (GetRaw(L, -1, key) == LUA_TNUMBER) value = ToInt(lua_tonumber(L, -1));
                lua_pop(L, 1);
                return value;
            };
            result = Destination{number("room"), number("x"), number("y"), GetString(L, -1, "logic")};
        }
        lua_settop(L, 0);
        return result;
    }

    std::optional<Scene> Game::GetScene(const MapInfo &map) {
        Host &h = *host;
        lua_State *L = h.L;
        if (h.scene < 0) return {};
        lua_rawgeti(L, LUA_REGISTRYINDEX, h.scene);
        h.map = &map;
        h.PushMap(map);
        const bool ok = h.Call(1, 1);
        h.map = nullptr;
        if (!ok) return {};
        std::optional<Scene> result;
        if (lua_istable(L, -1)) {
            h.CheckKeys("scene", {"width", "height", "top", "centerX", "centerY", "loopX", "loopY", "layers", "front"});
            Scene scene;
            scene.width = std::clamp(GetInt(L, -1, "width"), 0, 100000);
            scene.height = std::clamp(GetInt(L, -1, "height"), 0, 100000);
            scene.top = GetInt(L, -1, "top");
            scene.centerX = GetInt(L, -1, "centerX", scene.width / 2);
            scene.centerY = GetInt(L, -1, "centerY", scene.height / 2);
            scene.loopX = GetBool(L, -1, "loopX", false);
            scene.loopY = GetBool(L, -1, "loopY", false);
            GetRaw(L, -1, "layers");
            ForEach(L, -1, [&] {
                if (!lua_istable(L, -1)) return;
                h.CheckKeys("scene layer", {"room", "scale", "paceX", "paceY", "x", "y"});
                SceneLayer layer{GetInt(L, -1, "room", -1), GetNumber(L, -1, "scale", 1), GetNumber(L, -1, "paceX", 1),
                                 GetNumber(L, -1, "paceY", 1), GetInt(L, -1, "x"), GetInt(L, -1, "y")};
                if (layer.scale > 0.01 && layer.scale < 100) scene.layers.push_back(layer);
                else h.Error("scene: wrong scale of a layer");
            });
            if (GetRaw(L, 1, "front") == LUA_TTABLE) {
                SceneLayer front{GetInt(L, -1, "room", -1), GetNumber(L, -1, "scale", 1)};
                if (front.scale > 0.01 && front.scale < 100) scene.front = front;
                else h.Error("scene: wrong scale of the room in front");
            }
            lua_pop(L, 1);
            result = std::move(scene);
        }
        lua_settop(L, 0);
        return result;
    }

    std::vector<RoomLayer> Game::GetRoomLayers(const Room &room) {
        Host &h = *host;
        lua_State *L = h.L;
        std::vector<RoomLayer> result;
        if (h.roomLayers < 0) return result;
        lua_rawgeti(L, LUA_REGISTRYINDEX, h.roomLayers);
        h.PushRoom(room);
        if (h.Call(1, 1) && lua_istable(L, -1)) {
            ForEach(L, -1, [&] {
                if (!lua_istable(L, -1)) return;
                h.CheckKeys("room layer", {"room", "label"});
                result.push_back({GetInt(L, -1, "room", -1), GetString(L, -1, "label")});
            });
            const auto isThis = [&](const RoomLayer &layer) { return layer.room == room.number; };
            if (std::ranges::count_if(result, isThis) != 1) {
                if (!result.empty()) h.Error("roomLayers: the room itself has to be there once");
                result.clear();
            }
        }
        lua_settop(L, 0);
        if (result.size() < 2) result.clear();
        return result;
    }

    std::string Game::GetRoomLabel(const Room &room) {
        Host &h = *host;
        lua_State *L = h.L;
        std::string result;
        if (h.roomName >= 0) {
            lua_rawgeti(L, LUA_REGISTRYINDEX, h.roomName);
            h.PushRoom(room);
            if (h.Call(1, 1)) result = ToString(L, -1);
            lua_settop(L, 0);
        }
        return result.empty() ? room.name : result;
    }

    std::string Game::GetObjectLabel(const Object &object, bool kind) {
        Host &h = *host;
        lua_State *L = h.L;
        std::string result;
        if (h.objectName >= 0) {
            Object copy = object;
            if (h.CallWithObject(h.objectName, copy, false, {}, 1, -1, kind ? "kind" : nullptr)) result = ToString(L, -1);
            lua_settop(L, 0);
        }
        return result.empty() ? object.logic : result;
    }

    const ObjectType *Game::GetType(const std::string &logic, const std::string &imageSet) const {
        const auto key = std::pair(logic, imageSet);
        if (const auto found = typeCache.find(key); found != typeCache.end()) return found->second;
        const ObjectType *result = nullptr;
        for (const auto &type : types) {
            const bool matches = type.anyLogic || Contains(type.logics, logic) ||
                                 (!type.logicContains.empty() && logic.find(type.logicContains) != std::string::npos);
            if (!matches || (!type.imageSets.empty() && !Contains(type.imageSets, imageSet)) ||
                Contains(type.exceptImageSets, imageSet)) continue;
            result = &type;
            break;
        }
        // Image sets can be typed in by hand, so don't let the cache grow without a limit.
        if (typeCache.size() > 4096) typeCache.clear();
        typeCache.emplace(key, result);
        return result;
    }

    std::vector<ToolbarItem> Game::GetToolbar(const Context &context, bool all) {
        std::vector<ToolbarItem> result;
        Host &h = *host;
        lua_State *L = h.L;
        if (h.toolbar < 0 || h.toolbarItems < 0) return result;
        lua_rawgeti(L, LUA_REGISTRYINDEX, h.toolbar);
        if (!h.Resolve(context.level)) return result;
        lua_rawgeti(L, LUA_REGISTRYINDEX, h.toolbarItems);
        lua_insert(L, -2);
        const Context *previous = h.context;
        h.context = &context;
        h.PushContext(context); // the same one for all items, so that scripts can keep in it what they have worked out
        lua_insert(L, 2);
        ForEach(L, -1, [&] { // groups
            bool startsGroup = true;
            ForEach(L, -1, [&] {
                ToolbarItem item;
                item.id = ToString(L, -1);
                if (item.id.empty() || GetRaw(L, 1, item.id.c_str()) != LUA_TTABLE) {
                    h.Error("the toolbar has no item '" + item.id + "'");
                    if (!item.id.empty()) lua_pop(L, 1);
                    return;
                }
                bool available = true;
                if (GetRaw(L, -1, "levels") == LUA_TTABLE && !all) {
                    available = false;
                    ForEach(L, -1, [&] { available |= lua_tonumber(L, -1) == context.level; });
                }
                lua_pop(L, 1);
                if (GetRaw(L, -1, "available") == LUA_TFUNCTION && !available) {
                    lua_pushvalue(L, 2);
                    if (h.Call(1, 1)) {
                        available = lua_toboolean(L, -1) != 0;
                        lua_pop(L, 1);
                    }
                } else lua_pop(L, 1);
                if (available) {
                    item.icon = GetString(L, -1, "icon");
                    item.menuIcon = GetString(L, -1, "menuIcon");
                    if (item.menuIcon.empty()) item.menuIcon = item.icon;
                    item.caption = GetString(L, -1, "caption");
                    item.tooltip = GetString(L, -1, "tooltip");
                    if (item.tooltip.empty()) item.tooltip = item.caption;
                    const auto drawing = info.directory / "toolbar" / (item.id + ".png");
                    if (std::error_code error; std::filesystem::is_regular_file(drawing, error)) {
                        const auto path = drawing.u8string();
                        item.drawing.assign(path.begin(), path.end());
                    }
                    item.imageSet = GetString(L, -1, "imageSet");
                    item.frame = GetInt(L, -1, "frame", -1);
                    item.startsGroup = startsGroup;
                    startsGroup = false;
                    result.push_back(std::move(item));
                }
                lua_pop(L, 1);
            });
        });
        h.context = previous;
        lua_settop(L, 0);
        return result;
    }

    std::optional<NewObject> Game::CreateObject(const std::string &toolbarItem, const Context &context) {
        Host &h = *host;
        lua_State *L = h.L;
        if (h.toolbarItems < 0) return {};
        lua_rawgeti(L, LUA_REGISTRYINDEX, h.toolbarItems);
        int create = -1;
        NewObject result;
        if (GetRaw(L, -1, toolbarItem.c_str()) == LUA_TTABLE) {
            create = GetFunction(L, -1, "create");
            result.openEditor = GetBool(L, -1, "openEditor", true);
        }
        lua_settop(L, 0);
        if (create < 0) {
            h.Error("can't create '" + toolbarItem + "'");
            return {};
        }
        result.object.params[ParamX] = context.x;
        result.object.params[ParamY] = context.y;
        result.object.params[ParamI] = -1;
        const bool ok = h.CallWithObject(create, result.object, true, context, 0);
        h.Unref(create);
        if (!ok) return {};
        return result;
    }

    std::vector<Item> Game::GetItems(int level) {
        std::vector<Item> result;
        Host &h = *host;
        lua_State *L = h.L;
        if (h.items < 0) return result;
        lua_rawgeti(L, LUA_REGISTRYINDEX, h.items);
        if (!h.Resolve(level)) return result;
        ForEach(L, -1, [&] {
            if (lua_istable(L, -1))
                result.push_back({GetInt(L, -1, "id", -1), GetString(L, -1, "imageSet"), GetString(L, -1, "hint"),
                                  GetString(L, -1, "unusableHint")});
        });
        lua_settop(L, 0);
        return result;
    }

    bool Game::HasSprite(const std::string &logic, const std::string &imageSet) const {
        const ObjectType *type = GetType(logic, imageSet);
        return type && type->sprite >= 0;
    }

    bool Game::HasContents(const Object &object) const {
        const ObjectType *type = GetType(object);
        return type && type->contents >= 0;
    }

    bool Game::HasOverlay(const Object &object) const {
        const ObjectType *type = GetType(object);
        return type && type->overlay >= 0;
    }

    std::optional<Sprite> Game::GetSprite(const Object &object, const Context &context) {
        const ObjectType *type = GetType(object);
        if (!type || type->sprite < 0) return {};
        lua_State *L = host->L;
        Object copy = object;
        if (!host->CallWithObject(type->sprite, copy, false, context, 1)) return {};
        std::optional<Sprite> result;
        if (lua_istable(L, -1)) {
            const int table = lua_gettop(L);
            Sprite s;
            s.imageSet = GetString(L, table, "imageSet");
            if (s.imageSet.empty()) s.imageSet = object.imageSet;
            s.frame = GetInt(L, table, "frame", object.params[ParamI]);
            s.copies = std::clamp(GetInt(L, table, "copies", 1), 1, 1000);
            s.stepX = GetInt(L, table, "stepX");
            s.stepY = GetInt(L, table, "stepY");
            s.x = GetInt(L, table, "x");
            s.y = GetInt(L, table, "y");
            s.colors = GetString(L, table, "colors");
            const auto readParts = [&](const char *key, std::vector<Sprite::Part> &parts) {
                GetRaw(L, table, key);
                ForEach(L, -1, [&] {
                    if (lua_istable(L, -1))
                        parts.push_back({GetString(L, -1, "imageSet"), GetInt(L, -1, "frame", -1), GetInt(L, -1, "x"),
                                         GetInt(L, -1, "y"), GetString(L, -1, "colors")});
                });
                lua_settop(L, table);
            };
            readParts("behind", s.behind);
            readParts("front", s.front);
            GetRaw(L, table, "surfaces");
            ForEach(L, -1, [&] {
                if (!lua_istable(L, -1)) return;
                const int item = lua_gettop(L);
                const auto getCorner = [&] {
                    return Sprite::Surface::Corner{GetNumber(L, -1, "x", 0), GetNumber(L, -1, "y", 0), GetNumber(L, -1, "depth", 0)};
                };
                Sprite::Surface surface;
                surface.imageSet = GetString(L, item, "imageSet");
                surface.frame = GetInt(L, item, "frame", -1);
                surface.corners[0] = getCorner();
                std::size_t count = 0;
                surface.turned = GetRaw(L, item, "corners") == LUA_TTABLE;
                ForEach(L, -1, [&] {
                    if (lua_istable(L, -1) && count < surface.corners.size()) surface.corners[count] = getCorner();
                    ++count;
                });
                lua_settop(L, item);
                if (!surface.turned || count == surface.corners.size()) s.surfaces.push_back(std::move(surface));
                else host->Error("sprite: a surface has four corners");
            });
            if (GetRaw(L, table, "margin") == LUA_TTABLE) s.margin = GetRect(L, -1);
            s.alpha = std::clamp(GetInt(L, table, "alpha", 255), 0, 255);
            s.marker = GetBool(L, table, "marker", false);
            s.order = GetInt(L, table, "order");
            if (GetRaw(L, table, "onScreen") == LUA_TTABLE) {
                s.onScreen = true;
                s.paceX = GetNumber(L, -1, "paceX", 0);
                s.paceY = GetNumber(L, -1, "paceY", 0);
                s.everyX = GetInt(L, -1, "everyX");
                s.everyY = GetInt(L, -1, "everyY");
            }
            result = std::move(s);
        }
        lua_settop(L, 0);
        return result;
    }

    Contents Game::GetContents(const Object &object) {
        const ObjectType *type = GetType(object);
        if (!type || type->contents < 0) return {};
        lua_State *L = host->L;
        Object copy = object;
        if (!host->CallWithObject(type->contents, copy, false, {}, 1)) return {};
        Contents result;
        if (lua_istable(L, -1)) {
            const int table = lua_gettop(L);
            ForEach(L, table, [&] { result.items.push_back(ToInt(lua_tonumber(L, -1))); });
            result.unusable = GetInts(L, table, "unusable");
            result.imageSet = GetString(L, table, "imageSet");
            result.count = std::clamp(GetInt(L, table, "count"), 0, 1000);
        }
        lua_settop(L, 0);
        return result;
    }

    std::vector<DrawCommand> Game::GetOverlay(const Object &object, const Context &context) {
        const ObjectType *type = GetType(object);
        if (!type || type->overlay < 0) return {};
        Object copy = object;
        if (!host->CallWithObject(type->overlay, copy, false, context, 1)) return {};
        return host->PopDrawing("type '" + type->id + "'");
    }

    std::pair<double, double> Handle::GetPlace() const {
        if (IsFree()) return {x, y};
        const double value = std::clamp(shown.empty() ? 0 : shown[0], min, max);
        return {x + value * stepX, y + value * stepY};
    }

    int Handle::GetValueAt(double atX, double atY) const {
        const double steps = ((atX - x) * stepX + (atY - y) * stepY) / (stepX * stepX + stepY * stepY);
        return static_cast<int>(std::clamp(std::round(steps), static_cast<double>(min), static_cast<double>(max)));
    }

    std::vector<Handle> Game::GetHandles(const Object &object, const Context &context) {
        const ObjectType *type = GetType(object);
        if (!type || type->handles < 0) return {};
        Object copy = object;
        if (!host->CallWithObject(type->handles, copy, false, context, 1)) return {};
        lua_State *L = host->L;
        std::vector<Handle> result;
        ForEach(L, -1, [&] {
            if (!lua_istable(L, -1)) return;
            const std::string where = "type '" + type->id + "': handle";
            Handle handle;
            handle.x = GetNumber(L, -1, "x", 0);
            handle.y = GetNumber(L, -1, "y", 0);
            const bool isFree = GetRaw(L, -1, "drag") == LUA_TFUNCTION;
            lua_pop(L, 1);
            if (isFree) {
                host->CheckKeys(where, {"id", "fields", "inputs", "shown", "x", "y", "drag"});
                handle.id = GetString(L, -1, "id");
                handle.fields = GetStrings(L, -1, "fields");
                handle.inputs = GetStrings(L, -1, "inputs");
                handle.shown = GetInts(L, -1, "shown");
            } else {
                host->CheckKeys(where, {"field", "input", "x", "y", "stepX", "stepY", "min", "max"});
                handle.id = GetString(L, -1, "field");
                handle.fields = {handle.id};
                handle.inputs = {GetString(L, -1, "input")};
                if (handle.inputs[0].empty()) handle.inputs = handle.fields;
                handle.stepX = GetNumber(L, -1, "stepX", 0);
                handle.stepY = GetNumber(L, -1, "stepY", 0);
                handle.min = GetInt(L, -1, "min", 0);
                handle.max = std::max(handle.min, GetInt(L, -1, "max", INT_MAX));
                if (const int *number = IntField(copy, handle.id.c_str())) handle.shown = {*number};
            }
            if (handle.inputs.empty()) handle.inputs = handle.fields;
            const bool numbers = std::ranges::all_of(handle.fields, [&](const auto &field) { return IntField(copy, field.c_str()); });
            if (handle.id.empty() || handle.fields.empty() || !numbers || handle.inputs.size() != handle.fields.size() ||
                handle.IsFree() != isFree) {
                host->Error(where + " needs numbers of the object, and a step or an id and \"drag\"");
                return;
            }
            result.push_back(std::move(handle));
        });
        lua_settop(L, 0);
        return result;
    }

    std::vector<int> Game::DragHandle(const Object &object, const Handle &handle, double x, double y, const Context &context) {
        Object copy = object;
        const auto [placeX, placeY] = handle.GetPlace();
        if (!handle.IsFree()) *IntField(copy, handle.fields[0].c_str()) = handle.GetValueAt(x, y);
        else if (std::abs(x - placeX) >= 1 || std::abs(y - placeY) >= 1) {
            // The script makes the handle again, with the function that belongs to it.
            const ObjectType *type = GetType(object);
            lua_State *L = host->L;
            if (type && type->handles >= 0 && host->CallWithObject(type->handles, copy, false, context, 1)) {
                int drag = -1;
                ForEach(L, -1, [&] {
                    if (drag < 0 && lua_istable(L, -1) && GetString(L, -1, "id") == handle.id) drag = host->GetReference("drag");
                });
                if (drag >= 0 && !host->CallWithObject(drag, copy, true, context, 0, -1, nullptr, {std::round(x), std::round(y)}))
                    copy = object;
                host->Unref(drag);
            }
            lua_settop(L, 0);
        }
        std::vector<int> result;
        for (const auto &field : handle.fields) result.push_back(*IntField(copy, field.c_str()));
        return result;
    }

    MovedArea Game::GetMovedArea(const Object &object) {
        MovedArea result;
        Host &h = *host;
        lua_State *L = h.L;
        if (h.movedArea < 0) return result;
        Object copy = object;
        if (!h.CallWithObject(h.movedArea, copy, false, {}, 2)) return result;
        if (const auto mode = ToString(L, -2); mode == "always") result.mode = MovedArea::Always;
        else if (mode == "ask") result.mode = MovedArea::Ask;
        else if (!lua_isnil(L, -2)) h.Error("movedArea can only return \"always\", \"ask\" or nothing");
        result.attackRect = ToString(L, -1) == "attackRect";
        lua_settop(L, 0);
        return result;
    }

    std::vector<std::string> Game::GetLaunchArguments(const std::string &map, const std::map<std::string, Value> &options) {
        std::vector<std::string> result;
        Host &h = *host;
        lua_State *L = h.L;
        if (h.launch < 0) return result;
        lua_rawgeti(L, LUA_REGISTRYINDEX, h.launch);
        lua_pushlstring(L, map.data(), map.size());
        lua_newtable(L);
        for (const auto &[name, value] : options) {
            PushValue(L, value);
            lua_setfield(L, -2, name.c_str());
        }
        if (!h.Call(2, 1)) return result;
        ForEach(L, -1, [&] { result.push_back(ToString(L, -1)); });
        lua_settop(L, 0);
        return result;
    }

    std::optional<std::string> Game::Evaluate(const std::string &code) {
        Host &h = *host;
        lua_State *L = h.L;
        if (luaL_loadbuffer(L, code.data(), code.size(), "=console") != 0) {
            h.Error(ToString(L, -1));
            lua_settop(L, 0);
            return {};
        }
        if (!h.Call(0, 1)) return {};
        std::string result;
        if (lua_isnumber(L, -1) || lua_isstring(L, -1)) result = lua_tostring(L, -1);
        else if (lua_isboolean(L, -1)) result = lua_toboolean(L, -1) ? "true" : "false";
        lua_settop(L, 0);
        return result;
    }

    bool Game::HasEditor(const Object &object) const {
        const ObjectType *type = GetType(object);
        if (!type || type->editor.empty() || host->editors < 0) return false;
        lua_State *L = host->L;
        lua_rawgeti(L, LUA_REGISTRYINDEX, host->editors);
        const bool described = GetRaw(L, -1, type->editor.c_str()) == LUA_TTABLE;
        lua_settop(L, 0);
        return described;
    }

    std::unique_ptr<Form> Game::OpenEditor(const Object &object, const Context &context) {
        const ObjectType *type = GetType(object);
        if (!type || type->editor.empty() || host->editors < 0) return nullptr;
        std::unique_ptr<Form> form(new Form(*this, object, context));
        if (!form->Open(type->editor)) return nullptr;
        return form;
    }

    Form::Form(Game &game, Object object, Context context)
        : game(game), object(std::move(object)), original(this->object), context(std::move(context)) {
        this->context.isNew = changedByUser = this->context.isNew || GetMapId() <= 0; // only new ones have no id yet
    }

    Form::~Form() {
        for (int *reference : {&values, &titleOf, &open, &layout, &changed, &save, &next, &moved, &overlay, &makeOthers}) game.host->Unref(*reference);
    }

    bool Form::Open(const std::string &editor) {
        auto &h = *game.host;
        lua_State *L = h.L;
        lua_rawgeti(L, LUA_REGISTRYINDEX, h.editors);
        if (GetRaw(L, -1, editor.c_str()) != LUA_TTABLE) { // not written yet
            lua_settop(L, 0);
            return false;
        }
        h.CheckKeys("editor '" + editor + "'", {"title", "open", "layout", "changed", "save", "next", "moved", "overlay", "others", "single"});
        titleOf = GetFunction(L, -1, "title");
        if (titleOf < 0) title = GetString(L, -1, "title");
        open = GetFunction(L, -1, "open");
        layout = GetFunction(L, -1, "layout");
        changed = GetFunction(L, -1, "changed");
        save = GetFunction(L, -1, "save");
        next = GetFunction(L, -1, "next");
        moved = GetFunction(L, -1, "moved");
        overlay = GetFunction(L, -1, "overlay");
        makeOthers = GetFunction(L, -1, "others");
        single = GetBool(L, -1, "single", false);
        lua_settop(L, 0);
        lua_newtable(L);
        values = luaL_ref(L, LUA_REGISTRYINDEX);
        if (layout < 0 || save < 0) {
            h.Error("editor '" + editor + "' needs layout and save");
            return false;
        }
        if (open >= 0 && !h.CallWithObject(open, object, true, context, 0, values)) return false;
        incoming = savedIncoming = game.GetHolders(object, GetMapId(), context);
        return Layout();
    }

    bool Form::Layout() {
        auto &h = *game.host;
        lua_State *L = h.L;
        if (!h.CallWithObject(layout, object, false, context, 1, values)) return false;
        static const std::map<std::string, Field::Kind, std::less<>> kinds = {
            {"label", Field::Label}, {"separator", Field::Separator}, {"checkbox", Field::Checkbox},
            {"number", Field::Number}, {"text", Field::Text}, {"choice", Field::Choice},
            {"imageChoice", Field::ImageChoice}, {"point", Field::Point}, {"area", Field::Area},
            {"vector", Field::Vector}, {"sound", Field::Sound}, {"list", Field::List}, {"image", Field::Image},
            {"handle", Field::Handle}, {"animation", Field::Animation},
            {"items", Field::Items}, {"button", Field::Button}, {"links", Field::Links}
        };
        std::vector<Field> result;
        lua_rawgeti(L, LUA_REGISTRYINDEX, values);
        const int valuesIndex = lua_gettop(L);
        lua_pushvalue(L, -2);
        question = lua_istable(L, -1) ? GetString(L, -1, "confirm") : "";
        ForEach(L, -1, [&] {
            if (!lua_istable(L, -1)) return;
            Field field;
            const auto kind = GetString(L, -1, "kind");
            const auto found = kinds.find(kind);
            if (found == kinds.end()) {
                h.Error("unknown field kind '" + kind + "'");
                return;
            }
            field.kind = found->second;
            h.CheckKeys("field", {
                "kind", "id", "label", "min", "max", "enabled", "invalid", "forNext", "pickHeight", "mirrored", "imageSet",
                "frame", "count", "unusable", "options", "hint", "rows",
                "columns", "upwards", "sameRow", "confirm", "saves", "groups", "separate", "pickTile", "link", "incoming"
            });
            field.id = GetString(L, -1, "id");
            field.label = GetString(L, -1, "label");
            field.min = GetInt(L, -1, "min");
            field.max = GetInt(L, -1, "max");
            field.enabled = GetBool(L, -1, "enabled", true);
            field.invalid = GetBool(L, -1, "invalid", false);
            field.forNext = GetBool(L, -1, "forNext", false);
            field.pickHeight = GetBool(L, -1, "pickHeight", false);
            field.pickTile = GetBool(L, -1, "pickTile", false);
            field.link = GetString(L, -1, "link");
            field.incoming = GetBool(L, -1, "incoming", false);
            field.mirrored = GetBool(L, -1, "mirrored", false);
            field.imageSet = GetString(L, -1, "imageSet");
            field.frame = GetInt(L, -1, "frame", -1);
            field.count = GetInt(L, -1, "count");
            field.unusable = GetInts(L, -1, "unusable");
            field.hint = GetString(L, -1, "hint");
            field.rows = std::clamp(GetInt(L, -1, "rows"), 0, 100);
            field.columns = std::clamp(GetInt(L, -1, "columns"), 0, 100);
            field.upwards = GetBool(L, -1, "upwards", false);
            field.sameRow = GetBool(L, -1, "sameRow", false);
            field.confirm = GetString(L, -1, "confirm");
            field.saves = GetBool(L, -1, "saves", false);
            for (auto &set : GetStrings(L, -1, "separate")) field.separate.insert(std::move(set));
            GetRaw(L, -1, "groups");
            ForEach(L, -1, [&] {
                if (!lua_istable(L, -1)) return;
                Field::Group group{GetString(L, -1, "label"), GetString(L, -1, "prefix"), {}};
                for (auto &set : GetStrings(L, -1, "imageSets")) group.imageSets.insert(std::move(set));
                field.groups.push_back(std::move(group));
            });
            lua_pop(L, 1);
            GetRaw(L, -1, "options");
            ForEach(L, -1, [&] {
                if (!lua_istable(L, -1)) return;
                Field::Option option;
                GetRaw(L, -1, "value");
                option.value = ToValue(L, -1);
                lua_pop(L, 1);
                option.label = GetString(L, -1, "label");
                option.icon = GetString(L, -1, "icon");
                option.imageSet = GetString(L, -1, "imageSet");
                option.hint = GetString(L, -1, "hint");
                option.index = GetInt(L, -1, "index", -1);
                option.enabled = GetBool(L, -1, "enabled", true);
                option.gap = GetBool(L, -1, "gap", false);
                field.options.push_back(std::move(option));
            });
            lua_pop(L, 1);
            if (field.kind == Field::Links) {
                const auto *link = game.info.GetLinkKind(field.link);
                if (!link) {
                    h.Error("there's no link '" + field.link + "'");
                    return;
                }
                if (field.id.empty()) field.id = field.link + (field.incoming ? "By" : "");
                if (field.label.empty()) field.label = link->label;
                field.max = field.incoming ? 0 : static_cast<int>(link->GetPlaces());
                field.value = field.incoming ? incoming[field.link] : GetLinks(*link, object);
            } else if (!field.id.empty()) {
                GetRaw(L, valuesIndex, field.id.c_str());
                field.value = ToValue(L, -1);
                lua_pop(L, 1);
            }
            result.push_back(std::move(field));
        });
        lua_settop(L, 0);
        fields = std::move(result);
        if (titleOf >= 0) {
            if (h.CallWithObject(titleOf, object, false, context, 1, values)) title = ToString(L, -1);
            lua_settop(L, 0);
        }
        return makeOthers < 0 || MakeOthers();
    }

    bool Form::MakeOthers() {
        auto &h = *game.host;
        lua_State *L = h.L;
        if (!h.CallWithObject(makeOthers, object, false, context, 1, values)) return false;
        std::vector<Object> result;
        ForEach(L, -1, [&] {
            if (!lua_istable(L, -1)) return;
            Object other = object;
            other.params[ParamID] = 0;
            const int table = lua_gettop(L);
            for (lua_pushnil(L); lua_next(L, table); lua_pop(L, 1)) {
                const auto key = ToString(L, -2);
                if (std::string *text = StringField(other, key.c_str())) *text = ToString(L, -1);
                else if (int *number = IntField(other, key.c_str())) *number = ToInt(lua_tonumber(L, -1));
                else if (Rect *rect = RectField(other, key.c_str())) *rect = lua_istable(L, -1) ? GetRect(L, -1) : Rect();
                else h.Error("objects have no field '" + key + "'");
            }
            result.push_back(std::move(other));
        });
        lua_settop(L, 0);
        others = std::move(result);
        return true;
    }

    int Form::GetMapId() const { return context.id > 0 ? context.id : object.params[ParamID]; }

    // Ids can repeat in a map, so another object with this one's id is only taken for it when it could be linked with itself.
    bool Form::CanBeItself(const LinkKind &kind) const {
        return game.CanHold(kind, object.logic, object.imageSet) && game.CanBeHeld(kind, object.logic, object.imageSet);
    }

    bool Form::IsRepeated(const LinkKind &kind, bool holder) const {
        if (CanBeItself(kind) || !context.find) return false;
        const auto others = context.find([&](const std::string &logic, const std::string &imageSet) {
            return game.IsOtherEnd(kind, holder, logic, imageSet);
        });
        return std::any_of(others.begin(), others.end(), [&](const Object &other) { return other.params[ParamID] == GetMapId(); });
    }

    std::vector<DrawCommand> Form::GetLinkArrows() { return game.GetLinkArrows(object, context, incoming); }

    bool Form::CanLink(const Field &field, const Object &other) const {
        const auto *kind = game.info.GetLinkKind(field.link);
        const int id = other.params[ParamID];
        if (!kind || id <= 0 || ((id == GetMapId() || id == object.params[ParamID]) && CanBeItself(*kind))) return false;
        if (!game.IsOtherEnd(*kind, field.incoming, other.logic, other.imageSet)) return false;
        if (const auto *ids = std::get_if<std::vector<int>>(&field.value); !field.incoming || (ids && IsLinked(*ids, id))) return true;
        Object copy = other; // to see if there's a place left
        return Link(*kind, copy, GetMapId() > 0 ? GetMapId() : INT_MAX); // a new object has no id yet
    }

    bool Form::SetLinks(const Field &field, const std::vector<int> &ids) {
        const auto *kind = game.info.GetLinkKind(field.link);
        if (!kind || std::any_of(ids.begin(), ids.end(), [&](int id) { return id <= 0 || (id == GetMapId() && !IsRepeated(*kind, field.incoming)); })) return false;
        if (field.incoming) {
            incoming[field.link] = ids;
            return true;
        }
        Object copy = object;
        for (const int id : GetLinks(*kind, object)) if (!IsLinked(ids, id)) Unlink(*kind, copy, id);
        for (const int id : ids) if (!Link(*kind, copy, id)) return false;
        object = std::move(copy);
        return true;
    }

    std::vector<Form::LinkChange> Form::GetLinkChanges() const {
        std::vector<LinkChange> result;
        for (const auto &kind : game.info.links) {
            const auto now = incoming.find(kind.id), before = savedIncoming.find(kind.id);
            const std::vector<int> none;
            const auto &ids = now == incoming.end() ? none : now->second, &old = before == savedIncoming.end() ? none : before->second;
            for (const int id : old) if (!IsLinked(ids, id)) result.push_back({&kind, id, false});
            for (const int id : ids) if (!IsLinked(old, id)) result.push_back({&kind, id, true});
        }
        return result;
    }

    std::vector<DrawCommand> Form::GetOverlay() {
        if (overlay < 0 || !game.host->CallWithObject(overlay, object, false, context, 1, values)) return {};
        return game.host->PopDrawing("editor");
    }

    bool Form::Set(const std::string &id, const Value &value) {
        const auto field = std::find_if(fields.begin(), fields.end(), [&](const Field &f) { return !f.id.empty() && f.id == id; });
        if (field == fields.end() || !field->enabled) return false;
        // Links from other objects aren't kept in this one.
        const bool changes = (field->kind == Field::Button || field->value != value) && !(field->kind == Field::Links && field->incoming);
        switch (field->kind) {
            case Field::Checkbox:
                if (!std::holds_alternative<bool>(value)) return false;
                break;
            case Field::Number: {
                const int *number = std::get_if<int>(&value);
                if (!number || ((field->min || field->max) && (*number < field->min || *number > field->max))) return false;
                break;
            }
            case Field::Text:
            case Field::Sound:
            case Field::Animation:
            case Field::Image:
                if (!std::holds_alternative<std::string>(value)) return false;
                break;
            case Field::Choice:
            case Field::List:
            case Field::ImageChoice:
                if (std::none_of(field->options.begin(), field->options.end(),
                                 [&](const Field::Option &o) { return o.enabled && !o.gap && o.value == value; })) return false;
                break;
            case Field::Button:
                break;
            case Field::Point:
            case Field::Handle:
            case Field::Vector:
            case Field::Area:
            case Field::Items: {
                const auto *list = std::get_if<std::vector<int>>(&value);
                if (!list) return false;
                if (field->kind == Field::Items ? static_cast<int>(list->size()) > field->max
                                                : list->size() != (field->kind == Field::Area ? 4u : 2u)) return false;
                break;
            }
            case Field::Links: {
                const auto *list = std::get_if<std::vector<int>>(&value);
                if (!list || !SetLinks(*field, *list)) return false;
                break;
            }
            default:
                return false;
        }
        changedByUser |= changes;
        auto &h = *game.host;
        lua_State *L = h.L;
        lua_rawgeti(L, LUA_REGISTRYINDEX, values);
        PushValue(L, value);
        lua_setfield(L, -2, id.c_str());
        lua_settop(L, 0);
        const bool ok = changed < 0 || h.CallWithObject(changed, object, true, context, 0, values, id.c_str());
        return Layout() && ok;
    }

    bool Form::CanSave() const {
        return !changedByUser || std::none_of(fields.begin(), fields.end(), [](const Field &f) { return f.invalid && f.enabled; });
    }

    bool Form::Save() {
        return !changedByUser || (CanSave() && game.host->CallWithObject(save, object, true, context, 0, values));
    }

    bool Form::Move(int x, int y) {
        Context movedContext = context;
        movedContext.movedX = x - object.params[ParamX];
        movedContext.movedY = y - object.params[ParamY];
        Place(object.params[ParamID], x, y);
        if (moved < 0) return Layout();
        changedByUser = true; // the script moves what belongs to the object
        movedContext.x = x;
        movedContext.y = y;
        return game.host->CallWithObject(moved, object, true, movedContext, 0, values) && Layout();
    }

    void Form::Place(int objectId, int x, int y) {
        object.params[ParamID] = objectId;
        object.params[ParamX] = context.x = x;
        object.params[ParamY] = context.y = y;
        for (const int param : {ParamID, ParamX, ParamY}) original.params[param] = object.params[param];
    }

    bool Form::PrepareNext() {
        incoming.clear();
        savedIncoming.clear();
        changedByUser = true;
        return next >= 0 && game.host->CallWithObject(next, object, true, context, 0, values) && Layout();
    }

    void Registry::Load(const std::filesystem::path &gamesDir, const Log &log) {
        games.clear();
        std::vector<std::string> ids;
        std::error_code error;
        for (std::filesystem::directory_iterator it(gamesDir, error), end; !error && it != end; it.increment(error)) {
            std::error_code ignored;
            if (std::filesystem::is_regular_file(it->path() / "game.lua", ignored))
                ids.push_back(it->path().filename().string());
        }
        if (error && log) log("Can't read the games directory: " + error.message());
        else if (ids.empty() && log) log("There are no games in the games directory.");
        std::sort(ids.begin(), ids.end());
        for (const auto &id : ids)
            if (auto game = Game::Load(gamesDir, id, log)) games.push_back(std::move(game));
        // The numbers also set the order of tabs in the options. Games without one go last.
        const auto order = [](const auto &game) { return game->info.wwdGame > 0 ? game->info.wwdGame : INT_MAX; };
        std::stable_sort(games.begin(), games.end(), [&](const auto &a, const auto &b) { return order(a) < order(b); });
        int last = 0;
        for (const auto &game : games) {
            int &number = game->info.wwdGame;
            if (number > 0 && number == last && log)
                log(game->info.id + ": another game has the same number, " + std::to_string(number));
            if (number <= last) number = last + 1;
            last = number;
        }
    }

    std::string *FindTextField(Object &object, const std::string &name) { return StringField(object, name.c_str()); }

    int *FindNumberField(Object &object, const std::string &name) { return IntField(object, name.c_str()); }

    Rect *FindRectField(Object &object, const std::string &name) { return RectField(object, name.c_str()); }

    const std::vector<std::string> &GetNumberFields() {
        static const std::vector<std::string> names = [] {
            std::vector<std::string> result(std::begin(ParamNames), std::end(ParamNames));
            for (char i = '1'; i <= '8'; ++i) result.push_back(std::string("user") + i);
            for (const char *flags : {"drawFlags", "dynamicFlags", "addFlags", "userFlags", "typeFlags", "hitTypeFlags"})
                result.emplace_back(flags);
            return result;
        }();
        return names;
    }

    const std::vector<std::string> &GetRectFields() {
        static const std::vector<std::string> names = {"moveRect", "hitRect", "attackRect", "clipRect", "userRect1", "userRect2"};
        return names;
    }

    std::string InsertNumber(std::string text, int number) {
        if (const auto position = text.find("%d"); position != std::string::npos)
            text.replace(position, 2, std::to_string(number));
        return text;
    }

    std::string GetBrushFile(std::string tileSet) {
        for (char &c : tileSet) {
            c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
            if (!(c >= 'a' && c <= 'z') && !(c >= '0' && c <= '9') && c != '-' && c != '_') return "";
        }
        return tileSet;
    }

    std::string Info::GetLevelName(int level) const {
        return levelName.empty() ? std::to_string(level) : InsertNumber(levelName, level);
    }

    std::string Info::GetTilesPath(int level) const {
        return newMap.tilesPath.empty() ? levelPrefix + std::to_string(level) + '\\' + folders.tiles
                                        : InsertNumber(newMap.tilesPath, level);
    }

    bool Info::IsBrushFile(const std::string &file) const {
        const auto dot = file.rfind('.');
        if (brushPrefix.empty() || dot == std::string::npos || !file.starts_with(brushPrefix)) return false;
        std::string extension = file.substr(dot);
        for (char &c : extension) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        return extension == ".lua" && std::find(oldBrushes.begin(), oldBrushes.end(), file.substr(0, dot)) == oldBrushes.end();
    }

    const Package *Info::GetPackageOfOtherLevels() const {
        for (const auto &package : packages)
            if (package.otherLevels && package.mount.find("%d") != std::string::npos) return &package;
        return nullptr;
    }

    Game *Registry::DetectByExtension(std::string_view extension) const {
        Game *result = nullptr;
        for (const auto &game : games) {
            const auto &own = game->GetInfo().extension;
            if (!std::equal(own.begin(), own.end(), extension.begin(), extension.end(), [](char a, char b) {
                return std::tolower(static_cast<unsigned char>(a)) == std::tolower(static_cast<unsigned char>(b));
            })) continue;
            if (result) return nullptr;
            result = game.get();
        }
        return result;
    }

    Game *Registry::Find(std::string_view id) const {
        for (const auto &game : games)
            if (game->GetInfo().id == id) return game.get();
        return nullptr;
    }

    Game *Registry::FindByWwdGame(int wwdGame) const {
        for (const auto &game : games)
            if (wwdGame && game->GetInfo().wwdGame == wwdGame) return game.get();
        return nullptr;
    }

    Game *Registry::Detect(std::string_view path, int &level) const {
        const auto detect = [&](std::string_view text) -> Game * {
            for (const auto &game : games) {
                const auto &prefix = game->GetInfo().levelPrefix;
                if (prefix.empty() || text.substr(0, prefix.size()) != prefix) continue;
                int number = 0;
                size_t digits = 0;
                for (char c : text.substr(prefix.size())) {
                    if (c < '0' || c > '9' || digits == 6) break;
                    number = number * 10 + (c - '0');
                    ++digits;
                }
                if (!digits) continue;
                level = number;
                return game.get();
            }
            return nullptr;
        };
        if (Game *game = detect(path)) return game;
        return path.empty() ? nullptr : detect(path.substr(1)); // some maps have a slash before the path
    }
}
