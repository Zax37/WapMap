#include "assetBundle.h"
#include "fileUtils.h"
#include "json.hpp"
#include <algorithm>
#include <cctype>
#include <climits>
#include <cstring>
#include <fstream>
#include <iterator>
#include <stdexcept>

#define STB_IMAGE_STATIC
#define STB_IMAGE_IMPLEMENTATION
#define STBI_ONLY_PNG
#define STBI_NO_STDIO
#include "../WapMap/third_party/stb_image.h"

namespace {
    using Json = nlohmann::json;
    using namespace AssetBundle;

    constexpr int MaxFrame = 999999;

    [[noreturn]] void Fail(const std::string &what) { throw std::runtime_error(what); }

    std::string ToUpper(std::string text) {
        std::ranges::transform(text, text.begin(), [](unsigned char c) { return static_cast<char>(std::toupper(c)); });
        return text;
    }

    std::string GetExtension(const std::string &name) {
        const size_t dot = name.rfind('.');
        return dot == std::string::npos ? "" : ToUpper(name.substr(dot));
    }

    // Files of a directory by their names in capital letters, because the game doesn't care about the case.
    class Directory {
    public:
        Directory(std::string folder, std::string prefix) : folder(std::move(folder)), prefix(std::move(prefix)) {
            for (const auto &entry : SHR::ListDirectory(this->folder))
                if (!entry.bDirectory) names.try_emplace(ToUpper(entry.strName), entry.strName);
        }

        const std::map<std::string, std::string> &GetNames() const { return names; }

        bool Has(const std::string &name) const { return names.contains(name); }

        std::string Locate(const std::string &name) const { return prefix + names.at(name); }

        std::string Read(const std::string &name) const {
            const auto found = names.find(name);
            std::ifstream file;
            if (found != names.end()) file.open(folder + '/' + found->second, std::ios::binary);
            if (!file.is_open()) Fail("can't open " + prefix + name);
            return {std::istreambuf_iterator<char>(file), {}};
        }

    private:
        std::string folder, prefix;
        std::map<std::string, std::string> names;
    };

    int GetInt(const Json &value, long long low, long long high) {
        if (!value.is_number_integer()) Fail("a number is expected");
        const auto number = value.get<long long>();
        if (number < low || number > high) Fail("a number is out of range");
        return static_cast<int>(number);
    }

    std::shared_ptr<const Atlas> ReadAtlas(const Directory &directory, const std::string &name) {
        const auto file = directory.Read(name);
        auto atlas = std::make_shared<Atlas>();
        atlas->file = directory.Locate(name);
        int channels;
        const std::unique_ptr<stbi_uc, void (*)(void *)> pixels(
            stbi_load_from_memory(reinterpret_cast<const stbi_uc *>(file.data()), static_cast<int>(file.size()),
                                  &atlas->width, &atlas->height, &channels, 4), stbi_image_free);
        if (!pixels) Fail(atlas->file + " isn't a PNG file that can be read");
        atlas->pixels.assign(pixels.get(), pixels.get() + static_cast<size_t>(atlas->width) * atlas->height * 4);
        return atlas;
    }

    // A frame's name ends with its number: "LAMP_001" is picture 1 of LAMP, and "001" of the nameless set.
    void ReadPictures(const Json &frames, const std::shared_ptr<const Atlas> &atlas, const std::string &prefix, bool tiles,
                      std::map<std::string, std::map<int, Picture>> &sets, std::vector<std::string> &problems) {
        for (const auto &frame : frames) {
            const auto name = frame.at("filename").get<std::string>();
            try {
                size_t digits = name.size();
                while (digits && std::isdigit(static_cast<unsigned char>(name[digits - 1]))) --digits;
                if (digits == name.size() || name.size() - digits > 9) Fail("no number at the end");
                const int number = std::stoi(name.substr(digits));
                if (number > MaxFrame) Fail("the number is too big");
                const size_t end = name.rfind('_');

                Picture picture;
                const auto &place = frame.at("frame");
                picture.atlas = atlas;
                picture.name = name;
                picture.x = GetInt(place.at("x"), 0, atlas->width - 1);
                picture.y = GetInt(place.at("y"), 0, atlas->height - 1);
                picture.width = GetInt(place.at("w"), 1, atlas->width - picture.x);
                picture.height = GetInt(place.at("h"), 1, atlas->height - picture.y);
                if (const auto offset = frame.find("offset"); offset != frame.end()) {
                    picture.offsetX = GetInt(offset->at("x"), -32768, 32767);
                    picture.offsetY = GetInt(offset->at("y"), -32768, 32767);
                }
                // Empty edges on the right and at the bottom may be cut off, and the centre is that of the whole picture.
                if (const auto size = frame.find("sourceSize"); size != frame.end()) {
                    picture.offsetX += picture.width / 2 - std::max(picture.width, GetInt(size->at("w"), 0, 32767)) / 2;
                    picture.offsetY += picture.height / 2 - std::max(picture.height, GetInt(size->at("h"), 0, 32767)) / 2;
                }
                if (tiles) sets[prefix][number] = std::move(picture);
                else if (end != std::string::npos && end) sets[prefix + '_' + ToUpper(name.substr(0, end))][number] = std::move(picture);
                else Fail("no name of a set");
            } catch (const std::exception &error) {
                problems.push_back(atlas->file + ", " + name + ": " + error.what());
            }
        }
    }

    void Write(std::string &out, unsigned value, int bytes) {
        for (int i = 0; i < bytes; ++i) out.push_back(static_cast<char>(value >> i * 8 & 255));
    }

    // The bundles have what ANI files have, only written as text.
    std::string MakeAni(const Json &sequence) {
        const auto image = sequence.at("imageSet").get<std::string>();
        const auto &frames = sequence.at("frames");
        if (!frames.is_array() || frames.empty() || frames.size() > 32767) Fail("wrong number of frames");
        std::string out;
        for (const unsigned value : {32u, 0u, 0u, static_cast<unsigned>(frames.size()), static_cast<unsigned>(image.size()), 0u, 0u, 0u})
            Write(out, value, 4);
        out += image;
        for (const auto &frame : frames) {
            const int flags = GetInt(frame.at("flags"), 0, 65535);
            Write(out, flags, 2);
            for (const char *field : {"imageOperation", "advanceOperation", "positionOperation", "imageArgument", "duration",
                                      "event", "offsetX", "offsetY"})
                Write(out, GetInt(frame.at(field), -32768, 32767), 2);
            Write(out, GetInt(frame.at("reserved"), 0, 65535), 2);
            if (!(flags & 2)) continue;
            const auto sounds = frame.at("sounds").get<std::string>();
            if (sounds.size() > 255 || sounds.find('\0') != sounds.npos) Fail("wrong names of sounds");
            out += sounds;
            out.push_back('\0');
        }
        return out;
    }

    // Some animations are different in each level.
    std::string SelectSequence(const Json &animation, int level) {
        const auto scope = "LEVEL" + std::to_string(level);
        if (const auto variants = animation.find("variants"); variants != animation.end())
            for (const auto &variant : *variants)
                for (const auto &name : variant.at("scopes"))
                    if (name == scope) return variant.at("sequence").get<std::string>();
        return animation.at("sequence").get<std::string>();
    }

    unsigned Read(const std::string &file, size_t at, int bytes) {
        if (at > file.size() || file.size() - at < static_cast<size_t>(bytes)) Fail("the sounds are cut off");
        unsigned value = 0;
        for (int i = 0; i < bytes; ++i) value |= static_cast<unsigned>(static_cast<unsigned char>(file[at + i])) << i * 8;
        return value;
    }

    // The samples of a WAV file, which have to be 16-bit.
    std::string_view GetSamples(const std::string &file) {
        if (file.size() < 12 || file.compare(0, 4, "RIFF") || file.compare(8, 4, "WAVE")) Fail("the sounds aren't in a WAV file");
        bool known = false;
        for (size_t at = 12; at + 8 <= file.size();) {
            const size_t length = Read(file, at + 4, 4), begin = at + 8;
            if (!file.compare(at, 4, "fmt ")) known = Read(file, begin, 2) == 1 && Read(file, begin + 14, 2) == 16;
            if (!file.compare(at, 4, "data")) {
                if (!known) Fail("the samples aren't 16-bit PCM");
                return std::string_view(file).substr(begin, length);
            }
            at = begin + length + length % 2;
        }
        Fail("the sounds are cut off");
    }

    std::string MakeWav(std::string_view samples, const Json &clip) {
        const int channels = clip.contains("channels") ? GetInt(clip.at("channels"), 1, 2) : 1;
        const size_t first = GetInt(clip.at("startSample"), 0, INT_MAX), count = GetInt(clip.at("sampleCount"), 1, INT_MAX);
        const unsigned rate = GetInt(clip.at("sampleRate"), 1, 384000);
        if (first + count > samples.size() / 2 || count % channels) Fail("there are no such samples");
        const unsigned length = static_cast<unsigned>(count * 2);
        std::string out = "RIFF";
        Write(out, length + 36, 4);
        out += "WAVEfmt ";
        Write(out, 16, 4);
        Write(out, 1, 2);
        Write(out, channels, 2);
        Write(out, rate, 4);
        Write(out, rate * channels * 2, 4);
        Write(out, channels * 2, 2);
        Write(out, 16, 2);
        out += "data";
        Write(out, length, 4);
        return out.append(samples.substr(first * 2, length));
    }

    void ReadBundle(const Directory &directory, const std::string &name, int baseLevel, bool images, Contents &result) {
        const auto json = name + ".JSON", source = directory.Locate(json);
        const auto attempt = [&](const std::string &what, const auto &action) {
            try {
                action();
            } catch (const std::exception &error) {
                result.problems.push_back(source + (what.empty() ? "" : ", " + what) + ": " + error.what());
            }
        };
        attempt("", [&] {
            const auto bundle = Json::parse(directory.Read(json));
            // Other files can lie there as well.
            if (!bundle.is_object() || bundle.value("format", Json()) != "claw-asset-bundle") return;
            if (bundle.at("version") != 1) Fail("a newer version of the format");
            if (const auto frames = bundle.find("frames"); images && frames != bundle.end())
                attempt("", [&] { ReadPictures(*frames, ReadAtlas(directory, name + ".PNG"), name, false, result.images, result.problems); });
            if (const auto animations = bundle.find("animations"); animations != bundle.end())
                for (const auto &[key, animation] : animations->items())
                    attempt(key, [&] {
                        result.animations[name + '_' + ToUpper(key)] =
                            {source, MakeAni(bundle.at("sequences").at(SelectSequence(animation, baseLevel)))};
                    });
            const auto sounds = bundle.find("sounds");
            if (sounds == bundle.end()) return;
            const auto &clips = sounds->at("clips");
            std::string file, location = source;
            std::string_view samples;
            // The game takes a FLAC file first, and both have the same sounds.
            attempt("", [&] {
                if (!directory.Has(name + ".WAV") && directory.Has(name + ".FLAC")) Fail("the editor can't play sounds from FLAC files");
                file = directory.Read(name + ".WAV");
                samples = GetSamples(file);
                location = directory.Locate(name + ".WAV");
            });
            for (const auto &[key, clip] : clips.items())
                attempt(key, [&] {
                    const auto full = ToUpper(key);
                    if (!full.starts_with(name + '_')) Fail("the sound's name has to begin with " + name + '_');
                    auto &sound = result.sounds[full];
                    sound.source = location;
                    if (samples.data()) sound.content = MakeWav(samples, clip);
                });
        });
    }
}

Contents AssetBundle::Read(const std::string &folder, int baseLevel, const std::vector<std::string> &withoutImages) {
    Contents result;
    const Directory own(folder, "");
    for (const auto &[file, name] : own.GetNames())
        if (GetExtension(file) == ".JSON") {
            const auto bundle = file.substr(0, file.size() - 5);
            ReadBundle(own, bundle, baseLevel, std::ranges::find(withoutImages, bundle) == withoutImages.end(), result);
        }
    std::string tiles = "TILES";
    for (const auto &entry : SHR::ListDirectory(folder))
        if (entry.bDirectory && ToUpper(entry.strName) == "TILES") tiles = entry.strName;
    const Directory sets(folder + '/' + tiles, tiles + '/');
    for (const auto &[file, name] : sets.GetNames()) {
        if (GetExtension(file) != ".JSON") continue;
        const auto set = file.substr(0, file.size() - 5);
        if (!sets.Has(set + ".PNG")) continue;
        try {
            const auto description = Json::parse(sets.Read(file));
            ReadPictures(description.at("frames"), ReadAtlas(sets, set + ".PNG"), set, true, result.tiles, result.problems);
        } catch (const std::exception &error) {
            result.problems.push_back(sets.Locate(file) + ": " + error.what());
        }
    }
    return result;
}

bool AssetBundle::IsPart(const std::string &path) {
    const auto extension = GetExtension(path);
    const size_t slash = path.find('/');
    if (slash != std::string::npos && (ToUpper(path.substr(0, slash)) != "TILES" || path.find('/', slash + 1) != std::string::npos))
        return false;
    return extension == ".JSON" || extension == ".PNG" || extension == ".WAV" || extension == ".FLAC";
}
