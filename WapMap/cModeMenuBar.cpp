#include "cModeMenuBar.h"
#include "globals.h"
#include "states/editing_ww.h"
#include "langID.h"
#include "cAppMenu.h"
#include "games/editor.h"
#include "games/wwdObject.h"
#include "../shared/jsonMap.h"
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
        for (Games::Context context; context.level <= game->GetInfo().levelsCount; ++context.level)
            for (const auto &item : game->GetToolbar(context, true)) {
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

    for (size_t i = 0; i < MaxOwnButtons; ++i) {
        auto *button = GV->editState->MakeButton(360, yOff, Icon_Star, GV->editState->conMain, 1, 0);
        button->setId("OFF");
        button->setVisible(false);
        vOwnButtons.push_back(button);
        vButtons.push_back(button);
    }

    for (auto *button : vButtons)
        button->setRenderBG(false);
}

const cGameToolbarButton *cmmbObject::GetGameButton(const gcn::Widget *widget) const {
    const auto found = std::ranges::find(vGameButtons, widget, &cGameToolbarButton::hButton);
    return found == vGameButtons.end() ? nullptr : &*found;
}

int cmmbObject::GetOwnObject(const gcn::Widget *widget) const {
    const auto found = std::ranges::find(vOwnButtons, widget);
    return found == vOwnButtons.end() ? -1 : static_cast<int>(found - vOwnButtons.begin());
}

float cmmbObject::GetOwnObjectX(size_t index) const {
    if (index < vOwnButtons.size() && vOwnButtons[index]->getId() != "OFF") return static_cast<float>(vOwnButtons[index]->getX());
    return static_cast<float>(iShownWidth - 34);
}

void cmmbObject::AddOwnObject(WWD::Object *object) {
    auto *state = GV->editState;
    cOwnObject own;
    own.object = Games::ToScript(*object);
    own.object.params[Games::ParamID] = 0;
    own.name = own.object.name.empty() ? own.object.logic : own.object.name;
    if (const auto described = WWD::GetMapObject(*state->hParser, *object)) own.properties = described->properties.dump();
    auto &objects = state->MDI->GetActiveDoc()->vOwnObjects;
    objects.push_back(std::move(own));
    iEditedOwnObject = static_cast<int>(objects.size()) - 1;
    state->MarkUnsaved();
    DocumentSwitched();
}

void cmmbObject::RenameOwnObject(size_t index, const std::string &name) {
    auto &objects = GV->editState->MDI->GetActiveDoc()->vOwnObjects;
    if (index >= objects.size() || objects[index].name == name) return;
    objects[index].name = name;
    GV->editState->MarkUnsaved();
    DocumentSwitched();
}

void cmmbObject::RemoveOwnObject(size_t index) {
    auto &objects = GV->editState->MDI->GetActiveDoc()->vOwnObjects;
    if (index >= objects.size()) return;
    objects.erase(objects.begin() + static_cast<std::ptrdiff_t>(index));
    GV->editState->MarkUnsaved();
    DocumentSwitched();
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

    iShownWidth = hge->System_GetState(HGE_SCREENWIDTH);
    const auto addButton = [&](SHR::But *button) {
        if (xOff + 34 > iShownWidth) return; // it's still in the menu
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
        for (const auto &item : game->GetToolbar(GV->editState->GetScriptContext(0, 0))) {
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

    auto *document = GV->editState->hParser && GV->editState->MDI ? GV->editState->MDI->GetActiveDoc() : nullptr;
    hShownBank = document ? document->hSprBank : nullptr;
    iShownRevision = iLastRevision = document && document->hSprBank ? document->hSprBank->GetRevision() : 0;
    if (document && !document->vOwnObjects.empty()) {
        addSeparator();
        conNewObject->AddSeparator();
        for (size_t i = 0; i < document->vOwnObjects.size(); ++i) {
            const auto &name = document->vOwnObjects[i].name;
            conNewObject->AddElement(NOBJCON_OWN + static_cast<int>(i), name.c_str(), GV->sprIcons16[Icon16_Star]);
            if (i >= vOwnButtons.size()) continue;
            addButton(vOwnButtons[i]);
            vOwnButtons[i]->SetTooltip((name + "\n" + GETL2S("OwnObject", "Hint")).c_str());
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
    auto *document = GV->editState->hParser && GV->editState->MDI ? GV->editState->MDI->GetActiveDoc() : nullptr;
    auto *bank = document ? document->hSprBank : nullptr;
    if (bank && bank == hShownBank) {
        // What the map can have depends on its graphics. While they are being loaded, wait for a frame without new ones.
        const int revision = bank->GetRevision();
        const bool settled = revision == std::exchange(iLastRevision, revision);
        if ((settled && revision != iShownRevision) || iShownWidth != hge->System_GetState(HGE_SCREENWIDTH)) DocumentSwitched();
    }
    if (document)
        for (size_t i = 0; i < document->vOwnObjects.size(); ++i) {
            const auto &object = document->vOwnObjects[i].object;
            auto *image = bank ? bank->GetSprite(object.imageSet.c_str(), object.params[Games::ParamI]) : nullptr;
            if (!image && bank) image = bank->GetSprite(object.imageSet.c_str(), -1);
            if (i < vOwnButtons.size()) vOwnButtons[i]->setIcon(image ? image : GV->sprIcons[Icon_Star]);
            if (auto *element = conNewObject->GetElementByID(NOBJCON_OWN + static_cast<int>(i)))
                element->SetIcon(image ? image : GV->sprIcons16[Icon16_Star]);
        }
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
    bFromMenu = true;
    if (id == NOBJCON_EMPTY) butIconNewObjEmpty->simulatePress();
    else if (id >= NOBJCON_GAME && id - NOBJCON_GAME < static_cast<int>(vGameButtons.size()))
        vGameButtons[id - NOBJCON_GAME].hButton->simulatePress();
    else if (id >= NOBJCON_OWN) GV->editState->CreateOwnObject(id - NOBJCON_OWN);
    bFromMenu = false;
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
