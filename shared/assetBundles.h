#ifndef H_SHARED_ASSETBUNDLES
#define H_SHARED_ASSETBUNDLES

#include "sheetFile.h"
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

// Files of games converted for the versions on RebornEngine: ASSETS/*.json ("claw-asset-bundle") with images in sheets, and
// tiles in TILES. Here they are again single files, named like in the archive of the original game.
//
// Images that the game draws in the colors of a team have numbers of colors in their sheet, and the colors in the JSON.
// They get the basic ones, the same as in the original files. Sounds and captions made of text are left out.
class AssetBundles {
public:
    using Bytes = SheetFile::Bytes;

    struct Folders {
        std::string images, tiles, anims;
        std::string palettes; // the whole path of what is in PALETTES, left out when empty
    };

    // The first of these directories that has converted files, or the directory above the map (up to three levels) that
    // does; empty when there's none.
    static std::string Find(const std::string &gameDirectory, const std::string &mapDirectory);

    // Only reads what belongs to the packages ("GAME", "AREA1"...). Messages about files that can't be used are added to
    // the errors. Transparent places get this color for games that recognize it.
    AssetBundles(const std::string &directory, const std::vector<std::string> &packages, const Folders &folders,
                 SheetFile::Color transparent, std::vector<std::string> &errors);

    std::vector<std::string> GetFiles() const;

    // Can be called from many threads. Empty when there's no such file, or it's damaged.
    Bytes Read(const std::string &file) const;

    // Frees the sheets; they're read again when needed.
    void Release();

private:
    struct Atlas {
        std::string path;
        std::vector<SheetFile::Color> colors; // of images with numbers instead of colors
        std::mutex mutex;
        std::shared_ptr<const SheetFile::Sheet> sheet; // read when needed

        std::shared_ptr<const SheetFile::Sheet> Get();
    };

    struct Part {
        std::string image;
        int x = 0, y = 0;           // in the whole picture
        int width = 0, height = 0;  // to fill by repeating, 0 for the size of the source
        int fromX = 0, fromY = 0, fromWidth = 0, fromHeight = 0; // the source, all of the image by default
    };

    struct Picture {
        std::shared_ptr<Atlas> atlas;
        int x = 0, y = 0, width = 0, height = 0;
        int offsetX = 0, offsetY = 0;
        bool light = false;
        std::vector<Part> parts; // instead of the place in the atlas
    };

    using Pictures = std::map<std::string, Picture>; // of one bundle

    struct File {
        std::shared_ptr<const Pictures> pictures;
        const Picture *picture = nullptr;
        Bytes content;
    };

    using Pixels = std::vector<std::array<unsigned char, 4>>;

    void AddBundle(const std::string &path, const std::string &package, const Folders &folders);
    void AddTiles(const std::string &path, const std::string &target);
    static bool Draw(const Pictures &pictures, const Picture &picture, Pixels &pixels, int depth = 0);

    std::map<std::string, File> files;
    SheetFile::Color transparent;
};

#endif
