#ifndef H_LAST_TWO
#define H_LAST_TWO

#include <optional>
#include <utility>

// The chosen thing and the one before it, for switching between them.
template<class T>
class cLastTwo {
public:
    // Call it with what's chosen now, as often as you like. With `browsing` it's only on the way to something else, so it isn't
    // remembered when it's left, unless it was used.
    void Follow(const T &now, bool browsing = false) {
        if (current && *current == now) return;
        if (current && (isWanted || !previous || *previous == now)) previous = current;
        current = now;
        isWanted = !browsing;
    }

    void Use() { isWanted = true; }

    // The one to choose now, if there was any other before. The next call gives back this one.
    std::optional<T> Switch() {
        if (!previous) return std::nullopt;
        std::swap(current, previous);
        isWanted = true;
        return current;
    }

private:
    std::optional<T> current, previous;
    bool isWanted = true;
};

#endif
