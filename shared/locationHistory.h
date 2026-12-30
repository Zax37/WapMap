#ifndef H_C_LOCATION_HISTORY
#define H_C_LOCATION_HISTORY

#include <vector>

// Places on a map that were left by going to another one, like pages in a browser.
class cLocationHistory {
public:
    struct Place {
        int room = -1; // none in maps without rooms
        float x = 0, y = 0; // the middle of the view
    };

    static constexpr size_t MaxPlaces = 200;

    // Null when there's nothing there.
    const Place *Get(bool back) const {
        const auto &places = back ? previous : next;
        return places.empty() ? nullptr : &places.back();
    }

    // A new place was opened from this one.
    void Leave(const Place &place) {
        next.clear();
        Add(previous, place);
    }

    // Went from this place to the one that Get gives.
    void Go(bool back, const Place &from) {
        auto &places = back ? previous : next;
        if (places.empty()) return;
        places.pop_back();
        Add(back ? next : previous, from);
    }

private:
    static void Add(std::vector<Place> &places, const Place &place) {
        if (places.size() >= MaxPlaces) places.erase(places.begin());
        places.push_back(place);
    }

    std::vector<Place> previous, next; // the nearest one is the last
};

#endif
