#ifndef H_WWD_HISTORY
#define H_WWD_HISTORY

#include "cWWD.h"
#include <memory>
#include <string>
#include <vector>

namespace WWD {
    // Undo and redo of changes in a map. It knows only the parser, so it works the same without the editor.
    //
    // A step is recorded between Begin() and End(). Everything a step can change has to be captured before its first
    // change; what really changed is found out in End(), so capturing too much costs only time. Objects are recognized
    // by their place on the plane's list, because their IDs repeat in a lot of maps made for the original games.
    class History {
    public:
        // Lets the editor keep its own data in step with the map.
        class Host {
        public:
            virtual ~Host() = default;

            virtual void ObjectInserted(Object *obj, Plane *plane, int index) {}

            // Called before the object leaves the list. It may come back later as a different step is redone.
            virtual void ObjectRemoving(Object *obj, Plane *plane, int index) {}

            // The object is still the same one, only its fields are different.
            virtual void ObjectModified(Object *obj, Plane *plane) {}

            virtual void ObjectsChanged(Plane *plane, int planeIndex) {}

            virtual void TilesChanged(Plane *plane, int planeIndex) {} // also the fill colour

            virtual void TileAttribsChanged() {}

            virtual void PropertiesChanged() {} // also the start position

            // Every plane is about to be replaced: nothing may point to planes and their objects after this.
            virtual void PlanesReplacing() {}

            virtual void PlanesReplaced() {}

            // Data of the map kept outside of the parser, in any form
            virtual std::string SaveExtra() { return {}; }

            virtual void LoadExtra(const std::string &data) {}

            // What was undone before can't be redone anymore.
            virtual void StepAdded() {}

            // The map was changed in a way that the steps don't fit.
            virtual void Cleared() {}
        };

        static constexpr size_t MaxSteps = 200;
        static constexpr size_t MaxBytes = 128 * 1024 * 1024;

        explicit History(Parser *parser, Host *host = nullptr);

        ~History();

        History(const History &) = delete;

        History &operator=(const History &) = delete;

        // The description is a key of a translation, see the editor's History window. An unfinished step is ended first.
        void Begin(const char *description);

        void CaptureTiles(Plane *plane);

        void CaptureObjects(Plane *plane);

        void CaptureFillColor(Plane *plane);

        void CaptureTileAttribs(int tile);

        // Everything from the header of the map, including the start position
        void CaptureProperties();

        void CaptureExtra();

        // For adding, deleting, sorting and resizing planes and changing their properties. Includes all of the above
        // except for the properties and extra data.
        void CapturePlanes();

        // Without changes there is no step, and what could be redone still can be. Returns whether a step was added.
        bool End();

        // Puts back everything that was captured.
        void Cancel();

        // A step made in a window: other steps begun and ended in the meantime become its parts, and nothing can be
        // undone until it's finished.
        void BeginSession(const char *description);

        void FinishSession(bool accepted);

        bool IsRecording() const { return bool(m_pending); }

        bool IsInSession() const { return m_session; }

        bool CanUndo() const { return !m_pending && m_position > 0; }

        bool CanRedo() const { return !m_pending && m_position < m_steps.size(); }

        // They return false when there is nothing to do or the map was changed behind the history's back; it's forgotten
        // in the second case.
        bool Undo();

        bool Redo();

        void Clear();

        void DropUndone() {
            m_steps.resize(m_position);
            if (m_saved > long(m_position)) m_saved = -1;
        }

        // For telling whether there is anything to save. The map is taken for saved when the history is created.
        void MarkSaved();

        // The map was changed without recording it, so no step gives the saved state back.
        void MarkChanged() { m_saved = -1; }

        bool IsSaved() const { return !m_pending && m_saved == long(m_position); }

        // The same for a position chosen by the caller, who knows that the map is like in the file there.
        void MarkSavedAt(size_t position) { m_saved = long(position); }

        bool IsSavedAt(size_t position) const { return m_saved == long(position); }

        // Steps from the oldest one; those from GetPosition() on are undone.
        size_t GetPosition() const { return m_position; }

        size_t GetStepsCount() const { return m_steps.size(); }

        const std::string &GetDescription(size_t step) const { return m_steps[step]->description; }

    private:
        struct TileChange {
            int index;
            Tile tile;
        };

        struct TilesDelta {
            int plane, count;
            std::vector<TileChange> changes;
        };

        struct Placed {
            int index;
            std::unique_ptr<Object> object;
        };

        struct Modified {
            int before, after; // places on the list
            std::unique_ptr<Object> object;
        };

        // Objects are in "removed" when they are only in the state before the step and in "added" when only after it.
        // The pointer is empty while the object is in the map.
        struct ObjectsDelta {
            int plane, countBefore, countAfter;
            std::vector<Placed> removed, added;
            std::vector<Modified> modified;
        };

        struct Properties {
            int flags = 0, startX = 0, startY = 0;
            std::string texts[16];

            bool operator==(const Properties &) const = default;
        };

        struct PlaneDeleter {
            void operator()(Plane *plane) const { delete plane; }
        };

        using PlanePtr = std::unique_ptr<Plane, PlaneDeleter>;

        struct Planes {
            std::vector<PlanePtr> planes;
            std::vector<std::unique_ptr<TileAttrib>> attribs;
        };

        struct Step {
            std::string description;
            std::vector<TilesDelta> tiles;
            std::vector<ObjectsDelta> objects;
            std::vector<std::pair<int, int>> fillColors;
            std::vector<std::pair<int, std::unique_ptr<TileAttrib>>> attribs;
            std::unique_ptr<Properties> properties;
            std::unique_ptr<std::string> extra;
            std::unique_ptr<Planes> planes;

            bool IsEmpty() const;

            size_t GetSize() const;
        };

        struct TilesBefore {
            int plane;
            std::vector<Tile> tiles;
        };

        struct ObjectsBefore {
            int plane;
            std::vector<std::pair<Object *, std::unique_ptr<Object>>> objects;
        };

        struct Pending {
            std::string description;
            std::vector<TilesBefore> tiles;
            std::vector<ObjectsBefore> objects;
            std::vector<std::pair<int, int>> fillColors;
            std::vector<std::pair<int, std::unique_ptr<TileAttrib>>> attribs;
            std::unique_ptr<Properties> properties;
            std::unique_ptr<std::string> extra;
            std::unique_ptr<Planes> planes;
        };

        Parser *m_parser;
        Host *m_host;
        Host m_noHost;
        std::vector<std::unique_ptr<Step>> m_steps;
        size_t m_position = 0;
        long m_saved = 0; // the position with the saved state, -1 if it can't be reached
        std::unique_ptr<Pending> m_pending;
        bool m_session = false;

        int FindPlane(Plane *plane) const;

        static std::unique_ptr<Object> Copy(Object *source);

        static std::unique_ptr<TileAttrib> Copy(TileAttrib *source);

        static PlanePtr Copy(Plane *source);

        static void SwapFields(Object &a, Object &b);

        static bool Equal(Object *a, Object *b);

        static bool Equal(TileAttrib *a, TileAttrib *b);

        static bool Equal(Plane *a, Plane *b);

        static size_t GetSize(const Object &object);

        bool Equal(const Planes &planes) const;

        Properties GetProperties() const;

        void SetProperties(const Properties &properties);

        std::unique_ptr<Step> TakePending();

        static ObjectsDelta Compare(ObjectsBefore &before, Plane *plane);

        bool Fits(const Step &step, bool undo) const;

        // Exchanges what the step holds with what is in the map, so the same step works in the other direction then.
        void Apply(Step &step, bool undo);

        void Apply(ObjectsDelta &delta, bool undo);
    };
}

#endif
