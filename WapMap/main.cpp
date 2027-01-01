#include "hge.h"
#include "version.h"
#include "globals.h"
#include "states/editing_ww.h"
#include "windows/about.h"
#include "cDataController.h"
#include "cMDI.h"
#include "cDocumentAssets.h"
#include "platform/platform.h"
#include "../shared/commonFunc.h"
#include <filesystem>
#ifdef _WIN32
#include <tlhelp32.h>
#endif

#ifdef WAPMAP_ENABLE_IMGUI
#include <imgui.h>
#include "imguiTheme.h"
#include "states/objedit.h"
#include "cAppMenu.h"
#endif

HGE *hge = 0;

static int frameDepth = 0; // above 1 when a dialog runs its own loop
static bool exitRequested = false;

static bool ProcessExitRequest() {
    auto *stateMgr = GV->StateMgr;
    if (!exitRequested || GV->bPromptingExit || frameDepth > 1 || stateMgr->IsChangePending())
        return false;

    if (stateMgr->GetStatesCount() > 1) {
        if (stateMgr->GetState() == GV->editState) {
            // area selection for the object properties, go back to them first
            GV->editState->_flipMe({ ReturnCodeType::ObjPropSelectedValues, 0 });
            GV->editState->SetTool(EWW_TOOL_NONE);
        } else {
            stateMgr->ExitFunc();
        }
        return false;
    }

    exitRequested = false;
    return stateMgr->ExitFunc();
}

bool FrameFunc() {
    ++frameDepth;
    const bool exit = GV->StateMgr->Think() || ProcessExitRequest();
    --frameDepth;
    if (exit)
        return true;

    if (GV->editState->hAU) {
        if (GV->editState->hAU->Think()) {
            delete GV->editState->hAU;
            GV->editState->hAU = 0;
        }
    }

    // One job per frame keeps the total asset budget independent of tab count.
    static size_t nextAssetDocument = 0;
    auto* mdi = GV->editState->MDI;
    bool loadingAssets = false;
    if (mdi && mdi->GetDocsCount()) {
        const size_t count = mdi->GetDocsCount();
        for (size_t i = 0; i < count; ++i) {
            nextAssetDocument %= count;
            auto* document = mdi->GetDocByIt(static_cast<int>(nextAssetDocument++));
            if (document->assetLoading) {
                AdvanceDocumentAssetLoading(document);
                loadingAssets = true;
                break;
            }
        }
    }
    // Loading fills most of each frame; waiting for the display would only slow it down.
    hge->System_SetState(HGE_FPS, loadingAssets ? HGEFPS_UNLIMITED : HGEFPS_VSYNC);
    if (GV->anyMapLoaded && GV->editState->hDataCtrl &&
        !mdi->GetActiveDoc()->assetLoading) {
        GV->editState->hDataCtrl->Think();
        if (GV->editState->hDataCtrl->HaveBundlesChanged()) StartDocumentAssetLoading(mdi->GetActiveDoc());
    }

    return false;
}

bool RenderFunc() {
    const bool shouldClose = GV->StateMgr->Render();
#ifdef WAPMAP_ENABLE_IMGUI
    if (!GV->editState->_isOnTop()) {
        hge->Input_SetKeyboardCaptureOverride(false);
        hge->Input_SetSharedKeys({});
    }
    // Keep submitting document windows while a modal state owns input. Missing
    // a frame destroys detached platform windows and leaves docked maps blank.
    if (GV->editState->fade_iAction >= 5 &&
        (GV->editState->_isOnTop() || !GV->StateMgr->GetState()->Opaque()))
        GV->editState->DrawNativeChrome();
    if (GV->editState->_isOnTop()) {
        for (auto* window : GV->editState->hWindows) window->DrawImGui();
        GV->editState->FirstRun_DrawImGui();
        if (GV->editState->hAU) GV->editState->hAU->DrawImGui();
        if (GV->editState->iActiveTool == EWW_TOOL_EDITOBJ && GV->editState->hEditObj)
            GV->editState->hEditObj->DrawImGui();
    }
    GV->editState->hAppMenu->DrawImGui();
#endif
    return shouldClose;
}

// Closing the application also closes the windows shown over the editor and only then asks about unsaved
// documents. Those windows may be waiting for an answer somewhere up the call stack, still using the document,
// so the request is finished in the main loop once they're all gone.
bool ExitFunc() {
    auto *stateMgr = GV->StateMgr;
    if (stateMgr->GetStatesCount() == 0)
        return true;

    if (GV->bPromptingExit) { // already asking
        Platform::Beep();
        return false;
    }

    const bool dismissed = stateMgr->GetState() == GV->editState || !stateMgr->ExitFunc();
    if (!dismissed && frameDepth == 0 && !GV->editState->MDI->IsAnyDocUnsaved())
        return true;

    gcn::Gui::invalidateInput(); // finishes dragging, which may still change the document
    exitRequested = true;
    return false;
}

bool GfxRestoreFunc() {
    GV->StateMgr->GfxRestore();
    return true;
}

bool FileDraggedInFunc() {
    GV->StateMgr->FileDraggedIn();
    return true;
}

bool FileDraggedOutFunc() {
    GV->StateMgr->FileDraggedOut();
    return true;
}

bool FileDroppedFunc() {
    GV->StateMgr->FileDropped();
    return true;
}

bool AppFocusOnFunc() {
    GV->StateMgr->AppFocus(true);
    return false;
}

bool AppFocusOffFunc() {
    gcn::Gui::invalidateInput();
    GV->StateMgr->AppFocus(false);
    return false;
}

bool AppResizeFunc() {
    GV->StateMgr->OnResize();
    return false;
}

bool AppToggleFullscreenFunc() {
    GV->editState->ToggleFullscreen();
    return false;
}

#ifndef _WIN32
#include <SDL3/SDL_hints.h>
#include <unistd.h>

static int RunEditor(const char *cmdline);

int main(int argc, char *argv[]) {
    // Wayland doesn't tell where windows are, which moving the window and the detached panels rely on.
    SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "x11,wayland");

    std::string command;
    if (argc > 1) {
        std::error_code ec;
        command = argv[1];
        if (command[0] != '-') // the editor changes its working directory
            command = std::filesystem::absolute(command, ec).string();
    }
    return RunEditor(command.c_str());
}

static int RunEditor(const char *cmdline) {
    {
        cClientIPC client;
        if (client.IsConnected()) {
            if (cmdline[0] && cmdline[0] != '-' && client.RemoteOpenMap(cmdline)) return 0;
            Platform::ShowErrorBox(PRODUCT_NAME, "WapMap is already running.");
            return 1;
        }
    }
    const long procid = getpid();
#else
int main(int argc, char *argv[]) {
    std::string command;
    for (int i = 1; i < argc; i++) {
        command += argv[i];

        if (i != argc - 1) //this check prevents adding a space after last argument.
            command += " ";
    }

    return WinMain(NULL, NULL, const_cast<char *>(command.c_str()), 0);
}

int WINAPI WinMain(HINSTANCE, HINSTANCE, LPSTR cmdline, int) {
    char tmp[768];
    ::GetModuleFileName(NULL, tmp, 768);

    remove(".wm_update.exe");

	// HKEY_CURRENT_USER\Software\Microsoft\Windows\CurrentVersion\Explorer\FileExts\.wwd ?

	HKEY hkey;
	std::string extension = ".wwd";
	const char* desc = "WAP32 Map Document";
	std::string app = std::string(tmp) + " %1";
	const char* action = "Edit with WapMap";

	std::string path = extension +
		"\\shell\\" +
		action +
		"\\"
		"command\\";

	if (RegCreateKeyEx(HKEY_CLASSES_ROOT, extension.c_str(), 0, 0, 0, KEY_ALL_ACCESS, 0, &hkey, 0) == ERROR_SUCCESS)
	{
		RegSetValueEx(hkey, "", 0, REG_SZ, (BYTE*)desc, strlen(desc));
		RegCloseKey(hkey);
	}

	if (RegCreateKeyEx(HKEY_CLASSES_ROOT, path.c_str(), 0, 0, 0, KEY_ALL_ACCESS, 0, &hkey, 0) == ERROR_SUCCESS)
	{
		RegSetValueEx(hkey, "", 0, REG_SZ, (BYTE*)app.c_str(), app.length());
		RegCloseKey(hkey);
	}

#ifndef BUILD_DEBUG
    char *fn = SHR::GetFile(tmp);
    if (strcmp(fn, EXENAME) != 0) {
        Platform::ShowErrorBox(PRODUCT_NAME, "This installation of WapMap is broken. Please download and install fresh version.");
        return 1;
    }
    delete[] fn;
#endif
    DWORD procid = GetCurrentProcessId();
    PROCESSENTRY32 entry;
    entry.dwSize = sizeof(PROCESSENTRY32);
    HANDLE snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, NULL);
    int refcnt = 0;
    if (Process32First(snapshot, &entry) == TRUE) {
        while (Process32Next(snapshot, &entry) == TRUE) {
            if (strcmpi(entry.szExeFile, EXENAME) == 0) {
                if (procid != entry.th32ProcessID) {
                    for (int retries = 0; retries <= 2; retries++) {
                        if (cmdline[0] && cmdline[0] != '-') {
                            cClientIPC *hIPC = new cClientIPC();
                            if (hIPC->IsConnected()) {
                                if (hIPC->RemoteOpenMap(cmdline)) {
                                    delete hIPC;
                                    return 0;
                                }
                            }
                            delete hIPC;
                        }

                        _sleep(2000);
                    }

                    Platform::ShowErrorBox(PRODUCT_NAME, "WapMap is already running.");
                    return 1;
                } else break;
            }
        }
    }
    CloseHandle(snapshot);

#endif

    std::error_code ec;
    std::filesystem::current_path(Platform::ApplicationDirectory(), ec);

    GV = new cGlobals();
    GV->dwProcID = procid;
    GV->szCmdLine = std::string(cmdline);
    GV->Console->Printf(GV->szCmdLine.length() > 0 ? "~w~CMD is `~y~%s~w~`." : "~w~CMD is empty.", cmdline);
    GV->Console->Printf("~w~Process ID: ~y~%ld", long(procid));

    hge = hgeCreate(HGE_VERSION);
#ifdef BUILD_DEBUG
    hge->System_SetState(HGE_LOGFILE, "log.txt");
#endif
    hge->System_SetState(HGE_FRAMEFUNC, FrameFunc);
    hge->System_SetState(HGE_RENDERFUNC, RenderFunc);
    hge->System_SetState(HGE_EXITFUNC, ExitFunc);
    hge->System_SetState(HGE_GFXRESTOREFUNC, GfxRestoreFunc);
    hge->System_SetState(HGE_FILEDRAGINFUNC, FileDraggedInFunc);
    hge->System_SetState(HGE_FILEDRAGOUTFUNC, FileDraggedOutFunc);
    hge->System_SetState(HGE_FILEDROPFUNC, FileDroppedFunc);
    hge->System_SetState(HGE_FOCUSLOSTFUNC, AppFocusOffFunc);
    hge->System_SetState(HGE_FOCUSGAINFUNC, AppFocusOnFunc);
    hge->System_SetState(HGE_RESIZEFUNC, AppResizeFunc);
    hge->System_SetState(HGE_FULLSCREENTOGGLEFUNC, AppToggleFullscreenFunc);
    hge->System_SetState(HGE_SCREENWIDTH, GV->iScreenW);
    hge->System_SetState(HGE_SCREENHEIGHT, GV->iScreenH);
    hge->System_SetState(HGE_ACCEPTFILES, true);
    hge->System_SetState(HGE_TITLE, WA_TITLEBAR);
    hge->System_SetState(HGE_WINDOWED, true);
    hge->System_SetState(HGE_USESOUND, true);
    hge->System_SetState(HGE_SHOWSPLASH, false);
    hge->System_SetState(HGE_DONTSUSPEND, true);
    hge->System_SetState(HGE_TEXTUREFILTER, false);
    //hge->System_SetState(HGE_FPS, 60);
    hge->System_SetState(HGE_WINDOWCAPTION, false);
    hge->System_SetState(HGE_HIDEMOUSE, false);

    if (hge->System_Initiate()) {
        GV->Init();
#ifdef WAPMAP_ENABLE_IMGUI
        auto* bitmapFont = WapMapImGui::ImportBitmapFont(*hge, *GV->fntMyriad16);
        ImGui::GetIO().FontDefault = bitmapFont;
        ImGui::GetStyle().FontSizeBase = bitmapFont->LegacySize;
        ImGui::GetStyle().FramePadding.y = std::max(0.f, (24.f - bitmapFont->LegacySize) * 0.5f);
#endif
        GV->StateMgr->Init();
        GV->StateMgr->Push(new State::EditingWW());
        hge->System_Start();
    } else {
        Platform::ShowErrorBox(PRODUCT_NAME, hge->System_GetErrorMessage());
    }
    GV->Console->Printf("~w~Application shutdown.");
    delete GV;
    hge->System_Shutdown();
    hge->Release();
    return 0;
}
