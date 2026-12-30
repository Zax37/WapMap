#ifndef H_C_MODEMENUBAR
#define H_C_MODEMENUBAR

#include "../shared/gcnWidgets/wButton.h"
#include "../shared/gcnWidgets/wContext.h"
#include "../shared/gcnWidgets/wDropDown.h"
#include <string>
#include <utility>
#include <vector>

// Buttons of the game scripts follow, in the order of cmmbObject::vGameButtons.
#define NOBJCON_EMPTY 0
#define NOBJCON_GAME  1
// Objects that the user added to the toolbar of the map, in the order of DocumentData::vOwnObjects.
#define NOBJCON_OWN   10000

namespace WWD { class Object; }

class cModeMenuBar {
protected:
    bool bVisible, bEnabled;

    virtual void _setVisible(bool bVis) {};

    virtual void _setEnabled(bool bEn) {};
public:
    cModeMenuBar(int startX);

    virtual ~cModeMenuBar();

    void SetVisible(bool bVis);

    void SetEnabled(bool bEn);

    bool IsVisible() { return bVisible; };

    bool IsEnabled() { return bEnabled; };

    virtual void DocumentSwitched() {};
    std::vector<int> vSeparators;
};

class cmmbTile : public cModeMenuBar {
private:
protected:
    virtual void _setVisible(bool bVis);

    virtual void _setEnabled(bool bEn);

public:
    SHR::DropDown* ddActivePlane;
    SHR::But *butIconSelect, *butIconPencil, *butIconBrush, *butIconFill, *butIconWriteID, *butZoom;

    cmmbTile(int startX);

    ~cmmbTile();

    // Without the list the buttons take its place.
    void SetLayerListShown(bool shown);

private:
    bool bLayerListShown = true;
};

// A toolbar button described by a game script.
struct cGameToolbarButton {
    std::string game, item;
    SHR::But *hButton;
};

class cmmbObject : public cModeMenuBar, public gcn::ActionListener {
private:
    SHR::Context *conNewObject;
    bool bFromMenu = false;
    std::vector<cGameToolbarButton> vGameButtons; // of all games

    // Buttons shown for this map whose icons are among its graphics.
    struct cShownIcon {
        int button; // in vGameButtons
        std::string imageSet;
        int frame;
        hgeSprite *icon, *menuIcon; // while the image isn't there
    };
    std::vector<cShownIcon> vShownIcons;
    bool bLayerListShown = false;

    // The first own objects have buttons, as many as fit; all of them are in the menu.
    static constexpr size_t MaxOwnButtons = 40;
    std::vector<SHR::But *> vOwnButtons;
    int iEditedOwnObject = -1;

    // What the buttons were laid out for.
    const void *hShownBank = nullptr;
    int iShownRevision = 0, iLastRevision = 0, iShownWidth = 0;

protected:
    virtual void _setVisible(bool bVis);

    virtual void _setEnabled(bool bEn);

public:
    SHR::But *butIconSearchObject, *butIconNewObjEmpty;
    std::vector<SHR::But *> vButtons;

    cmmbObject(int startX);

    ~cmmbObject();

    SHR::Context *GetContext() { return conNewObject; };

    // Whether the object is being added from the menu, so it belongs where that was opened.
    bool IsAddingFromMenu() const { return bFromMenu; }

    // Null when it isn't a button of a game script.
    const cGameToolbarButton *GetGameButton(const gcn::Widget *widget) const;

    virtual void DocumentSwitched();

    // Its index in DocumentData::vOwnObjects, or -1 when the button isn't of an own object.
    int GetOwnObject(const gcn::Widget *widget) const;

    // Where its button is, or the end of the toolbar when it doesn't fit there.
    float GetOwnObjectX(size_t index) const;

    void AddOwnObject(WWD::Object *object);

    void RenameOwnObject(size_t index, const std::string &name);

    void RemoveOwnObject(size_t index);

    // The one that has just been added and waits for a name, or -1; asked once.
    int TakeEditedOwnObject() { return std::exchange(iEditedOwnObject, -1); }

    // The list of layers of the other bar, for games where they are rooms with their own objects.
    void SetLayerListShown(bool shown);

    // Images come and go with the graphics of the map, so this has to be called before drawing.
    void UpdateIcons();

    void action(const gcn::ActionEvent &actionEvent); //inherited from ActionListener
};

#endif
