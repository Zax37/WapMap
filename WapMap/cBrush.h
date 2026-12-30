#ifndef H_C_BRUSH
#define H_C_BRUSH

#include "../shared/cWWD.h"
#include "cTileGhost.h"

#include "../shared/gcnWidgets/wLabel.h"
#include "../shared/gcnWidgets/wWin.h"
#include "../shared/gcnWidgets/wScrollArea.h"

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

class cBrush {
private:
    std::vector<cBrushSetting *> vSettings;
    char *m_szErrorInfo;
    int m_iBaseLvl;
    char *m_szName, *m_szFilename;
    int m_iIconTile;
    lua_State *m_L;
    cTileImageSet *m_hOwner;
    enBrushStatus m_enStatus;
    char *m_szLayerName;
    int m_iStepX = 1, m_iStepY = 1;
    int m_iID;
    bool m_bTools = false;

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
    bool Apply(WWD::Plane *phPlane, const std::vector<cBrushUse> &uses, bool remove, enBrushPaintOn paintOn,
               std::vector<TileGhost> *preview = NULL);

    // From now on wmGetTileBefore() remembers what was on the map.
    static void StartStroke();

    void SetOwner(cTileImageSet *n) { m_hOwner = n; };

    const char *GetName() { return (const char *) m_szName; };

    int GetIcon() { return m_iIconTile; };

    const char *GetLayerName() { return m_szLayerName; };

    enBrushStatus GetStatus() { return m_enStatus; };

    const char *GetErrorInfo() { return m_szErrorInfo; };
};

#endif
