#ifndef SHR_INV_H
#define SHR_INV_H

#include "../cGUIparts.h"

#include <algorithm>
#include <string>
#include <vector>

#include "guichan/focuslistener.hpp"
#include "guichan/graphics.hpp"
#include "guichan/keylistener.hpp"
#include "guichan/mouseevent.hpp"
#include "guichan/mouselistener.hpp"
#include "guichan/platform.hpp"
#include "guichan/widget.hpp"

#include "cTooltip.h"

#include "../../WapMap/cInventoryController.h"

using namespace gcn;

namespace SHR {
    class GCN_CORE_DECLSPEC InvTab : public gcn::Widget,
                                     public MouseListener
        //public cTooltip
    {
    public:
        InvTab(guiParts *Parts);

        void adjustSize();

        virtual void draw(Graphics *graphics);

        virtual void mousePressed(MouseEvent &mouseEvent);

        virtual void mouseReleased(MouseEvent &mouseEvent);

        virtual void mouseEntered(MouseEvent &mouseEvent);

        virtual void mouseExited(MouseEvent &mouseEvent);

        virtual void mouseDragged(DragEvent &mouseEvent);

        cInventoryItem GetItem() { return mItem; };

        void ObjectDropped();

        void SetItem(cInventoryItem it) { mItem = it; };

        // An image drawn behind the item, for example of what it's dropped by.
        void SetBackground(const std::string &imageSet) { mBackground = imageSet; }
        const std::string &GetBackground() const { return mBackground; }

        // Items that do nothing here are drawn in red.
        void SetUnusable(const std::vector<int> &items) { mUnusable = items; }
        bool IsUnusable(int item) const { return std::ranges::find(mUnusable, item) != mUnusable.end(); }

    protected:
        guiParts *hGfx;

        bool mHasMouse;
        bool mKeyPressed;
        bool mMousePressed;
        cInventoryItem mItem;
        std::string mBackground;
        std::vector<int> mUnusable;
    };
}

#endif
