#pragma once

#include <filesystem>
#include <optional>
#include <string>
#include <vector>

// Everything the editor asks the operating system for outside of its own window.
// Text, URLs and paths are UTF-8. app.manifest makes it also the narrow encoding of Windows, so that paths can go straight
// to fopen() and the like. Windows older than 10 1903 ignores that: paths stay in its ANSI code page there and still work,
// only their letters from outside of ASCII show wrong. NarrowPath() and std::filesystem::path convert either way.
namespace Platform {
    // Extensions without dots, separated by semicolons: "jpg;jpeg", or "*" for all files.
    struct FileFilter {
        const char *name;
        const char *extensions;
    };

    // These wait until the user closes the dialog. Cancelling returns nothing and leaves the error empty.
    // The initial path may be a directory or, when saving, a suggested file.
    std::vector<std::filesystem::path> OpenFiles(const std::vector<FileFilter> &filters,
                                                 const std::filesystem::path &initial,
                                                 bool multiple, std::string *error = nullptr);

    // Adds the extension of the chosen filter to names without one.
    std::optional<std::filesystem::path> SaveFile(const std::vector<FileFilter> &filters,
                                                  const std::filesystem::path &initial,
                                                  std::string *error = nullptr);

    std::string NarrowPath(const std::filesystem::path &path);

    // Converts a text written before the editor switched to UTF-8, when it used the ANSI code page of Windows.
    std::string FromAnsi(const std::string &text);

    // For messages shown before the editor can draw its own.
    void ShowErrorBox(const char *title, const char *message);

    // In the encoding of the legacy text fields.
    std::string GetClipboardText();

    bool SetClipboardText(const std::string &text);

    struct Point {
        int x, y;
    };

    struct Rectangle {
        int x, y, width, height;
    };

    // Both are relative to the desktop.
    Point CursorPosition();

    Point WindowPosition();

    void MoveWindow(Point position);

    void SetWindowBounds(const Rectangle &bounds);

    // The part of the current screen not covered by the task bar.
    Rectangle WorkArea();

    void MinimizeWindow();

    // These are for the windows of maps, given by their SDL identifiers.
    void MinimizeWindow(unsigned id);

    void RaiseWindow(unsigned id, bool activate);

    // File dialogs belong to this window, or to the main one when it's 0.
    void SetDialogParent(unsigned id);

    // A maximized window has no borders to resize it with.
    void SetWindowResizable(unsigned id, bool resizable);

    // The corners and the frame along them are drawn by the system, where it can. The main window is 0.
    void SetWindowRounded(unsigned id, bool rounded, int borderGrey = 0x58);

    // The system asked to maximize the window, for example with a key.
    bool TakeMaximizeRequest(unsigned id);

    // The size of the main screen. Works before there is a window.
    Point DesktopSize();

    // In milliseconds.
    unsigned DoubleClickTime();

    void Beep();

    enum class Cursor {
        Default, Text, Move, Hand, Grab, ZoomIn, ZoomOut, ResizeX, ResizeY, ResizeDown, ResizeUp, Count
    };

    void SetCursor(Cursor cursor);

    bool OpenUrl(const char *url);

    // Opens a file or a directory in the program assigned to it.
    bool OpenPath(const std::filesystem::path &path);

    // Shows a file in the file manager.
    bool RevealFile(const std::filesystem::path &path);

    // Starts one of the games. Outside of Windows it's run by Wine.
    bool RunGame(const std::filesystem::path &executable, const std::vector<std::string> &arguments);

    // The path of a file as the started game sees it, in the narrow encoding.
    std::string GamePath(const std::filesystem::path &path);

    std::filesystem::path ApplicationDirectory();

    // Where to keep a file that the editor writes for itself, like the settings. On Windows that's next to
    // the program, so the name is returned as it is. Other systems have a separate directory for each user.
    std::string UserFile(const std::string &name);
}
