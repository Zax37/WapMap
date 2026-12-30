#pragma once
#ifdef WAPMAP_ENABLE_IMGUI
#include "../imguiTheme.h"
#include <array>
#include <string>
#include <unordered_map>
#include "guichan/widget.hpp"

namespace WapMapImGui {
// Text that is being typed; only valid text gets to the widget.
struct Draft {
    std::array<char, 1025> text{};
    std::string legacy;
};
using Drafts = std::unordered_map<gcn::Widget *, Draft>;

// Shows a guichan widget with ImGui at the cursor. The widget keeps the value. Returns true when a button was pressed or
// a value changed; the widget's listeners aren't called for buttons.
bool GuichanControl(gcn::Widget *widget, Drafts &drafts);
}
#endif
