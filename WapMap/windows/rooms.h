#ifndef H_WIN_ROOMS
#define H_WIN_ROOMS

#include "window.h"
#include "../../shared/gcnWidgets/wListbox.h"
#include "../../shared/gcnWidgets/wScrollArea.h"
#include <string>
#include <vector>

// The list of rooms of the active map; choosing one shows it in place of the current one.
class winRooms : public cWindow, private gcn::ListModel {
private:
    SHR::ListBox *lbRooms;
    SHR::ScrollArea *saRooms;
    std::vector<std::string> names;
    std::vector<int> numbers; // of the rooms, in the order of the list
    int current = -1;
#ifdef WAPMAP_ENABLE_IMGUI
    bool open = false, positionOnOpen = false, showCurrent = false;
    int requested = -1;
#endif

    int getNumberOfElements() override { return static_cast<int>(names.size()); }

    std::string getElementAt(int i) override { return i >= 0 && i < getNumberOfElements() ? names[i] : ""; }

public:
    winRooms();

    void Toggle();

    // Opens it where it was and doesn't take the keyboard.
    void Restore();

    // The active map or its room has changed.
    void Refresh();

    // Whether there's anything to choose from.
    bool HasRooms() const { return names.size() > 1; }

    void action(const gcn::ActionEvent &actionEvent) override;

#ifdef WAPMAP_ENABLE_IMGUI
    void Think() override;
    void Open() override;
    void Close() override;
    void DrawImGui() override;
    bool isOpened() override { return open; }
#endif
};

#endif // H_WIN_ROOMS
