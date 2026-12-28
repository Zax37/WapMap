#include "options.h"
#include "../globals.h"
#include "../langID.h"
#include "../states/editing_ww.h"
#include "../cDocumentAssets.h"
#include "../cMDI.h"
#include "../../shared/commonFunc.h"
#include "../cInterfaceSheet.h"
#include "../../shared/gcnWidgets/wIconListbox.h"
#include "../cNativeController.h"
#include "../games/editor.h"
#include "../platform/platform.h"
#ifdef WAPMAP_ENABLE_IMGUI
#include "../imguiTheme.h"
#include "../legacyText.h"
#endif
#include <algorithm>
#include <cstdio>

extern HGE *hge;

cListModelDisplay::cListModelDisplay(bool bCrazyHook) {
    if (bCrazyHook) {
        const char *cptr = GETL2S("Options", "Default");
        m_vOpt.push_back(std::string(cptr));
    }

    int horizontal, vertical;
    GV->GetDesktopResolution(horizontal, vertical);
    std::vector<SHR::DisplayMode> displays = SHR::GetDisplayModes();

    for (int i = 0; i < displays.size(); i++) {
        if (displays[i].iDepth == 32 && ((bCrazyHook && displays[i].iWidth >= 640 && displays[i].iHeight >= 480) ||
                                        (!bCrazyHook && displays[i].iWidth >= MIN_SUPPORTED_SCREEN_WIDTH
                                                     && displays[i].iHeight >= MIN_SUPPORTED_SCREEN_HEIGHT))
                                        && (bCrazyHook || (displays[i].iWidth <= horizontal && displays[i].iHeight <= vertical))) {
            char tmp[256];
            sprintf(tmp, "%dx%d", displays[i].iWidth, displays[i].iHeight);
            bool already = 0;
            for (int x = 0; x < m_vOpt.size(); x++)
                if (!strcmp(tmp, m_vOpt[x].c_str())) {
                    already = 1;
                    break;
                }
            if (already) continue;
            m_vOpt.push_back(std::string(tmp));
        }
    }

    if (!bCrazyHook) {
        std::string screenRes = std::to_string(horizontal) + 'x' + std::to_string(vertical);

        bool already = 0;
        for (int x = 0; x < m_vOpt.size(); x++)
            if (screenRes == m_vOpt[x]) {
                already = 1;
                break;
            }
        if (!already) m_vOpt.push_back(screenRes);
    }
}

cListModelDisplay::~cListModelDisplay() {

}

std::string cListModelDisplay::getElementAt(int i) {
    if (i >= 0 && i < m_vOpt.size())
        return m_vOpt[i];
    return "";
}

int cListModelDisplay::getNumberOfElements() {
    return m_vOpt.size();
}


winOptions::winOptions() : cWindow(GETL(Lang_Options)) {
    vp = new WIDG::Viewport(this, 0);
    myWin.add(vp, 0, 0);

    for (const auto &game : GV->games.GetGames())
        if (game->GetInfo().offered)
            gamePages.push_back({static_cast<WWD::GAME>(game->GetInfo().wwdGame), &game->GetInfo()});

    settingsCategoriesList = new SHR::IconListBox(this);
    settingsCategoriesList->adjustSize();
    settingsCategoriesList->setWidth(140);
    settingsCategoriesList->addActionListener(this);
    scrollAreaCategories = new SHR::ScrollArea(settingsCategoriesList, SHR::ScrollArea::SHOW_NEVER, SHR::ScrollArea::SHOW_NEVER);
    scrollAreaCategories->setDimension(settingsCategoriesList->getDimension());
    scrollAreaCategories->setOpaque(false);
    myWin.add(scrollAreaCategories, 0, 8);
    // the pages need the height of at least four categories
    myWin.setHeight(26 + std::max(settingsCategoriesList->getHeight(), 4 * static_cast<int>(settingsCategoriesList->getRowHeight())));

    auto* conWapMap = new SHR::Container();
    conWapMap->setOpaque(false);
    {
        int xOffset = 8, yOffset = 10;
        labLang = new SHR::Lab(std::string(GETL(Lang_Language)) + ':');
        labLang->adjustSize();
        conWapMap->add(labLang, xOffset, yOffset);

        lmLang = new cDynamicListModel();

        ddoptLang = new SHR::DropDown();
        ddoptLang->setListModel(lmLang);
        ddoptLang->setDimension(gcn::Rectangle(0, 0, 150, 20));
        ddoptLang->addActionListener(this);
        ddoptLang->SetGfx(&GV->gcnParts);
        ddoptLang->adjustHeight();
        conWapMap->add(ddoptLang, xOffset + labLang->getWidth() + 8, yOffset - 2);

        HANDLE hFind = INVALID_HANDLE_VALUE;
        WIN32_FIND_DATA fdata;
        hFind = FindFirstFile("lang/*", &fdata);
        if (hFind != INVALID_HANDLE_VALUE) {
            do {
                if (fdata.cFileName[0] != '.') {
                    std::string filen = fdata.cFileName;
                    filen = filen.substr(0, filen.rfind('.'));
                    lmLang->Add(filen);
                }
            } while (FindNextFile(hFind, &fdata) != 0);
            FindClose(hFind);
        }

        yOffset += 22;

        labChangesLang = new SHR::Lab(GETL(Lang_OptionChangesAfterRestart));
        labChangesLang->adjustSize();
        labChangesLang->setVisible(false);
        conWapMap->add(labChangesLang, xOffset, yOffset);

        yOffset += 25;

        cbOptionsAlfaHigherPlanes = new SHR::CBox(GV->hGfxInterface, GETL(Lang_AlphaOverlapping));
        cbOptionsAlfaHigherPlanes->adjustSize();
        cbOptionsAlfaHigherPlanes->addActionListener(this);
        conWapMap->add(cbOptionsAlfaHigherPlanes, xOffset, yOffset);

        yOffset += 25;

        cboptSmoothZooming = new SHR::CBox(GV->hGfxInterface, GETL(Lang_UseSmoothZooming));
        cboptSmoothZooming->adjustSize();
        conWapMap->add(cboptSmoothZooming, xOffset, yOffset);

        yOffset += 25;

        cboptAutoUpdate = new SHR::CBox(GV->hGfxInterface, GETL(Lang_AutoUpdate));
        cboptAutoUpdate->adjustSize();
        conWapMap->add(cboptAutoUpdate, xOffset, yOffset);

        yOffset += 25;

        cboptStartMaximized = new SHR::CBox(GV->hGfxInterface, GETL(Lang_StartMaximized));
        cboptStartMaximized->adjustSize();
        conWapMap->add(cboptStartMaximized, xOffset, yOffset);

        yOffset += 25;

        labKeepBackups = new SHR::Lab(GETL2S("Options", "KeepBackups"));
        labKeepBackups->adjustSize();
        conWapMap->add(labKeepBackups, xOffset, yOffset);

        tfKeepBackups = new SHR::TextField("");
        tfKeepBackups->SetNumerical(true, false);
        tfKeepBackups->setMaxLength(2);
        tfKeepBackups->setDimension(gcn::Rectangle(0, 0, 40, 20));
        conWapMap->add(tfKeepBackups, xOffset + labKeepBackups->getWidth() + 8, yOffset - 2);
    }
    optionsForCategory.push_back(conWapMap);
    myWin.add(conWapMap, scrollAreaCategories->getWidth(), 8);

    auto *controller = GV->editState->hNativeController;
    for (auto &page : gamePages) {
        int xOffset = 8, yOffset = 10;
        auto* conGame = new SHR::Container();
        conGame->setOpaque(false);

        const auto addLabel = [&](const std::string &caption, int x, int y) {
            auto *label = new SHR::Lab(caption);
            label->adjustSize();
            conGame->add(label, x, y);
            widgetsToDelete.push_back(label);
            return label;
        };

        auto labDesc = addLabel(GETL2S("Options", "GameInstallDir"), xOffset, yOffset);

        xOffset += 8 + labDesc->getWidth();

        page.path = new SHR::TextField(GV->gamePaths[page.game].c_str());
        page.path->adjustSize();
        page.path->addActionListener(this);
        page.path->setWidth(250);
        conGame->add(page.path, xOffset, yOffset);
        widgetsToDelete.push_back(page.path);

        xOffset += 8 + page.path->getWidth();

        page.pickPath = GV->editState->MakeButton(xOffset, yOffset - 6, Icon_Open, conGame, true, true, this);
        widgetsToDelete.push_back(page.pickPath);

        const auto &launch = page.info->launch;
        if (launch.described) {
            yOffset = 15 + page.path->getHeight();
            page.version = addLabel(std::string(GETL2S("Options", "DetectedVer")) + " " + controller->GetVersionStr(page.game),
                                    page.path->getX(), yOffset);
            yOffset += 30;
            page.title = addLabel(Games::GetText(launch.title), 8, yOffset);
            yOffset += 30;

            for (const auto &option : launch.options) {
                const auto caption = Games::GetText(option.label);
                if (option.kind == Games::LaunchOption::Resolution) {
                    if (page.resolution) continue;
                    page.resolutionLabel = addLabel(caption + ':', 8, yOffset);
                    page.resolution = new SHR::DropDown();
                    page.resolution->setListModel(new cListModelDisplay(true));
                    page.resolution->setDimension(gcn::Rectangle(0, 0, 150, 20));
                    page.resolution->addActionListener(this);
                    page.resolution->SetGfx(&GV->gcnParts);
                    page.resolution->adjustHeight();
                    conGame->add(page.resolution, 16 + page.resolutionLabel->getWidth(), yOffset - 2);
                    widgetsToDelete.push_back(page.resolution);
                    yOffset += 30;
                } else {
                    auto *checkbox = new SHR::CBox(GV->hGfxInterface, caption.c_str());
                    checkbox->adjustSize();
                    conGame->add(checkbox, 8, yOffset);
                    widgetsToDelete.push_back(checkbox);
                    page.checkboxes.emplace_back(option.id, checkbox);
                    yOffset += 25;
                }
            }
        }

        optionsForCategory.push_back(conGame);
        myWin.add(conGame, scrollAreaCategories->getWidth(), 8);
    }

    butSave = new SHR::But(GV->hGfxInterface, GETL(Lang_Save));
    butSave->setDimension(gcn::Rectangle(0, 0, 100, 33));
    butSave->addActionListener(this);
    myWin.add(butSave, myWin.getWidth() - 90, myWin.getHeight() - 55);
    butSave->setX(butSave->getX() - 10);
}

winOptions::~winOptions() {
    delete labChangesLang;
    delete labLang;
    delete butSave;
    delete ddoptLang;
    delete lmLang;
    delete cbOptionsAlfaHigherPlanes;
    delete cboptAutoUpdate;
    delete cboptSmoothZooming;
    delete cboptStartMaximized;
    delete labKeepBackups;
    delete tfKeepBackups;

    for (auto widget : widgetsToDelete) {
        delete widget;
    }

    for (auto option : optionsForCategory) {
        delete option;
    }

    delete vp;
}

void winOptions::Think() {
#ifdef WAPMAP_ENABLE_IMGUI
    if (!nativeOpen || busy || !GV->editState->_isOnTop()) return;
    auto* widget = pendingAction; pendingAction = nullptr;
    if (pendingProbe || widget == butSave) {
        pendingProbe = false;
        for (const auto &page : gamePages) UpdatedExePath(page);
    }
    if (widget) {
        busy = true;
        action(gcn::ActionEvent(widget, ""));
        busy = false;
    }
#endif
}

void winOptions::Draw(int piCode) {
    /*int dx, dy;
    myWin.getAbsolutePosition(dx, dy);

    unsigned char alpha = myWin.getAlpha();
    DWORD col = SETA(0xFFFFFFFF, alpha),
            colt = SETA(0xFFFFFFFF, (unsigned char) (alpha * 0.5f));

    GV->sprIcons[Icon_WapMap]->SetColor(col);
    GV->sprIcons[Icon_WapMap]->Render(dx + 5, dy + 90);

    GV->sprIcons[Icon_CrazyHook]->SetColor(GV->editState->hNativeController->IsCrazyHookAvailable() ? col : colt);
    GV->sprIcons[Icon_CrazyHook]->Render(dx + 300, dy + 90);

    //upper
    hge->Gfx_RenderLine(dx, dy + 80, dx + myWin.getWidth(), dy + 80, GV->colLineDark);
    hge->Gfx_RenderLine(dx, dy + 81, dx + myWin.getWidth(), dy + 81, GV->colLineBright);

    //bottom
    hge->Gfx_RenderLine(dx, dy + 270, dx + myWin.getWidth(), dy + 270, GV->colLineDark);
    hge->Gfx_RenderLine(dx, dy + 271, dx + myWin.getWidth(), dy + 271, GV->colLineBright);

    //middle
    hge->Gfx_RenderLine(dx + 296, dy + 81, dx + 296, dy + 270, GV->colLineDark);
    hge->Gfx_RenderLine(dx + 297, dy + 81, dx + 297, dy + 270, GV->colLineBright);*/
}

void winOptions::Open(WWD::GAME game) {
    int category = 0;
    for (size_t i = 0; i < gamePages.size(); ++i)
        if (gamePages[i].game == game) category = static_cast<int>(i) + 1;
#ifdef WAPMAP_ENABLE_IMGUI
    myWin.setVisible(false);
    nativeOpen = positionOnOpen = true;
    pendingProbe = false; pendingAction = nullptr;
#else
    cWindow::Open();
#endif

    settingsCategoriesList->setSelected(category);
    for (int i = 0; i < static_cast<int>(optionsForCategory.size()); ++i)
        optionsForCategory[i]->setVisible(i == category);

    std::string lang(GV->Lang->GetName());
    for (int i = 0; i < lmLang->getNumberOfElements(); ++i) {
        if (lmLang->getElementAt(i) == lang) {
            ddoptLang->setSelected(i);
            break;
        }
    }
    labChangesLang->setVisible(false);
    cbOptionsAlfaHigherPlanes->setSelected(GV->bAlphaHigherPlanes);
    cboptSmoothZooming->setSelected(GV->bSmoothZoom);
    cboptAutoUpdate->setSelected(GV->bAutoUpdate);
    cboptStartMaximized->setSelected(GV->bStartMaximized);
    tfKeepBackups->setText(std::to_string(GV->iKeepBackups));

    auto *controller = GV->editState->hNativeController;
    for (const auto &page : gamePages) {
        page.path->setText(GV->gamePaths[page.game]);
        UpdatedExePath(page, true);
        if (page.resolution) {
            int w, h;
            controller->GetDisplayResolution(page.game, &w, &h);
            const auto res = std::to_string(w) + 'x' + std::to_string(h);
            auto *model = page.resolution->getListModel();
            if (w == -1 && h == -1) page.resolution->setSelected(0);
            else for (int i = 0; i < model->getNumberOfElements(); ++i)
                if (model->getElementAt(i) == res) {
                    page.resolution->setSelected(i);
                    break;
                }
        }
        for (const auto &[id, checkbox] : page.checkboxes) checkbox->setSelected(controller->IsOptionOn(page.game, id));
    }
#ifdef WAPMAP_ENABLE_IMGUI
    paths.resize(gamePages.size());
    for (int i = 0; i < static_cast<int>(paths.size()); ++i) UpdateNativePath(i);
#endif
}

void winOptions::Close() {
#ifdef WAPMAP_ENABLE_IMGUI
    nativeOpen = pendingProbe = false; pendingAction = nullptr;
#endif
    cWindow::Close();
    // Executable-change notifications also read these retained fields. Restore
    // saved paths so a later notification cannot revive a cancelled draft.
    for (const auto &page : gamePages) {
        page.path->setText(GV->gamePaths[page.game]);
        GV->editState->hNativeController->SetPath(page.game, GV->gamePaths[page.game]);
    }
}

void winOptions::SyncWithExe(WWD::GAME game) {
    for (const auto &page : gamePages)
        if (page.game == game) UpdatedExePath(page);
}

void winOptions::PickAndSetGameLocation(WWD::GAME game) {
    const auto found = std::find_if(gamePages.begin(), gamePages.end(), [&](const auto &page) { return page.game == game; });
    if (found == gamePages.end()) return;
    const auto &name = found->info->executable;
    const auto extension = name.substr(name.rfind('.') + 1);
    const auto files = Platform::OpenFiles({{name.c_str(), extension.c_str()}}, GV->szLastOpenPath, false);
    if (!files.empty()) {
        const std::string path = Platform::NarrowPath(files.front().parent_path());
        found->path->setText(path, true);
#ifdef WAPMAP_ENABLE_IMGUI
        if (nativeOpen) UpdateNativePath(static_cast<int>(found - gamePages.begin()));
#endif
        GV->SetLastOpenPath(path.c_str());
    }
}

void winOptions::action(const ActionEvent &actionEvent) {
    if (actionEvent.getSource() == &myWin) {
        Close();
    } else if (actionEvent.getSource() == settingsCategoriesList) {
        for (int i = 0; i < optionsForCategory.size(); ++i) {
            optionsForCategory[i]->setVisible(settingsCategoriesList->getSelected() == i);
        }
    } else if (actionEvent.getSource() == ddoptLang) {
        labChangesLang->setVisible(
                !(!strcmp(ddoptLang->getListModel()->getElementAt(ddoptLang->getSelected()).c_str(),
                          GV->Lang->GetName())));
    } else if (actionEvent.getSource() == butSave) {
        if (ddoptLang->getSelected() < 0 || ddoptLang->getSelected() >= lmLang->getNumberOfElements()) return;
        for (const auto &page : gamePages) {
            const std::string path = page.path->getText();
            const bool changed = GV->gamePaths[page.game] != path;
            GV->gamePaths[page.game] = path;
            if (changed) {
                auto* mdi = GV->editState->MDI;
                for (int doc = 0; doc < mdi->GetDocsCount(); ++doc) {
                    auto* document = mdi->GetDocByIt(doc);
                    if (document->hParser->GetGame() == page.game)
                        StartDocumentAssetLoading(document);
                }
            }
            GV->ini->SetValue("Paths", page.info->name.c_str(), path.c_str());
        }

        GV->ini->SetValue("WapMap", "Language",
                          ddoptLang->getListModel()->getElementAt(ddoptLang->getSelected()).c_str());
        char tmp[8];
        sprintf(tmp, "%d", cbOptionsAlfaHigherPlanes->isSelected());
        GV->ini->SetValue("WapMap", "AlphaOverlapping", tmp);
        GV->bAlphaHigherPlanes = cbOptionsAlfaHigherPlanes->isSelected();

        sprintf(tmp, "%d", cboptAutoUpdate->isSelected());
        GV->ini->SetValue("WapMap", "AutoUpdate", tmp);
        GV->bAutoUpdate = cboptAutoUpdate->isSelected();

        sprintf(tmp, "%d", cboptSmoothZooming->isSelected());
        GV->ini->SetValue("WapMap", "SmoothZoom", tmp);
        if (GV->bSmoothZoom != cboptSmoothZooming->isSelected())
            GV->editState->fZoom = GV->editState->fDestZoom;
        GV->bSmoothZoom = cboptSmoothZooming->isSelected();

        sprintf(tmp, "%d", cboptStartMaximized->isSelected());
        GV->ini->SetValue("WapMap", "StartMaximized", tmp);
        GV->bStartMaximized = cboptStartMaximized->isSelected();

        GV->iKeepBackups = atoi(tfKeepBackups->getText().c_str());
        GV->ini->SetValue("WapMap", "KeepBackups", std::to_string(GV->iKeepBackups).c_str());

        auto *controller = GV->editState->hNativeController;
        for (const auto &page : gamePages) {
            if (page.resolution && page.resolution->getSelected() >= 0) {
                int w = -1, h = -1;
                if (page.resolution->getSelected() > 0)
                    sscanf(page.resolution->getListModel()->getElementAt(page.resolution->getSelected()).c_str(), "%dx%d", &w, &h);
                controller->SetDisplayResolution(page.game, w, h);
            }
            for (const auto &[id, checkbox] : page.checkboxes) controller->SetOption(page.game, id, checkbox->isSelected());
        }
        controller->SaveOptions();

        GV->ini->SaveFile("settings.cfg");
        Close();
    } else for (const auto &page : gamePages) {
        if (actionEvent.getSource() == page.path) {
            UpdatedExePath(page);
            return;
        }
        if (actionEvent.getSource() == page.pickPath) {
            PickAndSetGameLocation(page.game);
            return;
        }
    }
}

std::string winOptions::getElementAt(int i) {
    if (i >= 1 && i <= static_cast<int>(gamePages.size())) return gamePages[i - 1].info->name;
    return "WapMap";
}

hgeSprite *winOptions::getIcon(int i) {
    if (i >= 1 && i <= static_cast<int>(gamePages.size())) return Games::GetBigGameIcon(gamePages[i - 1].game);
    return GV->sprIcons[Icon_WapMap];
}

void winOptions::UpdatedExePath(const GamePage &page, bool forceDetect) {
    if (!page.version) return;
    auto *controller = GV->editState->hNativeController;
    const std::string path = page.path->getText();
    if (forceDetect || !controller->IsValid(page.game) || controller->GetPath(page.game) != path)
        controller->SetPath(page.game, path);
    const bool supported = controller->AreOptionsSupported(page.game);
    for (const auto &[id, checkbox] : page.checkboxes) checkbox->setEnabled(supported);
    page.title->setCaption(Games::GetText(supported ? page.info->launch.title : page.info->launch.missing));
    page.title->adjustSize();
    if (page.resolution) {
        page.resolution->setEnabled(supported);
        page.resolutionLabel->setColor(SETA(0xe1e1e1, supported ? 0xFF : 0x77));
    }

    if (controller->IsValid(page.game)) {
        page.version->setCaption(std::string(GETL2S("Options", "DetectedVer")) + " " + controller->GetVersionStr(page.game));
        page.version->adjustSize();
        page.version->setVisible(true);
    } else {
        page.version->setVisible(false);
    }
}

#ifdef WAPMAP_ENABLE_IMGUI
void winOptions::UpdateNativePath(int index) {
    if (index < 0 || index >= static_cast<int>(paths.size())) return;
    const auto text = LegacyText::ToUtf8(gamePages[index].path->getText(), CP_ACP);
    std::snprintf(paths[index].data(), paths[index].size(), "%s", text.c_str());
}

void winOptions::DrawImGui() {
    if (!nativeOpen || busy || !GV->editState->_isOnTop()) return;
    const auto area = myWin.getChildrenArea();
    int width = myWin.getWidth(), height = myWin.getHeight();
    for (auto* category : optionsForCategory)
        height = std::max(height, area.y + category->getY() + category->getHeight() + 8);
    if (positionOnOpen) {
        const auto* viewport = ImGui::GetMainViewport();
        ImGui::SetNextWindowPos(viewport->GetCenter(), ImGuiCond_FirstUseEver, {0.5f, 0.5f});
        ImGui::SetNextWindowFocus(); positionOnOpen = false;
    }
    ImGui::SetNextWindowSize({static_cast<float>(width), static_cast<float>(height)}, ImGuiCond_Always);
    const auto cp = LegacyText::CodePage(GV->Lang->GetCode());
    const auto title = LegacyText::ToUtf8(GETL(Lang_Options), cp) + "###WapMapSettings";
    bool visible = true;
    if (WapMapImGui::BeginFixedWindow(title.c_str(), &visible, ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoCollapse)) {
        WapMapImGui::WindowChrome(*hge, *GV->fntMyriad16, GV->sprTabCloseButton, GETL(Lang_Options));
        const auto origin = ImGui::GetWindowPos(); auto* draw = ImGui::GetWindowDrawList();
        const auto position = [&](gcn::Widget* widget) {
            auto* parent = widget->getParent();
            const bool inCategory = parent != &myWin;
            ImGui::SetCursorPos({static_cast<float>(area.x + widget->getX() + (inCategory ? parent->getX() : 0)),
                static_cast<float>(area.y + widget->getY() + (inCategory ? parent->getY() : 0))});
        };
        int selected = std::clamp(settingsCategoriesList->getSelected(), 0, static_cast<int>(optionsForCategory.size()) - 1);
        ImGui::SetCursorPos({static_cast<float>(area.x), area.y + 8.f});
        ImGui::PushStyleColor(ImGuiCol_ChildBg, WapMapImGui::Grey(0x13));
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, {0, 0});
        ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, {0, 0});
        if (ImGui::BeginChild("categories", {140.f, static_cast<float>(settingsCategoriesList->getHeight())}, ImGuiChildFlags_NavFlattened)) {
            for (int i = 0; i < getNumberOfElements(); ++i) {
                ImGui::PushID(i); const auto p = ImGui::GetCursorScreenPos();
                const float row = static_cast<float>(settingsCategoriesList->getRowHeight());
                // The category list is one tab stop; arrows may still visit
                // every row. Share navigation with the form outside the child.
                ImGui::PushItemFlag(ImGuiItemFlags_NoTabStop, i != selected);
                const bool activated = ImGui::InvisibleButton("##category", {140.f, row}, ImGuiButtonFlags_EnableNav);
                ImGui::PopItemFlag();
                if (activated || (WapMapImGui::IsKeyboardFocused() && selected != i)) {
                    selected = i; settingsCategoriesList->setSelected(i);
                    action(gcn::ActionEvent(settingsCategoriesList, ""));
                }
                auto* listDraw = ImGui::GetWindowDrawList();
                if (selected == i || ImGui::IsItemHovered() || ImGui::IsItemFocused())
                    listDraw->AddRectFilled(p, {p.x + 140, p.y + row}, selected == i ? IM_COL32(21, 133, 226, 255) : IM_COL32(255, 255, 255, 34));
                WapMapImGui::Sprite(listDraw, *hge, getIcon(i), {p.x + 4, p.y + 8});
                const auto caption = getElementAt(i);
                WapMapImGui::BitmapText(listDraw, *hge, *GV->fntMyriad16, {p.x + 40, p.y + (row - GV->fntMyriad16->GetHeight()) / 2}, caption.c_str());
                ImGui::PopID();
            }
        }
        ImGui::EndChild(); ImGui::PopStyleVar(2); ImGui::PopStyleColor();
        auto* category = optionsForCategory[selected];
        GamePage* page = selected > 0 ? &gamePages[selected - 1] : nullptr;
        const auto label = [&](SHR::Lab* lab) {
            if (lab->getParent() != category || !lab->isLocallyVisible()) return;
            const ImVec2 p{origin.x + area.x + category->getX() + lab->getX(), origin.y + area.y + category->getY() + lab->getY()};
            const bool disabled = page && lab == page->resolutionLabel && !page->resolution->isLocallyEnabled();
            WapMapImGui::BitmapText(draw, *hge, *GV->fntMyriad16, p, lab->getCaption().c_str(), IM_COL32(225, 225, 225, disabled ? 119 : 255));
        };
        for (auto* lab : {labLang, labChangesLang, labKeepBackups}) label(lab);
        for (auto* widget : widgetsToDelete) if (auto* lab = dynamic_cast<SHR::Lab*>(widget)) label(lab);
        ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, {5.f, std::max(0.f, (20.f - GV->fntMyriad16->GetHeight()) / 2)});
        ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, 3.f);
        ImGui::PushStyleVar(ImGuiStyleVar_FrameBorderSize, 1.f);
        ImGui::PushStyleColor(ImGuiCol_FrameBg, WapMapImGui::Grey(0x23));
        for (auto* dropdown : {ddoptLang, page ? page->resolution : nullptr}) if (dropdown && dropdown->getParent() == category) {
            ImGui::PushID(dropdown); position(dropdown); ImGui::SetNextItemWidth(static_cast<float>(dropdown->getWidth()));
            auto* model = dropdown->getListModel(); const int index = dropdown->getSelected();
            const auto preview = index >= 0 && index < model->getNumberOfElements() ? LegacyText::ToUtf8(model->getElementAt(index), cp) : std::string{};
            ImGui::BeginDisabled(!dropdown->isLocallyEnabled());
            if (WapMapImGui::BeginCombo(*hge, GV->hGfxInterface->sprDropDownBarArrow, "##value", preview.c_str())) {
                for (int i = 0; i < model->getNumberOfElements(); ++i) {
                    ImGui::PushID(i); const auto text = LegacyText::ToUtf8(model->getElementAt(i), cp);
                    if (ImGui::Selectable(text.c_str(), index == i)) {
                        dropdown->setSelected(i);
                        if (dropdown == ddoptLang) action(gcn::ActionEvent(ddoptLang, ""));
                    }
                    if (index == i) ImGui::SetItemDefaultFocus(); ImGui::PopID();
                }
                ImGui::EndCombo();
            }
            ImGui::EndDisabled(); ImGui::PopID();
        }
        if (page) {
            const int index = selected - 1; auto* field = page->path;
            position(field); ImGui::SetNextItemWidth(static_cast<float>(field->getWidth()));
            const bool entered = ImGui::InputText("##path", paths[index].data(), paths[index].size(), ImGuiInputTextFlags_EnterReturnsTrue);
            const auto encoded = LegacyText::FromUtf8(paths[index].data(), CP_ACP, 4096);
            if (!encoded) {
                draw->AddRect(ImGui::GetItemRectMin(), ImGui::GetItemRectMax(), IM_COL32(220, 75, 75, 255));
                if (ImGui::IsItemHovered()) {
                    const auto message = LegacyText::ToUtf8(GETL2S("MapProperties", "InvalidText"), cp);
                    ImGui::SetTooltip("%s", message.c_str());
                }
            }
            if (encoded && (entered || ImGui::IsItemDeactivatedAfterEdit())) {
                field->setText(*encoded);
                if (page->version) pendingProbe = true;
            }
        }
        if (tfKeepBackups->getParent() == category) {
            std::array<char, 3> text{};
            std::snprintf(text.data(), text.size(), "%s", tfKeepBackups->getText().c_str());
            position(tfKeepBackups); ImGui::SetNextItemWidth(static_cast<float>(tfKeepBackups->getWidth()));
            if (ImGui::InputText("##keepBackups", text.data(), text.size(), ImGuiInputTextFlags_CharsDecimal)) {
                std::string digits = text.data();
                std::erase_if(digits, [](char c) { return c < '0' || c > '9'; });
                tfKeepBackups->setText(digits);
            }
        }
        ImGui::PopStyleColor(); ImGui::PopStyleVar(3);
        std::vector<SHR::CBox*> checkboxes{cbOptionsAlfaHigherPlanes, cboptSmoothZooming, cboptAutoUpdate, cboptStartMaximized};
        if (page) for (const auto& option : page->checkboxes) checkboxes.push_back(option.second);
        for (auto* checkbox : checkboxes) if (checkbox->getParent() == category) {
            ImGui::PushID(checkbox); position(checkbox); bool value = checkbox->isSelected();
            ImGui::BeginDisabled(!checkbox->isLocallyEnabled());
            if (WapMapImGui::BitmapCheckbox(*hge, *GV->fntMyriad16, *GV->hGfxInterface, checkbox->getCaption().c_str(), value)) checkbox->setSelected(value);
            ImGui::EndDisabled(); ImGui::PopID();
        }
        if (page) {
            auto* button = page->pickPath; position(button);
            ImGui::PushID(button);
            ImGui::BeginDisabled(pendingAction != nullptr);
            if (WapMapImGui::BitmapButton(*hge, *GV->fntMyriad16, *GV->hGfxInterface, "", {static_cast<float>(button->getWidth()), static_cast<float>(button->getHeight())})) pendingAction = button;
            const auto p = ImGui::GetItemRectMin(); const auto* icon = button->getIcon();
            if (icon) WapMapImGui::Sprite(draw, *hge, icon, {p.x + (button->getWidth() - icon->GetWidth()) / 2, p.y + (button->getHeight() - icon->GetHeight()) / 2});
            ImGui::EndDisabled();
            ImGui::PopID();
        }
        std::vector<std::optional<std::string>> encodedPaths;
        bool valid = ddoptLang->getSelected() >= 0 && ddoptLang->getSelected() < lmLang->getNumberOfElements();
        for (const auto& path : paths) {
            encodedPaths.push_back(LegacyText::FromUtf8(path.data(), CP_ACP, 4096));
            valid = valid && encodedPaths.back().has_value();
        }
        ImGui::SetCursorPos({static_cast<float>(width - 108), static_cast<float>(height - 39)});
        ImGui::BeginDisabled(!valid || pendingAction != nullptr);
        if (WapMapImGui::BitmapButton(*hge, *GV->fntMyriad16, *GV->hGfxInterface, butSave->getCaption().c_str(), {100, 33})) {
            for (int i = 0; i < static_cast<int>(gamePages.size()); ++i) gamePages[i].path->setText(*encodedPaths[i]);
            pendingAction = butSave;
        }
        ImGui::EndDisabled();
        draw->AddLine({origin.x + area.x + 140, origin.y + 25}, {origin.x + area.x + 140, origin.y + height}, IM_COL32(86, 86, 86, 255));
        if (ImGui::IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows) && ImGui::IsKeyPressed(ImGuiKey_Escape)) visible = false;
    }
    ImGui::End();
    if (!visible) {
        pendingProbe = false;
        pendingAction = &myWin;
    }
}
#endif
