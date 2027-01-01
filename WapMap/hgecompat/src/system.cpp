/*
** WapMap HGE compatibility layer
** HGE-derived interface portions are covered by ../LICENSE.txt.
*/
#include "hge.h"
#include "hge_internal.h"
#ifdef _WIN32
#include "win32.h"
#else
#include "desktopWindow.h"
#endif

#define SDL_MAIN_HANDLED
#include <SDL3/SDL_main.h>

#ifdef WAPMAP_ENABLE_IMGUI
#include <imgui.h>
#include <imgui_impl_opengl3.h>
#include <imgui_impl_sdl3.h>
#include "../../imguiTheme.h"
#include "imguiPointerCapture.h"
#endif

#include <algorithm>
#include <deque>
#include <stdexcept>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>

namespace {

#ifdef _WIN32
HWND GetNativeWindow(SDL_Window* window) {
    return window ? static_cast<HWND>(SDL_GetPointerProperty(
        SDL_GetWindowProperties(window), SDL_PROP_WINDOW_WIN32_HWND_POINTER, nullptr)) : nullptr;
}
#endif

SDL_Point GetWindowOrigin(SDL_Window* window) {
#ifdef _WIN32
    POINT origin{};
    ClientToScreen(GetNativeWindow(window), &origin);
    return {static_cast<int>(origin.x), static_cast<int>(origin.y)};
#else
    SDL_Point origin{};
    SDL_GetWindowPosition(window, &origin.x, &origin.y);
    return origin;
#endif
}

bool IsTopWindowAt(SDL_Window* window, const SDL_Point& position) {
#ifdef _WIN32
    return WindowFromPoint({position.x, position.y}) == GetNativeWindow(window);
#else
    (void) position;
    return SDL_GetMouseFocus() == window;
#endif
}

bool HasFocus(SDL_Window* window) {
    return window && (SDL_GetWindowFlags(window) & SDL_WINDOW_INPUT_FOCUS) != 0;
}

struct PhysicalMouse {
    SDL_MouseButtonFlags buttons{};
    SDL_Point screen{};
    SDL_Point client{};
    bool down(const int button) const { return (buttons & SDL_BUTTON_MASK(button)) != 0; }
};

// HGE and ImGui both number buttons left, right, middle.
constexpr int mouseButtons[]{SDL_BUTTON_LEFT, SDL_BUTTON_RIGHT, SDL_BUTTON_MIDDLE};

PhysicalMouse GetPhysicalMouse(SDL_Window* window) {
    PhysicalMouse mouse;
    float x{}, y{};
    mouse.buttons = SDL_GetGlobalMouseState(&x, &y);
    mouse.screen = {static_cast<int>(x), static_cast<int>(y)};
    mouse.client = mouse.screen;
    if (window) {
        const auto origin = GetWindowOrigin(window);
        mouse.client.x -= origin.x;
        mouse.client.y -= origin.y;
    }
    return mouse;
}

float SecondsSince(const std::uint64_t start, const std::uint64_t now = SDL_GetTicksNS()) {
    return static_cast<float>(static_cast<double>(now - start) / SDL_NS_PER_SECOND);
}

#ifdef WAPMAP_ENABLE_IMGUI
constexpr int documentMinWidth = 320, documentMinHeight = 200; // of the window of a detached map
using CreatePlatformWindowFn = void (*)(ImGuiViewport*);
using RenderPlatformWindowFn = void (*)(ImGuiViewport*, void*);
CreatePlatformWindowFn originalCreatePlatformWindow{};
RenderPlatformWindowFn originalRenderPlatformWindow{};
#ifdef _WIN32
std::unordered_map<HWND, WNDPROC> previousViewportWindowProcs;
LRESULT CALLBACK ViewportWindowProc(HWND window, UINT message, WPARAM wparam, LPARAM lparam);

LONG_PTR SetWindowLongPtrChecked(HWND window, int index, LONG_PTR value) {
    SetLastError(ERROR_SUCCESS);
    const LONG_PTR previous = SetWindowLongPtrW(window, index, value);
    const DWORD error = GetLastError();
    if (previous == 0 && error != ERROR_SUCCESS) {
        throw std::runtime_error("Could not configure an ImGui viewport window (Win32 error " +
                                 std::to_string(error) + ").");
    }
    return previous;
}

void ConfigurePlatformWindow(ImGuiViewport* viewport) {
    originalCreatePlatformWindow(viewport);
    const auto window = static_cast<HWND>(viewport->PlatformHandleRaw);
    if (!window) {
        throw std::runtime_error(std::string("Could not create an ImGui viewport window: ") + SDL_GetError());
    }
    const auto extendedStyle = GetWindowLongPtrW(window, GWL_EXSTYLE);
    const bool hideFromTaskbar = (viewport->Flags & ImGuiViewportFlags_NoTaskBarIcon) != 0;
    const LONG_PTR windowStyle = hideFromTaskbar
        ? (extendedStyle | WS_EX_TOOLWINDOW) & ~static_cast<LONG_PTR>(WS_EX_APPWINDOW)
        : (extendedStyle | WS_EX_APPWINDOW) & ~static_cast<LONG_PTR>(WS_EX_TOOLWINDOW);
    SetWindowLongPtrChecked(window, GWL_EXSTYLE, windowStyle);
    const auto previousProc = reinterpret_cast<WNDPROC>(GetWindowLongPtrW(window, GWLP_WNDPROC));
    const auto [entry, inserted] = previousViewportWindowProcs.emplace(window, previousProc);
    if (!inserted) {
        throw std::runtime_error("An ImGui viewport already has a mouse-activation hook.");
    }
    try {
        SetWindowLongPtrChecked(window, GWLP_WNDPROC,
                                reinterpret_cast<LONG_PTR>(ViewportWindowProc));
    } catch (const std::runtime_error&) {
        previousViewportWindowProcs.erase(entry);
        throw;
    }
    if (!SetWindowPos(window, nullptr, 0, 0, 0, 0,
                      SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED)) {
        throw std::runtime_error("Could not refresh an ImGui viewport window style (Win32 error " +
                                 std::to_string(GetLastError()) + ").");
    }
}

LRESULT CALLBACK ViewportWindowProc(HWND window, UINT message, WPARAM wparam, LPARAM lparam) {
    const auto found = previousViewportWindowProcs.find(window);
    if (found == previousViewportWindowProcs.end()) {
        return DefWindowProcW(window, message, wparam, lparam);
    }
    const auto previousProc = found->second;
    if (message == WM_MOUSEACTIVATE) {
        return MA_ACTIVATE;
    }
    if (GetWindowLongPtrW(window, GWL_STYLE) & WS_THICKFRAME) { // a map
        if (message == WM_NCCALCSIZE || message == WM_NCPAINT) return 0;
        if (message == WM_NCACTIVATE) return TRUE;
        if (message == WM_GETMINMAXINFO) { // SDL doesn't know that it can be resized and allows only its current size
            auto* info = reinterpret_cast<MINMAXINFO*>(lparam);
            info->ptMinTrackSize = {documentMinWidth, documentMinHeight};
            return 0;
        }
        if (message == WM_SYSCOMMAND && (wparam & 0xFFF0) == SC_MAXIMIZE) {
            int count{};
            if (auto** windows = SDL_GetWindows(&count)) {
                for (int i = 0; i < count; ++i) {
                    const auto properties = SDL_GetWindowProperties(windows[i]);
                    if (SDL_GetPointerProperty(properties, SDL_PROP_WINDOW_WIN32_HWND_POINTER, nullptr) == window)
                        SDL_SetBooleanProperty(properties, "WapMap.maximize", true);
                }
                SDL_free(windows);
            }
            return 0;
        }
    }
    if (message == WM_NCDESTROY) {
        previousViewportWindowProcs.erase(found);
    }
    return CallWindowProcW(previousProc, window, message, wparam, lparam);
}
#else
void ConfigurePlatformWindow(ImGuiViewport* viewport) {
    originalCreatePlatformWindow(viewport);
    if (!viewport->PlatformHandle) {
        throw std::runtime_error(std::string("Could not create an ImGui viewport window: ") + SDL_GetError());
    }
}
#endif

// The windows of maps have no frame of the system, so a part of their inside is used to resize them.
SDL_HitTestResult SDLCALL DocumentHitTest(SDL_Window* window, const SDL_Point* area, void*) {
    if (ImGui::GetCurrentContext()->MovingWindow ||
        SDL_GetBooleanProperty(SDL_GetWindowProperties(window), "WapMap.maximized", false)) {
        return SDL_HITTEST_NORMAL;
    }
    constexpr int border = 7, corner = 22;
    int width{}, height{};
    SDL_GetWindowSize(window, &width, &height);
    const int right = width - 1 - area->x, bottom = height - 1 - area->y;
    if (std::min({area->x, area->y, right, bottom}) >= border) return SDL_HITTEST_NORMAL;
    if (area->y < corner && area->x < corner) return SDL_HITTEST_RESIZE_TOPLEFT;
    if (area->y < corner && right < corner) return SDL_HITTEST_RESIZE_TOPRIGHT;
    if (bottom < corner && area->x < corner) return SDL_HITTEST_RESIZE_BOTTOMLEFT;
    if (bottom < corner && right < corner) return SDL_HITTEST_RESIZE_BOTTOMRIGHT;
    if (area->x < border) return SDL_HITTEST_RESIZE_LEFT;
    if (right < border) return SDL_HITTEST_RESIZE_RIGHT;
    return area->y < border ? SDL_HITTEST_RESIZE_TOP : SDL_HITTEST_RESIZE_BOTTOM;
}

void CreatePlatformWindow(ImGuiViewport* viewport) {
    ConfigurePlatformWindow(viewport);
    if (viewport->Flags & ImGuiViewportFlags_NoTaskBarIcon) return;
    auto* window = SDL_GetWindowFromID(static_cast<SDL_WindowID>(reinterpret_cast<std::uintptr_t>(viewport->PlatformHandle)));
#ifdef _WIN32
    MakeWin32WindowResizable(static_cast<HWND>(viewport->PlatformHandleRaw));
#else
    SDL_SetWindowResizable(window, true);
#endif
    SDL_SetWindowMinimumSize(window, documentMinWidth, documentMinHeight);
    SDL_SetWindowHitTest(window, DocumentHitTest, nullptr);
}

void RenderPlatformWindow(ImGuiViewport* viewport, void* argument) {
    UseTextureFilters(viewport->DrawData);
    originalRenderPlatformWindow(viewport, argument);
}

void InstallPlatformWindowHooks() {
    auto& platformIO = ImGui::GetPlatformIO();
    originalCreatePlatformWindow = platformIO.Platform_CreateWindow;
    originalRenderPlatformWindow = platformIO.Renderer_RenderWindow;
    if (!originalCreatePlatformWindow || !originalRenderPlatformWindow) {
        throw std::runtime_error("The ImGui platform backend does not support detached viewports.");
    }
    platformIO.Platform_CreateWindow = CreatePlatformWindow;
    platformIO.Renderer_RenderWindow = RenderPlatformWindow;
}

void ShutdownImGui() {
    ImGui_ImplOpenGL3_Shutdown();
    ImGui_ImplSDL3_Shutdown();
    ImGui::DestroyContext();
    originalCreatePlatformWindow = nullptr;
    originalRenderPlatformWindow = nullptr;
}

// Other systems keep them above their parent window, and raising a window there would also activate it.
#ifdef _WIN32
// Menus and dialogs of the main window or a map are drawn in it, so a tool window over them has to wait below it.
HWND WindowOfCoveredPopup(const ImGuiViewportP* viewport) {
    if (viewport->Window && viewport->Window->Flags & (ImGuiWindowFlags_Popup | ImGuiWindowFlags_Tooltip)) return nullptr;
    for (const auto& popup : ImGui::GetCurrentContext()->OpenPopupStack) {
        if (!popup.Window || !popup.Window->Active || !popup.Window->Viewport) continue;
        const auto* owner = popup.Window->Viewport;
        if ((owner == ImGui::GetMainViewport() || (owner->Flags & ImGuiViewportFlags_NoTaskBarIcon) == 0) &&
            popup.Window->Rect().Overlaps(viewport->GetMainRect()))
            return static_cast<HWND>(owner->PlatformHandleRaw);
    }
    return nullptr;
}

void PlaceWindowBelow(const HWND window, const HWND above) {
    SetWindowPos(window, above, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE | SWP_NOOWNERZORDER);
}

// Tool windows stay above the main window and all detached maps, also the one that was just clicked.
void KeepToolWindowsAboveMaps() {
    const auto& viewports = ImGui::GetCurrentContext()->Viewports;
    const auto main = static_cast<HWND>(viewports[0]->PlatformHandleRaw);
    HWND highestMap = nullptr;
    std::vector<HWND> covered; // from the highest one
    for (HWND window = GetTopWindow(nullptr); window; window = GetWindow(window, GW_HWNDNEXT)) {
        const auto found = std::find_if(viewports.begin(), viewports.end(),
                                        [&](const auto* viewport) { return viewport->PlatformHandleRaw == window; });
        if (found == viewports.end() || !IsWindowVisible(window) || IsIconic(window)) continue;
        if (window == main || ((*found)->Flags & ImGuiViewportFlags_NoTaskBarIcon) == 0) {
            if (!highestMap) highestMap = window;
        } else if (WindowOfCoveredPopup(*found)) {
            if (!highestMap) covered.insert(covered.begin(), window);
        } else if (highestMap) covered.push_back(window);
    }
    if (!highestMap) return;
    for (const auto window : covered) {
        const auto found = std::find_if(viewports.begin(), viewports.end(),
                                        [&](const auto* viewport) { return viewport->PlatformHandleRaw == window; });
        if (const HWND owner = WindowOfCoveredPopup(*found)) {
            PlaceWindowBelow(window, owner);
            continue;
        }
        const HWND above = GetWindow(highestMap, GW_HWNDPREV);
        const bool alwaysOnTop = above && GetWindowLongPtr(above, GWL_EXSTYLE) & WS_EX_TOPMOST;
        PlaceWindowBelow(window, above && !alwaysOnTop ? above : HWND_TOP);
    }
}
#endif
#endif

#ifndef _WIN32
// Punctuation depends on the layout, while a key without a Latin letter keeps the one from its position.
int MapLayoutKey(const SDL_KeyboardEvent& event) {
    if (event.key >= SDLK_A && event.key <= SDLK_Z) return HGEK_A + static_cast<int>(event.key - SDLK_A);
    if (event.scancode == SDL_SCANCODE_0) return HGEK_0;
    if (event.scancode >= SDL_SCANCODE_1 && event.scancode <= SDL_SCANCODE_9) {
        return HGEK_1 + (event.scancode - SDL_SCANCODE_1);
    }
    switch (event.key) {
    case SDLK_SEMICOLON: return HGEK_SEMICOLON;
    case SDLK_EQUALS: return HGEK_EQUALS;
    case SDLK_COMMA: return HGEK_COMMA;
    case SDLK_MINUS: return HGEK_MINUS;
    case SDLK_PERIOD: return HGEK_PERIOD;
    case SDLK_SLASH: return HGEK_SLASH;
    case SDLK_GRAVE: return HGEK_GRAVE;
    case SDLK_LEFTBRACKET: return HGEK_LBRACKET;
    case SDLK_BACKSLASH: return HGEK_BACKSLASH;
    case SDLK_RIGHTBRACKET: return HGEK_RBRACKET;
    case SDLK_APOSTROPHE: return HGEK_APOSTROPHE;
    default: break;
    }
    if (event.scancode >= SDL_SCANCODE_A && event.scancode <= SDL_SCANCODE_Z) {
        return HGEK_A + (event.scancode - SDL_SCANCODE_A);
    }
    return HGEK_NO_KEY;
}
#endif

// HGE key codes are Windows virtual keys. Translating the hardware scan code
// follows the active keyboard layout, exactly like the original WM_KEYDOWN.
int MapKeyboardKey(const SDL_KeyboardEvent& event) {
    switch (event.scancode) {
    case SDL_SCANCODE_LCTRL:
    case SDL_SCANCODE_RCTRL: return HGEK_CTRL;
    case SDL_SCANCODE_LSHIFT:
    case SDL_SCANCODE_RSHIFT: return HGEK_SHIFT;
    case SDL_SCANCODE_LALT:
    case SDL_SCANCODE_RALT: return HGEK_ALT;
    case SDL_SCANCODE_LGUI: return HGEK_LWIN;
    case SDL_SCANCODE_RGUI: return HGEK_RWIN;
    case SDL_SCANCODE_APPLICATION: return HGEK_APPS;
    case SDL_SCANCODE_PAUSE: return HGEK_PAUSE;
    case SDL_SCANCODE_PRINTSCREEN: return HGEK_PRTSCR;
    case SDL_SCANCODE_NUMLOCKCLEAR: return HGEK_NUMLOCK;
    case SDL_SCANCODE_SCROLLLOCK: return HGEK_SCROLLLOCK;
    case SDL_SCANCODE_CAPSLOCK: return HGEK_CAPSLOCK;
    case SDL_SCANCODE_ESCAPE: return HGEK_ESCAPE;
    case SDL_SCANCODE_SPACE: return HGEK_SPACE;
    case SDL_SCANCODE_RETURN:
    case SDL_SCANCODE_KP_ENTER: return HGEK_ENTER;
    case SDL_SCANCODE_BACKSPACE: return HGEK_BACKSPACE;
    case SDL_SCANCODE_TAB: return HGEK_TAB;
    case SDL_SCANCODE_PAGEUP: return HGEK_PGUP;
    case SDL_SCANCODE_PAGEDOWN: return HGEK_PGDN;
    case SDL_SCANCODE_END: return HGEK_END;
    case SDL_SCANCODE_HOME: return HGEK_HOME;
    case SDL_SCANCODE_INSERT: return HGEK_INSERT;
    case SDL_SCANCODE_DELETE: return HGEK_DELETE;
    case SDL_SCANCODE_LEFT: return HGEK_LEFT;
    case SDL_SCANCODE_RIGHT: return HGEK_RIGHT;
    case SDL_SCANCODE_UP: return HGEK_UP;
    case SDL_SCANCODE_DOWN: return HGEK_DOWN;
    case SDL_SCANCODE_KP_PLUS: return HGEK_ADD;
    case SDL_SCANCODE_KP_MINUS: return HGEK_SUBTRACT;
    case SDL_SCANCODE_KP_MULTIPLY: return HGEK_MULTIPLY;
    case SDL_SCANCODE_KP_DIVIDE: return HGEK_DIVIDE;
    default: break;
    }
    if (event.scancode >= SDL_SCANCODE_F1 && event.scancode <= SDL_SCANCODE_F12) {
        return HGEK_F1 + (event.scancode - SDL_SCANCODE_F1);
    }
    // Windows sends navigation keys from the numeric pad without Num Lock.
    if (event.scancode >= SDL_SCANCODE_KP_1 && event.scancode <= SDL_SCANCODE_KP_PERIOD) {
        const int index = event.scancode - SDL_SCANCODE_KP_1;
        constexpr int digits[]{HGEK_NUMPAD1, HGEK_NUMPAD2, HGEK_NUMPAD3, HGEK_NUMPAD4,
                               HGEK_NUMPAD5, HGEK_NUMPAD6, HGEK_NUMPAD7, HGEK_NUMPAD8,
                               HGEK_NUMPAD9, HGEK_NUMPAD0, HGEK_DECIMAL};
        constexpr int navigation[]{HGEK_END, HGEK_DOWN, HGEK_PGDN, HGEK_LEFT, HGEK_NO_KEY,
                                   HGEK_RIGHT, HGEK_HOME, HGEK_UP, HGEK_PGUP, HGEK_INSERT,
                                   HGEK_DELETE};
        const bool numeric = (event.mod & SDL_KMOD_NUM) != 0 && (event.mod & SDL_KMOD_SHIFT) == 0;
        return numeric ? digits[index] : navigation[index];
    }
#ifndef _WIN32
    return MapLayoutKey(event);
#else
    if (event.raw) {
        const auto key = MapVirtualKeyW(event.raw, MAPVK_VSC_TO_VK_EX);
        return key < 256 ? static_cast<int>(key) : HGEK_NO_KEY;
    }
    // Injected events may lack a scan code.
    if (event.key >= SDLK_A && event.key <= SDLK_Z) return HGEK_A + static_cast<int>(event.key - SDLK_A);
    if (event.key >= SDLK_0 && event.key <= SDLK_9) return HGEK_0 + static_cast<int>(event.key - SDLK_0);
    return HGEK_NO_KEY;
#endif
}

int MapMouseButton(const Uint8 button) {
    switch (button) {
    case SDL_BUTTON_LEFT: return HGEK_LBUTTON;
    case SDL_BUTTON_RIGHT: return HGEK_RBUTTON;
    case SDL_BUTTON_MIDDLE: return HGEK_MBUTTON;
    default: return HGEK_NO_KEY;
    }
}

int MouseButtonIndex(const Uint8 button) {
    for (int index = 0; index < 3; ++index) {
        if (mouseButtons[index] == button) return index;
    }
    return -1;
}

// Characters that Windows reports through WM_CHAR, but SDL leaves to key events.
int GetControlCharacter(const int key, const SDL_Keymod modifiers) {
    switch (key) {
    case HGEK_ENTER: return '\r';
    case HGEK_BACKSPACE: return '\b';
    case HGEK_TAB: return '\t';
    case HGEK_ESCAPE: return 27;
    default: break;
    }
    if ((modifiers & SDL_KMOD_CTRL) && !(modifiers & SDL_KMOD_ALT) &&
        key >= HGEK_A && key <= HGEK_Z) {
        return key - HGEK_A + 1;
    }
    return 0;
}

hgeCallback GetCallback(const std::map<hgeFuncState, hgeCallback>& callbacks,
                        const hgeFuncState state) {
    const auto it = callbacks.find(state);
    return it == callbacks.end() ? nullptr : it->second;
}

}

#ifdef WAPMAP_ENABLE_IMGUI
bool HGE::Impl::CapturePointer(SDL_Point position) const {
    const auto mouse = GetPhysicalMouse(nullptr);
    if (ImGui::GetIO().ConfigFlags & ImGuiConfigFlags_ViewportsEnable) {
        const auto origin = GetWindowOrigin(window);
        position.x += origin.x;
        position.y += origin.y;
    }
    const bool legacyDragging = currentKeys[HGEK_LBUTTON] || currentKeys[HGEK_RBUTTON] || currentKeys[HGEK_MBUTTON];
    bool nativeDragging = false;
    // MouseDownOwned describes the previous click until ImGui handles a new
    // one, so a press it has not seen yet must not count as its drag.
    for (int button = 0; button < 3; ++button)
        nativeDragging |= imguiCapturedMouseButtons[button] ||
            (ImGui::GetIO().MouseDownOwned[button] && ImGui::GetIO().MouseDown[button] &&
             mouse.down(mouseButtons[button]));
    return WapMapImGui::CapturePointerAt({static_cast<float>(position.x), static_cast<float>(position.y)}, legacyDragging, nativeDragging);
}
#endif

HGE::HGE() : impl_(std::make_unique<Impl>()) {}

HGE::~HGE() {
    System_Shutdown();
}

void HGE::Release() {}

bool HGE::System_Initiate() {
    auto& state = *impl_;
    System_Shutdown();

    const auto width = System_GetState(HGE_SCREENWIDTH);
    const auto height = System_GetState(HGE_SCREENHEIGHT);
    if (width <= 0 || height <= 0) {
        state.errorMessage = "Window dimensions must be positive.";
        return false;
    }
    const auto fail = [&](std::string message) {
        System_Shutdown();
        state.errorMessage = std::move(message);
        return false;
    };
    const auto failSDL = [&](const char* action) {
        return fail(std::string(action) + ": " + SDL_GetError());
    };

    SDL_SetMainReady();
    // The editor's bitmap UI has no high-DPI layout; let Windows scale it.
    SDL_SetHint("SDL_WINDOWS_DPI_AWARENESS", "unaware");
    SDL_SetHint(SDL_HINT_VIDEO_ALLOW_SCREENSAVER, "1");
    SDL_SetHint(SDL_HINT_MOUSE_FOCUS_CLICKTHROUGH, "1");
    // Closing always goes through HGE_EXITFUNC, which may ask about unsaved maps.
    SDL_SetHint(SDL_HINT_WINDOWS_CLOSE_ON_ALT_F4, "0");
    SDL_SetHint(SDL_HINT_QUIT_ON_LAST_WINDOW_CLOSE, "0");
    if (!SDL_InitSubSystem(SDL_INIT_VIDEO)) {
        return failSDL("Could not initialize SDL");
    }
    state.videoInitialized = true;
#ifdef _WIN32
    // A window accepts a single drop target and win32.cpp registers its own.
    for (const auto type : {SDL_EVENT_DROP_FILE, SDL_EVENT_DROP_TEXT, SDL_EVENT_DROP_BEGIN,
                            SDL_EVENT_DROP_COMPLETE, SDL_EVENT_DROP_POSITION}) {
        SDL_SetEventEnabled(type, false);
    }
#endif

    SDL_GL_ResetAttributes();
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 0);
    SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);
    SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE, 0);
    const auto titleIt = state.stringStates.find(HGE_TITLE);
    const auto title = titleIt == state.stringStates.end() ? std::string("HGE") : titleIt->second;
    SDL_WindowFlags flags = SDL_WINDOW_OPENGL | SDL_WINDOW_HIDDEN;
    if (!System_GetState(HGE_WINDOWCAPTION)) flags |= SDL_WINDOW_BORDERLESS;
    state.window = SDL_CreateWindow(title.c_str(), width, height, flags);
    if (!state.window) {
        return failSDL("Could not create the application window");
    }
    state.glContext = SDL_GL_CreateContext(state.window);
    if (!state.glContext) {
        return failSDL("OpenGL 3.0 is required, but could not be initialized");
    }
    SDL_GL_SetSwapInterval(System_GetState(HGE_FPS) == HGEFPS_VSYNC ? 1 : 0);
    std::string graphicsError;
    if (!CreateGraphicsDevice(graphicsError)) {
        return fail(graphicsError);
    }
    state.graphics.window = state.window;

#ifdef _WIN32
    const auto handle = GetNativeWindow(state.window);
    if (const auto icon = LoadIcon(GetModuleHandle(nullptr), MAKEINTRESOURCE(100))) {
        SendMessage(handle, WM_SETICON, ICON_BIG, reinterpret_cast<LPARAM>(icon));
        SendMessage(handle, WM_SETICON, ICON_SMALL, reinterpret_cast<LPARAM>(icon));
    }
    if (!InstallWin32WindowFeatures(handle, this, System_GetState(HGE_ACCEPTFILES))) {
        return fail("Could not install Win32 window hooks or file-drop support.");
    }
#else
    if (!InstallDesktopWindowFeatures(state.window, this)) {
        return failSDL("Could not make the window resizable");
    }
#endif

#ifdef WAPMAP_ENABLE_IMGUI
    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    auto& io = ImGui::GetIO();
    io.ConfigFlags |= ImGuiConfigFlags_DockingEnable | ImGuiConfigFlags_ViewportsEnable |
                      ImGuiConfigFlags_NavEnableKeyboard;
    io.ConfigViewportsNoTaskBarIcon = true;
    io.ConfigViewportsNoAutoMerge = false;
    io.ConfigViewportsNoDecoration = true;
    ImGui_ImplSDL3_InitForOpenGL(state.window, state.glContext);
    ImGui_ImplOpenGL3_Init("#version 130");
    state.imguiInitialized = true;
    try {
        InstallPlatformWindowHooks();
    } catch (const std::exception& error) {
        return fail(error.what());
    }
    WapMapImGui::ApplyTheme();
#endif

    SDL_ShowWindow(state.window);
    SDL_StartTextInput(state.window);
    const auto mouse = GetPhysicalMouse(state.window);
    state.mouseX = mouse.client.x;
    state.mouseY = mouse.client.y;
    state.mouseOver = mouse.client.x >= 0 && mouse.client.y >= 0 &&
                      mouse.client.x < width && mouse.client.y < height;
    state.applicationFocused = HasFocus(state.window);
    state.applicationStart = state.frameStart = state.fpsStart = SDL_GetTicksNS();
    state.delta = 0.f;
    state.fps = 0;
    state.framesSinceFpsUpdate = 0;
    state.errorMessage.clear();
    state.closed = false;
    state.initialized = true;
    return true;
}

void HGE::System_Shutdown() {
    auto& state = *impl_;
    CloseAudio(state.audio);
#ifdef WAPMAP_ENABLE_IMGUI
    if (state.imguiInitialized) {
        ShutdownImGui();
        state.imguiInitialized = false;
    }
#endif
    state.graphics = {};
    if (state.glContext) {
        DestroyGraphicsDevice();
        SDL_GL_DestroyContext(state.glContext);
        state.glContext = nullptr;
    }
    if (state.window) {
#ifdef _WIN32
        RemoveWin32WindowFeatures(GetNativeWindow(state.window));
#endif
        SDL_DestroyWindow(state.window);
        state.window = nullptr;
    }
    if (state.videoInitialized) {
        SDL_QuitSubSystem(SDL_INIT_VIDEO);
        state.videoInitialized = false;
    }
    state.initialized = false;
}

bool HGE::System_Start() {
    if (!impl_->initialized) {
        impl_->errorMessage = "System_Initiate must succeed before System_Start.";
        return false;
    }
    const SDL_EventFilter watch = [](void* hge, SDL_Event* event) {
        if (event->type == SDL_EVENT_WINDOW_EXPOSED && event->window.data1 == 1) // in the middle of resizing
            static_cast<HGE*>(hge)->DrawWhileResizing(event->window.windowID);
        return true;
    };
    SDL_AddEventWatch(watch, this);
    while (!impl_->closed && RunOneFrame()) {}
    SDL_RemoveEventWatch(watch, this);
    // Textures are released by their owners later, so keep the OpenGL context
    // until System_Shutdown and only take the window off the screen.
    impl_->closed = true;
    SDL_HideWindow(impl_->window);
    return true;
}

char* HGE::System_GetErrorMessage() {
    return impl_->errorMessage.data();
}

void HGE::System_Log(const char*, ...) {}

std::vector<std::string>& HGE::System_GetDraggedFiles() {
    return impl_->draggedFiles;
}

void HGE::System_GetDroppedFilesPosition(int* x, int* y) {
#ifdef _WIN32
    GetWin32DroppedFilesPosition(x, y);
#else
    GetDesktopDroppedFilesPosition(x, y);
#endif
}

void HGE::System_DoManualMainLoop() {
    if (impl_->initialized && !impl_->closed) {
        RunOneFrame();
    }
}

void HGE::System_SetState(const hgeBoolState state, const bool value) {
    impl_->boolStates[state] = value;
}

void HGE::System_SetState(const hgeFuncState state, const hgeCallback value) {
    impl_->callbacks[state] = value;
}

#ifdef _WIN32
void HGE::System_SetState(hgeHwndState, HWND) {}

HWND HGE::System_GetState(const hgeHwndState state) {
    return state == HGE_HWND ? GetNativeWindow(impl_->window) : nullptr;
}
#endif

void HGE::System_SetState(const hgeIntState state, const int value) {
    const int previous = std::exchange(impl_->intStates[state], value);
    if (state == HGE_FPS && value != previous && impl_->glContext) {
        SDL_GL_SetSwapInterval(value == HGEFPS_VSYNC ? 1 : 0);
    }
    if (state == HGE_FXVOLUME) {
        SetMasterVolume(impl_->audio, value);
    }
}

void HGE::System_SetState(const hgeStringState state, const char* value) {
    if (state == HGE_ICON) {
        return;
    }
    if (value) {
        impl_->stringStates[state] = value;
        if (state == HGE_TITLE && impl_->window) {
            SDL_SetWindowTitle(impl_->window, value);
        }
    } else {
        impl_->stringStates.erase(state);
    }
}

bool HGE::System_GetState(const hgeBoolState state) {
    const auto it = impl_->boolStates.find(state);
    if (it != impl_->boolStates.end()) {
        return it->second;
    }

    switch (state) {
    case HGE_WINDOWED:
    case HGE_TEXTUREFILTER:
    case HGE_USESOUND:
    case HGE_HIDEMOUSE:
    case HGE_SHOWSPLASH:
        return true;
    default:
        return false;
    }
}

hgeCallback HGE::System_GetState(const hgeFuncState state) {
    return GetCallback(impl_->callbacks, state);
}

SDL_Window* HGE::System_GetWindow() {
    return impl_->window;
}

int HGE::System_GetState(const hgeIntState state) {
    const auto it = impl_->intStates.find(state);
    return it == impl_->intStates.end() ? 0 : it->second;
}

const char* HGE::System_GetState(const hgeStringState state) {
    const auto it = impl_->stringStates.find(state);
    return it == impl_->stringStates.end() ? nullptr : it->second.c_str();
}

void HGE::Input_GetMousePos(float* x, float* y) {
    const auto& state = *impl_;
    if (x) *x = static_cast<float>(state.mouseX);
    if (y) *y = static_cast<float>(state.mouseY);
}

void HGE::Input_SetMousePos(const float x, const float y) {
    if (impl_->window) {
        SDL_WarpMouseInWindow(impl_->window, x, y);
        impl_->mouseX = static_cast<int>(x);
        impl_->mouseY = static_cast<int>(y);
    }
}

#ifdef WAPMAP_ENABLE_IMGUI
void HGE::Input_SetMouseStateOverride(const float x, const float y, const bool left,
                                      const bool right, const bool middle, const int wheel) {
    auto& state = *impl_;
    const auto isMouseKey = [](const int key) {
        return key == HGEK_LBUTTON || key == HGEK_RBUTTON || key == HGEK_MBUTTON;
    };
    std::erase_if(state.inputEvents, [&](const hgeInputEvent& event) {
        return event.type == INPUT_MOUSEMOVE || event.type == INPUT_MOUSEWHEEL ||
               event.type == INPUT_MBUTTONDOWN || event.type == INPUT_MBUTTONUP ||
               ((event.type == INPUT_KEYDOWN || event.type == INPUT_KEYUP) && isMouseKey(event.key));
    });

    state.mouseX = static_cast<int>(x);
    state.mouseY = static_cast<int>(y);
    state.mouseOver = true;
    state.mouseWheel = wheel;
    state.inputEvents.push_back({INPUT_MOUSEMOVE, 0, 0, 0, 0, x, y});

    const int keys[]{HGEK_LBUTTON, HGEK_RBUTTON, HGEK_MBUTTON};
    const bool buttons[]{left, right, middle};
    for (int i = 0; i < 3; ++i) {
        const auto index = static_cast<size_t>(keys[i]);
        const bool wasDown = state.previousKeys[index];
        state.currentKeys[index] = buttons[i];
        state.pressedKeys[index] = buttons[i] && !wasDown;
        state.releasedKeys[index] = !buttons[i] && wasDown;
        if (buttons[i] != wasDown) {
            const int flags = (state.currentKeys[HGEK_SHIFT] ? HGEINP_SHIFT : 0) |
                              (state.currentKeys[HGEK_CTRL] ? HGEINP_CTRL : 0) |
                              (state.currentKeys[HGEK_ALT] ? HGEINP_ALT : 0);
            state.inputEvents.push_back({buttons[i] ? INPUT_MBUTTONDOWN : INPUT_MBUTTONUP,
                                         keys[i], flags, 0, 0, x, y});
        }
    }
    if (wheel != 0) state.inputEvents.push_back({INPUT_MOUSEWHEEL, 0, 0, 0, wheel, x, y});
}

void HGE::Input_GetPhysicalMousePos(float* x, float* y) {
    const auto& state = *impl_;
    if (x) *x = static_cast<float>(state.physicalMouseX);
    if (y) *y = static_cast<float>(state.physicalMouseY);
}

void HGE::Input_GetPhysicalMouseScreenPos(float* x, float* y) {
    const auto& state = *impl_;
    if (x) *x = static_cast<float>(state.physicalMouseScreenX);
    if (y) *y = static_cast<float>(state.physicalMouseScreenY);
}

void HGE::Input_SetPhysicalMouseScreenPos(const float x, const float y) {
    SDL_WarpMouseGlobal(x, y);
}

void HGE::Input_GetPhysicalMouseButtons(bool* left, bool* right, bool* middle) {
    const auto mouse = GetPhysicalMouse(nullptr);
    if (left) *left = mouse.down(SDL_BUTTON_LEFT);
    if (right) *right = mouse.down(SDL_BUTTON_RIGHT);
    if (middle) *middle = mouse.down(SDL_BUTTON_MIDDLE);
}

void HGE::Input_SetKeyboardCaptureOverride(const bool enabled) {
    impl_->imguiKeyboardCaptureOverride = enabled;
}

void HGE::Input_SetSharedKeys(std::vector<int> keys) {
    impl_->sharedKeys = std::move(keys);
}
#endif

int HGE::Input_GetMouseWheel() {
    return impl_->mouseWheel;
}

bool HGE::Input_IsMouseOver() {
    return impl_->mouseOver;
}

bool HGE::Input_KeyDown(const int key) {
    return key >= 0 && key < static_cast<int>(impl_->pressedKeys.size())
           && (impl_->pressedKeys[static_cast<size_t>(key)]
               || (impl_->currentKeys[static_cast<size_t>(key)]
                   && !impl_->previousKeys[static_cast<size_t>(key)]));
}

bool HGE::Input_KeyUp(const int key) {
    return key >= 0 && key < static_cast<int>(impl_->releasedKeys.size())
           && (impl_->releasedKeys[static_cast<size_t>(key)]
               || (!impl_->currentKeys[static_cast<size_t>(key)]
                   && impl_->previousKeys[static_cast<size_t>(key)]));
}

bool HGE::Input_GetKeyState(const int key) {
    return key >= 0 && key < static_cast<int>(impl_->currentKeys.size())
           && impl_->currentKeys[static_cast<size_t>(key)];
}

int HGE::Input_GetChar() {
    return impl_->inputChar;
}

bool HGE::Input_GetEvent(hgeInputEvent* event) {
    if (!event || impl_->inputEvents.empty()) {
        return false;
    }
    *event = impl_->inputEvents.front();
    impl_->inputEvents.pop_front();
    return true;
}

int HGE::Random_Int(const int min, const int max) {
    if (min > max) {
        throw std::invalid_argument("Random_Int requires min <= max.");
    }
    return std::uniform_int_distribution<int>(min, max)(impl_->random);
}

float HGE::Random_Float(const float min, const float max) {
    if (!(min <= max)) {
        throw std::invalid_argument("Random_Float requires min <= max.");
    }
    return std::uniform_real_distribution<float>(min, max)(impl_->random);
}

float HGE::Timer_GetTime() {
    return SecondsSince(impl_->applicationStart);
}

float HGE::Timer_GetDelta() {
    return impl_->delta;
}

float HGE::Timer_GetDeltaRealtime() {
    return impl_->delta;
}

int HGE::Timer_GetFPS() {
    return impl_->fps;
}

// Windows runs its own loop while the edge of a window is dragged, so RunOneFrame
// doesn't return until the button is released. SDL reports from inside that loop
// that the window has to be drawn, but only to event watchers.
void HGE::DrawWhileResizing(const unsigned windowId) {
    auto& state = *impl_;
    if (state.closed || state.drawing) return;
    if (windowId == SDL_GetWindowID(state.window)) {
        int width{}, height{};
        SDL_GetWindowSize(state.window, &width, &height);
        if (width != state.intStates[HGE_SCREENWIDTH] || height != state.intStates[HGE_SCREENHEIGHT]) {
            state.intStates[HGE_SCREENWIDTH] = width;
            state.intStates[HGE_SCREENHEIGHT] = height;
            if (const auto callback = GetCallback(state.callbacks, HGE_RESIZEFUNC)) callback();
        }
    }
#ifdef WAPMAP_ENABLE_IMGUI
    else if (auto* viewport = state.imguiInitialized ? ImGui::FindViewportByPlatformHandle(
                 reinterpret_cast<void*>(static_cast<std::uintptr_t>(windowId))) : nullptr) {
        // The events with the new bounds of a detached map are still in the queue.
        viewport->PlatformRequestMove = viewport->PlatformRequestResize = true;
    }
#endif
    DrawFrame(true);
}

// While resizing, the cursor belongs to the system.
void HGE::DrawFrame(const bool resizing) {
    auto& state = *impl_;
    state.drawing = true;
#ifdef WAPMAP_ENABLE_IMGUI
    if (state.imguiInitialized) {
        // Legacy frame callbacks can run modal loops. Start NewFrame only after
        // those callbacks finish, and preserve the cursor selected by guichan.
        auto& io = ImGui::GetIO();
        // A native dialog can swallow the release of a button pressed before it opened.
        const auto currentMouse = GetPhysicalMouse(state.window);
        for (int button = 0; button < 3; ++button) {
            if (io.MouseDown[button] && !currentMouse.down(mouseButtons[button])) {
                io.AddMouseButtonEvent(button, false);
            }
        }
        const bool imguiCursor = !resizing && state.CapturePointer(currentMouse.client);
        // ImGui sets its cursor only when it changes, so bring it back after a legacy one.
        if (!resizing && imguiCursor != state.imguiOwnsCursor) {
            state.imguiOwnsCursor = imguiCursor;
            if (!imguiCursor) state.imguiCursor = SDL_GetCursor();
            SDL_SetCursor(imguiCursor && state.imguiCursor ? state.imguiCursor : SDL_GetDefaultCursor());
        }
        const auto savedFlags = io.ConfigFlags;
        if (!imguiCursor) io.ConfigFlags |= ImGuiConfigFlags_NoMouseCursorChange;
        ImGui_ImplOpenGL3_NewFrame();
        ImGui_ImplSDL3_NewFrame();
        ImGui::NewFrame();
        WapMapImGui::ClampMovingWindowToMonitorWorkArea();
        io.ConfigFlags = savedFlags;
        // ImGui stops text input together with its own fields, but the legacy
        // ones need it as well.
        if (!SDL_TextInputActive(state.window)) SDL_StartTextInput(state.window);
    }
#endif
    ClearBackbuffer(state.graphics);
    if (const auto renderCallback = GetCallback(state.callbacks, HGE_RENDERFUNC)) {
        renderCallback();
    }
#ifdef WAPMAP_ENABLE_IMGUI
    if (state.imguiInitialized) {
        ImGui::Render();
        UseTextureFilters(ImGui::GetDrawData());
        ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
        ImGui::UpdatePlatformWindows();
        ImGui::RenderPlatformWindowsDefault();
        SDL_GL_MakeCurrent(state.window, state.glContext);
#ifdef _WIN32
        KeepToolWindowsAboveMaps();
#endif
    }
#endif
    SDL_GL_SwapWindow(state.window);
    state.drawing = false;
}

bool HGE::RunOneFrame() {
    auto& state = *impl_;
    const auto frameStart = SDL_GetTicksNS();
    state.delta = SecondsSince(state.frameStart, frameStart);
    state.frameStart = frameStart;
    state.previousKeys = state.currentKeys;
    state.pressedKeys.fill(false);
    state.releasedKeys.fill(false);
    state.inputEvents.clear();
    state.inputChar = 0;
    state.mouseWheel = 0;

    const auto queueInputEvent = [&state](const int type, const int key, int flags,
                                          const int chr, const int wheel,
                                          const int x, const int y) {
        if (state.currentKeys[HGEK_SHIFT]) flags |= HGEINP_SHIFT;
        if (state.currentKeys[HGEK_CTRL]) flags |= HGEINP_CTRL;
        if (state.currentKeys[HGEK_ALT]) flags |= HGEINP_ALT;
        const auto modifiers = SDL_GetModState();
        if (modifiers & SDL_KMOD_CAPS) flags |= HGEINP_CAPSLOCK;
        if (modifiers & SDL_KMOD_SCROLL) flags |= HGEINP_SCROLLLOCK;
        if (modifiers & SDL_KMOD_NUM) flags |= HGEINP_NUMLOCK;
        state.inputEvents.push_back({type, key, flags, chr, wheel,
                                     static_cast<float>(x), static_cast<float>(y)});
    };
    const auto updateKey = [&state, &queueInputEvent](const int key, const bool down,
                                                      const bool repeated, const int eventType,
                                                      const int x, const int y, const int chr = 0) {
        if (key <= HGEK_NO_KEY || key >= static_cast<int>(state.currentKeys.size())) {
            return;
        }
        const auto index = static_cast<size_t>(key);
        if (down) {
            if (!state.currentKeys[index]) {
                state.currentKeys[index] = true;
                state.pressedKeys[index] = !repeated;
            }
        } else if (state.currentKeys[index]) {
            state.currentKeys[index] = false;
            state.releasedKeys[index] = true;
        }
        queueInputEvent(eventType, key, repeated ? HGEINP_REPEAT : 0, chr, 0, x, y);
    };
    const auto updateModifierState = [&state](const SDL_Scancode key, const bool down) {
        if (key == SDL_SCANCODE_LSHIFT) state.leftShift = down;
        if (key == SDL_SCANCODE_RSHIFT) state.rightShift = down;
        if (key == SDL_SCANCODE_LCTRL) state.leftControl = down;
        if (key == SDL_SCANCODE_RCTRL) state.rightControl = down;
        if (key == SDL_SCANCODE_LALT) state.leftAlt = down;
        if (key == SDL_SCANCODE_RALT) state.rightAlt = down;
        const auto updateAggregate = [&state](const int code, const bool isDown) {
            const auto index = static_cast<size_t>(code);
            if (!state.currentKeys[index] && isDown) {
                state.pressedKeys[index] = true;
            } else if (state.currentKeys[index] && !isDown) {
                state.releasedKeys[index] = true;
            }
            state.currentKeys[index] = isDown;
        };
        updateAggregate(HGEK_SHIFT, state.leftShift || state.rightShift);
        updateAggregate(HGEK_CTRL, state.leftControl || state.rightControl);
        updateAggregate(HGEK_ALT, state.leftAlt || state.rightAlt);
    };

    const auto mainWindowId = SDL_GetWindowID(state.window);
    const auto toPoint = [](const float x, const float y) {
        return SDL_Point{static_cast<int>(x), static_cast<int>(y)};
    };
    SDL_Event event;
    while (!state.closed && SDL_PollEvent(&event)) {
        const auto* eventWindow = SDL_GetWindowFromEvent(&event);
#ifdef WAPMAP_ENABLE_IMGUI
        ImGui_ImplSDL3_ProcessEvent(&event);
#endif
        // Everything below serves the legacy UI, which lives in the main window.
        if (!eventWindow) continue;
        const bool inMainWindow = eventWindow == state.window;
        if (!inMainWindow) {
#ifdef WAPMAP_ENABLE_IMGUI
            // Shortcuts work also in tool windows and maps that are outside of it. Alt+F4 closes only that window.
            if (event.type != SDL_EVENT_KEY_DOWN && event.type != SDL_EVENT_KEY_UP) continue;
            if (event.type == SDL_EVENT_KEY_DOWN && (event.key.mod & SDL_KMOD_ALT) &&
                (event.key.scancode == SDL_SCANCODE_RETURN || event.key.scancode == SDL_SCANCODE_F4)) continue;
#else
            continue;
#endif
        }
        // Legacy widgets only override the cursor for special cases.
        // Restore the default before dispatching each new mouse movement.
        if (event.type == SDL_EVENT_MOUSE_MOTION && !state.imguiOwnsCursor &&
            SDL_GetCursor() != SDL_GetDefaultCursor()) {
            SDL_SetCursor(SDL_GetDefaultCursor());
        }
        const bool isMouseButton = event.type == SDL_EVENT_MOUSE_BUTTON_DOWN ||
                                   event.type == SDL_EVENT_MOUSE_BUTTON_UP;
#ifdef WAPMAP_ENABLE_IMGUI
        const int buttonIndex = isMouseButton ? MouseButtonIndex(event.button.button) : -1;
        if (event.type == SDL_EVENT_KEY_UP &&
            state.imguiCapturedKeyCodes.erase(static_cast<int>(event.key.scancode)) != 0) {
            continue;
        }
        if (event.type == SDL_EVENT_MOUSE_BUTTON_UP && buttonIndex >= 0 &&
            state.imguiCapturedMouseButtons[static_cast<size_t>(buttonIndex)]) {
            state.imguiCapturedMouseButtons[static_cast<size_t>(buttonIndex)] = false;
            continue;
        }
        if ((ImGui::GetIO().WantCaptureKeyboard || !inMainWindow) && !state.imguiKeyboardCaptureOverride) {
            const bool systemShortcut =
                event.type == SDL_EVENT_KEY_DOWN && (event.key.mod & SDL_KMOD_ALT) &&
                (event.key.scancode == SDL_SCANCODE_RETURN || event.key.scancode == SDL_SCANCODE_F4);
            // Undoing, redoing and commands for whole maps work also right after a click on a toolbar or in a window.
            bool mapShortcut = false;
            if (event.type == SDL_EVENT_KEY_DOWN && !ImGui::GetIO().WantTextInput) {
                const auto key = MapKeyboardKey(event.key);
                const bool popup = ImGui::IsPopupOpen("", ImGuiPopupFlags_AnyPopupId | ImGuiPopupFlags_AnyPopupLevel);
                mapShortcut = key == HGEK_CTRL || key == HGEK_SHIFT ||
                    ((event.key.mod & SDL_KMOD_CTRL) && (key == HGEK_Z || key == HGEK_Y ||
                        (!popup && (key == HGEK_S || key == HGEK_O || key == HGEK_N)))) ||
                    (!popup && !(event.key.mod & (SDL_KMOD_CTRL | SDL_KMOD_ALT)) &&
                        std::find(state.sharedKeys.begin(), state.sharedKeys.end(), key) != state.sharedKeys.end());
            }
            if (event.type == SDL_EVENT_KEY_DOWN && !systemShortcut && !mapShortcut) {
                state.imguiCapturedKeyCodes.insert(static_cast<int>(event.key.scancode));
                const auto key = MapKeyboardKey(event.key);
                if (key != HGEK_NO_KEY && state.currentKeys[static_cast<size_t>(key)]) {
                    const bool isModifier =
                        key == HGEK_SHIFT || key == HGEK_CTRL || key == HGEK_ALT;
                    if (isModifier) {
                        updateModifierState(event.key.scancode, false);
                        queueInputEvent(INPUT_KEYUP, key, 0, 0, 0,
                                        state.mouseX, state.mouseY);
                    } else {
                        updateKey(key, false, false, INPUT_KEYUP,
                                  state.mouseX, state.mouseY);
                    }
                }
                continue;
            }
            if (event.type == SDL_EVENT_TEXT_INPUT) {
                continue;
            }
            if (event.type == SDL_EVENT_KEY_UP) {
                const auto key = MapKeyboardKey(event.key);
                if (key == HGEK_NO_KEY || !state.currentKeys[static_cast<size_t>(key)]) {
                    continue;
                }
            }
        }
        if (event.type == SDL_EVENT_MOUSE_MOTION || event.type == SDL_EVENT_MOUSE_WHEEL || isMouseButton) {
            const SDL_Point pointerPosition =
                event.type == SDL_EVENT_MOUSE_MOTION ? toPoint(event.motion.x, event.motion.y)
                : event.type == SDL_EVENT_MOUSE_WHEEL ? toPoint(event.wheel.mouse_x, event.wheel.mouse_y)
                                                      : toPoint(event.button.x, event.button.y);
            if (state.CapturePointer(pointerPosition)) {
                if (event.type == SDL_EVENT_MOUSE_MOTION) {
                    state.mouseOver = false;
                    state.mouseX = state.mouseY = -1;
                    queueInputEvent(INPUT_MOUSEMOVE, 0, 0, 0, 0, -1, -1);
                    continue;
                }
                if (event.type == SDL_EVENT_MOUSE_WHEEL) {
                    continue;
                }
                if (event.type == SDL_EVENT_MOUSE_BUTTON_DOWN) {
                    if (buttonIndex >= 0) {
                        state.imguiCapturedMouseButtons[static_cast<size_t>(buttonIndex)] = true;
                    }
                    continue;
                }
                const int key = MapMouseButton(event.button.button);
                if (key == HGEK_NO_KEY || !state.currentKeys[static_cast<size_t>(key)]) {
                    continue;
                }
            }
        }
#endif
        switch (event.type) {
        case SDL_EVENT_WINDOW_CLOSE_REQUESTED: {
            const auto exitCallback = GetCallback(state.callbacks, HGE_EXITFUNC);
            if (!exitCallback || exitCallback()) {
                state.closed = true;
            }
            break;
        }
        case SDL_EVENT_WINDOW_FOCUS_LOST:
            state.imguiCapturedKeyCodes.clear();
            state.imguiCapturedMouseButtons.fill(false);
            for (size_t key = 1; key < state.currentKeys.size(); ++key) {
                if (state.currentKeys[key]) {
                    state.currentKeys[key] = false;
                    state.releasedKeys[key] = true;
                    queueInputEvent(INPUT_KEYUP, static_cast<int>(key), 0, 0, 0,
                                    state.mouseX, state.mouseY);
                }
            }
            state.leftShift = state.rightShift = false;
            state.leftControl = state.rightControl = false;
            state.leftAlt = state.rightAlt = false;
            state.mouseOver = false;
            state.mouseX = state.mouseY = -1;
            queueInputEvent(INPUT_MOUSEMOVE, 0, 0, 0, 0, -1, -1);
#ifndef WAPMAP_ENABLE_IMGUI
            if (const auto callback = GetCallback(state.callbacks, HGE_FOCUSLOSTFUNC)) {
                callback();
            }
#endif
            break;
        case SDL_EVENT_WINDOW_FOCUS_GAINED:
#ifndef WAPMAP_ENABLE_IMGUI
            if (const auto callback = GetCallback(state.callbacks, HGE_FOCUSGAINFUNC)) {
                callback();
            }
#endif
            break;
        case SDL_EVENT_KEY_DOWN: {
            const auto key = MapKeyboardKey(event.key);
            if (key == HGEK_NO_KEY) {
                break;
            }
            const bool repeated = state.currentKeys[static_cast<size_t>(key)];
            const bool isModifier = key == HGEK_SHIFT || key == HGEK_CTRL || key == HGEK_ALT;
            if (isModifier) {
                updateModifierState(event.key.scancode, true);
            }
            const bool alt = (event.key.mod & SDL_KMOD_ALT) != 0;
            if (alt && key == HGEK_ENTER) {
                if (const auto callback = GetCallback(state.callbacks, HGE_FULLSCREENTOGGLEFUNC)) {
                    callback();
                }
                break;
            }
            if (alt && key == HGEK_F4) {
                const auto callback = GetCallback(state.callbacks, HGE_EXITFUNC);
                if (!callback || callback()) {
                    state.closed = true;
                }
                break;
            }
            const auto chr = GetControlCharacter(key, event.key.mod);
            if (chr) state.inputChar = chr;
            if (isModifier) {
                queueInputEvent(INPUT_KEYDOWN, key, repeated ? HGEINP_REPEAT : 0,
                                chr, 0, state.mouseX, state.mouseY);
            } else {
                updateKey(key, true, repeated, INPUT_KEYDOWN, state.mouseX, state.mouseY, chr);
            }
            break;
        }
        case SDL_EVENT_KEY_UP: {
            const auto key = MapKeyboardKey(event.key);
            if (key == HGEK_NO_KEY) {
                break;
            }
            const bool isModifier = key == HGEK_SHIFT || key == HGEK_CTRL || key == HGEK_ALT;
            if (isModifier) {
                updateModifierState(event.key.scancode, false);
                queueInputEvent(INPUT_KEYUP, key, 0, 0, 0, state.mouseX, state.mouseY);
            } else {
                updateKey(key, false, false, INPUT_KEYUP, state.mouseX, state.mouseY);
            }
            break;
        }
        case SDL_EVENT_TEXT_INPUT: {
            const char* text = event.text.text;
            while (const Uint32 character = SDL_StepUTF8(&text, nullptr)) {
                state.inputChar = static_cast<int>(character);
                for (auto it = state.inputEvents.rbegin(); it != state.inputEvents.rend(); ++it) {
                    if (it->type == INPUT_KEYDOWN && it->chr == 0) {
                        it->chr = state.inputChar;
                        break;
                    }
                }
            }
            break;
        }
        case SDL_EVENT_MOUSE_MOTION: {
            const auto position = toPoint(event.motion.x, event.motion.y);
            state.mouseX = position.x;
            state.mouseY = position.y;
            state.mouseOver = true;
            queueInputEvent(INPUT_MOUSEMOVE, 0, 0, 0, 0, position.x, position.y);
            break;
        }
        case SDL_EVENT_WINDOW_MOUSE_ENTER:
            state.mouseOver = true;
            break;
        case SDL_EVENT_WINDOW_MOUSE_LEAVE:
            state.mouseOver = false;
            state.mouseX = state.mouseY = -1;
            queueInputEvent(INPUT_MOUSEMOVE, 0, 0, 0, 0, -1, -1);
            break;
        case SDL_EVENT_MOUSE_BUTTON_DOWN:
        case SDL_EVENT_MOUSE_BUTTON_UP: {
            const auto position = toPoint(event.button.x, event.button.y);
            const int key = MapMouseButton(event.button.button);
            if (key == HGEK_NO_KEY) {
                break;
            }
            if (event.type == SDL_EVENT_MOUSE_BUTTON_DOWN) {
                updateKey(key, true, state.currentKeys[static_cast<size_t>(key)],
                          INPUT_MBUTTONDOWN, position.x, position.y);
            } else {
                updateKey(key, false, false, INPUT_MBUTTONUP, position.x, position.y);
            }
            break;
        }
        case SDL_EVENT_MOUSE_WHEEL: {
            const auto position = toPoint(event.wheel.mouse_x, event.wheel.mouse_y);
            state.mouseX = position.x;
            state.mouseY = position.y;
            state.wheelRemainder += event.wheel.y;
            const auto wheel = static_cast<int>(state.wheelRemainder);
            state.wheelRemainder -= static_cast<float>(wheel);
            state.mouseWheel += wheel;
            if (wheel != 0) {
                queueInputEvent(INPUT_MOUSEWHEEL, 0, 0, 0, wheel, position.x, position.y);
            }
            break;
        }
        case SDL_EVENT_WINDOW_RESIZED:
            state.intStates[HGE_SCREENWIDTH] = event.window.data1;
            state.intStates[HGE_SCREENHEIGHT] = event.window.data2;
            if (const auto callback = GetCallback(state.callbacks, HGE_RESIZEFUNC)) {
                callback();
            }
            break;
#ifndef _WIN32
        case SDL_EVENT_DROP_BEGIN:
        case SDL_EVENT_DROP_FILE:
        case SDL_EVENT_DROP_COMPLETE:
            if (System_GetState(HGE_ACCEPTFILES)) HandleDropEvent(event.drop, this);
            break;
#endif
        default:
            break;
        }
    }

    bool applicationFocused = HasFocus(state.window);
#ifdef WAPMAP_ENABLE_IMGUI
    const ImGuiPlatformIO& platformIO = ImGui::GetPlatformIO();
    for (int i = 1; i < platformIO.Viewports.Size && !applicationFocused; ++i) {
        applicationFocused = HasFocus(SDL_GetWindowFromID(static_cast<SDL_WindowID>(
            reinterpret_cast<std::uintptr_t>(platformIO.Viewports[i]->PlatformHandle))));
    }
    if (applicationFocused != state.applicationFocused) {
        state.applicationFocused = applicationFocused;
        const auto callback = GetCallback(
            state.callbacks, applicationFocused ? HGE_FOCUSGAINFUNC : HGE_FOCUSLOSTFUNC);
        if (callback) {
            callback();
        }
    }
#endif

    if (state.closed) {
        return false;
    }
    // Leave events are not sufficient with capture, maximize and overlapping native
    // viewports. Reconcile once per frame and expose one coherent input snapshot.
    const auto mouse = GetPhysicalMouse(state.window);
    const auto position = mouse.client;
    int windowWidth{}, windowHeight{};
    SDL_GetWindowSize(state.window, &windowWidth, &windowHeight);
    state.physicalMouseX = position.x;
    state.physicalMouseY = position.y;
    state.physicalMouseScreenX = mouse.screen.x;
    state.physicalMouseScreenY = mouse.screen.y;
    // A detached modeless viewport may own keyboard focus while the pointer is
    // over the editor. Hover belongs to the window under the pointer; guichan
    // still enforces modal focus when distributing these events.
    bool mouseOver = applicationFocused && position.x >= 0 && position.y >= 0 &&
                     position.x < windowWidth && position.y < windowHeight &&
                     IsTopWindowAt(state.window, mouse.screen);
#ifdef WAPMAP_ENABLE_IMGUI
    const bool pointerCaptured = state.CapturePointer(position);
    mouseOver = mouseOver && !pointerCaptured;
#endif
    const bool legacyDragging = state.currentKeys[HGEK_LBUTTON] ||
                                state.currentKeys[HGEK_RBUTTON] ||
                                state.currentKeys[HGEK_MBUTTON];
    const bool tracked = mouseOver || (legacyDragging && HasFocus(state.window));
    const int mouseX = tracked ? position.x : -1;
    const int mouseY = tracked ? position.y : -1;
    if (mouseX != state.mouseX || mouseY != state.mouseY || mouseOver != state.mouseOver) {
        queueInputEvent(INPUT_MOUSEMOVE, 0, 0, 0, 0, mouseX, mouseY);
    }
    state.mouseX = mouseX;
    state.mouseY = mouseY;
    state.mouseOver = mouseOver;

    if (const auto frameCallback = GetCallback(state.callbacks, HGE_FRAMEFUNC);
        frameCallback && frameCallback()) {
        state.closed = true;
        return false;
    }
    // A nested loop inside the callback may have closed the application.
    if (state.closed) {
        return false;
    }
    DrawFrame(false);
    // Nothing waits for the display while the window is minimized.
    if (SDL_GetWindowFlags(state.window) & SDL_WINDOW_MINIMIZED) SDL_Delay(15);
    // Neither does the driver when the screen is off, or when it ignores the
    // swap interval. Several quick frames in a row tell that from a late one.
    const Uint64 frameTime = SDL_GetTicksNS() - state.frameEnd;
    const auto* display = SDL_GetCurrentDisplayMode(SDL_GetDisplayForWindow(state.window));
    const float refreshRate = display && display->refresh_rate > 0.f ? display->refresh_rate : 60.f;
    const auto framePeriod = static_cast<Uint64>(SDL_NS_PER_SECOND / refreshRate);
    if (System_GetState(HGE_FPS) != HGEFPS_VSYNC || frameTime >= framePeriod / 2) state.unpacedFrames = 0;
    else if (state.unpacedFrames < 10) ++state.unpacedFrames;
    else SDL_DelayNS(framePeriod - frameTime);
    state.frameEnd = SDL_GetTicksNS();

    ++state.framesSinceFpsUpdate;
    const auto fpsElapsed = SecondsSince(state.fpsStart);
    if (fpsElapsed >= 1.f) {
        state.fps = static_cast<int>(state.framesSinceFpsUpdate / fpsElapsed);
        state.framesSinceFpsUpdate = 0;
        state.fpsStart = SDL_GetTicksNS();
    }
    return true;
}

extern "C" HGE* HGE_CALL hgeCreate(const int version) {
    if (version != HGE_VERSION) {
        return nullptr;
    }
    static HGE instance;
    return &instance;
}
