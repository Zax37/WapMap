// Switching between the two last chosen things.
#include "lastTwo.h"
#include <cstdio>

static int failures = 0;

#define CHECK(cond) \
    do { if (!(cond)) { printf("%s:%d: failed: %s\n", __FILE__, __LINE__, #cond); ++failures; } } while (0)

int main() {
    cLastTwo<int> last;
    CHECK(!last.Switch());
    last.Follow(1);
    last.Follow(1);
    CHECK(!last.Switch());
    last.Follow(2);
    CHECK(last.Switch() == 1);
    last.Follow(1); // the editor sees what was switched
    CHECK(last.Switch() == 2);
    CHECK(last.Switch() == 1);

    // Chosen by hand, also the one that Switch would give.
    last.Follow(2);
    CHECK(last.Switch() == 1);
    last.Follow(3);
    CHECK(last.Switch() == 1);
    CHECK(last.Switch() == 3);

    // What was only passed on the way isn't remembered.
    last.Follow(4, true);
    last.Follow(5, true);
    last.Follow(6, true);
    CHECK(last.Switch() == 3);
    CHECK(last.Switch() == 6);
    last.Follow(7, true);
    last.Use();
    last.Follow(8, true);
    CHECK(last.Switch() == 7);

    if (!failures) printf("last two: ok\n");
    return failures != 0;
}
