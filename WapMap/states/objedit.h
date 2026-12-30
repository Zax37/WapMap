#ifndef H_C_OBJECTEDIT
#define H_C_OBJECTEDIT

#include "../../shared/cStateMgr.h"
#include "../../shared/gcnWidgets/wContainer.h"
#include "../../shared/gcnWidgets/wSlider.h"
#include "../../shared/gcnWidgets/wWin.h"
#include "../../shared/gcnWidgets/wButton.h"
#include "../../shared/gcnWidgets/wScrollArea.h"
#include "../../shared/gcnWidgets/wCheckbox.h"
#include "../../shared/gcnWidgets/wDropDown.h"
#include "../../shared/gcnWidgets/wLabel.h"
#include "../../shared/gcnWidgets/wTextField.h"
#include "../../shared/gcnWidgets/wTabbedArea.h"
#include "../../shared/gcnWidgets/wRadioBut.h"
#include "../../shared/cWWD.h"
#include "../wViewport.h"
#include "../cSoundPlayer.h"
#include "guichan.hpp"
#ifdef WAPMAP_ENABLE_IMGUI
#include <array>
#include <map>
#endif

namespace State {
    class EditingWW;
}

class cBankImageSet;
namespace SHR { class InvTab; }

namespace ObjEdit {
    class EditingWW;

    class cObjEdit;

    class cObjEditVP : public WIDG::VpCallback {
    protected:
		cObjEdit *m_hOwn;
    public:
		virtual void Draw(int iCode);

        cObjEditVP(cObjEdit *owner) { m_hOwn = owner; };
    };

    class cObjEditAL : public gcn::ActionListener {
    private:
        cObjEdit *m_hOwn;
    public:
        void action(const gcn::ActionEvent &actionEvent);

        cObjEditAL(cObjEdit *owner) { m_hOwn = owner; };
    };

    class cObjEdit {
    private:
        bool bObjectSaved, bChangesMade;
        bool _bAddNext;

        void SaveChanges();

    protected:
        int _iDragOffX, _iDragOffY;
#ifdef WAPMAP_ENABLE_IMGUI
        bool nativeWindow = false, nativePosition = true, nativeInputFocused = false, nativeBusy = false;
        bool nativeOnScreen = false;
        bool nativeReturning = false; // the map keeps the focus
        bool nativeValid = true;
        bool nativeTextFields = false; // fields that aren't numerical hold any text
        float nativeFooterY = -1;
        // What the window keeps, 0 for the size of the content. "win" has the size of the whole content.
        struct NativeSize { int width = 0; float height = 0; };
        NativeSize nativeSize;
        int nativeLeastWidth = 0;
        float nativeWidth = 0, nativeHeight = 0; // of the window in the last frame
        bool nativeDocked = false, nativeResizing = false, nativeScrollbar = false;
        void PlaceNativeWindow();
        void ReadNativeSize();
        struct NativeInteger { std::array<char, 64> text{}; std::string legacy; };
        std::map<SHR::TextField*, NativeInteger> nativeIntegers;
        struct NativeText { std::array<char, 4096> text{}; std::string legacy; };
        std::map<gcn::Widget*, NativeText> nativeTexts;
        gcn::Widget* nativeAction = nullptr;
        SHR::InvTab* nativeInventoryTarget = nullptr;
        int nativeInventoryItem = -1, nativeInventorySelection = -1;
        bool BeginNativeWindow();
        void DrawNativeControls(SHR::Container* container = nullptr, int offsetX = 0, int offsetY = 0);
        void EndNativeWindow();
#endif
        DWORD dwHighlightColor;
        bool bAllowDragging;
        bool _bDragging;
		cObjEditVP *vpCB;

        WWD::Object *hOrigObj;
        WWD::Object *hTempObj;

        WIDG::Viewport *vpAdv;
        State::EditingWW *hState;
        bool bKill;
        cObjEditAL *hAL;

		SHR::Win *win;
        SHR::But *_butAddNext, *_butSave;

        friend class cObjEditVP;

        friend class cObjEditAL;

        bool ChangesMade();

        virtual void _Think(bool bMouseConsumed) {};

        virtual WWD::Rect GetDragArea(); // where the mouse has to be pressed to move the object

        virtual std::string GetTooltip(const gcn::Widget *widget) const { return ""; }
    public:
        virtual ~cObjEdit();

        cObjEdit(WWD::Object *obj, State::EditingWW *st);

        virtual void Draw() {};
#ifdef WAPMAP_ENABLE_IMGUI
        virtual void DrawImGui();
#endif

        virtual void RenderObjectOverlay() {};

        virtual bool HasOverlay() const { return false; } // instead of the usual one of the object

        virtual void Think(bool bMouseConsumed);

        virtual void Action(const gcn::ActionEvent &actionEvent) {};

        virtual void Save() {};

        void SetKill(bool b) { bKill = b; };

        bool Kill() { return bKill; };

        bool ObjectSaved() { return bObjectSaved; };

        WWD::Object *GetOrigObj() { return hOrigObj; };

        WWD::Object *GetTempObj() { return hTempObj; };

        // The ones made besides the edited one, if they were saved.
        virtual std::vector<WWD::Object *> GetOtherObjects() const { return {}; }

        bool IsAddingNext() { return _bAddNext; };

        DWORD GetHighlightColor() { return dwHighlightColor; };
        int _iMoveInitX, _iMoveInitY;

        bool IsMovingObject() { return _bDragging; };

        virtual void *GenerateNextObjectData() { return NULL; };

        virtual void ApplyDataFromPrevObject(void *ptr) {};

        virtual void ObjectMovedInsideEasyEdit(int fromX, int fromY) {};

		virtual bool IsAnyInputFocused();

        void GetWindowPosition(int& x, int& y);

        void SetWindowPosition(int x, int y);

#ifdef WAPMAP_ENABLE_IMGUI
        NativeSize GetNativeSize() const { return {nativeSize.width, nativeHeight}; }

        void SetNativeSize(NativeSize size) { nativeSize = size; }
#endif

        virtual void HandleEscape();

        // The window hides when another map becomes active and comes back with this one. Both are called while the map is
        // the active one.
        virtual void Suspend();

        virtual void Resume();

        // The graphics and sounds of the map were loaded again. Called between the two above.
        virtual void AssetsReplaced() {};

        // Whether closing the window would lose anything. A new object isn't on the map until it's saved.
        virtual bool HasUnappliedChanges(bool creating) { return !bObjectSaved && (creating || ChangesMade()); }
    };
};

#endif
