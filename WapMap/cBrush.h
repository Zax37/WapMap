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
    BrushSetDropdown
};

struct cBrushSetting {
    SHR::Lab *labDesc;
    gcn::Widget *hWidg;
    enBrushSettingType iType;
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

    // Never repeats, also after the brush is deleted. Starts from 1.
    int GetID() const { return m_iID; }

    // While the button is held, the brush is used again after moving at least this many tiles in one of the directions.
    int GetStepX() { return m_iStepX; };

    int GetStepY() { return m_iStepY; };

    bool Apply(WWD::Plane *phPlane, int piX, int piY);

    void ApplyGhosting(WWD::Plane *phPlane, int piX, int piY, std::vector<TileGhost> *vec);

    void SetOwner(cTileImageSet *n) { m_hOwner = n; };

    const char *GetName() { return (const char *) m_szName; };

    int GetIcon() { return m_iIconTile; };

    const char *GetLayerName() { return m_szLayerName; };

    enBrushStatus GetStatus() { return m_enStatus; };

    const char *GetErrorInfo() { return m_szErrorInfo; };
};

#endif
