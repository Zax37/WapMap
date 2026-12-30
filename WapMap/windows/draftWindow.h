#pragma once
#ifdef WAPMAP_ENABLE_IMGUI
#include "window.h"
#include "../cMDI.h"
#include <map>
#include <utility>

// A window that edits one map and applies the changes only when told to. It belongs to that map:
// it hides when another map becomes active and comes back with everything typed into it.
// Draft holds what is being edited and tells with IsChanged() if it differs from the map.
template <typename Draft>
class cDraftWindow : public cWindow, protected Draft {
    std::map<const WWD::Parser*, Draft> hidden;
    bool returning{};
protected:
    bool open{}, positionOnOpen{};
    WWD::Parser* document{};

    // The draft is shown for the active map again, or the assets of the map were replaced.
    virtual void Attach() {}

    // The map keeps the focus when the window comes back together with it.
    ImGuiWindowFlags AppearingFlags() { return std::exchange(returning, false) ? ImGuiWindowFlags_NoFocusOnAppearing : 0; }
public:
    using cWindow::cWindow;

    void OnDocumentChange() override {
        auto* active = cMDI::GetActiveParser();
        if (open && document != active) {
            hidden.insert_or_assign(document, std::move(static_cast<Draft&>(*this)));
            static_cast<Draft&>(*this) = Draft{};
            open = false;
            document = nullptr;
        }
        if (!open) {
            const auto draft = hidden.find(active);
            if (draft == hidden.end()) return;
            static_cast<Draft&>(*this) = std::move(draft->second);
            hidden.erase(draft);
            document = active;
            open = returning = true;
        }
        Attach();
    }

    void OnDocumentClosed(const WWD::Parser* parser) override {
        hidden.erase(parser);
        if (document == parser) Close();
    }

    bool HasUnappliedChanges(const WWD::Parser* parser) override {
        if (open && document == parser) return Draft::IsChanged();
        const auto draft = hidden.find(parser);
        return draft != hidden.end() && draft->second.IsChanged();
    }

    bool isOpened() override { return open; }
};
#endif
