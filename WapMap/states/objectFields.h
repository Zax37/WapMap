#ifndef H_C_OBJECTFIELDS
#define H_C_OBJECTFIELDS
#ifdef WAPMAP_ENABLE_IMGUI

#include "../../shared/cStateMgr.h"
#include "../../shared/jsonMap.h"
#include <set>
#include <string>
#include <vector>

namespace State {
    class EditingWW;

    // Properties of an object from a map in the common format (*.map.json). It shows what the object has in the file, under
    // the names its game uses, in place of the fixed fields of a WWD that ObjProp has.
    class ObjectFields : public SHR::cState {
    public:
        ObjectFields(EditingWW *main, WWD::Object *obj, bool move);

        bool Think() override;

        bool Render() override;

        bool PromptExit() override {
            action = Action::Cancel;
            return false;
        }

        void GainFocus(const ReturnCode &code, bool flipped) override;

    private:
        using Json = engine::map::Json;

        // How a value is edited; lists are those of numbers, and Other is anything else as JSON.
        enum class Kind { Number, Text, Switch, List, Other };

        struct Row {
            std::string name;
            Json value; // the last correct one
            Kind kind;
            std::vector<std::string> texts; // as they are typed in, one for each number of a list
            bool reference = false;
        };

        enum class Action { None, Save, Cancel, Pick };

        EditingWW *hState;
        WWD::Object *hObj;
        bool bMove; // the object sticks to the cursor after saving
        engine::map::Object edited; // without properties, they are in rows
        std::vector<Row> rows;
        std::vector<WWD::KnownProperty> known;
        std::set<std::string> keys; // of the object itself that are shown
        std::set<int> ids; // of other objects
        std::string id, x, y, z, rotation, scaleX, scaleY, opacity; // as they are typed in
        std::string imagePrefix;
        bool ownNames; // the game has its own names of properties
        bool wholeMap; // made of rooms, so the ids aren't those from the file

        std::string newName, filter;
        int newKind = 0;
        Action action = Action::None;
        std::string picked; // name of the property whose area is being picked, empty for minX to maxY
        bool valid = true, positioned = false, suspended = false, scrollDown = false;
        bool busy = false; // Escape only leaves the list or the field that is in use
        float listHeight = 200;
        float windowX = 0, windowY = 0;

        static Kind GetKind(const Json &value);

        static Row MakeRow(const std::string &name, const Json &value);

        Row *FindRow(const std::string &name);

        void AddRow(const std::string &name, const Json &value);

        void UpdateKnown();

        engine::map::Object Collect() const;

        bool Save();

        void Leave();

        void StartPicking();

        void Draw(bool interactive);

        void DrawKeys();

        void DrawRows();

        void DrawAdding();

        void DrawImageChoices();

        // The next field in the column of values.
        void Label(const std::string &text);

        void Mark(bool correct);

        bool NumberField(const char *name, std::string &text, float width, bool whole, Json &value);
    };
}

#endif
#endif
