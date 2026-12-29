#ifndef H_MCP_DOCUMENT
#define H_MCP_DOCUMENT

#include "assets.h"
#include "server.h"
#include "../WapMap/games/game.h"
#include "../shared/cWWD.h"
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <vector>

namespace Mcp {
    // Keeps what the editor writes after the map (guides, favourite places, versions) exactly as it was.
    class EditorData : public WWD::CustomMetaSerializer {
    public:
        void SerializeTo(std::iostream *stream) override;
        void DeserializeFrom(std::istream *stream) override;
        unsigned int getSize() override { return static_cast<unsigned int>(block.size()); }

        // The same for maps in JSON. Not marked as overrides, because the parser only asks for them when it reads JSON.
        virtual std::string GetEditorData() { return json; }
        virtual void SetEditorData(const std::string &data) { json = data; }

    private:
        std::string block, json;
    };

    // Texts of the interface from a language file, for descriptions written as "Section.Key".
    class Texts {
    public:
        void Load(const std::string &path);
        std::string Get(const std::string &text) const;

    private:
        std::map<std::string, std::string> values;
    };

    // The settings of the editor.
    class Settings {
    public:
        void Load(const std::string &path);
        std::string Get(const std::string &section, const std::string &key, const std::string &fallback = "") const;

    private:
        std::map<std::string, std::string> values;
    };

    class Workspace;

    // An open map. Everything that changes it goes through Edit(), so it can be undone, and never stays half done.
    class Document {
    public:
        const std::string &GetPath() const { return path; }
        WWD::Parser &GetParser() { return *parser; }
        Games::Game *GetGame() const { return game; }
        int GetLevel() const { return level; }
        bool IsModified() const { return current != saved; }
        bool IsNew() const { return modificationTime == 0; }
        size_t GetUndoCount() const { return position; }
        size_t GetRedoCount() const { return states.size() - position - 1; }

        // Returns whether anything has changed. After an exception the map is as it was before.
        bool Edit(const std::string &name, const std::function<void()> &change);

        // Returns names of the undone changes. A negative count is for redo.
        std::vector<std::string> Undo(int count);

        // Some maps have many rooms. Only one of them is in the parser at a time, and the rest waits in the states.
        std::vector<std::string> GetRooms() const;
        int GetRoom() const { return room; }
        void OpenRoom(int number);

        // For questions that are easiest to answer by changing the map.
        void Restore();

        Assets &GetAssets();
        Games::Context GetContext(int x = 0, int y = 0);

    private:
        friend class Workspace;
        struct State {
            std::string name; // of the change that made it
            std::shared_ptr<const std::string> content;
            int number;
        };

        Document(Workspace &workspace, std::string path);
        void Read(const std::string &content); // keeps the old state if it fails
        std::string Write();
        void Remember(const std::string &name, std::string content);
        void Identify(const std::string &gameId, int forcedLevel);

        Workspace &workspace;
        std::string path;
        EditorData editorData;
        std::unique_ptr<WWD::Parser> parser;
        Games::Game *game = nullptr;
        int level = 0, room = 0;
        bool identifiedByHand = false;
        std::vector<State> states;
        size_t position = 0;
        int current = 0, saved = 0, nextNumber = 0;
        long long modificationTime = 0;
        std::string checksum; // of the file, as it was read or written
        std::unique_ptr<Assets> assets;
        std::string assetsKey;
    };

    class Workspace {
    public:
        struct Options {
            std::string dataDirectory; // with games, lang and brush
            std::string settingsFile;
            std::map<std::string, std::string> gamePaths; // by the id of the game, instead of what the settings say
        };

        explicit Workspace(const Options &options);

        const Games::Registry &GetGames() const { return games; }
        const std::string &GetDataDirectory() const { return options.dataDirectory; }
        const Settings &GetSettings() const { return settings; }
        std::string GetText(const std::string &text) const { return texts.Get(text); }
        std::string GetGamePath(const Games::Info &game) const;
        std::shared_ptr<REZ::Parser> GetArchive(const Games::Info &game); // null when there is none
        std::vector<Document *> GetDocuments() const;

        // Opens the map if it isn't open yet. When its file was changed by another program in the meantime, it's read
        // again, unless there are unsaved changes.
        Document &Open(const std::string &path);

        // For maps that nothing in the file or its name tells the game of. An empty id leaves the detected one.
        void Identify(Document &document, const std::string &gameId, int level);

        struct NewMap {
            std::string game, name, author;
            int level = 1, width = 0, height = 0;
            bool extraPlanes = true;
        };
        Document &Create(const std::string &path, const NewMap &description, bool overwrite);

        // One that isn't in the list, to try something on it.
        std::unique_ptr<Document> Make(const std::string &path, const NewMap &description);

        struct Saved {
            std::string path;
            int backups = 0;
            size_t size = 0;
        };
        // An empty path is for the one the map was opened from.
        Saved Save(Document &document, const std::string &path, bool overwrite);

        void Close(Document &document);

        // What the scripts have reported since the last call.
        std::vector<std::string> TakeLog();

        // Refuses texts that can't be written to the map. The limit is in bytes.
        static void CheckText(const std::string &what, const std::string &text, size_t limit);

        static std::string NormalizePath(const std::string &path);

    private:
        friend class Document;
        void Load(Document &document);

        Options options;
        Settings settings;
        Texts texts;
        Games::Registry games;
        std::vector<std::string> log;
        std::map<std::string, std::shared_ptr<REZ::Parser>> archives; // by path
        std::map<std::string, std::unique_ptr<Document>> documents;
    };
}

#endif
