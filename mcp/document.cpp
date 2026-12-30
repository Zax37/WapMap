#include "document.h"
#include "../WapMap/legacyText.h"
#include "../WapMap/games/wwdObject.h"
#include "../shared/fileUtils.h"
#include <algorithm>
#include <climits>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <sstream>
#include <zlib.h>
#if __has_include("../shared/jsonMap.h")
#include "../shared/jsonMap.h"
#define MCP_JSON_MAPS
#endif

namespace Mcp {
namespace {
    constexpr size_t statesLimit = 101, statesMemory = 256 * 1024 * 1024;

    std::filesystem::path ToPath(const std::string &text) { return {std::u8string(text.begin(), text.end())}; }

    std::string FromPath(const std::filesystem::path &path) {
        const auto text = path.generic_u8string();
        return {text.begin(), text.end()};
    }

    std::string ToLower(std::string text) {
        for (char &c : text) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        return text;
    }

    std::string ReadFile(const std::string &path) {
        std::ifstream file(ToPath(path), std::ios::binary);
        if (!file) throw ToolError("can't read " + path);
        std::string content{std::istreambuf_iterator<char>(file), {}};
        if (file.bad()) throw ToolError("can't read " + path);
        return content;
    }

    std::string GetChecksum(const std::string &content) {
        return std::to_string(content.size()) + ":" + std::to_string(crc32(0, reinterpret_cast<const Bytef *>(content.data()), static_cast<uInt>(content.size())));
    }

    bool IsJson(const std::string &path) { return ToLower(path).ends_with(".map.json"); }

    // How many characters at the end belong to the extension.
    size_t GetExtensionLength(const std::string &path) {
        if (IsJson(path)) return 9;
        const size_t dot = path.rfind('.');
        return dot == std::string::npos || path.find('/', dot) != std::string::npos ? 0 : path.size() - dot;
    }

    // Lines of "key = value" in sections. Keys become "section.key" in lower case.
    void ReadIni(const std::string &path, std::map<std::string, std::string> &values) {
        std::ifstream file(ToPath(path));
        std::string section;
        const auto trim = [](const std::string &text) {
            const size_t begin = text.find_first_not_of(" \t\r");
            return begin == std::string::npos ? "" : text.substr(begin, text.find_last_not_of(" \t\r") - begin + 1);
        };
        bool first = true;
        for (std::string line; std::getline(file, line); first = false) {
            if (first && line.starts_with("\xEF\xBB\xBF")) line.erase(0, 3);
            line = trim(line);
            if (line.starts_with('[') && line.ends_with(']')) section = ToLower(line.substr(1, line.size() - 2));
            const size_t equals = line.find('=');
            if (line.empty() || line[0] == ';' || line[0] == '#' || line.starts_with("//") || equals == std::string::npos) continue;
            values[section + '.' + ToLower(trim(line.substr(0, equals)))] = trim(line.substr(equals + 1));
        }
    }

    std::string Explain(const WWD::Exception &error) {
        switch (error.iErrorCode) {
            case WWD::Error_BadMagicNumber: return "it isn't a WWD map";
            case WWD::Error_NoMainPlane: return "it has no main plane";
            case WWD::Error_InvalidTileProperty: return "it has broken tile attributes";
            case WWD::Error_Inflate: return "its compressed part is broken";
            case WWD::Error_NotCompleteCRC: return "there is something unknown at its end";
            default: return "error " + std::to_string(error.iErrorCode);
        }
    }
}

// The block ends with a tag. Before it there is the size of everything, together with the tags.
void EditorData::DeserializeFrom(std::istream *stream) {
    static const std::string begin = "<wm_meta>", end = "</wm_meta>";
    block.clear();
    stream->clear();
    stream->seekg(0, std::ios::end);
    const long long fileSize = stream->tellg();
    if (fileSize < 37) return;
    std::string tail(end.size() + 4, '\0');
    stream->seekg(fileSize - static_cast<long long>(tail.size()));
    stream->read(tail.data(), static_cast<std::streamsize>(tail.size()));
    if (tail.substr(4) != end) return;
    int size;
    memcpy(&size, tail.data(), 4);
    if (size < 37 || size > fileSize) return;
    std::string content(size, '\0');
    stream->seekg(fileSize - size);
    stream->read(content.data(), size);
    if (content.starts_with(begin)) block = std::move(content);
}

void EditorData::SerializeTo(std::iostream *stream) { stream->write(block.data(), static_cast<std::streamsize>(block.size())); }

void Texts::Load(const std::string &path) {
    ReadIni(path, values);
    for (auto &[key, value] : values)
        for (size_t i; (i = value.find("\\n")) != std::string::npos;) value.replace(i, 2, "\n");
}

std::string Texts::Get(const std::string &text) const {
    if (const auto open = text.find('{'); open != std::string::npos)
        if (const auto close = text.find('}', open); close != std::string::npos)
            return text.substr(0, open) + Get(text.substr(open + 1, close - open - 1)) + Get(text.substr(close + 1));
    const auto found = values.find(ToLower(text));
    if (found == values.end()) return text;
    std::string result; // without colors of the console, like "~r~"
    for (size_t i = 0; i < found->second.size(); ++i) {
        if (found->second[i] == '~' && i + 2 < found->second.size() && found->second[i + 2] == '~') i += 2;
        else result += found->second[i];
    }
    return result;
}

void Settings::Load(const std::string &path) { ReadIni(path, values); }

std::string Settings::Get(const std::string &section, const std::string &key, const std::string &fallback) const {
    const auto found = values.find(ToLower(section + '.' + key));
    return found == values.end() || found->second.empty() ? fallback : found->second;
}

Document::Document(Workspace &workspace, std::string path) : workspace(workspace), path(std::move(path)) {}

void Document::Read(const std::string &content) {
    std::unique_ptr<WWD::Parser> loaded;
    try {
#ifdef MCP_JSON_MAPS
        if (IsJson(path)) {
            loaded.reset(WWD::LoadJsonMap(content, path.c_str(), &editorData, room));
        } else
#endif
        {
            if (content.size() < sizeof(WWD::WWDHeader)) throw WWD_EXCEPTION(WWD::Error_BadMagicNumber);
            loaded = std::make_unique<WWD::Parser>(&editorData);
            std::istringstream stream(content, std::ios::binary);
            loaded->LoadFromStream(&stream);
        }
    } catch (const WWD::Exception &error) {
        throw ToolError("can't open " + path + ": " + Explain(error));
    } catch (const std::exception &error) {
        throw ToolError("can't open " + path + ": " + error.what());
    }
    loaded->SetFilePath(path.c_str());
    parser = std::move(loaded);
}

std::string Document::Write() {
    std::stringstream stream(std::ios::binary | std::ios::in | std::ios::out);
    const bool compressed = parser->GetFlag(WWD::Flag_w_Compress);
    // States kept for undo have the flag cleared, and remember it in their first byte.
    parser->SetFlag(WWD::Flag_w_Compress, false);
    try {
        parser->CompileToStream(&stream);
    } catch (...) {
        parser->SetFlag(WWD::Flag_w_Compress, compressed);
        throw;
    }
    parser->SetFlag(WWD::Flag_w_Compress, compressed);
    return (compressed ? '1' : '0') + std::move(stream).str();
}

void Document::Restore() {
    const std::string &state = *states[position].content;
    Read(state.substr(1));
    parser->SetFlag(WWD::Flag_w_Compress, state[0] == '1');
    if (!identifiedByHand) Identify("", 0);
}

std::vector<std::string> Document::GetRooms() const {
    std::vector<std::string> names;
#ifdef MCP_JSON_MAPS
    if (auto *format = parser->GetFormat())
        for (const auto &entry : format->GetRooms()) names.push_back(entry.name);
#endif
    return names;
}

void Document::OpenRoom(int number) {
    const auto rooms = GetRooms();
    if (number < 0 || number >= static_cast<int>(rooms.size())) {
        throw ToolError(rooms.empty() ? "this map has no rooms" : "this map has rooms from 0 to " + std::to_string(rooms.size() - 1));
    }
    if (number == room) return;
    const int previous = std::exchange(room, number);
    try {
        Restore();
    } catch (...) {
        room = previous;
        throw;
    }
}

void Document::Remember(const std::string &name, std::string content) {
    if (!states.empty()) states.resize(position + 1);
    current = nextNumber++;
    states.push_back({name, std::make_shared<const std::string>(std::move(content)), current});
    size_t memory = 0, kept = 0;
    for (auto state = states.rbegin(); state != states.rend(); ++state, ++kept)
        if (kept >= 2 && ((memory += state->content->size()) > statesMemory || kept >= statesLimit)) break;
    states.erase(states.begin(), states.end() - static_cast<std::ptrdiff_t>(kept));
    position = states.size() - 1;
}

bool Document::Edit(const std::string &name, const std::function<void()> &change) {
    std::string content;
    try {
        change();
        content = Write();
    } catch (...) {
        Restore();
        throw;
    }
    if (content == *states[position].content) return false;
    Remember(name, std::move(content));
    if (!identifiedByHand) Identify("", 0);
    return true;
}

std::vector<std::string> Document::Undo(int count) {
    std::vector<std::string> names;
    const int step = count > 0 ? -1 : 1;
    for (int i = 0; i < std::abs(count); ++i) {
        if (step < 0 ? position == 0 : position + 1 >= states.size()) break;
        names.push_back(states[step < 0 ? position : position + 1].name);
        position += step;
    }
    if (!names.empty()) {
        Restore();
        current = states[position].number;
    }
    return names;
}

void Document::Identify(const std::string &gameId, int forcedLevel) {
    const auto &games = workspace.games;
    if (!gameId.empty()) {
        game = games.Find(gameId);
        level = forcedLevel;
        identifiedByHand = true;
        return;
    }
    game = games.FindByWwdGame(parser->GetGame());
    level = parser->GetBaseLevel();
    if (!game) {
        const size_t dot = path.rfind('.');
        game = dot == std::string::npos ? nullptr : games.DetectByExtension(path.substr(dot + 1));
    }
}

Assets &Document::GetAssets() {
    const std::string key = (game ? game->GetInfo().id : "") + '|' + std::to_string(level) + '|' + path;
    if (assets && key == assetsKey) return *assets;
    const auto *info = game ? &game->GetInfo() : nullptr;
    assets = std::make_unique<Assets>(info, level, info ? workspace.GetArchive(*info) : nullptr, info ? workspace.GetGamePath(*info) : "",
                                      path.substr(0, path.size() - GetExtensionLength(path)));
    assetsKey = key;
    return *assets;
}

Games::Context Document::GetContext(int x, int y) {
    Games::Context context;
    context.level = level;
    context.x = x;
    context.y = y;
    auto *plane = parser->GetMainPlane();
    context.planeWidth = plane->GetPlaneWidthPx();
    context.planeHeight = plane->GetPlaneHeightPx();
    auto &assets = GetAssets();
    if (!assets.GetSounds().empty()) context.firstSound = *assets.GetSounds().begin();
    // Without the files of the game there is no way to know, so nothing is called missing.
    const bool known = assets.HasGameFiles();
    context.hasImageSet = [&assets, known](const std::string &name) { return !known || assets.GetImageSets().contains(name); };
    context.hasSound = [&assets, known](const std::string &name) { return !known || assets.GetSounds().contains(name); };
    context.imageSets = [&assets] {
        std::vector<std::string> names;
        for (const auto &[name, images] : assets.GetImageSets()) names.push_back(name);
        return names;
    };
    context.images = [&assets](const std::string &name) {
        std::vector<int> ids;
        if (const auto set = assets.GetImageSets().find(name); set != assets.GetImageSets().end())
            for (const auto &[id, file] : set->second) ids.push_back(id);
        return ids;
    };
    context.imageWidth = [&assets](const std::string &name, int id) {
        const auto *image = assets.GetImage(name, id);
        return image ? image->width : 0;
    };
    context.sameLook = [&assets](const std::string &first, const std::string &second) { return assets.HaveSameLook(first, second); };
    context.text = [this](const std::string &text) { return workspace.GetText(text); };
    const auto find = [plane](const std::function<bool(WWD::Object &)> &accepts) {
        std::vector<Games::Object> result;
        for (int i = 0; i < plane->GetObjectsCount(); ++i)
            if (auto *object = plane->GetObjectByIterator(i); accepts(*object)) result.push_back(Games::ToScript(*object));
        return result;
    };
    context.object = [find](int id) -> std::optional<Games::Object> {
        const auto found = find([&](WWD::Object &object) { return object.GetParam(WWD::Param_ID) == id; });
        return found.empty() ? std::nullopt : std::optional(found.front());
    };
    context.objects = [find](const std::string &logic) { return find([&](WWD::Object &object) { return logic == object.GetLogic(); }); };
    context.find = [find](const std::function<bool(const std::string &, const std::string &)> &accepts) {
        return find([&](WWD::Object &object) { return accepts(object.GetLogic(), object.GetImageSet()); });
    };
    return context;
}

Workspace::Workspace(const Options &options) : options(options) {
    if (!options.settingsFile.empty()) settings.Load(options.settingsFile);
    texts.Load(options.dataDirectory + "/lang/English.ini");
    games.Load(ToPath(options.dataDirectory + "/games"), [this](const std::string &message) {
        if (log.size() < 100) log.push_back(message);
    });
    LegacyText::mapCodePage = LegacyText::CodePage(settings.Get("WapMap", "Language", "English").c_str());

    WWD::SetGameDetector([this](std::string_view tilesPath, std::string_view extension, int &level) {
        const auto *game = tilesPath.empty() ? games.DetectByExtension(extension) : games.Detect(tilesPath, level);
        return static_cast<WWD::GAME>(game ? game->GetInfo().wwdGame : 0);
    });
#ifdef MCP_JSON_MAPS
    WWD::SetGameFinder([this](std::string_view id) {
        const auto *game = games.Find(id);
        return static_cast<WWD::GAME>(game ? game->GetInfo().wwdGame : 0);
    });
    WWD::SetObjectProperties([this](WWD::GAME id) {
        std::vector<WWD::ObjectProperty> result;
        if (const auto *game = games.FindByWwdGame(id))
            for (const auto &p : game->GetInfo().properties)
                result.push_back({p.name, p.fields, p.list, p.reference, p.flagProperty, p.flag, p.types, p.optional, p.numbers, p.text,
                                  p.mirror, p.invert, p.layer, p.layers, p.axis, p.special});
        return result;
    });
#endif
}

std::string Workspace::GetGamePath(const Games::Info &game) const {
    const auto given = options.gamePaths.find(game.id);
    std::string path = given != options.gamePaths.end() ? given->second : settings.Get("Paths", game.name);
    std::replace(path.begin(), path.end(), '\\', '/');
    while (path.size() > 1 && path.ends_with('/')) path.pop_back();
    return path;
}

std::shared_ptr<REZ::Parser> Workspace::GetArchive(const Games::Info &game) {
    const std::string directory = GetGamePath(game);
    if (directory.empty() || game.archive.empty()) return nullptr;
    const std::string path = SHR::FindPath(directory + '/' + game.archive);
    auto &archive = archives[path];
    if (!archive && SHR::PathExists(path)) {
        try {
            archive = std::make_shared<REZ::Parser>(path.c_str());
            archive->DetachFile(); // each file is read on its own, so other programs can replace the archive
        } catch (const REZ::Exception &error) {
            log.push_back("can't read " + path + ": " + error.ErrorStr);
            archive = nullptr;
        }
    }
    return archive;
}

std::vector<Document *> Workspace::GetDocuments() const {
    std::vector<Document *> result;
    for (const auto &[path, document] : documents) result.push_back(document.get());
    return result;
}

std::string Workspace::NormalizePath(const std::string &path) {
    if (path.empty()) throw ToolError("the path is empty");
    std::error_code error;
    const auto absolute = std::filesystem::absolute(ToPath(path), error);
    if (error) throw ToolError("wrong path: " + path);
    auto result = std::filesystem::weakly_canonical(absolute, error);
    return FromPath(error ? absolute.lexically_normal() : result);
}

void Workspace::Load(Document &document) {
    const std::string content = ReadFile(document.path);
    document.Read(content);
    document.Identify("", 0);
    document.modificationTime = std::max<long long>(1, SHR::GetFileModificationTime(document.path));
    document.checksum = GetChecksum(content);
    document.states.clear();
    document.Remember("", document.Write());
    document.saved = document.current;
}

Document &Workspace::Open(const std::string &path) {
    const std::string normalized = NormalizePath(path);
    if (const auto open = documents.find(normalized); open != documents.end()) {
        auto &document = *open->second;
        const long long time = SHR::GetFileModificationTime(normalized);
        if (time && !document.IsNew() && !document.IsModified() && time != document.modificationTime) {
            if (GetChecksum(ReadFile(normalized)) != document.checksum) Load(document);
            document.modificationTime = time;
        }
        return document;
    }
#ifndef MCP_JSON_MAPS
    if (IsJson(normalized)) throw ToolError("this version can't open *.map.json maps");
#endif
    if (std::error_code error; !std::filesystem::is_regular_file(ToPath(normalized), error)) throw ToolError("there is no file " + normalized);
    std::unique_ptr<Document> document(new Document(*this, normalized));
    Load(*document);
    return *(documents[normalized] = std::move(document));
}

void Workspace::Identify(Document &document, const std::string &gameId, int level) {
    if (gameId.empty()) return;
    if (!games.Find(gameId)) throw ToolError("there is no game \"" + gameId + "\"");
    document.Identify(gameId, level);
}

Document &Workspace::Create(const std::string &path, const NewMap &description, bool overwrite) {
    const std::string normalized = NormalizePath(path);
    if (!ToLower(normalized).ends_with(".wwd")) throw ToolError("the name of a new map has to end with .wwd");
    if (documents.contains(normalized)) throw ToolError("this map is already open; close it first");
    if (std::error_code error; std::filesystem::exists(ToPath(normalized), error) && !overwrite)
        throw ToolError(normalized + " already exists; pass overwrite to replace it when the new map is saved");
    auto document = Make(normalized, description);
    if (overwrite) document->checksum = "*";
    return *(documents[normalized] = std::move(document));
}

std::unique_ptr<Document> Workspace::Make(const std::string &path, const NewMap &description) {
    auto *game = games.Find(description.game);
    if (!game) throw ToolError("there is no game \"" + description.game + "\"");
    const auto &info = game->GetInfo();
    if (description.level < 1 || (info.levelsCount > 0 && description.level > info.levelsCount))
        throw ToolError(info.name + " has levels from 1 to " + std::to_string(info.levelsCount));

    std::unique_ptr<Document> document(new Document(*this, path));
    const std::string file = info.newMap.file.empty() ? "" : FromPath(info.directory) + '/' + Games::InsertNumber(info.newMap.file, description.level);
    if (!file.empty() && SHR::PathExists(file)) {
        document->Read(ReadFile(SHR::FindPath(file)));
        auto &parser = *document->parser;
        if (!description.extraPlanes && info.newMap.extraPlanes)
            for (int i = parser.GetPlanesCount() - 1; i >= 0; --i)
                if (parser.GetPlane(i) != parser.GetMainPlane()) parser.DeletePlane(i);
        auto *plane = parser.GetMainPlane();
        plane->Resize(description.width, description.height, 0, 0, true);
        parser.SetStartX(plane->GetPlaneWidthPx() / 2);
        parser.SetStartY(plane->GetPlaneHeightPx() / 2);
    } else {
        document->parser = std::make_unique<WWD::Parser>(static_cast<WWD::GAME>(info.wwdGame), description.level, description.width, description.height);
        document->parser->SetTilesPath(info.GetTilesPath(description.level).c_str());
        document->parser->SetCustomMetaSerializer(&document->editorData);
        document->parser->SetFilePath(path.c_str());
    }
    document->parser->SetName(description.name.c_str());
    document->parser->SetAuthor(description.author.c_str());
    document->parser->UpdateDate();
    document->Identify("", 0);
    if (document->game != game) document->Identify(description.game, description.level);
    document->Remember("", document->Write());
    document->saved = -1;
    return document;
}

Workspace::Saved Workspace::Save(Document &document, const std::string &newPath, bool overwrite) {
    const std::string target = newPath.empty() ? document.path : NormalizePath(newPath);
    const bool moved = target != document.path;
    std::error_code error;
    if (moved) {
        if (IsJson(target) != IsJson(document.path)) throw ToolError("a map can't be saved in another format");
        if (!IsJson(target) && !ToLower(target).ends_with(".wwd")) throw ToolError("the name of a map has to end with .wwd");
        if (documents.contains(target)) throw ToolError("another open map has this path");
    }
    if (std::filesystem::exists(ToPath(target), error) && !overwrite) {
        if (moved) throw ToolError(target + " already exists; pass overwrite to replace it");
        if (document.checksum != "*" && GetChecksum(ReadFile(target)) != document.checksum)
            throw ToolError("another program has changed " + target + " since it was opened. Save under another path, close the map with "
                            "discard to see the new version, or pass overwrite to replace it");
    }
    if (const auto directory = ToPath(target).parent_path(); !std::filesystem::is_directory(directory, error))
        throw ToolError("there is no directory " + FromPath(directory));

    // The same number of backups as in the editor.
    const int backups = std::clamp(atoi(settings.Get("WapMap", "KeepBackups", "1").c_str()), 0, 100);
    try {
        document.parser->CompileToFile(target.c_str(), true, backups);
    } catch (const WWD::Exception &) {
        throw ToolError("can't write " + target);
    }
    const std::string content = ReadFile(target);
    if (moved) {
        auto node = documents.extract(document.path);
        node.key() = document.path = target;
        documents.insert(std::move(node));
        document.parser->SetFilePath(target.c_str());
        if (!document.identifiedByHand) document.Identify("", 0);
    }
    document.saved = document.current;
    document.checksum = GetChecksum(content);
    document.modificationTime = std::max<long long>(1, SHR::GetFileModificationTime(target));
    return {target, backups, content.size()};
}

void Workspace::Close(Document &document) { documents.erase(std::string(document.path)); }

std::vector<std::string> Workspace::TakeLog() { return std::exchange(log, {}); }

void Workspace::CheckText(const std::string &what, const std::string &text, size_t limit) {
    if (text.find('\0') != std::string::npos || !LegacyText::MapText(text, INT_MAX))
        throw ToolError(what + " has characters that can't be written to the map: " + text);
    if (!LegacyText::MapText(text, limit)) throw ToolError(what + " can't be longer than " + std::to_string(limit) + " bytes");
}
}
