#ifndef H_C_AUTOUPDATER
#define H_C_AUTOUPDATER

#ifdef _WIN32
#include <windows.h>
#endif
#include "../shared/gcnWidgets/wContainer.h"
#include "../shared/gcnWidgets/wWin.h"
#include "../shared/gcnWidgets/wButton.h"
#include "../shared/gcnWidgets/wLink.h"
#include "../shared/gcnWidgets/wLabel.h"
#include "../shared/gcnWidgets/wContext.h"
#include "../shared/gcnWidgets/wProgressBar.h"
#include "wViewport.h"
#include "platform/download.h"
#include <json.hpp>
#include <memory>

#define AU_NONE 0
#define AU_SEARCHING_FOR_UPDATES 1
#define AU_ASKING_TO_UPDATE 2
#define AU_DOWNLOADING_UPDATE 3

/*
cAutoUpdater checks whether there are any updates,
and if so, downloads them. Integrates interface
handling and all things done dirty way.
*/

class cAutoUpdater;

struct GitAPIReleaseAsset {
    std::string browser_download_url;
    uint32_t size;
};

void from_json(const nlohmann::json &j, GitAPIReleaseAsset &releaseAsset);

//internal action listener for gui
class cAUAL : public gcn::ActionListener {
private:
    cAutoUpdater *m_hOwn;
public:
    void action(const gcn::ActionEvent &actionEvent);

    cAUAL(cAutoUpdater *owner);
};

//internal viewport callback for gui
/*class cAUVP : public WIDG::VpCallback {
private:
    cAutoUpdater *m_hOwn;
public:
    cAUVP(cAutoUpdater *owner) { m_hOwn = owner; };
};*/

class cAutoUpdater {
    friend class cAUVP;

public:
    int iState;
    bool bKill = false;

    GitAPIReleaseAsset releaseAsset { "", 0 };
    std::unique_ptr<Platform::Download> download;
    std::string updatePackage; // the downloaded archive

    cAutoUpdater();

    ~cAutoUpdater();

    bool Think();

    cAUAL *hAL;
    //cAUVP *hVP;
    SHR::Win *winActualize;
    SHR::Lab *labActualize;
    SHR::But *butYes, *butNo;
    SHR::ProgressBar *pbProgress = nullptr;
    WIDG::Viewport *vpActualize;

    void PopupQuestion();

    void TransformToDownload();

    void TransformToExit();

#ifdef WAPMAP_ENABLE_IMGUI
    void DrawImGui();
#endif

private:
#ifdef WAPMAP_ENABLE_IMGUI
    SHR::But *pressed = nullptr; // handled in Think(), outside of drawing
#endif

    bool HandleReleaseInfo(const std::string &response);
};

#endif
