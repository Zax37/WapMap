#ifndef H_C_TILEGHOST
#define H_C_TILEGHOST

struct TileGhost {
    int x, y, id;
    WWD::Plane *pl;
};

// Where an object of a structure is shown while the structure is dragged.
struct ObjectGhost {
    WWD::Object *object;
    int x, y;
    bool isRemoved;
};

#endif
