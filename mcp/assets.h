#ifndef H_MCP_ASSETS
#define H_MCP_ASSETS

#include "canvas.h"
// First, because it includes windows.h, whose macros rename functions like GetObject.
#include "../shared/cWWD.h"
#include "../WapMap/games/game.h"
#include "../shared/cPID.h"
#include "../shared/cREZ.h"
#include <map>
#include <memory>
#include <set>
#include <string>

namespace Mcp {
    // An image with the place of its hot spot in it.
    struct Picture : Image {
        int hotX = 0, hotY = 0;
    };

    // The pictures, sounds and animations one map can use: from the archive of the game, its "Assets" directory, and
    // the directory of the map. They are found and named like in the editor.
    class Assets {
    public:
        struct File {
            REZ::File *archived = nullptr;
            std::string path; // on the disk, or only for its extension
        };
        using Set = std::map<int, File>;

        // The archive can be null, and paths empty. The map's is without the extension.
        Assets(const Games::Info *game, int level, std::shared_ptr<REZ::Parser> archive, const std::string &gamePath,
               const std::string &customPath);

        const std::map<std::string, Set> &GetImageSets() const { return imageSets; }
        const std::map<std::string, Set> &GetTileSets() const { return tileSets; }
        const std::set<std::string> &GetSounds() const { return sounds; }
        const std::set<std::string> &GetAnimations() const { return animations; }
        const std::set<std::string> &GetCustomLogics() const { return customLogics; }

        // Whether anything of the game itself was found. When not, nothing can be said about what is missing.
        bool HasGameFiles() const { return gameFiles; }

        // The first image of the set when there is none with the number, or it's negative. Null when there is no such set.
        // The result is valid until Trim().
        const Picture *GetImage(const std::string &set, int id);

        // Whether the sets have the same images, as far as people can see. Compares numbers of all and pixels of the first one.
        bool HaveSameLook(const std::string &first, const std::string &second);

        // Null when there is no such tile.
        const Picture *GetTile(const std::string &set, int id);

        // Forgets decoded pictures when there are too many of them.
        void Trim();

        Color GetColor(int index) { return palette.GetColor(index & 255); }

        // From the center of the image, as game scripts expect it.
        static std::pair<double, double> GetHotSpot(const Picture &picture);

    private:

        void AddPackage(const std::string &source, const std::string &prefix, const std::vector<std::string> &directories,
                        REZ::Dir *archive);
        const Picture *Load(const File &file, const std::string &key);

        Games::Info game;
        std::shared_ptr<REZ::Parser> archive;
        std::map<std::string, Set> imageSets, tileSets;
        std::set<std::string> sounds, animations, customLogics;
        PID::Palette palette;
        std::map<std::string, Picture> cache;
        size_t cachedPixels = 0;
        bool gameFiles = false;
    };
}

#endif
