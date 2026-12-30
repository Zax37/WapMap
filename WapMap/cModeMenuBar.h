#ifndef H_C_MODEMENUBAR
#define H_C_MODEMENUBAR

#include "../shared/gcnWidgets/wButton.h"
#include "../shared/gcnWidgets/wContext.h"
#include "../shared/gcnWidgets/wDropDown.h"
#include <string>
#include <vector>

// Buttons of the game scripts follow, in the order of cmmbObject::vGameButtons.
#define NOBJCON_EMPTY 0
#define NOBJCON_GAME  1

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

protected:
    virtual void _setVisible(bool bVis);

    virtual void _setEnabled(bool bEn);

public:
    SHR::But *butIconSearchObject, *butIconNewObjEmpty;
    std::vector<SHR::But *> vButtons;

    cmmbObject(int startX);

    ~cmmbObject();

    SHR::Context *GetContext() { return conNewObject; };

    // Null when it isn't a button of a game script.
    const cGameToolbarButton *GetGameButton(const gcn::Widget *widget) const;

    virtual void DocumentSwitched();

    // The list of layers of the other bar, for games where they are rooms with their own objects.
    void SetLayerListShown(bool shown);

    // Images come and go with the graphics of the map, so this has to be called before drawing.
    void UpdateIcons();

    void action(const gcn::ActionEvent &actionEvent); //inherited from ActionListener
};

#endif
