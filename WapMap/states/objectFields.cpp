#include "objectFields.h"
#ifdef WAPMAP_ENABLE_IMGUI
#include "dialog.h"
#include "editing_ww.h"
#include "../cObjectUserData.h"
#include "../databanks/anims.h"
#include "../databanks/imageSets.h"
#include "../games/editor.h"
#include "../globals.h"
#include "../imguiTheme.h"
#include "../langID.h"
#include "../version.h"
#include "../windows/assetBrowserUi.h"
#include <cfloat>
#include <charconv>
#include <cmath>
#include <sstream>

extern HGE *hge;

namespace {
    constexpr float WindowWidth = 520, ValueX = 190, ValueWidth = 250, RowHeight = 26, NumberWidth = 58;
    constexpr int NumbersInRow = 4;
    constexpr size_t LongestList = 32; // longer ones are edited as JSON
    const char *const AreaKeys[] = {"minX", "minY", "maxX", "maxY"};
    const char *const AreaLists[] = {"moveRect", "hitRect", "attackRect", "clipRect", "userRect1", "userRect2"};

    int Resize(ImGuiInputTextCallbackData *data) {
        if (data->EventFlag == ImGuiInputTextFlags_CallbackResize) {
            auto &text = *static_cast<std::string *>(data->UserData);
            text.resize(data->BufTextLen);
            data->Buf = text.data();
        }
        return 0;
    }

    bool EditText(const char *id, std::string &text, float width, ImGuiInputTextFlags flags = 0) {
        ImGui::SetNextItemWidth(width);
        return ImGui::InputText(id, text.data(), text.capacity() + 1, flags | ImGuiInputTextFlags_CallbackResize, Resize, &text);
    }

    std::optional<engine::map::Json> ParseNumber(const std::string &text, bool whole) {
        const char *begin = text.data(), *end = begin + text.size();
        while (begin < end && *begin == ' ') ++begin;
        while (end > begin && end[-1] == ' ') --end;
        if (whole) {
            int value = 0;
            const auto result = std::from_chars(begin, end, value);
            if (result.ec == std::errc() && result.ptr == end) return value;
            return {};
        }
        std::istringstream stream(std::string(begin, end));
        stream.imbue(std::locale::classic());
        double value = 0;
        if (!(stream >> value) || stream.peek() != std::istringstream::traits_type::eof() || !std::isfinite(value)) return {};
        return value;
    }

    std::string ToText(double value) {
        return value == std::floor(value) && std::abs(value) < 1e9 ? std::to_string(static_cast<int>(value))
                                                                  : engine::map::Json(value).dump();
    }

    bool PushButton(const char *caption, float width, float height = 20) {
        return WapMapImGui::BitmapButton(*hge, *GV->fntMyriad16, *GV->hGfxInterface, caption, {width, height});
    }

    bool Check(const char *caption, bool &value) {
        return WapMapImGui::BitmapCheckbox(*hge, *GV->fntMyriad16, *GV->hGfxInterface, caption, value);
    }

    // The arrow of a field that opens a list under it.
    bool BeginList(const char *id, float width, ImVec2 size, ImVec2 most) {
        if (WapMapImGui::FieldArrow(*hge, GV->hGfxInterface->sprDropDownBarArrow, "##arrow")) ImGui::OpenPopup(id);
        const auto corner = ImGui::GetItemRectMax();
        ImGui::SetNextWindowPos({corner.x - width, corner.y}, ImGuiCond_Appearing);
        ImGui::SetNextWindowSizeConstraints(size, most);
        if (!ImGui::BeginPopup(id)) return false;
        if (ImGui::IsKeyPressed(ImGuiKey_Escape)) ImGui::CloseCurrentPopup();
        return true;
    }

    float WidthOf(const char *text) { return static_cast<float>(GV->fntMyriad16->GetStringWidth(text)); }
}

State::ObjectFields::ObjectFields(EditingWW *main, WWD::Object *obj, bool move)
    : hState(main), hObj(obj), bMove(move), edited(*WWD::GetMapObject(*main->hParser, *obj)) {
    const auto &info = Games::GetInfo(main->hParser->GetGame());
    imagePrefix = info.describesAssets ? "GAME_" : "";
    ownNames = !info.properties.empty();
    wholeMap = !main->hParser->GetFormat()->GetRoomAreas().empty();
    for (int i = 0; i < main->hParser->GetPlanesCount(); ++i) {
        auto *plane = main->hParser->GetPlane(i);
        for (int j = 0; j < plane->GetObjectsCount(); ++j)
            if (auto *other = plane->GetObjectByIterator(j); other != obj) ids.insert(other->GetParam(WWD::Param_ID));
    }
    id = std::to_string(edited.id);
    x = ToText(edited.x), y = ToText(edited.y), z = std::to_string(edited.z);
    rotation = ToText(edited.rotation), opacity = ToText(edited.opacity);
    scaleX = ToText(edited.scale.x), scaleY = ToText(edited.scale.y);

    const engine::map::Object usual;
    if (edited.name != usual.name) keys.insert("name");
    if (edited.image != usual.image) keys.insert("image");
    if (edited.animation != usual.animation) keys.insert("animation");
    if (edited.z != usual.z) keys.insert("z");
    if (edited.rotation != usual.rotation) keys.insert("rotation");
    if (edited.scale != usual.scale) keys.insert("scale");
    if (edited.opacity != usual.opacity) keys.insert("opacity");
    if (edited.flipX) keys.insert("flipX");
    if (edited.flipY) keys.insert("flipY");
    if (edited.hidden) keys.insert("hidden");

    UpdateKnown();
    if (edited.properties.is_object())
        for (const auto &[name, value] : edited.properties.items()) AddRow(name, value);
    edited.properties = Json::object();
    scrollDown = false; // only for those that are added later
}

State::ObjectFields::Kind State::ObjectFields::GetKind(const Json &value) {
    if (value.is_number()) return Kind::Number;
    if (value.is_string()) return Kind::Text;
    if (value.is_boolean()) return Kind::Switch;
    if (value.is_array() && value.size() <= LongestList &&
        std::all_of(value.begin(), value.end(), [](const Json &each) { return each.is_number(); })) return Kind::List;
    return Kind::Other;
}

State::ObjectFields::Row State::ObjectFields::MakeRow(const std::string &name, const Json &value) {
    Row row{name, value, GetKind(value), {}, false};
    if (row.kind == Kind::List) for (const auto &each : value) row.texts.push_back(each.dump());
    else if (row.kind == Kind::Text) row.texts.push_back(value.get<std::string>());
    else row.texts.push_back(value.dump());
    return row;
}

State::ObjectFields::Row *State::ObjectFields::FindRow(const std::string &name) {
    for (auto &row : rows) if (row.name == name) return &row;
    return nullptr;
}

void State::ObjectFields::AddRow(const std::string &name, const Json &value) {
    rows.push_back(MakeRow(name, value));
    for (const auto &each : known) if (each.name == name) rows.back().reference = each.reference;
    scrollDown = true;
}

// What an object can have depends on what it is.
void State::ObjectFields::UpdateKnown() {
    known = WWD::GetKnownProperties(*hState->hParser, edited.type);
    keys.merge(WWD::GetUsedObjectKeys(*hState->hParser, edited.type));
    for (auto &row : rows) {
        row.reference = false;
        for (const auto &each : known) if (each.name == row.name) row.reference = each.reference;
    }
}

engine::map::Object State::ObjectFields::Collect() const {
    auto result = edited;
    for (const auto &row : rows) result.properties[row.name] = row.value;
    return result;
}

bool State::ObjectFields::Save() {
    const auto &logics = hState->hDataCtrl->GetLogics();
    if (!logics.empty() && edited.type != hObj->GetLogic() && std::find(logics.begin(), logics.end(), edited.type) == logics.end() &&
        State::MessageBox(PRODUCT_NAME, GETL2S("ObjectProperties", "NoLogicStandard"), ST_DIALOG_ICON_WARNING, ST_DIALOG_BUT_YESNO) != RETURN_YES)
        return false;
    if (WWD::SetMapObject(*hState->hParser, *hObj, Collect())) hState->MarkUnsaved();
    GetUserDataFromObj(hObj)->SyncToObj();
    hState->vPort->MarkToRedraw();
    hState->bEditObjDelete = false;
    return true;
}

void State::ObjectFields::StartPicking() {
    auto *area = new int[4]();
    if (picked.empty()) {
        for (int i = 0; i < 4; ++i) if (const auto *row = FindRow(AreaKeys[i]); row && row->kind == Kind::Number) area[i] = row->value.get<int>();
    } else if (const auto *row = FindRow(picked); row && row->kind == Kind::List && row->value.size() == 4) {
        for (int i = 0; i < 4; ++i) area[i] = row->value[i].get<int>();
    }
    suspended = true;
    _flipMe({ReturnCodeType::ObjectProp, reinterpret_cast<std::intptr_t>(area)});
}

void State::ObjectFields::GainFocus(const ReturnCode &code, bool flipped) {
    suspended = false;
    if (!flipped || code.type != ReturnCodeType::ObjPropSelectedValues || !code.value) return;
    const auto *area = reinterpret_cast<int *>(code.value);
    if (picked.empty()) {
        for (int i = 0; i < 4; ++i)
            if (auto *row = FindRow(AreaKeys[i])) *row = MakeRow(row->name, area[i]);
    } else if (auto *row = FindRow(picked)) {
        *row = MakeRow(row->name, Json{area[0], area[1], area[2], area[3]});
    }
    delete[] area;
}

void State::ObjectFields::Leave() {
    suspended = true;
    hState->vPort->GetWidget()->requestFocus(); // for shortcuts
}

bool State::ObjectFields::Think() {
    switch (std::exchange(action, Action::None)) {
        case Action::Save:
            if (Save()) {
                _popMe({ReturnCodeType::ObjectProp, bMove});
                Leave();
            }
            break;
        case Action::Cancel: {
            const bool created = bMove || hState->bEditObjDelete; // it isn't on the map until it's saved
            if (created) hState->bEditObjDelete = false;
            _popMe({ReturnCodeType::ObjectProp, created ? 2 : -1});
            Leave();
            break;
        }
        case Action::Pick:
            StartPicking();
            break;
        case Action::None:
            break;
    }
    return false;
}

bool State::ObjectFields::Render() {
    if (!suspended) Draw(_isOnTop());
    return false;
}

void State::ObjectFields::Label(const std::string &text) {
    const auto position = ImGui::GetCursorScreenPos();
    const float top = ImGui::GetCursorPosY();
    auto *draw = ImGui::GetWindowDrawList();
    draw->PushClipRect(position, {position.x + ValueX - 16, position.y + RowHeight}, true);
    WapMapImGui::BitmapText(draw, *hge, *GV->fntMyriad16, {position.x, position.y + 1}, text.c_str());
    draw->PopClipRect();
    if (WidthOf(text.c_str()) > ValueX - 16 && ImGui::IsWindowHovered() &&
        ImGui::IsMouseHoveringRect(position, {position.x + ValueX - 16, position.y + RowHeight - 4}))
        ImGui::SetTooltip("%s", text.c_str());
    ImGui::SetCursorPos({ValueX, top});
}

void State::ObjectFields::Mark(bool correct) {
    if (correct) return;
    valid = false;
    ImGui::GetWindowDrawList()->AddRect(ImGui::GetItemRectMin(), ImGui::GetItemRectMax(), IM_COL32(220, 75, 75, 255));
}

// Numbers that were whole stay so unless a fraction is typed in.
bool State::ObjectFields::NumberField(const char *name, std::string &text, float width, bool whole, Json &value) {
    const bool changed = EditText(name, text, width, ImGuiInputTextFlags_CharsScientific);
    auto number = ParseNumber(text, true);
    if ((!number || value.is_number_float()) && !whole) number = ParseNumber(text, false);
    const bool same = !changed && value.is_number(); // it can be too big for the editor
    Mark(number.has_value() || same);
    if (changed && number) value = *number;
    return changed && number;
}

void State::ObjectFields::DrawImageChoices() {
    auto *bank = hState->SprBank;
    if (!BeginList("images", ValueWidth, {0, 0}, {FLT_MAX, FLT_MAX})) return;
    if (ImGui::IsWindowAppearing()) {
        filter.clear();
        ImGui::SetKeyboardFocusHere();
    }
    constexpr float width = ValueWidth - 18;
    EditText("##filter", filter, width);
    if (ImGui::BeginChild("list", {width, 300}, ImGuiChildFlags_NavFlattened)) {
        std::string wanted = filter;
        for (char &c : wanted) c = static_cast<char>(toupper(static_cast<unsigned char>(c)));
        std::vector<cSprBankAsset *> sets;
        for (int i = 0; bank && i < bank->getNumberOfElements(); ++i) {
            auto *set = bank->GetAssetByIterator(i);
            const std::string_view name = set->GetID();
            if (name.ends_with('\'')) continue; // the editor's own, see assets.lua of the games
            if (name.starts_with(imagePrefix) && name.substr(imagePrefix.size()).find(wanted) != name.npos) sets.push_back(set);
        }
        ImGuiListClipper clipper;
        clipper.Begin(static_cast<int>(sets.size()), 42);
        while (clipper.Step()) for (int i = clipper.DisplayStart; i < clipper.DisplayEnd; ++i) {
            ImGui::PushID(i);
            const std::string name = std::string(sets[i]->GetID()).substr(imagePrefix.size());
            const auto position = ImGui::GetCursorScreenPos();
            if (ImGui::Selectable("##set", name == edited.image, 0, {0, 36})) {
                edited.image = name;
                ImGui::CloseCurrentPopup();
            }
            auto *image = sets[i]->GetSpritesCount() ? sets[i]->GetIMGByIterator(0) : nullptr;
            AssetBrowserUi::Preview(*hge, image ? image->GetSprite() : nullptr, {position.x + 4, position.y + 2}, 32, false, false);
            WapMapImGui::BitmapText(ImGui::GetWindowDrawList(), *hge, *GV->fntMyriad16, {position.x + 46, position.y + 8}, name.c_str());
            ImGui::PopID();
        }
    }
    ImGui::EndChild();
    ImGui::EndPopup();
}

// What the format has for objects of all games. Those that the map doesn't use are among the properties to add.
void State::ObjectFields::DrawKeys() {
    auto next = [&, top = ImGui::GetCursorPosY()]() mutable { ImGui::SetCursorPos({10, top += RowHeight}); };
    ImGui::SetCursorPosX(10);
    const auto label = [](const char *text) { return std::string(text) + ":"; };
    auto *game = hState->GetGameScript();
    const auto choices = [&](std::string &text, const auto &names, bool types = false) {
        bool changed = false;
        if (BeginList("choices", ValueWidth, {ValueWidth, 0}, {500, 320})) {
            for (const auto &name : names) {
                Games::Object object;
                object.logic = name;
                const auto called = types && game ? Games::GetText(game->GetObjectLabel(object, true)) : name;
                if (ImGui::Selectable(called == name ? name.c_str() : (name + ": " + called).c_str(), name == text)) text = name, changed = true;
            }
            ImGui::EndPopup();
        }
        return changed;
    };

    Label(label(GETL(Lang_ID)));
    ImGui::BeginDisabled(wholeMap);
    Json number = edited.id;
    if (NumberField("##id", id, NumberWidth, true, number)) edited.id = number.get<int>();
    Mark(!ids.contains(edited.id));
    ImGui::EndDisabled();
    if (ids.contains(edited.id) && ImGui::IsItemHovered()) ImGui::SetTooltip("%s", GETL2S("ObjectFields", "SameId"));
    next();

    ImGui::PushID("type");
    Label(label(GETL2S("ObjectFields", "Type")));
    ImGui::SetNextItemAllowOverlap();
    bool changed = EditText("##type", edited.type, ValueWidth);
    if (choices(edited.type, hState->hDataCtrl->GetLogics(), true)) changed = true;
    if (changed) UpdateKnown();
    ImGui::PopID();
    next();

    Label(label(GETL(Lang_Location)));
    number = edited.x;
    if (NumberField("##x", x, NumberWidth, false, number)) edited.x = number.get<double>();
    ImGui::SameLine();
    number = edited.y;
    if (NumberField("##y", y, NumberWidth, false, number)) edited.y = number.get<double>();
    next();

    if (keys.contains("z")) {
        Label("Z:");
        number = edited.z;
        if (NumberField("##z", z, NumberWidth, true, number)) edited.z = number.get<int>();
        next();
    }
    if (keys.contains("name")) {
        Label(label(GETL2S("ObjectFields", "Name")));
        EditText("##name", edited.name, ValueWidth);
        next();
    }
    if (keys.contains("image")) {
        Label(label(GETL(Lang_Graphic)));
        ImGui::SetNextItemAllowOverlap();
        EditText("##image", edited.image, ValueWidth);
        DrawImageChoices();
        next();
    }
    if (keys.contains("animation")) {
        ImGui::PushID("animation");
        Label(label(GETL(Lang_Anim)));
        ImGui::SetNextItemAllowOverlap();
        EditText("##animation", edited.animation, ValueWidth);
        std::vector<std::string> names;
        if (ImGui::IsPopupOpen("choices") || ImGui::IsMouseReleased(ImGuiMouseButton_Left))
            for (int i = 0; hState->hAniBank && i < hState->hAniBank->getNumberOfElements(); ++i) names.push_back(hState->hAniBank->getElementAt(i));
        choices(edited.animation, names);
        ImGui::PopID();
        next();
    }
    if (keys.contains("rotation")) {
        Label(label(GETL2S("ObjectFields", "Rotation")));
        number = edited.rotation;
        if (NumberField("##rotation", rotation, NumberWidth, false, number)) edited.rotation = number.get<double>();
        next();
    }
    if (keys.contains("scale")) {
        Label(label(GETL2S("ObjectFields", "Scale")));
        number = edited.scale.x;
        if (NumberField("##scaleX", scaleX, NumberWidth, false, number)) edited.scale.x = number.get<double>();
        ImGui::SameLine();
        number = edited.scale.y;
        if (NumberField("##scaleY", scaleY, NumberWidth, false, number)) edited.scale.y = number.get<double>();
        next();
    }
    if (keys.contains("opacity")) {
        Label(label(GETL2S("ObjectFields", "Opacity")));
        number = edited.opacity;
        if (NumberField("##opacity", opacity, NumberWidth, false, number)) edited.opacity = number.get<double>();
        next();
    }
    const std::tuple<const char *, const char *, bool *> flags[] = {
        {"flipX", GETL(Lang_Mirror), &edited.flipX}, {"flipY", GETL(Lang_Invert), &edited.flipY}, {"hidden", GETL(Lang_NoDraw), &edited.hidden}
    };
    float place = 10;
    for (const auto &[key, caption, value] : flags) {
        if (!keys.contains(key)) continue;
        ImGui::SetCursorPosX(place);
        ImGui::PushID(key);
        const float top = ImGui::GetCursorPosY();
        Check(caption, *value);
        ImGui::PopID();
        place += std::max(ValueX - 10, WidthOf(caption) + 40);
        ImGui::SetCursorPosY(top);
    }
    if (place > 10) next();
}

void State::ObjectFields::DrawRows() {
    float top = ImGui::GetCursorPosY();
    int removed = -1;
    bool areaButton = false;
    for (int i = 0; i < static_cast<int>(rows.size()); ++i) {
        auto &row = rows[i];
        ImGui::PushID(i);
        ImGui::SetCursorPos({10, top});
        Label(row.name);
        float height = RowHeight;
        const char *pick = nullptr;
        const auto isReference = [&](const Json &value) {
            return !row.reference || !value.is_number() || value == 0 || value == edited.id || ids.contains(value.get<int>());
        };
        if (row.kind == Kind::Number) {
            NumberField("##value", row.texts[0], NumberWidth, false, row.value);
            Mark(isReference(row.value));
            if (!isReference(row.value) && ImGui::IsItemHovered()) ImGui::SetTooltip("%s", GETL2S("ObjectFields", "NoObject"));
            if (!areaButton && std::find(std::begin(AreaKeys), std::end(AreaKeys), row.name) != std::end(AreaKeys)) {
                areaButton = true;
                pick = "";
            }
        } else if (row.kind == Kind::Switch) {
            bool value = row.value.get<bool>();
            if (Check("", value)) row.value = value;
        } else if (row.kind == Kind::Text) {
            const auto lines = std::count(row.texts[0].begin(), row.texts[0].end(), '\n');
            const float field = 20 + lines * ImGui::GetFontSize();
            if (ImGui::InputTextMultiline("##value", row.texts[0].data(), row.texts[0].capacity() + 1, {ValueWidth, field},
                                          ImGuiInputTextFlags_CallbackResize, Resize, &row.texts[0])) row.value = row.texts[0];
            height = field + RowHeight - 20;
        } else if (row.kind == Kind::Other) {
            if (EditText("##value", row.texts[0], ValueWidth))
                if (auto value = Json::parse(row.texts[0], nullptr, false); !value.is_discarded()) row.value = std::move(value);
            Mark(!Json::parse(row.texts[0], nullptr, false).is_discarded());
        } else {
            const int count = static_cast<int>(row.texts.size());
            for (int j = 0; j < count; ++j) {
                ImGui::PushID(j);
                ImGui::SetCursorPos({ValueX + j % NumbersInRow * (NumberWidth + 6), top + j / NumbersInRow * RowHeight});
                NumberField("##number", row.texts[j], NumberWidth, false, row.value[j]);
                Mark(isReference(row.value[j]));
                if (ImGui::IsItemHovered(ImGuiHoveredFlags_DelayShort)) {
                    if (isReference(row.value[j])) ImGui::SetTooltip("%d", j + 1);
                    else ImGui::SetTooltip("%s", GETL2S("ObjectFields", "NoObject"));
                }
                ImGui::PopID();
            }
            // The buttons for a longer and a shorter list come after the last number.
            const int line = count / NumbersInRow;
            ImGui::SetCursorPos({ValueX + count % NumbersInRow * (NumberWidth + 6), top + line * RowHeight});
            ImGui::BeginDisabled(count >= static_cast<int>(LongestList));
            if (PushButton("+", 24)) row.value.push_back(0), row.texts.push_back("0");
            ImGui::EndDisabled();
            ImGui::SameLine(0, 4);
            ImGui::BeginDisabled(!count);
            if (PushButton("-", 24) && count) row.value.erase(row.value.size() - 1), row.texts.pop_back();
            ImGui::EndDisabled();
            height = (line + 1) * RowHeight;
            // Other games can count them from the object.
            if (count == 4 && !ownNames && std::find(std::begin(AreaLists), std::end(AreaLists), row.name) != std::end(AreaLists))
                pick = row.name.c_str();
        }
        if (pick) {
            const char *caption = GETL2S("EditObj_Warp", "Pick");
            ImGui::SetCursorPos({ValueX + 2 * (NumberWidth + 6), top + height - RowHeight});
            if (PushButton(caption, std::max(60.f, WidthOf(caption) + 16))) picked = pick, action = Action::Pick;
        }
        ImGui::SetCursorPos({WindowWidth - 54, top});
        if (PushButton("x", 24)) removed = i;
        if (ImGui::IsItemHovered(ImGuiHoveredFlags_DelayShort)) ImGui::SetTooltip("%s", GETL2S("ObjectFields", "RemoveHint"));
        ImGui::PopID();
        top += height;
    }
    if (rows.empty()) {
        ImGui::SetCursorPos({10, top});
        WapMapImGui::BitmapText(ImGui::GetWindowDrawList(), *hge, *GV->fntMyriad16, ImGui::GetCursorScreenPos(),
                                GETL2S("ObjectFields", "None"), IM_COL32(225, 225, 225, 119));
        top += RowHeight;
    }
    if (removed >= 0) rows.erase(rows.begin() + removed);
    ImGui::SetCursorPos({0, top});
    ImGui::Dummy({1, 1});
}

void State::ObjectFields::DrawAdding() {
    ImGui::PushID("adding");
    const float top = ImGui::GetCursorPosY();
    ImGui::SetCursorPosX(10);
    ImGui::SetNextItemAllowOverlap();
    ImGui::SetNextItemWidth(ValueX + 40);
    bool add = ImGui::InputTextWithHint("##name", GETL2S("ObjectFields", "NewName"), newName.data(), newName.capacity() + 1,
        ImGuiInputTextFlags_CallbackResize | ImGuiInputTextFlags_EnterReturnsTrue, Resize, &newName);
    if (BeginList("known", ValueX + 40, {ValueX + 40, 0}, {500, 320})) {
        for (const auto &each : known)
            if (!FindRow(each.name) && ImGui::Selectable(each.name.c_str())) AddRow(each.name, each.empty);
        const std::pair<const char *, const char *> others[] = {
            {"z", "Z"}, {"name", GETL2S("ObjectFields", "Name")}, {"image", GETL(Lang_Graphic)}, {"animation", GETL(Lang_Anim)},
            {"rotation", GETL2S("ObjectFields", "Rotation")}, {"scale", GETL2S("ObjectFields", "Scale")},
            {"opacity", GETL2S("ObjectFields", "Opacity")}, {"flipX", GETL(Lang_Mirror)}, {"flipY", GETL(Lang_Invert)},
            {"hidden", GETL(Lang_NoDraw)}
        };
        ImGui::Separator();
        for (const auto &[key, caption] : others)
            if (!keys.contains(key) && ImGui::Selectable((std::string(caption) + "##" + key).c_str())) keys.insert(key);
        ImGui::EndPopup();
    }

    const auto match = std::find_if(known.begin(), known.end(), [&](const auto &each) { return each.name == newName; });
    const char *kinds[] = {GETL2S("ObjectFields", "KindNumber"), GETL2S("ObjectFields", "KindText"), GETL2S("ObjectFields", "KindSwitch"),
                           GETL2S("ObjectFields", "KindList"), GETL2S("ObjectFields", "KindOther")};
    ImGui::SetCursorPos({ValueX + 58, top});
    ImGui::BeginDisabled(match != known.end());
    ImGui::SetNextItemWidth(130);
    const int kind = match != known.end() ? static_cast<int>(GetKind(match->empty)) : newKind;
    if (WapMapImGui::BeginCombo(*hge, GV->hGfxInterface->sprDropDownBarArrow, "##kind", kinds[kind])) {
        for (int i = 0; i < 5; ++i) if (ImGui::Selectable(kinds[i], i == newKind)) newKind = i;
        ImGui::EndCombo();
    }
    ImGui::EndDisabled();
    ImGui::SetCursorPos({ValueX + 196, top});
    const bool possible = !newName.empty() && !FindRow(newName);
    ImGui::BeginDisabled(!possible);
    if (PushButton(GETL(Lang_Add), WindowWidth - ValueX - 206)) add = true;
    ImGui::EndDisabled();
    if (add && possible) {
        const Json empty[] = {0, "", false, Json::array({0}), Json::object()};
        AddRow(newName, match != known.end() ? match->empty : empty[newKind]);
        newName.clear();
    }
    ImGui::PopID();
}

void State::ObjectFields::Draw(bool interactive) {
    const auto title = std::string(GETL(Lang_ObjectProperties)) + (interactive ? "###WapMapObjectFields" : "###WapMapObjectFieldsBackdrop");
    if (interactive && !ImGui::IsPopupOpen(title.c_str())) ImGui::OpenPopup(title.c_str());
    const auto *viewport = ImGui::GetMainViewport();
    const float title_ = ImGui::GetFrameHeight();
    const float mostHeight = std::max(120.f, viewport->WorkSize.y - 160);
    const float list = std::min(listHeight, mostHeight);
    const float height = title_ + 6 + list + 8 + 26 + 10 + 33 + 10;
    if (!interactive) ImGui::SetNextWindowPos({windowX, windowY}, ImGuiCond_Always);
    else if (!positioned) {
        const auto *map = GV->editState->MDI->GetDialogViewport();
        ImGui::SetNextWindowPos((map ? map : viewport)->GetCenter(), ImGuiCond_Appearing, {0.5f, 0.5f});
    }
    ImGui::SetNextWindowSize({WindowWidth, height}, ImGuiCond_Always);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, {0, 0});
    ImGui::PushStyleColor(ImGuiCol_ModalWindowDimBg, IM_COL32(0, 0, 0, 90));
    const auto flags = ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse;
    bool open = true;
    const bool shown = interactive ? ImGui::BeginPopupModal(title.c_str(), &open, flags) :
        ImGui::Begin(title.c_str(), nullptr, flags | ImGuiWindowFlags_NoDocking | ImGuiWindowFlags_NoInputs |
            ImGuiWindowFlags_NoFocusOnAppearing | ImGuiWindowFlags_NoBringToFrontOnFocus);
    ImGui::PopStyleColor();
    ImGui::PopStyleVar();
    if (!shown) {
        if (interactive && !open) action = Action::Cancel;
        if (!interactive) ImGui::End();
        return;
    }
    WapMapImGui::KeepWindowOnScreen();
    if (interactive) windowX = ImGui::GetWindowPos().x, windowY = ImGui::GetWindowPos().y;
    ImGui::BeginDisabled(!interactive || action != Action::None);
    WapMapImGui::WindowChrome(*hge, *GV->fntMyriad16, GV->sprTabCloseButton, GETL(Lang_ObjectProperties));
    ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, {4.f, std::max(0.f, (20.f - GV->fntMyriad16->GetHeight()) / 2.f)});

    valid = true;
    ImGui::SetCursorPos({0, title_ + 6});
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, {0, 0});
    if (ImGui::BeginChild("fields", {WindowWidth - 2, list}, ImGuiChildFlags_NavFlattened)) {
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, {8, 8});
        DrawKeys();
        const auto line = ImGui::GetCursorScreenPos();
        ImGui::GetWindowDrawList()->AddLine({line.x - 10, line.y + 2}, {line.x + WindowWidth - 12, line.y + 2}, IM_COL32(31, 31, 31, 255));
        ImGui::SetCursorPosY(ImGui::GetCursorPosY() + 10);
        DrawRows();
        listHeight = ImGui::GetCursorPosY();
        if (std::exchange(scrollDown, false)) ImGui::SetScrollHereY(1);
        ImGui::PopStyleVar();
    }
    ImGui::EndChild();
    ImGui::PopStyleVar();

    ImGui::SetCursorPos({0, title_ + 6 + list + 8});
    DrawAdding();
    ImGui::SetCursorPos({WindowWidth - 220, height - 43});
    ImGui::BeginDisabled(!valid);
    if (PushButton(GETL(Lang_Save), 100, 33)) action = Action::Save;
    ImGui::EndDisabled();
    ImGui::SetCursorPos({WindowWidth - 110, height - 43});
    if (PushButton(GETL(Lang_Cancel), 100, 33)) action = Action::Cancel;

    if (interactive && (!open || (!busy && ImGui::IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows) &&
                                  ImGui::IsKeyPressed(ImGuiKey_Escape)))) action = Action::Cancel;
    busy = ImGui::IsAnyItemActive() || ImGui::IsPopupOpen("", ImGuiPopupFlags_AnyPopupId);
    if (interactive && (action == Action::Cancel || action == Action::Pick)) ImGui::CloseCurrentPopup();
    ImGui::PopStyleVar();
    ImGui::EndDisabled();
    if (interactive) ImGui::EndPopup(); else ImGui::End();
}
#endif
