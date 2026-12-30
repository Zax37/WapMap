#include "cModeMenuBar.h"
#include "globals.h"
#include "states/editing_ww.h"
#include "langID.h"
#include "cAppMenu.h"
#include "games/editor.h"
#include "databanks/imageSets.h"
#include "../shared/gcnWidgets/wComboButton.h"
#include <algorithm>
#include <set>

namespace {
    constexpr int LayerListSpace = 160;

    void Move(cModeMenuBar &bar, const std::vector<SHR::But *> &buttons, int distance) {
        for (auto *button : buttons) button->setX(button->getX() + distance);
        for (size_t i = 1; i < bar.vSeparators.size(); ++i) bar.vSeparators[i] += distance;
    }
}

cModeMenuBar::cModeMenuBar(int startX) {
    bEnabled = 1;
    bVisible = 1;

    vSeparators.push_back(startX);
}

cModeMenuBar::~cModeMenuBar() {

}

void cModeMenuBar::SetVisible(bool bVis) {
    if (bVis == bVisible) return;
    bVisible = bVis;
    _setVisible(bVis);
}

void cModeMenuBar::SetEnabled(bool bEn) {
    if (bEn == bEnabled) return;
    bEnabled = bEn;
    _setEnabled(bEn);
}

cmmbTile::cmmbTile(int startX) : cModeMenuBar(startX) {
    ddActivePlane = new SHR::DropDown();
    ddActivePlane->setListModel(new State::EditingWWlModel(GV->editState, LMODEL_LAYERS));
    ddActivePlane->setDimension(gcn::Rectangle(0, 0, 150, 20));
    ddActivePlane->addActionListener(GV->editState->mainListener);
    ddActivePlane->SetGfx(&GV->gcnParts);
    ddActivePlane->adjustHeight();
    ddActivePlane->SetTooltip(GETL2("Tooltip", Lang_TT_ActivePlane));
    GV->editState->conMain->add(ddActivePlane, startX + 5, LAY_MODEBAR_Y + 5);

    startX += LayerListSpace;
    vSeparators.push_back(startX);

    butIconSelect = GV->editState->MakeButton(startX, LAY_MODEBAR_Y + 1, Icon_Select, GV->editState->conMain);
    butIconSelect->setRenderBG(false);
    butIconSelect->SetTooltip(GETL2("Tooltip", Lang_TT_Select));
    startX += 32;
    butIconPencil = GV->editState->MakeButton(startX, LAY_MODEBAR_Y + 1, Icon_Pencil, GV->editState->conMain);
    butIconPencil->setRenderBG(false);
    butIconPencil->SetTooltip(GETL2("Tooltip", Lang_TT_Pencil));
    startX += 32;
    butIconBrush = GV->editState->MakeButton(startX, LAY_MODEBAR_Y + 1, Icon_Brush, GV->editState->conMain);
    butIconBrush->setRenderBG(false);
    butIconBrush->SetTooltip(GETL2("Tooltip", Lang_TT_Brush));
    startX += 32;
    butIconFill = GV->editState->MakeButton(startX, LAY_MODEBAR_Y + 1, Icon_Fill, GV->editState->conMain);
    butIconFill->setRenderBG(false);
    butIconFill->SetTooltip(GETL2("Tooltip", Lang_TT_Fill));
    startX += 32;
    butIconWriteID = GV->editState->MakeButton(startX, LAY_MODEBAR_Y + 1, Icon_WriteID, GV->editState->conMain);
    butIconWriteID->setRenderBG(false);
    butIconWriteID->SetTooltip(GETL2("Tooltip", Lang_TT_WriteID));
    startX += 32;
    butZoom = GV->editState->MakeButton(startX, LAY_MODEBAR_Y + 1, Icon_Zoom, GV->editState->conMain);
    butZoom->setRenderBG(false);
    butZoom->SetTooltip(GETL2("Tooltip", Lang_TT_ZoomTool));
}

cmmbTile::~cmmbTile() {
    delete ddActivePlane;
    delete butIconSelect;
    delete butIconPencil;
    delete butIconBrush;
    delete butIconFill;
    delete butIconWriteID;
    delete butZoom;
}

void cmmbTile::SetLayerListShown(bool shown) {
    if (shown == bLayerListShown) return;
    bLayerListShown = shown;
    if (bVisible) ddActivePlane->setVisible(shown);
    Move(*this, {butIconSelect, butIconPencil, butIconBrush, butIconFill, butIconWriteID, butZoom}, shown ? LayerListSpace : -LayerListSpace);
}

void cmmbTile::_setVisible(bool bVis) {
    ddActivePlane->setVisible(bVis && bLayerListShown);
    butIconSelect->setVisible(bVis);
    butIconPencil->setVisible(bVis);
    butIconBrush->setVisible(bVis);
    butIconFill->setVisible(bVis);
    butIconWriteID->setVisible(bVis);
    butZoom->setVisible(bVis);
}

void cmmbTile::_setEnabled(bool bEn) {
    ddActivePlane->setEnabled(bEn);
    butIconSelect->setEnabled(bEn);
    butIconPencil->setEnabled(bEn);
    butIconBrush->setEnabled(bEn);
    butIconFill->setEnabled(bEn);
    butIconWriteID->setEnabled(bEn);
    butZoom->setEnabled(bEn);
}

cmmbObject::cmmbObject(int startX) : cModeMenuBar(startX) {
    conNewObject = new SHR::Context(&GV->gcnParts, GV->fntMyriad16);
    conNewObject->hide();
    conNewObject->addActionListener(this);

    int yOff = LAY_MODEBAR_Y + 1;

    butIconSearchObject = GV->editState->MakeButton(69, yOff, Icon_Search, GV->editState->conMain, 1, 0);
    butIconSearchObject->SetTooltip(GETL2("Tooltip", Lang_TT_SearchObject));

    butIconNewObjEmpty = GV->editState->MakeButton(360, yOff, Icon_Star, GV->editState->conMain, 1, 0);
    butIconNewObjEmpty->SetTooltip(GETL2("Tooltip", Lang_TT_NewObject));

    vButtons.push_back(butIconSearchObject);
    vButtons.push_back(butIconNewObjEmpty);

    // Buttons of all games are made here; DocumentSwitched shows the ones the map's game has on the level.
    for (const auto &game : GV->games.GetGames()) {
        std::set<std::string> added;
        for (int level = 0; level <= game->GetInfo().levelsCount; ++level)
            for (const auto &item : game->GetToolbar(level)) {
                if (!added.insert(item.id).second) continue;
                auto *button = GV->editState->MakeButton(360, yOff, static_cast<Gfx32Icons>(Games::GetIcon(item.icon)),
                                                         GV->editState->conMain, 1, 0);
                button->SetTooltip(Games::GetText(item.tooltip).c_str());
                button->setId("OFF");
                button->setVisible(false);
                vGameButtons.push_back({game->GetInfo().id, item.id, button});
                vButtons.push_back(button);
            }
    }

    for (auto *button : vButtons)
        button->setRenderBG(false);
}

const cGameToolbarButton *cmmbObject::GetGameButton(const gcn::Widget *widget) const {
    const auto found = std::ranges::find(vGameButtons, widget, &cGameToolbarButton::hButton);
    return found == vGameButtons.end() ? nullptr : &*found;
}

void cmmbObject::DocumentSwitched() {
    auto *game = GV->editState->GetGameScript();
    int xOff = GV->editState->cbutActiveMode->getWidth() + 14 + (bLayerListShown ? LayerListSpace : 0);

    vSeparators.resize(1);
    for (auto *button : vButtons) {
        button->setId("OFF");
        button->setVisible(false);
    }
    conNewObject->ClearElements();
    vShownIcons.clear();

    const auto addButton = [&](SHR::But *button) {
        button->setId("");
        button->setVisible(bVisible);
        button->setX(xOff);
        xOff += 34;
    };
    const auto addSeparator = [&] {
        vSeparators.push_back(xOff + 5);
        xOff += 10;
    };

    if (bLayerListShown) vSeparators.push_back(vSeparators[0] + LayerListSpace);
    addButton(butIconSearchObject);
    addSeparator();
    addButton(butIconNewObjEmpty);
    conNewObject->AddElement(NOBJCON_EMPTY, GETL2S("ContextNewObj", "Empty"), GV->sprIcons16[Icon16_Star]);
    if (game) {
        for (const auto &item : game->GetToolbar(GV->editState->hParser->GetBaseLevel())) {
            const auto found = std::ranges::find_if(vGameButtons, [&](const cGameToolbarButton &button) {
                return button.item == item.id && button.game == game->GetInfo().id;
            });
            if (found == vGameButtons.end()) continue;
            if (item.startsGroup) addSeparator();
            addButton(found->hButton);
            const int index = static_cast<int>(found - vGameButtons.begin());
            auto *drawing = item.drawing.empty() ? nullptr : Games::GetToolbarIcon(item.drawing, false);
            auto *menuIcon = drawing ? Games::GetToolbarIcon(item.drawing, true) : Games::GetMenuIcon(item.menuIcon);
            conNewObject->AddElement(NOBJCON_GAME + index, Games::GetText(item.caption).c_str(), menuIcon);
            if (drawing) found->hButton->setIcon(drawing);
            else if (!item.imageSet.empty())
                vShownIcons.push_back({index, item.imageSet, item.frame, GV->sprIcons[Games::GetIcon(item.icon)], menuIcon});
        }
    }

    // With nothing but an empty object to add, the menu entry itself adds it.
    const bool hasGameButtons = conNewObject->GetElementsCount() > 1;
    GV->editState->conmodAtEmpty->GetElementByID(OBJMENU_NEWOBJ)->SetCascade(hasGameButtons ? conNewObject : NULL);
    GV->editState->conmodAtEmptyPaste->GetElementByID(OBJMENU_NEWOBJ)->SetCascade(hasGameButtons ? conNewObject : NULL);
    if (hasGameButtons) conNewObject->adjustSize();
    UpdateIcons();
}

void cmmbObject::UpdateIcons() {
    if (vShownIcons.empty()) return;
    auto *document = GV->editState->MDI ? GV->editState->MDI->GetActiveDoc() : nullptr;
    auto *bank = document ? document->hSprBank : nullptr;
    for (const auto &shown : vShownIcons) {
        auto *image = bank ? bank->GetSprite(shown.imageSet.c_str(), shown.frame) : nullptr;
        vGameButtons[shown.button].hButton->setIcon(image ? image : shown.icon);
        if (auto *element = conNewObject->GetElementByID(NOBJCON_GAME + shown.button))
            element->SetIcon(image ? image : shown.menuIcon);
    }
}

void cmmbObject::action(const gcn::ActionEvent &actionEvent) {
    if (actionEvent.getSource() != conNewObject) return;
    const int id = conNewObject->GetSelectedID();
    if (id == NOBJCON_EMPTY) butIconNewObjEmpty->simulatePress();
    else if (id >= NOBJCON_GAME && id - NOBJCON_GAME < static_cast<int>(vGameButtons.size()))
        vGameButtons[id - NOBJCON_GAME].hButton->simulatePress();
    else return;
    GV->editState->objContext->setVisible(false);
}

cmmbObject::~cmmbObject() {
    for (int i = 0; i < vButtons.size(); i++)
        delete vButtons[i];
}

void cmmbObject::SetLayerListShown(bool shown) {
    if (shown == bLayerListShown) return;
    bLayerListShown = shown;
    if (bVisible) GV->editState->hmbTile->ddActivePlane->setVisible(shown);
    Move(*this, vButtons, shown ? LayerListSpace : -LayerListSpace);
    if (shown) vSeparators.insert(vSeparators.begin() + 1, vSeparators[0] + LayerListSpace);
    else vSeparators.erase(vSeparators.begin() + 1);
}

void cmmbObject::_setVisible(bool bVis) {
    GV->editState->hmbTile->ddActivePlane->setVisible(bVis && bLayerListShown);
    for (int i = 0; i < vButtons.size(); i++)
        vButtons[i]->setVisible(vButtons[i]->getId() == "OFF" ? 0 : bVis);
}

void cmmbObject::_setEnabled(bool bEn) {
    GV->editState->hmbTile->ddActivePlane->setEnabled(bEn);
    for (int i = 0; i < vButtons.size(); i++)
        vButtons[i]->setEnabled(bEn);
}
