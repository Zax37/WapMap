#include "platform.h"
#include "../legacyText.h"

#include "cursorImages.h"
#include "hge.h"

#include <SDL3/SDL.h>

#include <algorithm>
#include <array>
#include <atomic>
#include <memory>

#ifdef _WIN32
#include <Shellapi.h>
#include <dwmapi.h>
#ifdef _MSC_VER
#pragma comment(lib, "Dwmapi.lib")
#endif
#endif

extern HGE *hge;

namespace {
    namespace fs = std::filesystem;

    std::string Utf8(const fs::path &path) {
        const auto text = path.u8string();
        return {reinterpret_cast<const char *>(text.data()), text.size()};
    }

    fs::path FromUtf8(const char *text) {
        return {reinterpret_cast<const char8_t *>(text)};
    }

    SDL_Window *MainWindow() {
        return hge ? hge->System_GetWindow() : nullptr;
    }

    unsigned dialogParent = 0;

    SDL_Window *DialogParent() {
        auto *window = dialogParent ? SDL_GetWindowFromID(dialogParent) : nullptr;
        return window ? window : MainWindow();
    }

    struct DialogResult {
        std::vector<fs::path> files;
        std::string error;
        int filter = -1;
        std::atomic<bool> done = false;
    };

    // Called from another thread on some systems.
    void SDLCALL DialogClosed(void *userdata, const char *const *files, const int filter) {
        auto &result = *static_cast<DialogResult *>(userdata);
        if (!files) {
            result.error = SDL_GetError();
            if (result.error.empty()) result.error = "Unknown error";
        } else {
            // zenity reports a cancelled dialog as a single empty path
            for (; *files; ++files)
                if (**files) result.files.push_back(FromUtf8(*files));
        }
        result.filter = filter;
        result.done = true;
    }

    // SDL reports an error instead of showing the dialog when it can't find the initial directory.
    std::string DialogLocation(const fs::path &initial) {
        if (initial.empty()) return {};
        std::error_code ec;
        fs::path path = fs::absolute(initial, ec).lexically_normal();
        if (ec) return {};
        if (fs::is_directory(path, ec)) path /= "";
        else if (!fs::is_directory(path.parent_path(), ec)) return Utf8(path.filename());
        return Utf8(path.make_preferred());
    }

    void ShowDialog(DialogResult &result, const SDL_FileDialogType type,
                    const std::vector<Platform::FileFilter> &filters, const std::string &location,
                    const bool multiple) {
        std::vector<SDL_DialogFileFilter> sdlFilters;
        for (const auto &filter : filters)
            sdlFilters.push_back({filter.name, filter.extensions});

        const auto properties = SDL_CreateProperties();
        SDL_SetPointerProperty(properties, SDL_PROP_FILE_DIALOG_FILTERS_POINTER, sdlFilters.data());
        SDL_SetNumberProperty(properties, SDL_PROP_FILE_DIALOG_NFILTERS_NUMBER, static_cast<Sint64>(sdlFilters.size()));
        SDL_SetPointerProperty(properties, SDL_PROP_FILE_DIALOG_WINDOW_POINTER, DialogParent());
        SDL_SetBooleanProperty(properties, SDL_PROP_FILE_DIALOG_MANY_BOOLEAN, multiple);
        if (!location.empty())
            SDL_SetStringProperty(properties, SDL_PROP_FILE_DIALOG_LOCATION_STRING, location.c_str());

        SDL_ShowFileDialogWithProperties(type, DialogClosed, &result, properties);
        while (!result.done) {
            SDL_PumpEvents(); // some systems deliver the result this way, and the window has to stay responsive
            SDL_Delay(10);
        }
        SDL_DestroyProperties(properties);

        // Not every system blocks the window behind the dialog. What was clicked or typed there shouldn't happen now.
        for (const auto event : {SDL_EVENT_KEY_DOWN, SDL_EVENT_TEXT_INPUT, SDL_EVENT_MOUSE_BUTTON_DOWN,
                                 SDL_EVENT_MOUSE_WHEEL})
            SDL_FlushEvent(event);
    }

    std::vector<fs::path> RunDialog(const SDL_FileDialogType type, const std::vector<Platform::FileFilter> &filters,
                                    const fs::path &initial, const bool multiple, int &filter, std::string *error) {
        const std::string location = DialogLocation(initial);
        auto result = std::make_unique<DialogResult>();
        ShowDialog(*result, type, filters, location, multiple);
        if (!result->error.empty() && !location.empty()) {
            result = std::make_unique<DialogResult>();
            ShowDialog(*result, type, filters, {}, multiple);
        }
        if (error) *error = result->error;
        filter = result->filter;
        return std::move(result->files);
    }

    std::string FileUrl(const fs::path &path) {
        static constexpr char hex[] = "0123456789ABCDEF";
        std::string url = "file://";
        for (const char c : Utf8(path)) {
            const auto byte = static_cast<unsigned char>(c);
            if ((byte < 128 && SDL_isalnum(byte)) || SDL_strchr("/-_.~", c)) url += c;
            else (url += '%') += {hex[byte >> 4], hex[byte & 15]};
        }
        return url;
    }

    // SDL frees them when it quits.
    std::array<SDL_Cursor *, static_cast<size_t>(Platform::Cursor::Count)> cursors{};

    SDL_Cursor *CreateCursor(const Platform::Cursor cursor) {
        const std::uint32_t *image;
        switch (cursor) {
            case Platform::Cursor::Text:
                return SDL_CreateSystemCursor(SDL_SYSTEM_CURSOR_TEXT);
            case Platform::Cursor::Move:
                return SDL_CreateSystemCursor(SDL_SYSTEM_CURSOR_MOVE);
            case Platform::Cursor::ResizeX:
                return SDL_CreateSystemCursor(SDL_SYSTEM_CURSOR_EW_RESIZE);
            case Platform::Cursor::ResizeY:
                return SDL_CreateSystemCursor(SDL_SYSTEM_CURSOR_NS_RESIZE);
            case Platform::Cursor::ResizeDown:
                return SDL_CreateSystemCursor(SDL_SYSTEM_CURSOR_NWSE_RESIZE);
            case Platform::Cursor::ResizeUp:
                return SDL_CreateSystemCursor(SDL_SYSTEM_CURSOR_NESW_RESIZE);
            case Platform::Cursor::Hand:
                image = CursorImages::hand;
                break;
            case Platform::Cursor::Grab:
                image = CursorImages::grab;
                break;
            case Platform::Cursor::ZoomIn:
                image = CursorImages::zoomIn;
                break;
            case Platform::Cursor::ZoomOut:
                image = CursorImages::zoomOut;
                break;
            default:
                return SDL_GetDefaultCursor();
        }
        SDL_Surface *surface = SDL_CreateSurfaceFrom(CursorImages::size, CursorImages::size, SDL_PIXELFORMAT_ARGB8888,
                                                     const_cast<std::uint32_t *>(image), CursorImages::size * 4);
        if (!surface) return nullptr;
        SDL_Cursor *result = SDL_CreateColorCursor(surface, 0, 0);
        SDL_DestroySurface(surface);
        return result;
    }
}

std::vector<fs::path> Platform::OpenFiles(const std::vector<FileFilter> &filters, const fs::path &initial,
                                          const bool multiple, std::string *error) {
    int filter;
    return RunDialog(SDL_FILEDIALOG_OPENFILE, filters, initial, multiple, filter, error);
}

std::optional<fs::path> Platform::SaveFile(const std::vector<FileFilter> &filters, const fs::path &initial,
                                           std::string *error) {
    int filter;
    auto files = RunDialog(SDL_FILEDIALOG_SAVEFILE, filters, initial, false, filter, error);
    if (files.empty()) return std::nullopt;
    fs::path path = std::move(files.front());
    if (!path.has_extension() && !filters.empty()) {
        // not every system tells which filter was chosen, and "all files" has no extension of its own
        std::string extensions = filters[filter >= 0 && filter < static_cast<int>(filters.size()) ? filter : 0].extensions;
        if (extensions == "*") extensions = filters.front().extensions;
        if (extensions != "*") path += "." + extensions.substr(0, extensions.find(';'));
    }
    return path;
}

std::string Platform::NarrowPath(const fs::path &path) {
#ifdef _WIN32
    const auto convert = [](const std::wstring &text, BOOL *substituted) {
        const int length = static_cast<int>(text.size());
        std::string result(WideCharToMultiByte(CP_ACP, 0, text.data(), length, nullptr, 0, nullptr, nullptr), 0);
        WideCharToMultiByte(CP_ACP, 0, text.data(), length, result.data(), static_cast<int>(result.size()), nullptr,
                            GetACP() == CP_UTF8 ? nullptr : substituted);
        return result;
    };
    BOOL substituted = FALSE;
    std::string result = convert(path.native(), &substituted);
    if (substituted) {
        // characters from outside of the code page: the short name of an existing file still works
        std::array<wchar_t, 1024> shortPath{};
        const DWORD length = GetShortPathNameW(path.c_str(), shortPath.data(), static_cast<DWORD>(shortPath.size()));
        if (length && length < shortPath.size()) return convert({shortPath.data(), length}, nullptr);
    }
    return result;
#else
    return path.string();
#endif
}

std::string Platform::FromAnsi(const std::string &text) {
#ifdef _WIN32
    DWORD codePage = CP_ACP; // GetACP() gives the one from the manifest
    GetLocaleInfoEx(LOCALE_NAME_SYSTEM_DEFAULT, LOCALE_IDEFAULTANSICODEPAGE | LOCALE_RETURN_NUMBER,
                    reinterpret_cast<wchar_t *>(&codePage), sizeof(codePage) / sizeof(wchar_t));
    std::wstring wide(MultiByteToWideChar(codePage, 0, text.data(), static_cast<int>(text.size()), nullptr, 0), 0);
    MultiByteToWideChar(codePage, 0, text.data(), static_cast<int>(text.size()), wide.data(), static_cast<int>(wide.size()));
    return NarrowPath(wide);
#else
    return LegacyText::ToUtf8(text, 1252);
#endif
}

void Platform::ShowErrorBox(const char *title, const char *message) {
    SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, title, message, MainWindow());
}

std::string Platform::GetClipboardText() {
    char *text = SDL_GetClipboardText();
    if (!text) return {};
    std::string result = text;
    SDL_free(text);
    return result;
}

bool Platform::SetClipboardText(const std::string &text) {
    return SDL_SetClipboardText(text.c_str());
}

#ifdef _WIN32
Platform::Point Platform::CursorPosition() {
    POINT position{};
    GetCursorPos(&position);
    return {position.x, position.y};
}

Platform::Point Platform::WindowPosition() {
    RECT bounds{};
    GetWindowRect(hge->System_GetState(HGE_HWND), &bounds);
    return {bounds.left, bounds.top};
}

void Platform::MoveWindow(const Point position) {
    SetWindowPos(hge->System_GetState(HGE_HWND), nullptr, position.x, position.y, 0, 0, SWP_NOSIZE | SWP_NOZORDER);
}

void Platform::SetWindowBounds(const Rectangle &bounds) {
    SetWindowPos(hge->System_GetState(HGE_HWND), nullptr, bounds.x, bounds.y, bounds.width, bounds.height,
                 SWP_SHOWWINDOW);
}

Platform::Rectangle Platform::WorkArea() {
    MONITORINFO info{};
    info.cbSize = sizeof(info);
    GetMonitorInfoA(MonitorFromWindow(hge->System_GetState(HGE_HWND), MONITOR_DEFAULTTOPRIMARY), &info);
    return {info.rcWork.left, info.rcWork.top, info.rcWork.right - info.rcWork.left,
            info.rcWork.bottom - info.rcWork.top};
}

void Platform::MinimizeWindow() {
    ShowWindow(hge->System_GetState(HGE_HWND), SW_MINIMIZE);
}

Platform::Point Platform::DesktopSize() {
    RECT desktop{};
    GetWindowRect(GetDesktopWindow(), &desktop);
    return {desktop.right, desktop.bottom};
}

unsigned Platform::DoubleClickTime() {
    return GetDoubleClickTime();
}

void Platform::Beep() {
    MessageBeep(MB_ICONWARNING);
}
#else
Platform::Point Platform::CursorPosition() {
    float x{}, y{};
    SDL_GetGlobalMouseState(&x, &y);
    return {static_cast<int>(x), static_cast<int>(y)};
}

Platform::Point Platform::WindowPosition() {
    Point position{};
    SDL_GetWindowPosition(MainWindow(), &position.x, &position.y);
    return position;
}

void Platform::MoveWindow(const Point position) {
    SDL_SetWindowPosition(MainWindow(), position.x, position.y);
}

void Platform::SetWindowBounds(const Rectangle &bounds) {
    SDL_SetWindowPosition(MainWindow(), bounds.x, bounds.y);
    SDL_SetWindowSize(MainWindow(), bounds.width, bounds.height);
    SDL_SyncWindow(MainWindow());
}

Platform::Rectangle Platform::WorkArea() {
    SDL_Rect area{};
    if (!SDL_GetDisplayUsableBounds(SDL_GetDisplayForWindow(MainWindow()), &area))
        SDL_GetDisplayUsableBounds(SDL_GetPrimaryDisplay(), &area);
    return {area.x, area.y, area.w, area.h};
}

void Platform::MinimizeWindow() {
    SDL_MinimizeWindow(MainWindow());
}

Platform::Point Platform::DesktopSize() {
    SDL_Rect bounds{};
    if (SDL_InitSubSystem(SDL_INIT_VIDEO)) {
        SDL_GetDisplayBounds(SDL_GetPrimaryDisplay(), &bounds);
        SDL_QuitSubSystem(SDL_INIT_VIDEO);
    }
    return {bounds.w, bounds.h};
}

unsigned Platform::DoubleClickTime() {
    return 500;
}

void Platform::Beep() {} // there's no common system sound
#endif

void Platform::SetCursor(const Cursor cursor) {
    auto &entry = cursors[static_cast<size_t>(cursor)];
    if (!entry) entry = CreateCursor(cursor);
    if (entry && SDL_GetCursor() != entry) SDL_SetCursor(entry);
}

void Platform::SetDialogParent(const unsigned id) {
    dialogParent = id;
}

void Platform::MinimizeWindow(const unsigned id) {
    SDL_MinimizeWindow(SDL_GetWindowFromID(id));
}

void Platform::RaiseWindow(const unsigned id, const bool activate) {
    auto *window = SDL_GetWindowFromID(id);
    if (!window || SDL_GetWindowFlags(window) & SDL_WINDOW_MINIMIZED) return;
    // Activating doesn't move a window that is already active, so these are two steps.
    SDL_SetHint(SDL_HINT_WINDOW_ACTIVATE_WHEN_RAISED, "0");
    SDL_RaiseWindow(window);
    SDL_ResetHint(SDL_HINT_WINDOW_ACTIVATE_WHEN_RAISED);
    if (activate) SDL_RaiseWindow(window);
}

void Platform::SetWindowResizable(const unsigned id, const bool resizable) {
    SDL_SetBooleanProperty(SDL_GetWindowProperties(SDL_GetWindowFromID(id)), "WapMap.maximized", !resizable);
    SetWindowRounded(id, resizable);
}

void Platform::SetWindowRounded(const unsigned id, const bool rounded, const int borderGrey) {
#ifdef _WIN32
    const auto properties = SDL_GetWindowProperties(id ? SDL_GetWindowFromID(id) : MainWindow());
    const Sint64 wanted = rounded ? 1 : 2;
    if (SDL_GetNumberProperty(properties, "WapMap.corners", 0) == wanted) return;
    SDL_SetNumberProperty(properties, "WapMap.corners", wanted);
    const auto window = static_cast<HWND>(SDL_GetPointerProperty(properties, SDL_PROP_WINDOW_WIN32_HWND_POINTER, nullptr));
    // Windows 10 refuses both and leaves the corners square.
    constexpr DWORD cornerPreference = 33, borderColor = 34;
    const DWORD corners = rounded ? 2 : 1;
    const COLORREF border = rounded ? RGB(borderGrey, borderGrey, borderGrey) : 0xFFFFFFFE; // or none
    DwmSetWindowAttribute(window, cornerPreference, &corners, sizeof(corners));
    DwmSetWindowAttribute(window, borderColor, &border, sizeof(border));
#endif
}

bool Platform::TakeMaximizeRequest(const unsigned id) {
    const auto properties = SDL_GetWindowProperties(SDL_GetWindowFromID(id));
    if (!SDL_GetBooleanProperty(properties, "WapMap.maximize", false)) return false;
    SDL_ClearProperty(properties, "WapMap.maximize");
    return true;
}

bool Platform::OpenUrl(const char *url) {
    return SDL_OpenURL(url);
}

bool Platform::OpenPath(const fs::path &path) {
    std::error_code ec;
    const fs::path absolute = fs::absolute(path, ec).lexically_normal();
    if (ec) return false;
#ifdef _WIN32
    return reinterpret_cast<INT_PTR>(ShellExecuteW(hge ? hge->System_GetState(HGE_HWND) : nullptr, L"open",
                                                  absolute.c_str(), nullptr, nullptr, SW_SHOWNORMAL)) > 32;
#else
    return SDL_OpenURL(FileUrl(absolute).c_str());
#endif
}

bool Platform::RevealFile(const fs::path &path) {
#ifdef _WIN32
    std::error_code ec;
    const auto arguments = L"/select,\"" + fs::absolute(path, ec).make_preferred().native() + L"\"";
    return reinterpret_cast<INT_PTR>(ShellExecuteW(hge ? hge->System_GetState(HGE_HWND) : nullptr, L"open",
                                                  L"explorer.exe", arguments.c_str(), nullptr, SW_SHOWNORMAL)) > 32;
#else
    std::error_code ec;
    return OpenPath(fs::absolute(path, ec).parent_path());
#endif
}

bool Platform::RunGame(const fs::path &executable, const std::vector<std::string> &arguments) {
#ifdef _WIN32
    // CrazyHook expects quotes only around the values, so the arguments are passed exactly as given.
    // ShellExecute, unlike CreateProcess, can also run games set to start as administrator.
    std::string line;
    for (const auto &argument : arguments)
        (line += line.empty() ? "" : " ") += argument;
    return reinterpret_cast<INT_PTR>(ShellExecuteW(nullptr, L"open", executable.c_str(),
                                                  line.empty() ? nullptr : fs::path(line).c_str(),
                                                  executable.parent_path().c_str(), SW_SHOWNORMAL)) > 32;
#else
    std::vector<std::string> words{"wine", executable.string()};
    for (std::string argument : arguments) {
        std::erase(argument, '"'); // there is no command line to split, Wine quotes the arguments itself
        words.push_back(std::move(argument));
    }
    std::vector<const char *> pointers;
    for (const auto &word : words) pointers.push_back(word.c_str());
    pointers.push_back(nullptr);

    const auto properties = SDL_CreateProperties();
    SDL_SetPointerProperty(properties, SDL_PROP_PROCESS_CREATE_ARGS_POINTER, pointers.data());
    SDL_SetStringProperty(properties, SDL_PROP_PROCESS_CREATE_WORKING_DIRECTORY_STRING,
                          executable.parent_path().c_str());
    SDL_SetBooleanProperty(properties, SDL_PROP_PROCESS_CREATE_BACKGROUND_BOOLEAN, true);
    SDL_Process *process = SDL_CreateProcessWithProperties(properties);
    SDL_DestroyProperties(properties);
    SDL_DestroyProcess(process); // the game keeps running
    return process != nullptr;
#endif
}

std::string Platform::GamePath(const fs::path &path) {
#ifdef _WIN32
    return NarrowPath(path);
#else
    std::error_code ec;
    std::string result = "Z:" + fs::absolute(path, ec).lexically_normal().string();
    std::replace(result.begin(), result.end(), '/', '\\');
    return result;
#endif
}

fs::path Platform::ApplicationDirectory() {
    const char *path = SDL_GetBasePath();
    return path ? FromUtf8(path) : fs::path();
}

std::string Platform::UserFile(const std::string &name) {
#ifdef _WIN32
    return name;
#else
    static const fs::path directory = [] {
        const char *config = SDL_getenv("XDG_CONFIG_HOME");
        const char *home = SDL_getenv("HOME");
        fs::path result = config && *config == '/' ? fs::path(config) : fs::path(home ? home : "/tmp") / ".config";
        result /= "wapmap";
        std::error_code ec;
        fs::create_directories(result, ec);
        return result;
    }();
    return (directory / name).string();
#endif
}
