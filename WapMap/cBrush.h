#ifndef H_C_BRUSH
#define H_C_BRUSH

#include "../shared/cWWD.h"
#include "cTileGhost.h"

#include "../shared/gcnWidgets/wLabel.h"
#include "../shared/gcnWidgets/wWin.h"
#include "../shared/gcnWidgets/wScrollArea.h"

#include <optional>
#include <string>
#include <vector>

extern "C" {
#include <lua.h>
#include <lualib.h>
#include <lauxlib.h>
}

#define BRUSH_EMPTY -2
#define BRUSH_FILLED -1
#define BRUSH_OUTOFBOUND -3

#define BRUSHICON_INVALID -1

class cDataController;

int wmRandInt(lua_State *L);

int wmPlaceTile(lua_State *L);

int wmGetTile(lua_State *L);

int Brush_Panic(lua_State *L);

enum enBrushStatus {
    BrushOK,
    BrushLuaError,
    BrushWrongGame,
    BrushWrongLevel,
    BrushWrongLayer,
    BrushOtherError
};

class cTileImageSet;

enum enBrushSettingType {
    BrushSetUnknown = 0,
    BrushSetCheckbox,
    BrushSetInput,
    BrushSetDropdown,
    BrushSetSlider
};

struct cBrushSetting {
    SHR::Lab *labDesc;
    gcn::Widget *hWidg;
    enBrushSettingType iType;
    std::string strName;
};

// Where the brush is used: under the cursor, or in a whole area when x2 and y2 are given.
struct cBrushUse {
    int x, y;
    int x2 = -1, y2 = -1;
};

// Which tiles the brush may paint, the script asks for it with wmGetPaintOn().
enum enBrushPaintOn {
    BrushPaintEverywhere = 0,
    BrushPaintOnEmpty,
    BrushPaintOnTiles
};

// Changes that a structure makes when it's dragged, before the button is released.
struct cBrushPreview {
    std::vector<TileGhost> tiles;
    std::vector<ObjectGhost> objects;
};

// What stands on the map as one thing: a ladder, a house, a rock, or a straight edge of a big rock.
struct cBrushStructure {
    int x = 0, y = 0; // one of its tiles, the script finds it again there
    int x1 = 0, y1 = 0, x2 = 0, y2 = 0; // the first and the last tile
    bool left = false, right = false, top = false, bottom = false; // which sides can be dragged
    bool movesX = false, movesY = false; // in which directions all of it can be moved
    bool isEdge = false;
    std::string name;
    int level = 0; // which of the things in this place it is: 0 is in front, higher ones are behind it or parts of it
};

// What a brush makes, for the list of brushes: rows of tiles from top to bottom, negative ones are empty.
struct cBrushPicture {
    int width = 0;
    std::vector<int> tiles;
};

class cBrush {
private:
    std::vector<cBrushSetting *> vSettings;
    char *m_szErrorInfo;
    int m_iBaseLvl;
    char *m_szName, *m_szFilename;
    int m_iIconTile;
    cBrushPicture picture;
    lua_State *m_L;
    cTileImageSet *m_hOwner;
    enBrushStatus m_enStatus;
    char *m_szLayerName;
    int m_iStepX = 1, m_iStepY = 1;
    int m_iID;
    bool m_bTools = false, m_bEraser = false, m_bStructures = false;

    // Calls a function that returns a structure. With `preview` changes go there.
    std::optional<cBrushStructure> CallForStructure(const char *function, WWD::Plane *plane,
                                                    const std::vector<std::optional<int>> &arguments, cBrushPreview *preview = NULL);

    static void CollectPreview(std::vector<TileGhost> *preview);

    void Place(WWD::Plane *phPlane, const cBrushUse &use, bool remove);

    friend class cTileImageSet;

public:
    // "ptr" is the script itself, without it the script is read from the brush directory. include() of the script looks
    // for files in "directory" and in brush/lib.
    cBrush(const char *pszName, cDataController *hDC, std::vector<std::string> vstrLayers, const char *ptr = NULL,
           const std::string &directory = "brush");

    ~cBrush();

    void AddSetting(cBrushSetting *n);

    bool HasSettings() { return vSettings.size() != 0; };

    const std::vector<cBrushSetting *> &GetSettings() const { return vSettings; }

    // The one that is shown at the top of the window, a brush can have only one.
    cBrushSetting *GetSlider() const {
        for (auto *setting : vSettings)
            if (setting->iType == BrushSetSlider) return setting;
        return NULL;
    }

    // Never repeats, also after the brush is deleted. Starts from 1.
    int GetID() const { return m_iID; }

    // While the button is held, the brush is used again after moving at least this many tiles in one of the directions.
    int GetStepX() { return m_iStepX; };

    int GetStepY() { return m_iStepY; };

    // The script fills areas, looks at wmGetPaintOn() and removes what it paints by itself. The editor does the first two
    // for scripts that don't.
    bool HasTools() { return m_bTools; };

    // Uses the brush in all these places, one after another. With `preview` the map stays as it is and the changes go there.
    // wmGetUsesLeft() tells the script how many of them are left, so it can do slow work only once, in the last one.
    bool Apply(WWD::Plane *phPlane, const std::vector<cBrushUse> &uses, bool remove, enBrushPaintOn paintOn,
               std::vector<TileGhost> *preview = NULL);

    // Removes whatever is on the map. It's a tool of its own, not one of the brushes to choose from.
    bool IsEraser() const { return m_bEraser; }

    // The script knows what stands on the map and can draw it anew in another place.
    bool HasStructures() const { return m_bStructures; }

    // What's in this place, if it can be taken as a whole. After the last level comes the first one again.
    std::optional<cBrushStructure> FindStructure(WWD::Plane *plane, int x, int y, int level = 0);

    // Moves or stretches `from` to the tiles of `to`. Returns what came out of it, for example shorter if something stood in the
    // way, or nothing when there's no room; then the map doesn't change.
    std::optional<cBrushStructure> ReshapeStructure(WWD::Plane *plane, const cBrushStructure &from, const cBrushStructure &to,
                                                    cBrushPreview *preview = NULL);

    // True if the map has changed.
    bool RemoveStructure(WWD::Plane *plane, const cBrushStructure &structure);

    // From now on wmGetTileBefore() remembers what was on the map, and wmGetStroke() returns another number. Each preview has its own
    // number too, so a script doesn't go on with what was only shown.
    static void StartStroke();

    void SetOwner(cTileImageSet *n) { m_hOwner = n; };

    const char *GetName() { return (const char *) m_szName; };

    int GetIcon() { return m_iIconTile; };

    // Empty when the tile of the icon is enough.
    const cBrushPicture &GetPicture() const { return picture; }

    const char *GetLayerName() { return m_szLayerName; };

    enBrushStatus GetStatus() { return m_enStatus; };

    const char *GetErrorInfo() { return m_szErrorInfo; };
};

#endif
