#ifndef H_WINDOW
#define H_WINDOW

#include "../wViewport.h"
#include "../../shared/gcnWidgets/wWin.h"
#include "../globals.h"

extern HGE* hge;

class cWindow : public WIDG::VpCallback, public gcn::ActionListener {
protected:
    SHR::Win myWin;
public:
    cWindow(const char* name) : myWin(&GV->gcnParts, name) {
        myWin.setVisible(false);
        myWin.setClose(true);
        myWin.addActionListener(this);
    }

    cWindow(const char* name, int w, int h) : cWindow(name) {
        myWin.setDimension(gcn::Rectangle(0, 0, w, h));
    }

    ~cWindow() override = default;

    virtual void Think() {};
#ifdef WAPMAP_ENABLE_IMGUI
    virtual void DrawImGui() {};
#endif

    // Another map is active, or the active one has new assets.
    virtual void OnDocumentChange() {};

    // The map is about to be deleted; the active one is another already.
    virtual void OnDocumentClosed(const WWD::Parser*) {};

    // Whether closing the map would lose something typed into this window.
    virtual bool HasUnappliedChanges(const WWD::Parser*) { return false; }

    virtual void Open() {
        myWin.setPosition((hge->System_GetState(HGE_SCREENWIDTH) - myWin.getWidth()) / 2,
                          (hge->System_GetState(HGE_SCREENHEIGHT) - myWin.getHeight()) / 2);
        myWin.setVisible(true);
        myWin.getParent()->moveToTop(&myWin);
    };

    virtual void Close() {
        myWin.setVisible(false);
    };

    SHR::Win *GetWindow() { return &myWin; };

    void action(const gcn::ActionEvent &) override {};

    virtual bool isOpened() { return myWin.isVisible();}
};

#endif // H_WINDOW
