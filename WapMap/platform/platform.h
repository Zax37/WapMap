#pragma once

#include <filesystem>
#include <optional>
#include <string>
#include <vector>

// Everything the editor asks the operating system for outside of its own window.
// Text and URLs are UTF-8. Paths from the rest of the editor still use the system's narrow encoding (the ANSI code page
// on Windows); std::filesystem::path converts them on the way in and NarrowPath() on the way out.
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

    // The size of the main screen. Works before there is a window.
    Point DesktopSize();

    // In milliseconds.
    unsigned DoubleClickTime();

    void Beep();

    enum class Cursor {
        Default, Text, Move, Hand, Grab, ZoomIn, ZoomOut, Count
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
