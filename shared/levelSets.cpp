#include "levelSets.h"
#include "mapFile.h"
#include <algorithm>
#include <cctype>
#include <vector>

using engine::map::Layer;
using engine::map::Map;

namespace {
    constexpr int SetSize = 65536;

    std::string LevelName(int level, const std::string &name, const LevelSets::Rules &rules) {
        auto result = rules.prefix;
        result.replace(result.find("%d"), 2, std::to_string(level));
        return result + name;
    }

    // Levels of the further sets of a regular layer, in their order.
    std::vector<int> LevelsOf(const Layer &layer, const LevelSets::Rules &rules) {
        std::vector<int> result;
        for (size_t i = 1; i < layer.tileSets.size(); ++i) result.push_back(LevelSets::LevelOf(layer.tileSets[i], rules));
        return result;
    }

    // Where each set goes when the levels are listed in another order; -1 for those that aren't there.
    std::vector<int> Places(const std::vector<int> &from, const std::vector<int> &to) {
        std::vector<int> result{0};
        for (int level : from) {
            const auto found = std::find(to.begin(), to.end(), level);
            result.push_back(found == to.end() ? -1 : static_cast<int>(found - to.begin()) + 1);
        }
        return result;
    }

    int Moved(int number, const std::vector<int> &places) {
        const size_t set = number / SetSize;
        if (number < 0 || set >= places.size()) return number;
        return places[set] < 0 ? -1 : places[set] * SetSize + number % SetSize;
    }

    void Arrange(Layer &layer, const std::vector<int> &levels, const LevelSets::Rules &rules) {
        const auto places = Places(LevelsOf(layer, rules), levels);
        for (auto &tile : layer.tiles) tile = Moved(tile, places);
        layer.tileSets.resize(1);
        for (int level : levels) layer.tileSets.push_back(LevelName(level, layer.tileSets[0], rules));
    }

    void ArrangeMeanings(LevelSets::Tiles &tiles, const std::vector<int> &places) {
        LevelSets::Tiles result;
        for (auto &[number, tile] : tiles) {
            const int moved = Moved(number, places);
            if (moved < 0) continue;
            if (tile.picture && *tile.picture >= 0) tile.picture = Moved(*tile.picture, places);
            for (auto &frame : tile.frames) frame = Moved(frame, places);
            result[moved] = std::move(tile);
        }
        tiles = std::move(result);
    }

    // Numbers in the map's "tiles" are those of the layers where the game happens.
    std::vector<Layer *> MainLayers(Map &map, const LevelSets::Rules &rules) {
        std::vector<Layer *> result;
        for (auto &room : map.rooms)
            if (auto *main = const_cast<Layer *>(room.mainLayer()); main && LevelSets::IsRegular(*main, rules))
                result.push_back(main);
        return result;
    }

    std::set<int> TilesOf(const std::vector<Layer *> &layers) {
        std::set<int> result;
        for (const auto *layer : layers) result.insert(layer->tiles.begin(), layer->tiles.end());
        return result;
    }
}

int LevelSets::LevelOf(std::string_view name, const Rules &rules) {
    const auto place = rules.prefix.find("%d");
    if (place == std::string::npos || !name.starts_with(std::string_view(rules.prefix).substr(0, place))) return 0;
    name.remove_prefix(place);
    size_t digits = 0;
    while (digits < name.size() && std::isdigit(static_cast<unsigned char>(name[digits]))) ++digits;
    if (!digits || digits > 4 || name[0] == '0' || !name.substr(digits).starts_with(std::string_view(rules.prefix).substr(place + 2)))
        return 0;
    const int level = std::stoi(std::string(name.substr(0, digits)));
    return level <= rules.count ? level : 0;
}

int LevelSets::BaseLevel(const Map &map, const Rules &rules) {
    const auto check = [&](int level) { return level >= 1 && level <= rules.count ? level : 0; };
    if (const auto own = map.properties.find("baseLevel"); own != map.properties.end() && own->is_number_integer())
        if (const int level = check(own->get<int>())) return level;
    const auto digit = std::find_if(map.name.begin(), map.name.end(), [](unsigned char c) { return std::isdigit(c); });
    int level = 0;
    for (auto it = digit; it != map.name.end() && std::isdigit(static_cast<unsigned char>(*it)) && level <= rules.count; ++it)
        level = level * 10 + (*it - '0');
    return check(level);
}

bool LevelSets::IsRegular(const Layer &layer, const Rules &rules) {
    if (rules.prefix.empty() || layer.kind != Layer::Kind::Tiles || layer.tileSets.empty() || LevelOf(layer.tileSets[0], rules))
        return false;
    std::set<int> levels;
    for (size_t i = 1; i < layer.tileSets.size(); ++i) {
        const int level = LevelOf(layer.tileSets[i], rules);
        if (!level || layer.tileSets[i] != LevelName(level, layer.tileSets[0], rules) || !levels.insert(level).second) return false;
    }
    return true;
}

void LevelSets::DropUnnamedSets(Map &map) {
    for (auto &room : map.rooms)
        for (auto &layer : room.layers) {
            const int highest = layer.tiles.empty() ? -1 : *std::max_element(layer.tiles.begin(), layer.tiles.end());
            while (layer.tileSets.size() > 1 && layer.tileSets.back().empty() &&
                   highest / SetSize < static_cast<int>(layer.tileSets.size()) - 1)
                layer.tileSets.pop_back();
        }
}

LevelSets::Tiles LevelSets::Expand(Map &map, std::set<int> levels, const Rules &rules) {
    Tiles added;
    if (!levels.empty()) DropUnnamedSets(map);
    std::vector<Layer *> layers;
    for (auto &room : map.rooms)
        for (auto &layer : room.layers)
            if (IsRegular(layer, rules)) {
                layers.push_back(&layer);
                for (int level : LevelsOf(layer, rules)) levels.insert(level);
            }
    if (levels.empty()) return added;
    const std::vector<int> order(levels.begin(), levels.end());
    const auto mains = MainLayers(map, rules);
    if (!mains.empty()) ArrangeMeanings(map.tiles, Places(LevelsOf(*mains[0], rules), order));
    for (auto *layer : layers) Arrange(*layer, order, rules);
    if (mains.empty() || !rules.readMap) return added;

    // A used tile without a meaning has none on purpose.
    const auto used = TilesOf(mains);
    for (size_t i = 0; i < order.size(); ++i) {
        const auto bytes = rules.readMap(order[i]);
        if (bytes.empty()) continue;
        const auto original = MapFile::Read(bytes, 0);
        const auto *main = original.rooms[0].mainLayer();
        if (!main || main->tileSets.empty() || main->tileSets[0] != mains[0]->tileSets[0]) continue;
        for (const auto &[number, tile] : original.tiles) {
            const int own = static_cast<int>(i + 1) * SetSize + number;
            if (number >= SetSize || used.contains(own) || map.tiles.contains(own)) continue;
            added[own] = map.tiles[own] = tile;
        }
    }
    return added;
}

void LevelSets::Compact(Map &map, const Tiles &added, const Rules &rules) {
    const auto levelsWithTiles = [&](const std::vector<Layer *> &layers) {
        std::set<int> levels;
        for (const auto *layer : layers) {
            const auto all = LevelsOf(*layer, rules);
            for (int tile : TilesOf({const_cast<Layer *>(layer)}))
                if (tile >= SetSize && static_cast<size_t>(tile / SetSize) <= all.size()) levels.insert(all[tile / SetSize - 1]);
        }
        return std::vector<int>(levels.begin(), levels.end());
    };
    const auto mains = MainLayers(map, rules);
    if (!mains.empty()) {
        const auto used = TilesOf(mains);
        std::erase_if(map.tiles, [&](const auto &item) {
            if (used.contains(item.first)) return false;
            const auto found = added.find(item.first);
            return found != added.end() && found->second == item.second;
        });
        const auto levels = levelsWithTiles(mains);
        if (LevelsOf(*mains[0], rules) != levels) ArrangeMeanings(map.tiles, Places(LevelsOf(*mains[0], rules), levels));
        for (auto *layer : mains) Arrange(*layer, levels, rules);
    }
    for (auto &room : map.rooms)
        for (auto &layer : room.layers)
            if (IsRegular(layer, rules) && std::find(mains.begin(), mains.end(), &layer) == mains.end())
                Arrange(layer, levelsWithTiles({&layer}), rules);
}

std::set<int> LevelSets::Used(const Map &map, const Rules &rules) {
    std::set<int> result;
    const auto add = [&](const std::string &name) { result.insert(LevelOf(name, rules)); };
    for (const auto &room : map.rooms)
        for (const auto &layer : room.layers) {
            for (const auto &set : layer.tileSets) add(set);
            for (const auto &object : layer.objects) add(object.image), add(object.animation);
        }
    result.erase(0);
    return result;
}
