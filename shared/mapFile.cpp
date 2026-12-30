#include "mapFile.h"
#include "../WapMap/legacyText.h"

#include <cstdint>
#include <cstring>
#include <optional>

using namespace engine::map;

namespace {
    // The block that WapMap adds at the end of a WWD, described in WapMap/io/cWWDx.h.
    constexpr std::string_view startTag = "<wm_meta>", endTag = "</wm_meta>";
    enum Block : unsigned char { Block_MetaInfo, Block_MetaEndInfo, Block_Header, Block_Guides, Block_Favourites, Block_Toolbar };
    constexpr size_t maxPlaceName = 63;

    const CodePage &PageOf(unsigned codePage) {
        static const auto page = [](unsigned number) {
            CodePage result{};
            for (size_t i = 0; i < result.size(); ++i) result[i] = LegacyText::Table(number)[i];
            return result;
        };
        static const CodePage page1250 = page(1250), page1251 = page(1251), page1252 = page(1252);
        return codePage == 1250 ? page1250 : codePage == 1251 ? page1251 : page1252;
    }

    class BlockReader {
        std::string_view data;
        const CodePage &page;

    public:
        BlockReader(std::string_view data, const CodePage &page) : data(data), page(page) {}

        bool failed = false;

        std::string_view Bytes(size_t count) {
            if (count > data.size()) {
                failed = true;
                count = 0;
            }
            const auto result = data.substr(0, count);
            data.remove_prefix(count);
            return result;
        }

        unsigned char Byte() {
            const auto byte = Bytes(1);
            return byte.empty() ? 0 : byte[0];
        }

        std::int32_t Int() {
            std::int32_t value = 0;
            const auto bytes = Bytes(4);
            memcpy(&value, bytes.data(), bytes.size());
            return value;
        }

        std::string Text() {
            const auto end = data.find('\0');
            if (end == std::string_view::npos) {
                failed = true;
                return {};
            }
            const auto text = Bytes(end + 1);
            return toUtf8(text.substr(0, end), page);
        }

        bool Empty() const { return data.empty(); }
    };

    // Reads as much of the block as makes sense, like the editor.
    Json ReadMeta(std::string_view file, const CodePage &page) {
        Json editor = Json::object();
        if (!file.ends_with(endTag) || file.size() < endTag.size() + 4) return editor;
        std::int32_t size;
        memcpy(&size, file.data() + file.size() - endTag.size() - 4, 4);
        if (size < 0 || size_t(size) > file.size() || size_t(size) < startTag.size() + endTag.size()) return editor;
        auto meta = file.substr(file.size() - size);
        if (!meta.starts_with(startTag)) return editor;
        meta.remove_prefix(startTag.size());
        meta.remove_suffix(endTag.size());

        for (BlockReader blocks(meta, page); !blocks.Empty();) {
            const auto type = blocks.Byte();
            const auto length = blocks.Int();
            BlockReader block(blocks.Bytes(length < 0 ? meta.size() + 1 : length), page);
            if (blocks.failed || type == Block_MetaEndInfo) break;

            if (type == Block_Header) {
                const int build = block.Int();
                const auto version = block.Text();
                const int mapBuild = block.Int();
                const auto mapVersion = block.Text(), description = block.Text();
                if (block.failed) continue;
                editor["program"] = {{"name", "WapMap"}, {"version", version}, {"build", build}};
                if (!mapVersion.empty()) editor["version"] = mapVersion;
                if (mapBuild) editor["build"] = mapBuild;
                if (!description.empty()) editor["description"] = description;
            } else if (type == Block_Guides) {
                for (int left = block.Int(); left > 0; --left) {
                    const char *axis = block.Byte() ? "y" : "x";
                    const int position = block.Int();
                    if (block.failed) break;
                    editor["guides"].push_back({{axis, position}});
                }
            } else if (type == Block_Favourites) {
                for (int left = block.Int(); left > 0; --left) {
                    const auto name = block.Text();
                    const int x = block.Int(), y = block.Int();
                    if (block.failed) break;
                    editor["places"].push_back({{"name", name}, {"x", x}, {"y", y}});
                }
            } else if (type == Block_Toolbar) {
                auto text = block.Bytes(length);
                text = text.substr(0, text.find('\0'));
                if (auto objects = Json::parse(text, nullptr, false); objects.is_array()) editor["toolbar"] = std::move(objects);
            }
        }
        return editor;
    }

    class MetaWriter {
        const CodePage &page;
        std::vector<Loss> &losses;

        void Lose(Loss::Kind kind, const std::string &detail) { losses.push_back({kind, {}, {}, detail}); }

        static void Append(std::string &to, std::int32_t value) {
            to.append(reinterpret_cast<const char *>(&value), 4);
        }

        void AppendText(std::string &to, const std::string &value, size_t limit = std::string::npos) {
            bool lost = false;
            auto text = fromUtf8(value, page, lost);
            const auto end = (std::min)({text.find('\0'), limit, text.size()});
            if (end < text.size()) lost = true;
            if (lost) Lose(Loss::Kind::Text, value);
            to.append(text, 0, end).push_back('\0');
        }

        // Takes a known key out of the object, so what stays in it is what can't be written.
        template<class T> std::optional<T> Take(Json &from, const char *key) {
            const auto found = from.find(key);
            if (found == from.end()) return {};
            if constexpr (std::is_same_v<T, int>) {
                if (!found->is_number()) return {};
                const auto value = found->template get<double>();
                if (value < -2147483648.0 || value > 2147483647.0 || value != std::int32_t(value)) return {};
            } else if (!found->is_string()) return {};
            auto value = found->template get<T>();
            from.erase(key);
            return value;
        }

        void Rest(const Json &from, const std::string &path) {
            for (const auto &[key, value] : from.items()) Lose(Loss::Kind::UnknownData, path + key);
        }

        static void AppendBlock(std::string &to, Block type, const std::string &data) {
            to += char(type);
            Append(to, std::int32_t(data.size()));
            to += data;
        }

        // The items of a list, each written by the function; the ones it refuses are lost.
        template<class F> std::string List(Json &from, const char *key, F &&write) {
            const auto found = from.find(key);
            if (found == from.end() || !found->is_array()) return {};
            std::string items;
            int count = 0;
            for (auto &item : *found) {
                if (item.is_object() && write(items, item)) {
                    ++count;
                    Rest(item, std::string("editor.") + key + ".");
                } else Lose(Loss::Kind::UnknownData, std::string("editor.") + key);
            }
            from.erase(key);
            std::string block;
            Append(block, count);
            return count ? block + items : std::string();
        }

    public:
        MetaWriter(const CodePage &page, std::vector<Loss> &losses) : page(page), losses(losses) {}

        std::string Write(Json editor) {
            if (editor.empty()) return {};
            auto program = Json::object();
            if (const auto found = editor.find("program"); found != editor.end() && found->is_object()) {
                program = *found;
                editor.erase("program");
            }
            std::string header;
            Take<std::string>(program, "name");
            Append(header, Take<int>(program, "build").value_or(0));
            AppendText(header, Take<std::string>(program, "version").value_or(""));
            Append(header, Take<int>(editor, "build").value_or(0));
            AppendText(header, Take<std::string>(editor, "version").value_or(""));
            AppendText(header, Take<std::string>(editor, "description").value_or(""));
            Rest(program, "editor.program.");

            const auto guides = List(editor, "guides", [&](std::string &to, Json &guide) {
                const bool horizontal = guide.contains("y");
                const auto position = Take<int>(guide, horizontal ? "y" : "x");
                if (!position) return false;
                to += char(horizontal);
                Append(to, *position);
                return true;
            });
            const auto places = List(editor, "places", [&](std::string &to, Json &place) {
                const auto x = Take<int>(place, "x"), y = Take<int>(place, "y");
                if (!x || !y) return false;
                AppendText(to, Take<std::string>(place, "name").value_or(""), maxPlaceName);
                Append(to, *x);
                Append(to, *y);
                return true;
            });
            std::string toolbar;
            if (const auto found = editor.find("toolbar"); found != editor.end() && found->is_array()) {
                if (!found->empty()) toolbar = found->dump(-1, ' ', false, Json::error_handler_t::replace) + '\0';
                editor.erase("toolbar");
            }
            Rest(editor, "editor.");

            std::string blocks;
            AppendBlock(blocks, Block_Header, header);
            if (!guides.empty()) AppendBlock(blocks, Block_Guides, guides);
            if (!places.empty()) AppendBlock(blocks, Block_Favourites, places);
            if (!toolbar.empty()) AppendBlock(blocks, Block_Toolbar, toolbar);
            constexpr size_t infoSize = 1 + 4 + 4;
            std::string size;
            Append(size, std::int32_t(startTag.size() + infoSize + blocks.size() + infoSize + endTag.size()));
            std::string meta(startTag);
            AppendBlock(meta, Block_MetaInfo, size);
            meta += blocks;
            AppendBlock(meta, Block_MetaEndInfo, size);
            return meta.append(endTag);
        }
    };
}

MapFile::Map MapFile::Read(std::string_view bytes, unsigned codePage, std::vector<Loss> *losses) {
    WWDOptions options;
    options.codePage = &PageOf(codePage);
    std::vector<char> data(bytes.begin(), bytes.end());
    WWDHeader header;
    const bool wwd = data.size() >= sizeof(header) && data[0] != '{'
        && (memcpy(&header, data.data(), sizeof(header)), header.header_size == std::int32_t(sizeof(header)));
    if (wwd && header.planesStart == 0) { // new maps saved by WapMap 0.6.0 and older have the planes right after it
        header.planesStart = sizeof(header);
        memcpy(data.data(), &header, sizeof(header));
    }
    auto map = load(std::move(data), options, losses);
    if (wwd) map.editor = ReadMeta(bytes, *options.codePage);
    return map;
}

std::string MapFile::ToJson(const Map &map) {
    return write(map);
}

std::string MapFile::ToWwd(const Map &map, unsigned codePage, std::vector<Loss> &losses) {
    WWDOptions options;
    options.codePage = &PageOf(codePage);
    const auto wwd = toWWD(map, losses, options);
    return std::string(wwd.begin(), wwd.end()) + MetaWriter(*options.codePage, losses).Write(map.editor);
}
