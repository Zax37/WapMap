#ifndef H_C_GAME
#define H_C_GAME

#include "gameObject.h"
#include <array>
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

    // One room of a map that has many.
    struct Room {
        std::string name;
        int number = 0; // from 0
        int width = 0, height = 0; // in tiles
        std::vector<std::string> logics; // of its objects, each one once
        std::string map; // name of the map
    };

    // What a tile of the map is.
    struct Tile {
        int id = 0, attribute = 0;
    };

    // Where a script is called: the map being edited and a place in it.
    struct Context {
        int id = 0; // that the edited object has in the map, when the form works on a copy with another one
        Room room;
        int level = 0;
        int x = 0, y = 0;
        int planeWidth = 0, planeHeight = 0;
        int movedX = 0, movedY = 0; // how far the object has just been dragged
        Rect bounds; // of the drawn object, on the map
        double hotX = 0, hotY = 0; // the hot spot of the object's own image, from the center of the image
        bool isNew = false; // whether the object is just being made, so the form can give it the usual values
        bool editing = false; // whether the object's editor is open; it may show the same things as the overlay
        std::string firstSound; // of the loaded ones, for objects that must have some
        std::function<bool(const std::string &)> hasImageSet, hasSound;
        std::function<std::vector<std::string>()> imageSets; // names of all that are loaded
        std::function<std::vector<int>(const std::string &)> images; // ids of the images in a set
        std::function<int(const std::string &, int)> imageWidth;
        std::function<bool(const std::string &, const std::string &)> sameLook; // whether two image sets look the same
        std::function<std::string(const std::string &)> text; // from the language file
        std::function<std::optional<Object>(int)> object; // of the map, by its id
        std::function<std::vector<Object>(const std::string &)> objects; // of the map, by their logic
        std::function<std::vector<std::string>()> logics; // what objects of the map can be
        // Objects of the map whose logic and image set are accepted.
        std::function<std::vector<Object>(const std::function<bool(const std::string &, const std::string &)> &)> find;
        std::function<std::optional<Tile>(int, int)> tile; // at a place in pixels
    };

    // A way in which one object keeps the ids of others: a trigger the switches that work it, a pot what comes out of it.
    struct LinkKind {
        std::string id, label;
        std::vector<std::string> from, to; // ids of the types that keep the ids and that can be linked, any when empty
        std::vector<std::string> fields; // numbers of the object, or rectangles with four places each; 0 is an empty place
        bool reversed = false; // the arrow leads to the object that keeps the id
        bool keepPlaces = false; // the places mean something, otherwise the list ends with the first empty one
        std::optional<std::uint32_t> color; // of the arrow, ARGB

        size_t GetPlaces() const;
    };

    // Ids by the kind of the link.
    using LinkMap = std::map<std::string, std::vector<int>>;

    // Without repetitions, in the order of the fields.
    std::vector<int> GetLinks(const LinkKind &kind, const Object &object);

    // Adds the id. With only one place it replaces what was there. Fails when there's no free place.
    bool Link(const LinkKind &kind, Object &object, int id);

    // Returns whether there was such a link.
    bool Unlink(const LinkKind &kind, Object &object, int id);

    // Puts other ids in the same places. Those replaced with 0 are removed.
    void ReplaceLinks(const LinkKind &kind, Object &object, const std::function<int(int)> &replace);

    struct Package {
        std::string source, mount;
        bool describesAssets = false; // the custom directory of a map can describe what is in this package
        bool otherLevels = false; // "%d" isn't the base level, but any that a map in the common format uses
    };

    // Where the game's own archive keeps each kind of files.
    struct Folders {
        std::string images = "IMAGES", sounds = "SOUNDS", anims = "ANIS", tiles = "TILES", logics = "LOGICS";
    };

    // Counted in map statistics by a part of the image set's name.
    struct Treasure {
        std::string imageSet, label;
        int value = 0;
    };

    struct LaunchOption {
        enum Kind { Checkbox, Resolution } kind = Checkbox;
        std::string id, key, label; // a resolution is kept under two keys, with "Width" and "Height" added
    };

    // Parameters for testing a map. The game may need a newer version, or a modified one, to understand them.
    struct Launch {
        bool described = false;
        int major = 0, minor = 0; // the first version that supports them
        std::string section; // of the settings file
        std::string title, missing; // shown over the options, the second one when the version is too old
        bool fromPosition = false; // the game can start in any place of the map
        std::vector<LaunchOption> options;

        bool SupportedBy(int versionMajor, int versionMinor) const {
            return versionMajor > major || (versionMajor == major && versionMinor >= minor);
        }
    };

    // A key of HKEY_LOCAL_MACHINE that contains the installation directory. The first subkey of "key" whose name begins
    // with "prefix" is searched when that isn't empty.
    struct InstallKey {
        std::string key, prefix, subkey, value;
    };

    struct NewMap {
        std::string file; // a map to start from, "%d" stands for the level number; an empty one is made without it
        std::string tilesPath; // in its header; made of the level prefix and the folder with tiles when not set
        bool extraPlanes = false; // whether planes other than the main one can be left out
    };

    // How the areas set in an object's parameters behave when it's moved.
    struct MovedArea {
        enum Mode { WithOthers, Ask, Always } mode = WithOthers; // WithOthers: only when copied or when others ask
        bool attackRect = false; // instead of minX, minY, maxX and maxY
    };

    struct StartMarker {
        std::string imageSet;
        int frame = 0, z = 0;
    };

    // What the game keeps under its own names in objects of a *.map.json, and the fields of an object that show it.
    struct Property {
        std::string name;
        std::vector<std::string> fields; // more than one for a list
        bool list = false;
        bool reference = false; // the id of another object
        std::string flagProperty; // has a bit set together with the reference
        int flag = 0;
        std::vector<std::string> types; // logics that have it, all when empty
        bool optional = false; // new objects don't say it when it's 0
        std::vector<int> numbers; // for a list of pairs of a number and a value: the number whose value each field has
        bool text = false; // shown as the name of the object
        // Bits that the editor shows in other ways: turned over, and the layer, whose lowest bit "layer" is.
        int mirror = 0, invert = 0, layer = 0, layers = 0;
        std::string axis; // "x" or "y" when it's a place in the room, "direction" when the direction of the object tells which
        std::optional<std::pair<int, int>> special; // a number that isn't a place, in the file and in the editor
    };

    // One of the kinds of ground the game has in place of clear, solid, ground, climb and death.
    struct Collision {
        int value = 0;
        std::string label;
        std::uint32_t color = 0; // ARGB
        // What part of the tile is colored: from these heights at its left and right edge down to the bottom, in
        // hundredths of the tile. The other way round, from the top down, with "hangs".
        int left = 0, right = 0;
        bool hangs = false;
        struct Part { int x1 = 0, y1 = 0, x2 = 0, y2 = 0; };
        std::vector<Part> parts; // in hundredths as well, in place of the heights
        std::string group, hint; // what the legend says about the color, and more about this one
        bool offered = true;     // listed also when a tile doesn't have it yet

        // The colored parts, each with vertical sides; places are from 0 to 1.
        struct Shape { float left, right, topLeft, topRight, bottomRight, bottomLeft; };
        std::vector<Shape> GetShapes() const;
    };

    // The map that a script lists the graphics for.
    struct MapInfo {
        std::string name, resources; // the second one is JSON
        Room room;
        std::vector<std::string> tileSets;
        std::function<std::optional<std::string>(const std::string &)> readFile; // that is next to the map
        std::function<std::vector<Object>(int)> objects; // of a room, by its number
    };

    // Another room that the game draws behind the edited one.
    struct SceneLayer {
        int room = 0;
        double scale = 1;
        // Where its camera is: this much of the way of the camera in the edited room, and further by these pixels.
        double paceX = 1, paceY = 1;
        int x = 0, y = 0;
    };

    // How the game shows a room together with others.
    struct Scene {
        int width = 0, height = 0; // of the game's screen
        int top = 0; // the camera doesn't go higher
        int centerX = 0, centerY = 0; // the place of the screen that layers with a scale get closer to
        bool loopX = false, loopY = false; // whoever leaves the room at one side comes back at the other
        std::vector<SceneLayer> layers; // the nearest one first
        // The room that has this one as the first of its layers, at this scale. Only its objects with surfaces that lead
        // here are shown, because whoever came can go back that way.
        std::optional<SceneLayer> front;
    };

    // A room that is a layer of what is seen in the game, for the list on the toolbar.
    struct RoomLayer {
        int room = 0;
        std::string label;
    };

    // Where an object leads to.
    struct Destination {
        std::optional<int> room; // the same one when not set
        std::optional<int> x, y;
        std::string logic; // the place is where the first object with it is, when there's no x and y
    };

    // A rectangle of a PNG next to the map, or in the directory of the game's script when "own" is set.
    struct ImagePart {
        std::string file;
        std::string palette; // another PNG with colors in a row for one with a palette, the file's own ones when empty
        int row = 0;
        bool own = false;
        int x = 0, y = 0, width = 0, height = 0; // everything when the size is 0
        int offsetX = 0, offsetY = 0; // of the upper left corner from the object
        bool flipX = false, flipY = false;
    };

    // What the map uses, for games that don't keep graphics in an archive.
    struct MapAssets {
        std::map<std::string, ImagePart> tileSets; // tiles in rows, all sets of a map have the same size of tiles
        std::map<std::string, std::map<int, std::vector<ImagePart>>> tiles; // sets with a place for every tile instead
        std::map<std::string, std::map<int, std::vector<ImagePart>>> images; // parts drawn one over another
        std::vector<std::string> logics; // that this map can have, instead of all of the game
    };

    // Images in the colors of a team: a color of one of the palettes in "from" becomes the one at the same place of the palette
    // whose name has the name of the team before it.
    struct TeamColors {
        std::string folder; // with the palettes, in the archive
        std::vector<std::string> from;
    };

    // Texts are either "Section.Key" of the language file or a literal; the editor resolves them.
    struct Info {
        std::string id, name;
        TeamColors teamColors;
        int wwdGame = 0; // only identifies the game while the editor is running; given automatically when not set
        std::filesystem::path directory;
        bool offered = true; // in the options and as the game of a new map
        std::string levelPrefix, archive, executable, extension;
        int levelsCount = 0;
        std::vector<Package> packages; // "%d" in the source stands for the level number
        int transparentIndex = -1;              // palette index, or
        std::optional<std::uint32_t> transparentColor; // 0xRRGGBB
        StartMarker startMarker;
        std::vector<std::string> icons; // files of the game with its icon, as seen from the map; the first one that is there is used
        std::optional<Destination> startPlace; // where the player starts when no object tells that
        // Names of the properties of a room that tell which rooms are next to it, when all of them make up one map.
        struct { std::string left, right, up, down; } roomLinks;
        std::string startLogic; // the player starts where this object is, and not at the place from the map's header
        std::vector<std::string> logics; // suggestions for object properties
        std::string levelName; // "%d" stands for the level number
        NewMap newMap;
        std::string brushPrefix; // of file names in the brush directory
        std::vector<std::string> oldBrushes; // files an older version had there, without the extension
        std::string brushConstant; // the name of the game in brushes
        Folders folders;
        std::string defaultDirection; // a part of image set names that animations leave out
        std::vector<Treasure> treasures;
        Launch launch;
        std::vector<InstallKey> installKeys;
        std::vector<Property> properties;
        std::vector<Collision> collisions;
        std::vector<LinkKind> links;
        bool mapBundles = false; // maps in the common format have their own files in shared/assetBundle.h's bundles
        std::vector<std::string> bundlesWithoutImages; // whose pictures the game doesn't take from a map
        bool describesAssets = false; // the script lists the graphics of each map
        // What the windows with properties of the map and of its planes show, everything when not set. See HasMapField.
        std::optional<std::vector<std::string>> mapFields, planeFields;

        const Collision *GetCollision(int value) const;
        const LinkKind *GetLinkKind(const std::string &id) const;
        std::string GetLevelName(int level) const;
        std::string GetTilesPath(int level) const;
        const Package *GetPackageOfOtherLevels() const; // null when maps can only use their base level
        bool IsBrushFile(const std::string &file) const; // whether a file from the brush directory is a script for this game
    };

    struct ObjectType {
        std::string id, editor;
        std::set<std::string> traits;

        bool Is(const std::string &trait) const { return traits.count(trait) != 0; }
        bool HasDestination() const { return destination >= 0; }

    private:
        friend class Game;
        std::vector<std::string> logics, imageSets, exceptImageSets;
        std::string logicContains;
        bool anyLogic = false;
        int sprite = -1, contents = -1, overlay = -1, handles = -1, destination = -1; // registry references
    };

    struct ToolbarItem {
        std::string id, icon, menuIcon, caption, tooltip;
        std::string drawing;  // the file with the icons, empty when the game has none for this item
        std::string imageSet; // the icon taken from the graphics of the map, "icon" is shown without them
        int frame = -1;       // id of the image, the first one by default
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
            std::string colors; // of a team, the image's own ones when empty
        };

        // Something between the edited room and the first one of Scene::layers.
        struct Surface {
            struct Corner {
                double x = 0, y = 0; // from the object
                double depth = 0; // 0 in the edited room, 1 in the other one
            };

            std::string imageSet;
            int frame = -1; // id of the image in the set, -1 for the first one
            // Of the image, from the left upper one and clockwise. It's seen only from this side. An image that isn't
            // turned has only its place, in the first one.
            std::array<Corner, 4> corners;
            bool turned = false;
        };

        std::string imageSet;
        int frame = 0;
        std::string colors;
        int copies = 1, stepX = 0, stepY = 0; // the sprite repeated in a row
        int x = 0, y = 0; // moves the sprite
        std::vector<Part> behind; // drawn before the sprite
        std::vector<Part> front; // drawn after it, never turned over
        std::vector<Surface> surfaces; // the furthest one first
        Rect margin; // how much further than the sprite the drawing reaches, x1 and y1 are negative then
        int alpha = 255;

        // How it looks in a room drawn behind another one, see Scene.
        bool marker = false; // only the editor shows it
        int order = 0; // of drawing, the highest one is in front
        bool onScreen = false; // it has a place on the screen, moved by a part of the way of the camera, and maybe
        double paceX = 0, paceY = 0; // it's repeated every this many pixels:
        int everyX = 0, everyY = 0;
    };

    struct Contents {
        std::vector<int> items;
        std::vector<int> unusable; // items that do nothing here
        std::string imageSet; // drawn behind the first "count" items
        int count = 0;
    };

    struct DrawCommand {
        enum Kind { Area, Arrow, Line, Image, Text } kind = Area;
        Rect rect; // on the map; an area's edge at 0 is unbounded, images and texts only use x1, y1
        bool fill = true;
        std::optional<std::uint32_t> color; // ARGB
        std::string text; // an area can have one too
        std::vector<int> values; // shown after the text
        std::string imageSet; // of an image, the object itself is drawn when there is none
        int frame = -1; // id of the image in the set, -1 for the first one
        int angle = 0; // of an image, in degrees clockwise
        bool twoHeaded = false;
        bool centered = false, large = false; // a text
        bool nextToImage = false; // a text to the right of the last image, whose center is at x1, y1
        int offsetX = 0, offsetY = 0; // of a text, in pixels regardless of zoom
    };

    // A point that changes numbers of the object when it's dragged on the map.
    struct Handle {
        std::string id;
        std::vector<std::string> fields; // numbers of the object that it changes
        std::vector<std::string> inputs; // the fields of the object's editor with the same numbers
        std::vector<int> shown; // while it's dragged
        double x = 0, y = 0; // the place when the number is 0, or the only one for a free handle
        double stepX = 0, stepY = 0; // how far it is to the next number; both 0 when it moves freely
        int min = 0, max = 0;

        bool IsFree() const { return stepX == 0 && stepY == 0; }
        std::pair<double, double> GetPlace() const;
        int GetValueAt(double x, double y) const; // the closest one, of a handle that isn't free
    };

    using Value = std::variant<std::monostate, bool, int, std::string, std::vector<int>>;

    struct Field {
        // The value of a Point is {x, y}, of an Area {x1, y1, x2, y2}, of Items a list of item ids where 0 is an empty
        // slot. A Vector is {x, y} from the object, shown as an arrow that can be dragged. A Sound is a name in the
        // sound bank, an Animation in the animation bank. A List is a Choice that shows a few rows at once. A Handle is
        // a point that can be dragged on the map, and isn't in the window. An Image is picked from all that are loaded;
        // its value is the name of the set, with ":" and the id of a single image if it's in "separate". Links are ids of
        // other objects, clicked on the map.
        enum Kind {
            Label, Separator, Checkbox, Number, Text, Choice, List, ImageChoice, Image, Point, Area, Vector, Handle, Items,
            Sound, Animation, Button, Links
        } kind = Label;

        struct Option {
            Value value;
            std::string label, icon, imageSet, hint;
            int index = -1; // of the image in the set, -1 to play all of them
            bool enabled = true;
            bool gap = false; // an empty place in a grid of icons
        };

        // A tab with images. A set belongs to the first one that lists it or its prefix, or has neither.
        struct Group {
            std::string label, prefix;
            std::set<std::string> imageSets;
        };

        std::string id, label, hint;
        Value value;
        std::vector<Option> options;
        int min = 0, max = 0; // of a number, no limit when both are 0; for Items max is the number of slots
        bool enabled = true;
        bool invalid = false; // marked, and the object can't be saved
        bool forNext = false; // used by "add next", shown next to its button
        bool pickHeight = false; // a number that can be picked on the map, as the height above the object
        bool pickTile = false; // the same, as the number of a tile
        std::string link; // kind of the links
        bool incoming = false; // the other objects keep the id of this one
        bool mirrored = false; // a vector pointing right for a negative x
        // The image a point is marked with on the map, or drawn next to the first "count" slots of Items.
        std::string imageSet;
        int frame = -1; // id of the image in the set, -1 for the first one
        int count = 0;
        std::vector<int> unusable; // items that can be put in but do nothing
        int rows = 0; // of a list or of a text with more than one line
        int columns = 0; // of a grid of icons, all in a row when 0, or of Items
        bool upwards = false; // Items with the first row at the bottom
        bool sameRow = false; // next to the field before it
        std::string confirm; // a question to ask before pressing a button
        bool saves = false; // a button that saves the object and closes the window
        std::vector<Group> groups;
        std::set<std::string> separate; // image sets in which every image is a separate choice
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
        const Object &GetObject() const { return GetShown(); }

        // More objects the window makes, besides the edited one. They are on the map right away and stay if it's saved.
        const std::vector<Object> &GetOthers() const { return others; }

        // Whether there's no way to go on to another object of the same kind.
        bool IsSingle() const { return single; }

        // Asked before saving, empty for none.
        const std::string &GetQuestion() const { return question; }

        // Drawn instead of the usual overlay of the object.
        bool HasOverlay() const { return overlay >= 0; }
        std::vector<DrawCommand> GetOverlay();

        // Between the edited object and those it's linked with now.
        std::vector<DrawCommand> GetLinkArrows();

        // Whether the object can be put in a field with links. Also true for one that is there already.
        bool CanLink(const Field &field, const Object &other) const;

        // What saving changes in other objects, which keep the id of this one.
        struct LinkChange {
            const LinkKind *kind;
            int holder;
            bool linked;
        };
        std::vector<LinkChange> GetLinkChanges() const;

        // Fails when there is no such field or the value has a wrong type or range.
        bool Set(const std::string &field, const Value &value);

        // Applies the values to the object. Fails while there are invalid fields.
        bool CanSave() const;
        bool Save();

        // The object was dragged on the map.
        bool Move(int x, int y);

        // The form is used for another object, prepared with PrepareNext.
        void Place(int objectId, int x, int y);
        void SetMapId(int id) { context.id = id; } // see Context::id

        // Whether the script knows how to prepare an object placed right after this one ("add next").
        bool CanAddNext() const { return next >= 0; }
        bool PrepareNext();

    private:
        friend class Game;
        Form(Game &game, Object object, Context context);
        bool Open(const std::string &editor);
        bool Layout();
        bool MakeOthers();
        int GetMapId() const;
        bool CanBeItself(const LinkKind &kind) const;
        bool IsRepeated(const LinkKind &kind, bool holder) const; // whether an object it can be linked with has the same id
        bool SetLinks(const Field &field, const std::vector<int> &ids);

        Game &game;
        const Object &GetShown() const { return changedByUser ? object : original; }

        Object object;
        Object original; // what it was before the form was opened, only its place is kept up to date
        bool changedByUser = false; // a form that was only opened leaves the object as it was; always set for new ones
        Context context;
        std::string title, question;
        std::vector<Field> fields;
        std::vector<Object> others;
        LinkMap incoming, savedIncoming; // objects that keep the id of this one
        int values = -1, titleOf = -1, open = -1, layout = -1, changed = -1, save = -1, next = -1, moved = -1, overlay = -1,
            makeOthers = -1; // registry references
        bool single = false;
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

        std::vector<ToolbarItem> GetToolbar(const Context &context, bool all = false); // "all": also what the map can't have
        std::optional<NewObject> CreateObject(const std::string &toolbarItem, const Context &context);
        std::vector<Item> GetItems(int level);

        // What to draw for the object when it isn't simply its own image set and frame.
        bool HasSprite(const std::string &logic, const std::string &imageSet) const;
        std::optional<Sprite> GetSprite(const Object &object, const Context &context = {});
        bool HasContents(const Object &object) const;
        Contents GetContents(const Object &object);
        bool HasOverlay(const Object &object) const;
        std::vector<DrawCommand> GetOverlay(const Object &object, const Context &context);

        // Whether objects like this can keep ids of others, and whether others can keep theirs.
        bool CanHold(const LinkKind &kind, const std::string &logic, const std::string &imageSet) const;
        bool CanBeHeld(const LinkKind &kind, const std::string &logic, const std::string &imageSet) const;

        // The same for one end of a link. Original maps repeat ids, so finding an object by its id needs this too.
        bool IsOtherEnd(const LinkKind &kind, bool holder, const std::string &logic, const std::string &imageSet) const;

        // Objects that keep this id. Needs Context::find.
        LinkMap GetHolders(const Object &object, int id, const Context &context) const;

        // Drawn for a selected object besides its overlay.
        std::vector<DrawCommand> GetLinkArrows(const Object &object, const Context &context) const;

        bool HasEditor(const Object &object) const;
        std::unique_ptr<Form> OpenEditor(const Object &object, const Context &context); // the form must not outlive the game

        std::vector<Handle> GetHandles(const Object &object, const Context &context);
        // The numbers in the handle's fields after it's moved from its place to another. The object is the one that the handle
        // was made for.
        std::vector<int> DragHandle(const Object &object, const Handle &handle, double x, double y, const Context &context);

        MovedArea GetMovedArea(const Object &object);

        // Whether the player starts where this object is, or finishes there.
        bool IsStart(const Object &object);
        bool IsEnd(const Object &object);

        // Where the object leads to. Nothing when it doesn't lead anywhere.
        std::optional<Destination> GetDestination(const Object &object, const Context &context);

        // Nothing when the game draws nothing behind the room and the room doesn't loop.
        std::optional<Scene> GetScene(const MapInfo &map);

        // Rooms seen together with this one, and itself, the nearest one first. Empty when it's alone.
        std::vector<RoomLayer> GetRoomLayers(const Room &room);

        // The graphics of a map, when Info::describesAssets is set. Nothing when the script fails.
        std::optional<MapAssets> GetAssets(const MapInfo &map);

        // How a room is called in the menu.
        std::string GetRoomLabel(const Room &room);
        // What the object is called in the editor, when its logic doesn't tell: a key or a template, see GetText.
        // "kind" tells to name the logic itself: the object has nothing else then.
        std::string GetObjectLabel(const Object &object, bool kind = false);

        // Command line arguments for testing a map, for example CL:"map.wwd".
        std::vector<std::string> GetLaunchArguments(const std::string &map, const std::map<std::string, Value> &options);

        // Runs a piece of code with the script's globals; for the console and tests.
        std::optional<std::string> Evaluate(const std::string &code);

    private:
        friend class Form;
        friend class Registry;
        struct Host;
        Game();

        std::vector<DrawCommand> GetLinkArrows(const Object &object, const Context &context, const LinkMap &holders) const;

        std::unique_ptr<Host> host;
        Info info;
        std::vector<ObjectType> types;
        mutable std::map<std::pair<std::string, std::string>, const ObjectType *, std::less<>> typeCache;
    };

    // Fields of an object by the names scripts use. Null when there's none of that kind.
    std::string *FindTextField(Object &object, const std::string &name);
    int *FindNumberField(Object &object, const std::string &name);
    Rect *FindRectField(Object &object, const std::string &name);

    // Of all numbers and rectangles, in the order of object properties.
    const std::vector<std::string> &GetNumberFields();
    const std::vector<std::string> &GetRectFields();

    // "%d" replaced with the number.
    std::string InsertNumber(std::string text, int number);

    // Name of the file with brushes for a set of tiles, without the extension: that of the set in lower case. Names come from maps,
    // so it's empty for one that could lead out of the directory.
    std::string GetBrushFile(std::string tileSet);

    // All games found in the games directory. Removing a game's directory removes its support.
    class Registry {
    public:
        void Load(const std::filesystem::path &gamesDir, const Log &log);

        const std::vector<std::unique_ptr<Game>> &GetGames() const { return games; }
        Game *Find(std::string_view id) const;
        Game *FindByWwdGame(int wwdGame) const;

        // Recognizes the game by the tiles path in the map's header, for example "LEVEL3_TILES" or "\AREA2\TILEZ".
        Game *Detect(std::string_view tilesPath, int &level) const;

        // Recognizes the game by the extension of the map, when only one game uses it.
        Game *DetectByExtension(std::string_view extension) const;

    private:
        std::vector<std::unique_ptr<Game>> games;
    };
}

#endif
