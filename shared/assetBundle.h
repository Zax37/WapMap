#ifndef H_SHARED_ASSETBUNDLE
#define H_SHARED_ASSETBUNDLE

#include <cstdint>
#include <map>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

// The files that a map in the common format has of its own, in the folder with its name. They're "claw-asset-bundle"s:
// a JSON description, a PNG with all pictures and a WAV with all sounds. The bundle's name is the prefix of what's
// inside, and TILES has sets of tiles. Claw 2 describes them in its docs/LEVEL-ASSETS.md and tools/AssetBundles.md.
namespace AssetBundle {
    struct Atlas {
        std::string file; // in the folder of the map
        int width = 0, height = 0;
        std::vector<unsigned char> pixels; // red, green, blue, alpha

        const unsigned char *At(int x, int y) const { return pixels.data() + (static_cast<size_t>(y) * width + x) * 4; }
    };

    struct Picture {
        std::shared_ptr<const Atlas> atlas;
        std::string name; // in the bundle
        int x = 0, y = 0, width = 0, height = 0;
        int offsetX = 0, offsetY = 0; // of the centre, as in PID files
    };

    struct File {
        std::string source; // the file it comes from, in the folder of the map
        std::string content;
    };

    struct Contents {
        std::map<std::string, std::map<int, Picture>> images, tiles; // by the name in the map and the number
        std::map<std::string, File> animations; // ANI files, by the name in the map
        std::map<std::string, File> sounds; // WAV files; empty when the editor can't read the sound
        std::vector<std::string> problems; // to be shown to the user

        bool IsEmpty() const { return images.empty() && tiles.empty() && animations.empty() && sounds.empty(); }
    };

    // Reads all bundles in the folder. Those named in withoutImages can't change pictures. What's broken is left out.
    Contents Read(const std::string &folder, int baseLevel, const std::vector<std::string> &withoutImages);

    // Whether a file with this name, relative to the folder, can be a part of a bundle.
    bool IsPart(const std::string &path);
}

#endif
