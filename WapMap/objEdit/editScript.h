#ifndef H_C_OE_SCRIPT
#define H_C_OE_SCRIPT

#include "../states/objedit.h"
#include "../games/game.h"
#include "../../shared/gcnWidgets/cTooltip.h"
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace SHR { class TextDropDown; }

class cSprBankAssetIMG;

namespace ObjEdit {
    class cInvPickbox;

    // The "easy edit" window of objects described by a game script. It lays out the fields listed by the script, passes
    // changes to it and shows the results right away.
    class cEditObjScript : public cObjEdit {
    private:
        struct Control;

        std::unique_ptr<Games::Form> hForm;
        std::vector<std::unique_ptr<Control>> vControls; // one for each field
        std::unique_ptr<SHR::Lab> labNext;
        std::unique_ptr<cSoundPlayer> hPlayer;
        std::unique_ptr<cInvPickbox> hInventory;
        std::string strSound; // the one in the player
        bool bRebuild = false;

        // The field picked on the map right now, empty for none.
        std::string strPicked;
        Games::Value hPickBackup;
        std::optional<std::pair<int, int>> pickStart; // of a dragged area
        WWD::Object *hLinkable = nullptr; // under the mouse when links are picked
        bool bDraggingVector = false;

        std::string strHandle; // the field dragged on the map, empty for none
        bool ThinkNumberHandles(bool mouseOnMap, int x, int y);
        void SetNumberHandle(double x, double y);
        std::optional<Games::Handle> hNumberHandle; // the one being dragged, as it was when it was grabbed
        Games::Object hNumberHandleObject; // from the same time
        int iHandleX = 0, iHandleY = 0; // from the mouse
        std::vector<Games::Object> vInitial; // the edited object and the others before any change
        std::vector<WWD::Object *> vOthers; // on the map, see Games::Form::GetOthers
        SHR::cTooltip hTooltip;
        const gcn::Widget *hHinted = nullptr;
#ifdef WAPMAP_ENABLE_IMGUI
        int nativeBuiltWidth = 0; // for which the fields were laid out
        bool nativeComplete = false; // the type of a new object is chosen, so the window has all its fields
#endif

        Control *GetPicked();

        std::vector<const Games::Field *> GetOrderedFields() const;

        bool MatchesFields() const;

        void Update(const Control *edited = nullptr);

        void Build();

        void Clear();

        void Refresh(const Control *edited = nullptr);

        void ApplyObject();

        void ApplyOthers();

        std::vector<Games::Object> GetEdited() const;

        void Press(Control &control);

        // Returns false if the script didn't accept the value.
        bool SetValue(Control &control, const Games::Value &value, bool typed = false);

        void SyncPosition();

        void StartPicking(Control &control);

        void StopPicking(bool accept);

        void ThinkPicking(bool mouseOnMap, int x, int y);

        void ThinkLinking(Control &control, bool mouseOnMap, int x, int y);

        void RenderLinks();

        void SaveLinks();

        // Returns whether one is being dragged.
        bool ThinkHandles(bool mouseOnMap, int x, int y);

        void ThinkVector(Control &control, bool mouseOnMap, float mx, float my);

        int GetHoveredOption(const Control &control, float mx, float my) const;

        std::string GetHint(const Control &control, int option) const;

        cSprBankAssetIMG *GetOptionImage(const Games::Field::Option &option) const; // null when there is none

    protected:
        void _Think(bool bMouseConsumed) override;

        WWD::Rect GetDragArea() override;

        std::string GetTooltip(const gcn::Widget *widget) const override;

    public:
        cEditObjScript(WWD::Object *obj, State::EditingWW *st, Games::Game &game);

        ~cEditObjScript() override;

        void Draw() override;
#ifdef WAPMAP_ENABLE_IMGUI
        void DrawImGui() override;
#endif

        void RenderObjectOverlay() override;

        bool HasOverlay() const override;

        std::vector<WWD::Object *> GetOtherObjects() const override;

        void Action(const gcn::ActionEvent &actionEvent) override;

        void Save() override;

        // The form itself is handed over to the window of the next object.
        void *GenerateNextObjectData() override;

        void ApplyDataFromPrevObject(void *ptr) override;

        void ObjectMovedInsideEasyEdit(int fromX, int fromY) override;

        void HandleEscape() override;

        void Suspend() override;

        void Resume() override;

        void AssetsReplaced() override;

        bool HasUnappliedChanges(bool creating) override;
    };
}

#endif
