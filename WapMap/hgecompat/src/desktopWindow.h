#ifndef WAPMAP_HGE_COMPAT_DESKTOP_WINDOW_H
#define WAPMAP_HGE_COMPAT_DESKTOP_WINDOW_H

#include <SDL3/SDL.h>

class HGE;

// The counterpart of win32.cpp for other systems: resizing by the borders of the custom frame,
// its minimum size, the icon and dropped files.
bool InstallDesktopWindowFeatures(SDL_Window* window, HGE* hge);

void HandleDropEvent(const SDL_DropEvent& event, HGE* hge);

void GetDesktopDroppedFilesPosition(int* x, int* y);

#endif
