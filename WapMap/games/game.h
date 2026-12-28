#ifndef H_C_GAME
#define H_C_GAME

#include "gameObject.h"
#include <cstdint>
#include <filesystem>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

struct lua_State;

// Everything the editor knows about a particular game comes from games/<id>/game.lua.
// See games/README.md for the script side of this interface.
namespace Games {
    using Log = std::function<void(const std::string &)>;

    // Where a script is called: the map being edited and a place in it.
    struct Context {
        int level = 0;
        int x = 0, y = 0;
        int planeWidth = 0, planeHeight = 0;
        int movedX = 0, movedY = 0; // how far the object has just been dragged
        Rect bounds; // of the drawn object, on the map
        double hotX = 0, hotY = 0; // the hot spot of the object's own image, from the center of the image
        bool editing = false; // whether the object's editor is open; it may show the same things as the overlay
        std::string firstSound; // of the loaded ones, for objects that must have some
        std::function<bool(const std::string &)> hasImageSet, hasSound;
    };

    struct Package {
        std::string source, mount;
    };

    struct StartMarker {
        std::string imageSet;
        int frame = 0, z = 0;
    };

    // Texts are either "Section.Key" of the language file or a literal; the editor resolves them.
    struct Info {
        std::string id, name;
        int wwdGame = 0;
        std::string levelPrefix, archive, executable, extension;
        int levelsCount = 0;
        std::vector<Package> packages; // "%d" in the source stands for the level number
        int transparentIndex = -1;              // palette index, or
        std::optional<std::uint32_t> transparentColor; // 0xRRGGBB
        StartMarker startMarker;
        std::vector<std::string> logics; // suggestions for object properties
    };

    struct ObjectType {
        std::string id, editor;
        std::set<std::string> traits;

        bool Is(const std::string &trait) const { return traits.count(trait) != 0; }

    private:
        friend class Game;
        std::vector<std::string> logics, imageSets, exceptImageSets;
        std::string logicContains;
        int sprite = -1, contents = -1, overlay = -1; // registry references
    };

    struct ToolbarItem {
        std::string id, icon, menuIcon, caption, tooltip;
        bool startsGroup = false;
    };

    struct NewObject {
        Object object;
        bool openEditor = true; // otherwise the object sticks to the cursor
    };

    struct Item {
        int id = -1;
        std::string imageSet;
        std::string hint, unusableHint; // what it does, and why it doesn't in some objects
    };

    struct Sprite {
        struct Part {
            std::string imageSet;
            int frame = -1; // id of the image in the set, -1 for the first one
            int x = 0, y = 0; // from the object
        };

        std::string imageSet;
        int frame = 0;
        int copies = 1, stepX = 0, stepY = 0; // the sprite repeated in a row
        int x = 0, y = 0; // moves the sprite
        std::vector<Part> behind; // drawn before the sprite
        Rect margin; // how much further than the sprite the drawing reaches, x1 and y1 are negative then
    };

    struct Contents {
        std::vector<int> items;
        std::vector<int> unusable; // items that do nothing here
        std::string imageSet; // drawn behind the first "count" items
        int count = 0;
    };

    struct DrawCommand {
        enum Kind { Area, Arrow, Image, Text } kind = Area;
        Rect rect; // on the map; an area's edge at 0 is unbounded, images and texts only use x1, y1
        bool fill = true;
        std::optional<std::uint32_t> color; // ARGB
        std::string text; // an area can have one too
        std::vector<int> values; // shown after the text
        std::string imageSet; // of an image, the object itself is drawn when there is none
        int frame = -1; // id of the image in the set, -1 for the first one
        bool twoHeaded = false;
        bool centered = false, large = false; // a text
        bool nextToImage = false; // a text to the right of the last image, whose center is at x1, y1
        int offsetX = 0, offsetY = 0; // of a text, in pixels regardless of zoom
    };

    using Value = std::variant<std::monostate, bool, int, std::string, std::vector<int>>;

    struct Field {
        // The value of a Point is {x, y}, of an Area {x1, y1, x2, y2}, of Items a list of item ids where 0 is an empty
        // slot. A Vector is {x, y} from the object, shown as an arrow that can be dragged. A Sound is a name in the
        // sound bank.
        enum Kind {
            Label, Separator, Checkbox, Number, Text, Choice, ImageChoice, Point, Area, Vector, Items, Sound, Button
        } kind = Label;

        struct Option {
            Value value;
            std::string label, icon, imageSet, hint;
            int index = -1; // of the image in the set, -1 to play all of them
        };

        std::string id, label;
        Value value;
        std::vector<Option> options;
        int min = 0, max = 0; // of a number, no limit when both are 0; for Items max is the number of slots
        bool enabled = true;
        bool invalid = false; // marked, and the object can't be saved
        bool forNext = false; // used by "add next", shown next to its button
        bool pickHeight = false; // a number that can be picked on the map, as the height above the object
        bool mirrored = false; // a vector pointing right for a negative x
        // The image a point is marked with on the map, or drawn next to the first "count" slots of Items.
        std::string imageSet;
        int frame = -1; // id of the image in the set, -1 for the first one
        int count = 0;
        std::vector<int> unusable; // items that can be put in but do nothing
    };

    class Game;

    // An open "easy edit" window. The script describes the fields; what they look like is up to the editor.
    class Form {
    public:
        ~Form();
        Form(const Form &) = delete;
        Form &operator=(const Form &) = delete;

        const std::string &GetTitle() const { return title; }
        const std::vector<Field> &GetFields() const { return fields; }
        const Object &GetObject() const { return object; }

        // Fails when there is no such field or the value has a wrong type or range.
        bool Set(const std::string &field, const Value &value);

        // Applies the values to the object. Fails while there are invalid fields.
        bool CanSave() const;
        bool Save();

        // The object was dragged on the map.
        bool Move(int x, int y);

        // The form is used for another object, prepared with PrepareNext.
        void Place(int objectId, int x, int y);

        // Whether the script knows how to prepare an object placed right after this one ("add next").
        bool CanAddNext() const { return next >= 0; }
        bool PrepareNext();

    private:
        friend class Game;
        Form(Game &game, Object object, Context context);
        bool Open(const std::string &editor);
        bool Layout();

        Game &game;
        Object object;
        Context context;
        std::string title;
        std::vector<Field> fields;
        int values = -1, open = -1, layout = -1, changed = -1, save = -1, next = -1, moved = -1;
    };

    class Game {
    public:
        // Returns null (after logging why) when the script can't be used.
        static std::unique_ptr<Game> Load(const std::filesystem::path &gamesDir, const std::string &id, const Log &log);
        ~Game();
        Game(const Game &) = delete;
        Game &operator=(const Game &) = delete;

        const Info &GetInfo() const { return info; }

        // Null for objects the game script doesn't describe. The result lives as long as the game.
        const ObjectType *GetType(const std::string &logic, const std::string &imageSet) const;
        const ObjectType *GetType(const Object &object) const { return GetType(object.logic, object.imageSet); }

        std::vector<ToolbarItem> GetToolbar(int level);
        std::optional<NewObject> CreateObject(const std::string &toolbarItem, const Context &context);
        std::vector<Item> GetItems(int level);

        // What to draw for the object when it isn't simply its own image set and frame.
        bool HasSprite(const std::string &logic, const std::string &imageSet) const;
        std::optional<Sprite> GetSprite(const Object &object, const Context &context = {});
        bool HasContents(const Object &object) const;
        Contents GetContents(const Object &object);
        bool HasOverlay(const Object &object) const;
        std::vector<DrawCommand> GetOverlay(const Object &object, const Context &context);

        bool HasEditor(const Object &object) const;
        std::unique_ptr<Form> OpenEditor(const Object &object, const Context &context); // the form must not outlive the game

        // Command line arguments for testing a map, for example "CL:\"map.wwd\"".
        std::string GetLaunchArguments(const std::string &map, const std::map<std::string, Value> &options);

        // Runs a piece of code with the script's globals; for the console and tests.
        std::optional<std::string> Evaluate(const std::string &code);

    private:
        friend class Form;
        struct Host;
        Game();

        std::unique_ptr<Host> host;
        Info info;
        std::vector<ObjectType> types;
        mutable std::map<std::pair<std::string, std::string>, const ObjectType *, std::less<>> typeCache;
    };

    // All games found in the games directory. Removing a game's directory removes its support.
    class Registry {
    public:
        void Load(const std::filesystem::path &gamesDir, const Log &log);

        const std::vector<std::unique_ptr<Game>> &GetGames() const { return games; }
        Game *Find(std::string_view id) const;
        Game *FindByWwdGame(int wwdGame) const;

        // Recognizes the game by the tiles path in the map's header, for example "LEVEL3_TILES" or "\AREA2\TILEZ".
        Game *Detect(std::string_view tilesPath, int &level) const;

    private:
        std::vector<std::unique_ptr<Game>> games;
    };
}

#endif
