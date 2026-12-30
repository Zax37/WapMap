// Going back and forth between places of a map.
#include "locationHistory.h"
#include <cstdio>

static int failures = 0;

#define CHECK(cond) \
    do { if (!(cond)) { printf("%s:%d: failed: %s\n", __FILE__, __LINE__, #cond); ++failures; } } while (0)

int main() {
    cLocationHistory history;
    CHECK(!history.Get(true) && !history.Get(false));
    history.Go(true, {}); // nowhere to go, so nothing happens
    CHECK(!history.Get(false));

    // Three rooms, and then all the way back and forth.
    history.Leave({0, 10, 20});
    history.Leave({1, 30, 40});
    CHECK(history.Get(true)->room == 1 && !history.Get(false));
    history.Go(true, {2, 50, 60});
    CHECK(history.Get(true)->room == 0 && history.Get(false)->room == 2);
    history.Go(true, {1, 31, 41}); // the view was moved a bit in the meantime
    CHECK(!history.Get(true) && history.Get(false)->room == 1 && history.Get(false)->x == 31);
    history.Go(false, {0, 10, 20});
    history.Go(false, {1, 31, 41});
    CHECK(history.Get(true)->room == 1 && !history.Get(false));

    // Another way from the middle.
    history.Go(true, {2, 50, 60});
    history.Leave({1, 0, 0});
    CHECK(history.Get(true)->room == 1 && !history.Get(false));

    for (int i = 0; i < 1000; ++i) history.Leave({i, 0, 0});
    CHECK(history.Get(true)->room == 999);
    size_t count = 0;
    for (; history.Get(true); ++count) history.Go(true, {});
    CHECK(count == cLocationHistory::MaxPlaces);

    if (!failures) printf("location history: ok\n");
    return failures != 0;
}
