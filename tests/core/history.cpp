// Tests of undo and redo. Whatever was done to a map, undoing it has to give the same file, byte for byte.
// Maps given in arguments are only read; without them it works on a small map made here.
#include "cHistory.h"

#include <cstdio>
#include <fstream>
#include <memory>
#include <random>
#include <set>
#include <sstream>

static int failures = 0;

#define CHECK(cond) \
    do { if (!(cond)) { printf("%s:%d: failed: %s\n", __FILE__, __LINE__, #cond); ++failures; } } while (0)

static std::string Compile(WWD::Parser &map) {
    std::stringstream data(std::ios::binary | std::ios::in | std::ios::out);
    map.CompileToStream(&data);
    return data.str();
}

// Keeps user data of objects the way the editor does, to find objects that were lost or left without it.
struct TestHost : WWD::History::Host {
    WWD::Parser *map;
    std::set<WWD::Object *> known;
    std::string extra;

    explicit TestHost(WWD::Parser *map) : map(map) { Collect(); }

    void Collect() {
        known.clear();
        for (int p = 0; p < map->GetPlanesCount(); ++p)
            for (int i = 0; i < map->GetPlane(p)->GetObjectsCount(); ++i)
                known.insert(map->GetPlane(p)->GetObjectByIterator(i));
    }

    void CheckKnown() {
        const auto before = known;
        Collect();
        CHECK(before == known);
    }

    void ObjectInserted(WWD::Object *obj, WWD::Plane *plane, int index) override {
        CHECK(plane->GetObjectByIterator(index) == obj);
        CHECK(known.insert(obj).second);
    }

    void ObjectRemoving(WWD::Object *obj, WWD::Plane *plane, int index) override {
        CHECK(plane->GetObjectByIterator(index) == obj);
        CHECK(known.erase(obj) == 1);
    }

    void ObjectModified(WWD::Object *obj, WWD::Plane *) override { CHECK(known.count(obj)); }

    void PlanesReplacing() override { known.clear(); }

    void PlanesReplaced() override { Collect(); }

    std::string SaveExtra() override { return extra; }

    void LoadExtra(const std::string &data) override { extra = data; }
};

static WWD::Object *AddObject(WWD::Plane *plane, int id, int x, const char *name) {
    auto *object = new WWD::Object;
    object->SetParam(WWD::Param_ID, id);
    object->SetParam(WWD::Param_LocationX, x);
    object->SetName(name);
    plane->AddObjectAndCalcID(object);
    object->SetParam(WWD::Param_ID, id); // maps of the original games repeat IDs
    return object;
}

static std::unique_ptr<WWD::Parser> MakeMap() {
    auto map = std::make_unique<WWD::Parser>(static_cast<WWD::GAME>(1), 3, 40, 30);
    map->SetName("Test map");
    auto *plane = map->GetMainPlane();
    for (int i = 0; i < 40 * 30; ++i)
        if (i % 3 == 0) plane->GetTile(i % 40, i / 40)->SetID(i % 50);
        else if (i % 3 == 1) plane->GetTile(i % 40, i / 40)->SetFilled();
    for (int i = 0; i < 10; ++i) AddObject(plane, i % 4, i, ("Object " + std::to_string(i)).c_str());
    plane->GetObjectByIterator(3)->SetMeta(7);
    map->SetTileAttribsCount(50);
    WWD::MaskTileAttrib mask(32, 32);
    mask.setArea(2, 3, 10, 20, WWD::Attrib_Ground);
    map->SetTileAttribs(5, &mask);
    return map;
}

static void TestSteps() {
    auto map = MakeMap();
    auto *plane = map->GetMainPlane();
    TestHost host(map.get());
    WWD::History history(map.get(), &host);
    const auto original = Compile(*map);

    // nothing changed, nothing to undo
    history.Begin("Nothing");
    history.CaptureTiles(plane);
    history.CaptureObjects(plane);
    history.CaptureProperties();
    history.CapturePlanes();
    CHECK(!history.End() && !history.CanUndo());

    // The object with a repeated ID is the one that comes back, at its old place.
    history.Begin("Delete");
    history.CaptureObjects(plane);
    host.known.erase(plane->GetObjectByIterator(5));
    plane->DeleteObjectByIterator(5);
    CHECK(!history.CanUndo()); // not before it ends
    CHECK(history.End());
    const auto deleted = Compile(*map);
    CHECK(deleted != original);
    CHECK(history.Undo());
    host.CheckKnown();
    CHECK(Compile(*map) == original);
    CHECK(std::string(plane->GetObjectByIterator(5)->GetName()) == "Object 5");

    // An empty step leaves what can be redone.
    history.Begin("Nothing");
    history.CaptureObjects(plane);
    CHECK(!history.End() && history.CanRedo());
    CHECK(history.Redo() && Compile(*map) == deleted);
    CHECK(history.Undo() && Compile(*map) == original);

    // Objects stay the same ones when only their fields change, so the editor's selection stays too.
    auto *object = plane->GetObjectByIterator(3);
    object->SetUserData(&host);
    history.Begin("Modify");
    history.CaptureObjects(plane);
    object->SetName("A much longer name than before");
    object->SetMeta(1);
    CHECK(history.End() && !history.CanRedo());
    CHECK(history.Undo() && plane->GetObjectByIterator(3) == object && object->GetUserData() == &host);
    CHECK(std::string(object->GetName()) == "Object 3" && object->GetMeta()->locationListIndex == 7);
    CHECK(history.Redo() && object->GetMeta()->locationListIndex == 1 && object->GetUserData() == &host);
    CHECK(history.Undo());
    object->SetUserData(nullptr);
    CHECK(Compile(*map) == original);

    // cancelling puts everything back and keeps the step to redo
    history.BeginSession("Window");
    history.CaptureObjects(plane);
    host.known.insert(AddObject(plane, 2, 100, "New"));
    history.Begin("Inside");
    history.CaptureTiles(plane);
    plane->GetTile(1, 1)->SetInvisible();
    history.End();
    history.Cancel();
    CHECK(history.IsInSession() && !history.CanUndo() && !history.CanRedo());
    history.FinishSession(false);
    host.CheckKnown();
    CHECK(Compile(*map) == original && history.CanRedo() && !history.CanUndo());

    // planes after a change of tiles in the same step, properties and extra data
    host.extra = "before";
    history.Begin("Everything");
    history.CaptureTiles(plane);
    history.CaptureFillColor(plane);
    history.CaptureTileAttribs(5);
    plane->GetTile(0, 0)->SetID(33);
    plane->SetFillColor(12);
    map->SetTileAttribs(5, nullptr);
    history.CapturePlanes();
    history.CaptureProperties();
    history.CaptureExtra();
    plane->Resize(50, 20);
    plane->SetFlag(WWD::Flag_p_MainPlane, false);
    auto *added = new WWD::Plane(5, 6);
    added->SetZCoord(-5);
    map->AddPlane(added);
    map->SortPlanes();
    map->UpdateMainPlane();
    map->SetTileAttribsCount(60);
    map->SetName("Other");
    map->SetStartX(5);
    host.extra = "after";
    CHECK(history.End() && history.GetStepsCount() == 1);
    const auto edited = Compile(*map);
    for (int i = 0; i < 2; ++i) {
        CHECK(history.Undo() && Compile(*map) == original && host.extra == "before");
        CHECK(map->GetMainPlane() == map->GetPlane(0) && map->GetMainPlane()->GetPlaneWidth() == 40);
        host.CheckKnown();
        CHECK(history.Redo() && Compile(*map) == edited && host.extra == "after");
        CHECK(map->GetMainPlane()->GetPlaneWidth() == 5);
    }
    CHECK(history.Undo());

    // changes made without the history must not be damaged
    plane = map->GetMainPlane();
    history.Begin("Delete");
    history.CaptureObjects(plane);
    plane->DeleteObjectByIterator(0);
    history.End();
    plane->DeleteObjectByIterator(0);
    CHECK(!history.Undo() && history.GetStepsCount() == 0 && plane->GetObjectsCount() == 8);

    // the oldest steps are forgotten
    for (size_t i = 0; i < WWD::History::MaxSteps + 10; ++i) {
        history.Begin("Fill");
        history.CaptureFillColor(plane);
        plane->SetFillColor(100 + i % 2);
        history.End();
    }
    CHECK(history.GetStepsCount() == WWD::History::MaxSteps && history.GetPosition() == WWD::History::MaxSteps);
}

static bool ChangeAnything(WWD::Parser &map, WWD::History &history, std::mt19937 &random) {
    const auto below = [&random](int n) { return n > 0 ? int(random() % n) : 0; };
    auto *plane = map.GetPlane(below(map.GetPlanesCount()));
    const int width = plane->GetPlaneWidth(), height = plane->GetPlaneHeight(), count = plane->GetObjectsCount();
    history.Begin("Random");
    switch (below(9)) {
        case 0:
        case 1:
            history.CaptureTiles(plane);
            for (int i = below(300); i >= 0 && width * height; --i) {
                auto *tile = plane->GetTile(below(width), below(height));
                if (below(4) == 0) tile->SetFilled();
                else if (below(4) == 0) tile->SetInvisible();
                else tile->SetID(below(400));
            }
            break;
        case 2:
            history.CaptureObjects(plane);
            for (int i = below(20); i >= 0; --i) AddObject(plane, below(50), below(5000), "Added");
            break;
        case 3:
            history.CaptureObjects(plane);
            for (int i = below(20); i >= 0 && plane->GetObjectsCount(); --i)
                plane->DeleteObjectByIterator(below(plane->GetObjectsCount()));
            break;
        case 4:
            history.CaptureObjects(plane);
            for (int i = below(20); i >= 0 && count; --i) {
                auto *object = plane->GetObjectByIterator(below(count));
                object->SetParam(WWD::Param_LocationX, below(9999));
                object->SetLogic(below(2) ? "Changed" : "");
                object->SetHitRect(WWD::Rect(1, 2, 3, below(100)));
            }
            break;
        case 5: { // everything at once, with a change of the order
            history.CaptureObjects(plane);
            if (count < 3) break;
            auto *object = plane->GetObjectByIterator(below(count - 1));
            for (int i = 0; i < count; ++i)
                if (plane->GetObjectByIterator(i) == object) {
                    plane->DeleteObjectFromListByIterator(i);
                    break;
                }
            const int id = object->GetParam(WWD::Param_ID);
            plane->AddObjectAndCalcID(object);
            object->SetParam(WWD::Param_ID, id);
            object->SetName("Moved");
            plane->DeleteObjectByIterator(0);
            AddObject(plane, 1, 2, "Added");
            break;
        }
        case 6:
            history.CaptureProperties();
            map.SetStartX(below(10000));
            map.SetAuthor(below(2) ? "Somebody" : "Nobody");
            break;
        case 7:
            if (map.GetTileAttribsCount()) {
                const int tile = below(map.GetTileAttribsCount());
                history.CaptureTileAttribs(tile);
                WWD::SingleTileAttrib attrib(32, 32, static_cast<WWD::TILE_ATTRIB>(below(5)));
                map.SetTileAttribs(tile, &attrib);
            }
            break;
        case 8:
            history.CapturePlanes();
            if (below(3) == 0 && map.GetPlanesCount() > 1 && !plane->GetFlag(WWD::Flag_p_MainPlane)) {
                for (int i = 0; i < map.GetPlanesCount(); ++i)
                    if (map.GetPlane(i) == plane) {
                        map.DeletePlane(i);
                        break;
                    }
            } else if (below(2)) {
                plane->Resize(width + 3, height + 1, below(2), below(2));
            } else {
                auto *added = new WWD::Plane(8, 8);
                added->SetFlag(WWD::Flag_p_MainPlane, false);
                added->SetZCoord(below(100));
                map.AddPlane(added);
                map.SortPlanes();
            }
            break;
    }
    return history.End();
}

// Whether there is something to save.
static void TestSaved() {
    auto map = MakeMap();
    auto *plane = map->GetMainPlane();
    WWD::History history(map.get());
    const auto change = [&](const char *name) {
        history.Begin(name);
        history.CaptureObjects(plane);
        plane->GetObjectByIterator(0)->SetName(name);
        CHECK(!history.IsSaved());
        history.End();
    };
    CHECK(history.IsSaved());
    change("a");
    CHECK(!history.IsSaved() && history.Undo() && history.IsSaved() && history.Redo() && !history.IsSaved());
    change("a"); // the same
    CHECK(history.GetStepsCount() == 1);

    // saved in the middle
    history.MarkSaved();
    change("b");
    CHECK(!history.IsSaved() && history.Undo() && history.IsSaved());
    CHECK(history.Undo() && !history.IsSaved() && history.Redo() && history.IsSaved());

    // another change takes the place of the saved one
    CHECK(history.Undo());
    change("c");
    CHECK(history.Undo() && !history.IsSaved() && history.Redo() && !history.IsSaved());

    history.MarkSaved();
    history.Clear();
    CHECK(history.IsSaved());
    change("d");
    history.MarkChanged();
    CHECK(history.Undo() && !history.IsSaved());

    // saved with something unfinished
    history.BeginSession("e");
    history.CaptureObjects(plane);
    plane->GetObjectByIterator(0)->SetName("e");
    history.MarkSaved();
    history.FinishSession(false);
    CHECK(!history.IsSaved());

    // the oldest steps are forgotten
    history.MarkSaved();
    for (int i = 0; i < 199; ++i) change(std::to_string(i).c_str());
    while (history.Undo());
    CHECK(history.IsSaved());
    while (history.Redo());
    for (int i = 0; i < 9; ++i) change((std::to_string(i) + "x").c_str());
    while (history.Undo());
    CHECK(!history.IsSaved());
}

static void TestRandom(WWD::Parser &map, unsigned seed, int steps) {
    std::mt19937 random(seed);
    WWD::History history(&map);
    map.SetFlag(WWD::Flag_w_Compress, false); // it would take most of the time
    std::vector<std::string> states{Compile(map)};
    for (int i = 0; i < steps; ++i) {
        // go back a bit now and then, so that new steps replace the undone ones
        if (random() % 5 == 0)
            for (int back = random() % 3; back >= 0 && history.CanUndo(); --back) {
                CHECK(history.Undo());
                states.pop_back();
                CHECK(Compile(map) == states.back());
            }
        if (ChangeAnything(map, history, random)) states.push_back(Compile(map));
        else CHECK(Compile(map) == states.back());
        // steps of a really big map may not fit in the limit
        CHECK(states.size() > history.GetPosition());
        states.erase(states.begin(), states.end() - history.GetPosition() - 1);
    }
    for (size_t i = states.size() - 1; i > 0; --i) CHECK(history.Undo() && Compile(map) == states[i - 1]);
    for (size_t i = 1; i < states.size(); ++i) CHECK(history.Redo() && Compile(map) == states[i]);
    for (size_t i = states.size() - 1; i > 0; --i) CHECK(history.Undo() && Compile(map) == states[i - 1]);
    CHECK(!history.CanUndo());
}

int main(int argc, char **argv) {
    TestSteps();
    TestSaved();
    for (unsigned seed = 0; seed < 30; ++seed) TestRandom(*MakeMap(), seed, 25);
    int maps = 0;
    for (int i = 1; i < argc; ++i) {
        const int before = failures;
        try {
            std::ifstream file(argv[i], std::ios::binary);
            WWD::Parser map;
            map.LoadFromStream(&file);
            TestRandom(map, i, 8);
            ++maps;
        } catch (const WWD::Exception &e) {
            printf("%s: can't be loaded, error %d\n", argv[i], e.iErrorCode);
        }
        if (failures != before) printf("%s: failed\n", argv[i]);
    }
    printf(failures ? "%d checks failed\n" : "All history tests passed, %d maps from files\n", failures ? failures : maps);
    return failures != 0;
}
