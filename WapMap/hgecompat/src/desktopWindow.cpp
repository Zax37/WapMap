/*
** WapMap HGE compatibility layer
** HGE-derived interface portions are covered by ../LICENSE.txt.
*/
#include "desktopWindow.h"
#include "hge.h"

#ifdef WAPMAP_ENABLE_IMGUI
#include <imgui_internal.h>
#endif

#include <string>

namespace {

SDL_Point droppedFilesPosition{};

SDL_HitTestResult SDLCALL HitTest(SDL_Window* window, const SDL_Point* area, void* data) {
    const auto border = static_cast<HGE*>(data)->System_GetState(HGE_BORDER_WIDTH);
#ifdef WAPMAP_ENABLE_IMGUI
    if (ImGui::GetCurrentContext() && ImGui::GetCurrentContext()->MovingWindow) {
        return SDL_HITTEST_NORMAL;
    }
#endif
    if (border <= 0) {
        return SDL_HITTEST_NORMAL;
    }
    int width{}, height{};
    SDL_GetWindowSize(window, &width, &height);
    const bool left = area->x < border;
    const bool right = area->x >= width - border;
    const bool top = area->y < border;
    const bool bottom = area->y >= height - border;

    if (top && left) return SDL_HITTEST_RESIZE_TOPLEFT;
    if (top && right) return SDL_HITTEST_RESIZE_TOPRIGHT;
    if (bottom && right) return SDL_HITTEST_RESIZE_BOTTOMRIGHT;
    if (bottom && left) return SDL_HITTEST_RESIZE_BOTTOMLEFT;
    if (left) return SDL_HITTEST_RESIZE_LEFT;
    if (right) return SDL_HITTEST_RESIZE_RIGHT;
    if (top) return SDL_HITTEST_RESIZE_TOP;
    if (bottom) return SDL_HITTEST_RESIZE_BOTTOM;
    return SDL_HITTEST_NORMAL;
}

void SetIcon(SDL_Window* window) {
    const char* directory = SDL_GetBasePath();
    if (!directory) return;
    if (auto* icon = SDL_LoadPNG((std::string(directory) + "icon.png").c_str())) {
        SDL_SetWindowIcon(window, icon);
        SDL_DestroySurface(icon);
    }
}

}

bool InstallDesktopWindowFeatures(SDL_Window* window, HGE* hge) {
    SetIcon(window);
    SDL_SetWindowMinimumSize(window, 1024, 550);
    return SDL_SetWindowResizable(window, true) && SDL_SetWindowHitTest(window, HitTest, hge);
}

// Unlike Windows, SDL only names the files when they are dropped, so the editor hears about both at once.
void HandleDropEvent(const SDL_DropEvent& event, HGE* hge) {
    auto& files = hge->System_GetDraggedFiles();
    switch (event.type) {
    case SDL_EVENT_DROP_BEGIN:
        files.clear();
        break;
    case SDL_EVENT_DROP_FILE:
        if (event.data) files.emplace_back(event.data);
        break;
    case SDL_EVENT_DROP_COMPLETE: {
        if (files.empty()) break;
        int x{}, y{};
        SDL_GetWindowPosition(SDL_GetWindowFromID(event.windowID), &x, &y);
        droppedFilesPosition = {x + static_cast<int>(event.x), y + static_cast<int>(event.y)};
        if (const auto callback = hge->System_GetState(HGE_FILEDRAGINFUNC)) callback();
        if (const auto callback = hge->System_GetState(HGE_FILEDROPFUNC)) callback();
        files.clear();
        break;
    }
    default:
        break;
    }
}

void GetDesktopDroppedFilesPosition(int* x, int* y) {
    if (x) *x = droppedFilesPosition.x;
    if (y) *y = droppedFilesPosition.y;
}
