#ifndef H_WIN_HOTKEYS
#define H_WIN_HOTKEYS

#include "../../shared/gcnWidgets/wSlider.h"
#include "../../shared/gcnWidgets/wScrollArea.h"

#include "window.h"

class winHotkeys : public cWindow {
private:
    const char* getStr(const wchar_t* str);
    WIDG::Viewport *vp;
    int m_width, m_height;
    int m_hotkeysPerFrame, m_separatorX, m_descrWidth, m_descrSpacing;
    SHR::ScrollArea *saHotkeys;
    SHR::Container *conHotkeys;
    std::vector<std::pair<const char*, const char*>> m_vHotkeysList;

public:
    winHotkeys();

    virtual void Think() override;
    virtual void Draw(int piCode) override;

    void createHotkeysList();

#ifdef WAPMAP_ENABLE_IMGUI
    void Open() override;
    void Close() override;
    void DrawImGui() override;
    bool isOpened() override { return open; }

private:
    bool open{}, positionOnOpen{};
#endif
};

#endif // H_WIN_HOTKEYS
