#ifndef H_WIN_HISTORY
#define H_WIN_HISTORY

#include "window.h"
#include "../../shared/gcnWidgets/wListbox.h"
#include "../../shared/gcnWidgets/wScrollArea.h"

class cUndoManager;

// The list of steps of the active map; choosing one goes back or forward to the state after it.
class winHistory : public cWindow, private gcn::ListModel {
private:
    SHR::ListBox *lbSteps;
    SHR::ScrollArea *saSteps;
    size_t shownPosition = 0, shownCount = 0;
#ifdef WAPMAP_ENABLE_IMGUI
    bool open = false, positionOnOpen = false;
    int requested = -1;
#endif

    static cUndoManager *GetHistory();

    // The first row is the state before the oldest step.
    int getNumberOfElements() override;

    std::string getElementAt(int i) override;

public:
    winHistory();

    void Toggle();

    // Opens it where it was and doesn't take the keyboard.
    void Restore();

    void Think() override;

    void action(const gcn::ActionEvent &actionEvent) override;

#ifdef WAPMAP_ENABLE_IMGUI
    void Open() override;
    void Close() override;
    void DrawImGui() override;
    bool isOpened() override { return open; }
#endif
};

#endif // H_WIN_HISTORY
