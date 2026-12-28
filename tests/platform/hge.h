// The part of HGE used by the platform module, so that it can be tested without the editor.
#pragma once

struct SDL_Window;

#ifdef _WIN32
#include <Windows.h>
enum hgeHwndState { HGE_HWND };
#endif

struct HGE {
    SDL_Window *window = nullptr;

    SDL_Window *System_GetWindow() { return window; }

#ifdef _WIN32
    HWND System_GetState(hgeHwndState) { return nullptr; }
#endif
};
