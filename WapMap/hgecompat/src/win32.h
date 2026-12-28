#ifndef WAPMAP_HGE_COMPAT_WIN32_H
#define WAPMAP_HGE_COMPAT_WIN32_H

#include <Windows.h>

class HGE;

bool InstallWin32WindowFeatures(HWND window, HGE* hge, bool acceptFiles);
void RemoveWin32WindowFeatures(HWND window);
// Decides whether the main window shows ImGui's cursor or leaves it to guichan.
void SetWin32CursorOwner(bool imgui);
void GetWin32DroppedFilesPosition(int* x, int* y);
void UpdateWin32ResizePreview(HWND window, UINT message, LPARAM lparam);

#endif
