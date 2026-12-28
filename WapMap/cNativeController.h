#ifndef H_C_NATIVECTRL
#define H_C_NATIVECTRL

#include <map>
#include <string>
#include <filesystem>
#include "../shared/cWWD.h"
#include "games/game.h"

/**
 Class used to connect WM with installed games. It's responsible for running them, and for the version and launch options
 of the ones whose scripts describe any.
**/

class cNativeController {
private:
    struct Installation {
        std::string path, version;
        bool valid = false;
        int major = -1, minor = -1;
        std::filesystem::file_time_type modification{};
        std::map<std::string, bool> options; // by the id
        int width = -1, height = -1;
    };

    std::map<WWD::GAME, Installation> installations;
    float fExeCheckTimer = 0;
    WWD::GAME game = WWD::Game_Unknown; // of the active map

public:
    cNativeController();

    bool SetPath(WWD::GAME game, const std::string &path);

    bool IsValid(WWD::GAME game) { return installations[game].valid; }

    const std::string &GetPath(WWD::GAME game) { return installations[game].path; }

    const std::string &GetVersionStr(WWD::GAME game) { return installations[game].version; }

    /* Whether the installed version understands the launch options from the game's script. */
    bool AreOptionsSupported(WWD::GAME game);

    bool IsOptionOn(WWD::GAME game, const std::string &id) { return installations[game].options[id]; }

    void SetOption(WWD::GAME game, const std::string &id, bool on) { installations[game].options[id] = on; }

    void GetDisplayResolution(WWD::GAME game, int *w, int *h);

    void SetDisplayResolution(WWD::GAME game, int w, int h);

    void SaveOptions();

    /* Returns a game whose executable has been replaced since the last check. */
    WWD::GAME GetChangedGame();

    /* Whether the active map can be started from any place. */
    bool CanStartAnywhere();

    void RunGame(std::string strMap, int iPosX = -1, int iPosY = -1);

    void SyncDocumentSwitched(WWD::Parser* hParser = NULL);
};

#endif // H_C_NATIVECTRL
