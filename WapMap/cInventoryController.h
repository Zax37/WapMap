#ifndef H_C_INVENTORYCONTROLLER
#define H_C_INVENTORYCONTROLLER

#include <string>
#include <utility>
#include <vector>
#include "games/game.h"

typedef std::pair<std::string, int> cInventoryItem;

#define GetInventoryItemImageSet(x) (x.first.c_str())
#define GetInventoryItemID(x)   (x.second)

class cInventoryController {
private:
    std::vector<Games::Item> vItems; // of the current map's game and level
    cInventoryItem hClipboard;
    int iDragOffX, iDragOffY;
    float fAnimTimer;
    int iAnimFrame;
public:
    cInventoryController();

    ~cInventoryController();

    cInventoryItem GetItemByID(int id);

    const std::vector<Games::Item> &GetItems() const { return vItems; }

    void SetItemInClipboard(cInventoryItem it, int offx, int offy);

    cInventoryItem GetItemInClipboard();

    void SetClipboardEmpty();

    bool IsClipboardEmpty();

    int GetAnimFrame() { return iAnimFrame; };

    void MapSwitch();

    void DrawDraggedObject();
};

#endif
