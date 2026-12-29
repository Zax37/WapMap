#include "about.h"
#include "../globals.h"
#include "../langID.h"
#include "../states/editing_ww.h"
#include "../version.h"

#include <SDL3/SDL_version.h>
#include <curl/curl.h>
#include <zlib.h>
#include "../../incl/json.hpp"

#ifdef WAPMAP_ENABLE_IMGUI
#include <imgui.h>
#include "../imguiTheme.h"
#endif

extern HGE *hge;

static const int usedLibsCreditsBlockWidth = 507;
static const int usedLibsCreditsBlockLineSpacing = 6;

#define ABOUT_STR2(x) #x
#define ABOUT_STR(x) ABOUT_STR2(x)

// Versions come from the headers of the libraries wherever they have them, so that they match what was built in.
static const char* const usedLibsCreditLines[] {
        "SDL " ABOUT_STR(SDL_MAJOR_VERSION) "." ABOUT_STR(SDL_MINOR_VERSION) "." ABOUT_STR(SDL_MICRO_VERSION) " - Copyright (c) 1997-2026 Sam Lantinga.",
#ifdef WAPMAP_ENABLE_IMGUI
        "Dear ImGui " IMGUI_VERSION " - Copyright (c) 2014-2026 Omar Cornut.",
#endif
        "Guichan 0.8.3 - Copyright (c) 2004-2007 Olof Naessen and Per Larsson. All rights reserved.",
        "Parts of HGE 1.81 - Copyright (c) 2003-2008 Relish Games.",
        LUA_RELEASE " - Copyright (c) 1994-2023 Lua.org, PUC-Rio.",
        "libcurl " LIBCURL_VERSION " - Copyright (c) " LIBCURL_COPYRIGHT,
        "zlib " ZLIB_VERSION " - Copyright (c) 1995-2024 Jean-loup Gailly and Mark Adler.",
        "JSON for Modern C++ " ABOUT_STR(NLOHMANN_JSON_VERSION_MAJOR) "." ABOUT_STR(NLOHMANN_JSON_VERSION_MINOR) "." ABOUT_STR(NLOHMANN_JSON_VERSION_PATCH)
                " - Copyright (c) 2013-2025 Niels Lohmann <https://nlohmann.me>.",
        "ziplib - Copyright (c) 2013 Petr Benes.",
        "hashlib++ 0.3.2 - Copyright (c) 2007-2011 Benjamin Grudelbach.",
        "stb_image and stb_image_write - Copyright (c) 2017 Sean Barrett.",
        "minimp3 by Lion (github.com/lieff).",
        "SimpleIni - Copyright (c) 2006-2012 Brodie Thiesfield.",
        "PT Sans - Copyright (c) 2009 ParaType Ltd."
};

winAbout::winAbout() : cWindow(GETL(Lang_About)) {
    int h = GV->sprLogoBig->GetHeight() + 105 + 22 * 5;
    for (auto line : usedLibsCreditLines) {
        h += GV->fntMyriad16->GetStringBlockHeight(usedLibsCreditsBlockWidth, line) + usedLibsCreditsBlockLineSpacing;
    }
    myWin.setDimension(gcn::Rectangle(0, 0, usedLibsCreditsBlockWidth + 2 * 32, h));
    vp = new WIDG::Viewport(this, 0);
    myWin.add(vp, 0, 0);
}

#ifdef WAPMAP_ENABLE_IMGUI
void winAbout::Open() {
    myWin.setVisible(false);
    imguiOpen = true;
    imguiPositionOnOpen = true;
}

void winAbout::Close() {
    imguiOpen = false;
    cWindow::Close();
}

void winAbout::DrawImGui() {
    if (!imguiOpen) {
        return;
    }

    if (imguiPositionOnOpen) {
        const auto* viewport = ImGui::GetMainViewport();
        ImGui::SetNextWindowPos(viewport->GetCenter(), ImGuiCond_FirstUseEver, ImVec2(0.5f, 0.5f));
        imguiPositionOnOpen = false;
    }
    ImGui::SetNextWindowSize(ImVec2(static_cast<float>(myWin.getWidth()),
                                    static_cast<float>(myWin.getHeight())),
                             ImGuiCond_Always);
    ImGui::SetNextWindowCollapsed(false);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(32.f, 0.f));
    // Keep native title-bar drag and close hit-testing. The floating title
    // is painted with the original atlas below; docked tabs stay native.
    const auto label = std::string(GETL(Lang_About)) + "###WapMapAbout";
    const bool visible = ImGui::Begin(label.c_str(), &imguiOpen,
        ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoResize);
    WapMapImGui::KeepWindowOnScreen();
    if (visible) {
        auto* draw = ImGui::GetWindowDrawList();
        WapMapImGui::WindowChrome(*hge, *GV->fntMyriad16, GV->sprTabCloseButton, GETL(Lang_About));

        const auto* font = GV->fntMyriad16;
        auto origin = ImGui::GetCursorScreenPos();
        origin.y += 8.f;
        WapMapImGui::Sprite(draw, *hge, GV->sprLogoBig, ImVec2(origin.x - 4.f, origin.y + 13.f));
        WapMapImGui::BitmapText(draw, *hge, *font, ImVec2(origin.x + 92.f, origin.y + 65.f), WA_VERSTRING);
        const float width = std::max(1.f, ImGui::GetContentRegionAvail().x);
        float y = origin.y + GV->sprLogoBig->GetHeight() + 32.f;
        const auto separator = [&]() {
            draw->AddLine(ImVec2(origin.x, y), ImVec2(origin.x + width - 2.f, y), IM_COL32(86, 86, 86, 255));
        };
        separator();
        y += 16.f;
        const std::string authors[] = {
            std::string(GETL2S("WinAuthors", "Func_1")) + " kijanek6 & Zax37.",
            std::string(GETL2S("WinAuthors", "AdditionalProgramming")) + " TSXD.",
            std::string(GETL2S("WinAuthors", "Func_2")) + " Tomalla.",
            std::string(GETL2S("WinAuthors", "Func_3")) + "."
        };
        for (int i = 0; i < 4; ++i) {
            WapMapImGui::BitmapText(draw, *hge, *font, ImVec2(origin.x, y), authors[i].c_str());
            y += i == 3 ? 32.f : 22.f;
        }
        separator();
        ImGui::SetCursorScreenPos(ImVec2(origin.x, y + 16.f));
        for (const auto* line : usedLibsCreditLines) {
            WapMapImGui::WrappedBitmapText(*hge, *font, line, width);
        }
    }
    if (ImGui::IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows) && ImGui::IsKeyPressed(ImGuiKey_Escape))
        imguiOpen = false;
    ImGui::End();
    ImGui::PopStyleVar();

    if (!imguiOpen) {
        cWindow::Close();
    }
}
#endif

void winAbout::Think() {

}

void winAbout::Draw(int piCode) {
    unsigned char alpha = myWin.getAlpha();
    int dx, dy, logoW = GV->sprLogoBig->GetWidth();
    myWin.getAbsolutePosition(dx, dy);

    dx += 16;

    GV->RenderLogoWithVersion(dx + logoW / 2 + 12, dy + 77, alpha);

    dx += 18;
    dy += GV->sprLogoBig->GetHeight() + 64;

    hge->Gfx_RenderLine(dx, dy, dx + usedLibsCreditsBlockWidth - 2, dy, SETA(GV->colLineBright, alpha));

    dy += 16;

    GV->fntMyriad16->printf(dx, dy, HGETEXT_LEFT, "%s kijanek6 & Zax37.",
                            0, GETL2S("WinAuthors", "Func_1"));
    dy += 22;
    GV->fntMyriad16->printf(dx, dy, HGETEXT_LEFT, "%s TSXD.",
                            0, GETL2S("WinAuthors", "AdditionalProgramming"));
    dy += 22;
    GV->fntMyriad16->printf(dx, dy, HGETEXT_LEFT, "%s Tomalla.",
                            0, GETL2S("WinAuthors", "Func_2"));
    dy += 22;
    GV->fntMyriad16->printf(dx, dy, HGETEXT_LEFT, "%s.",
                            0, GETL2S("WinAuthors", "Func_3"));
    dy += 32;

    hge->Gfx_RenderLine(dx, dy, dx + usedLibsCreditsBlockWidth - 2, dy, SETA(GV->colLineBright, alpha));

    dy += 16;

    for (auto line : usedLibsCreditLines) {
        GV->fntMyriad16->printfb(dx, dy, usedLibsCreditsBlockWidth, 200, 0, 0, line);
        dy += GV->fntMyriad16->GetStringBlockHeight(usedLibsCreditsBlockWidth, line) + usedLibsCreditsBlockLineSpacing;
    }
}
