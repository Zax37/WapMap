#ifndef H_STATE_LOADMAP
#define H_STATE_LOADMAP

#include "../../shared/cStateMgr.h"
#include "../../shared/gcnWidgets/wWin.h"
#include "../../shared/gcnWidgets/wLabel.h"
#include "../../shared/gcnWidgets/wProgressBar.h"
#include "../../shared/cWWD.h"
#include "../../shared/cProgressInfo.h"
#include "guichan.hpp"
#include "../cDataController.h"
#include "../cParallelLoop.h"
#include "../cMDI.h"

#include <future>

namespace State {
    class LoadMap : public SHR::cState, public cParallelCallback {
    private:
        std::string alt_map; // contents of the template of a new map
        bool alt_planes;
        int alt_width, alt_height;
        std::string alt_name, alt_author;
        bool wasRendered = false;
        bool finishing = false;
        int loadError = -1;

    public:
        LoadMap(WWD::Parser* parser);

        // A document made by the caller from the file that is already open, for another room of it.
        LoadMap(DocumentData *document);

        LoadMap(const char *pszFilename);

        LoadMap(std::string map, bool addPlanes, int mw, int mh, const char* name, const char* author);

        ~LoadMap();

        // Tells the user why a map couldn't be opened.
        static void ShowError(const std::exception &error);

        virtual bool Opaque();

        virtual void Init();

        virtual void Destroy();

        virtual bool Think();

        virtual bool Render();

        gcn::Gui *gui;
        SHR::Win *winLoad;
        SHR::ProgressBar *barWhole, *barAction;
        SHR::Lab *labWhole, *labAction, *labDesc;

        char *szDir, *szFilename, *szFilepath;

        std::future<DocumentData*> mapLoading;
        DocumentData* MapLoadTask();

        //int iGlobalProgress, iDetailedProgress, iDetailed

        //sMapData * md;
        //friend class LoadMapActionListener;
    };
};

#endif
