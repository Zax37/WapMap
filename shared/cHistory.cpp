#include "cHistory.h"
#include <algorithm>
#include <cstring>
#include <unordered_map>

namespace {
    // Whether the plane or the tile with this index is already captured
    template<typename T>
    bool Contains(const std::vector<T> &captured, int index) {
        return std::any_of(captured.begin(), captured.end(), [index](const T &entry) {
            if constexpr (requires { entry.plane; }) return entry.plane == index;
            else return entry.first == index;
        });
    }

    bool SameTile(WWD::Tile a, WWD::Tile b) {
        if (a.IsInvisible() || a.IsFilled()) return a.IsInvisible() == b.IsInvisible() && a.IsFilled() == b.IsFilled();
        return a.GetID() == b.GetID() && !b.IsInvisible() && !b.IsFilled();
    }
}

WWD::History::History(Parser *parser, Host *host) : m_parser(parser), m_host(host ? host : &m_noHost) {}

WWD::History::~History() = default;

int WWD::History::FindPlane(Plane *plane) const {
    const auto &planes = m_parser->m_hPlanes;
    const auto it = std::find(planes.begin(), planes.end(), plane);
    return plane && it != planes.end() ? int(it - planes.begin()) : -1;
}

std::unique_ptr<WWD::Object> WWD::History::Copy(Object *source) {
    auto copy = std::make_unique<Object>(source);
    if (source->GetMeta()) copy->SetMeta(source->GetMeta()->locationListIndex);
    return copy;
}

std::unique_ptr<WWD::TileAttrib> WWD::History::Copy(TileAttrib *source) {
    if (source) {
        switch (source->getType()) {
            case AttribType_Single:
                return std::make_unique<SingleTileAttrib>(static_cast<SingleTileAttrib *>(source));
            case AttribType_Double:
                return std::make_unique<DoubleTileAttrib>(static_cast<DoubleTileAttrib *>(source));
            case AttribType_Mask:
                return std::make_unique<MaskTileAttrib>(static_cast<MaskTileAttrib *>(source));
        }
    }
    return nullptr;
}

WWD::History::PlanePtr WWD::History::Copy(Plane *source) {
    PlanePtr copy(new Plane(*source)); // the fields; what they point to still belongs to the source
    const int width = source->GetPlaneWidth(), height = source->GetPlaneHeight();
    copy->m_hTiles = nullptr;
    copy->rowOffsets = nullptr;
    copy->m_vObjects.clear();
    if (source->m_hTiles) {
        copy->m_hTiles = new Tile[width * height];
        std::copy_n(source->m_hTiles, width * height, copy->m_hTiles);
        copy->rowOffsets = new unsigned[height];
        std::copy_n(source->rowOffsets, height, copy->rowOffsets);
    }
    copy->m_vObjects.reserve(source->m_vObjects.size());
    for (auto *object : source->m_vObjects) copy->m_vObjects.push_back(Copy(object).release());
    return copy;
}

// Swaps the memory instead of each field, so that none is forgotten when a new one is added.
void WWD::History::SwapFields(Object &a, Object &b) {
    alignas(Object) char memory[sizeof(Object)];
    std::memcpy(memory, static_cast<void *>(&a), sizeof(Object));
    std::memcpy(static_cast<void *>(&a), static_cast<void *>(&b), sizeof(Object));
    std::memcpy(static_cast<void *>(&b), memory, sizeof(Object));
    std::swap(a.m_hUserData, b.m_hUserData);
}

bool WWD::History::Equal(Object *a, Object *b) {
    const auto *metaA = a->GetMeta(), *metaB = b->GetMeta();
    if (!metaA != !metaB || (metaA && metaA->locationListIndex != metaB->locationListIndex)) return false;
    if (a->m_hSource != b->m_hSource) return false; // properties of a *.map.json that have no field here
    return std::equal(std::begin(a->m_iParams), std::end(a->m_iParams), b->m_iParams) &&
           std::equal(std::begin(a->m_iUserValues), std::end(a->m_iUserValues), b->m_iUserValues) &&
           a->m_iFlagsAdd == b->m_iFlagsAdd && a->m_iFlagsDynamic == b->m_iFlagsDynamic &&
           a->m_iFlagsDraw == b->m_iFlagsDraw && a->m_iFlagsUser == b->m_iFlagsUser &&
           a->m_iFlagsType == b->m_iFlagsType && a->m_iFlagsHitType == b->m_iFlagsHitType &&
           a->m_rMove == b->m_rMove && a->m_rHit == b->m_rHit && a->m_rAttack == b->m_rAttack &&
           a->m_rClip == b->m_rClip && a->m_rUser[0] == b->m_rUser[0] && a->m_rUser[1] == b->m_rUser[1] &&
           !strcmp(a->m_szName, b->m_szName) && !strcmp(a->m_szLogic, b->m_szLogic) &&
           !strcmp(a->m_szImageSet, b->m_szImageSet) && !strcmp(a->m_szAnim, b->m_szAnim);
}

bool WWD::History::Equal(TileAttrib *a, TileAttrib *b) {
    if (!a || !b) return a == b;
    return a->getType() == b->getType() && !(*a != *b);
}

bool WWD::History::Equal(Plane *a, Plane *b) {
    if (std::memcmp(&a->m_Header, &b->m_Header, sizeof(PlaneHeader)) != 0 || a->m_strName != b->m_strName ||
        a->m_vImageSets != b->m_vImageSets || a->m_vObjects.size() != b->m_vObjects.size() ||
        !a->m_hTiles != !b->m_hTiles)
        return false;
    if (a->m_hTiles && !std::equal(a->m_hTiles, a->m_hTiles + a->GetPlaneWidth() * a->GetPlaneHeight(), b->m_hTiles,
                                   SameTile))
        return false;
    return std::equal(a->m_vObjects.begin(), a->m_vObjects.end(), b->m_vObjects.begin(),
                      [](Object *first, Object *second) { return Equal(first, second); });
}

bool WWD::History::Equal(const Planes &planes) const {
    return std::equal(planes.planes.begin(), planes.planes.end(), m_parser->m_hPlanes.begin(),
                      m_parser->m_hPlanes.end(),
                      [](const PlanePtr &a, Plane *b) { return Equal(a.get(), b); }) &&
           std::equal(planes.attribs.begin(), planes.attribs.end(), m_parser->m_hTileAttribs.begin(),
                      m_parser->m_hTileAttribs.end(),
                      [](const std::unique_ptr<TileAttrib> &a, TileAttrib *b) { return Equal(a.get(), b); });
}

size_t WWD::History::GetSize(const Object &object) {
    return sizeof(Object) + strlen(object.m_szName) + strlen(object.m_szLogic) + strlen(object.m_szImageSet) +
           strlen(object.m_szAnim) + 64; // about what the allocator adds
}

WWD::History::Properties WWD::History::GetProperties() const {
    Properties properties;
    properties.flags = m_parser->m_Header.m_iFlags;
    properties.startX = m_parser->GetStartX();
    properties.startY = m_parser->GetStartY();
    auto *text = properties.texts;
    for (const auto *field : {&m_parser->m_strMapName, &m_parser->m_strAuthor, &m_parser->m_strRezPath,
                              &m_parser->m_strTilesPath, &m_parser->m_strPalPath, &m_parser->m_strExePath})
        *text++ = *field;
    for (int i = 0; i < 4; ++i) {
        *text++ = m_parser->m_strImageSets[i];
        *text++ = m_parser->m_strSetsPrefixes[i];
    }
    return properties;
}

void WWD::History::SetProperties(const Properties &properties) {
    m_parser->m_Header.m_iFlags = properties.flags;
    m_parser->SetStartX(properties.startX);
    m_parser->SetStartY(properties.startY);
    const auto *text = properties.texts;
    for (auto *field : {&m_parser->m_strMapName, &m_parser->m_strAuthor, &m_parser->m_strRezPath,
                        &m_parser->m_strTilesPath, &m_parser->m_strPalPath, &m_parser->m_strExePath})
        *field = *text++;
    for (int i = 0; i < 4; ++i) {
        m_parser->m_strImageSets[i] = *text++;
        m_parser->m_strSetsPrefixes[i] = *text++;
    }
}

bool WWD::History::Step::IsEmpty() const {
    return tiles.empty() && objects.empty() && fillColors.empty() && attribs.empty() && !properties && !extra &&
           !planes;
}

size_t WWD::History::Step::GetSize() const {
    size_t size = sizeof(Step) + sizeof(Properties) + (extra ? extra->size() : 0);
    for (const auto &delta : tiles) size += delta.changes.capacity() * sizeof(TileChange);
    for (const auto &delta : objects) {
        for (const auto *list : {&delta.removed, &delta.added})
            for (const auto &placed : *list)
                size += sizeof(Placed) + (placed.object ? History::GetSize(*placed.object) : sizeof(Object));
        for (const auto &modified : delta.modified) size += sizeof(Modified) + History::GetSize(*modified.object);
    }
    const auto attribSize = [](const std::unique_ptr<TileAttrib> &attrib) {
        if (!attrib) return size_t(0);
        const size_t mask = attrib->getType() == AttribType_Mask
                            ? size_t(attrib->getWidth()) * attrib->getHeight() * sizeof(TILE_ATTRIB) : 0;
        return sizeof(DoubleTileAttrib) + mask;
    };
    for (const auto &attrib : attribs) size += attribSize(attrib.second);
    if (planes) {
        for (const auto &plane : planes->planes) {
            size += sizeof(Plane) + sizeof(Tile) * plane->GetPlaneWidth() * plane->GetPlaneHeight();
            for (const auto *object : plane->m_vObjects) size += History::GetSize(*object);
        }
        for (const auto &attrib : planes->attribs) size += attribSize(attrib);
    }
    return size;
}

void WWD::History::Begin(const char *description) {
    if (m_session) return;
    if (m_pending) End();
    m_pending = std::make_unique<Pending>();
    m_pending->description = description;
}

void WWD::History::CaptureTiles(Plane *plane) {
    const int index = FindPlane(plane);
    if (!m_pending || m_pending->planes || index < 0 || !plane->m_hTiles || Contains(m_pending->tiles, index)) return;
    m_pending->tiles.push_back({index, std::vector<Tile>(
            plane->m_hTiles, plane->m_hTiles + plane->GetPlaneWidth() * plane->GetPlaneHeight())});
}

void WWD::History::CaptureObjects(Plane *plane) {
    const int index = FindPlane(plane);
    if (!m_pending || m_pending->planes || index < 0 || Contains(m_pending->objects, index)) return;
    ObjectsBefore before{index, {}};
    before.objects.reserve(plane->m_vObjects.size());
    for (auto *object : plane->m_vObjects) before.objects.emplace_back(object, Copy(object));
    m_pending->objects.push_back(std::move(before));
}

void WWD::History::CaptureFillColor(Plane *plane) {
    const int index = FindPlane(plane);
    if (!m_pending || m_pending->planes || index < 0 || Contains(m_pending->fillColors, index)) return;
    m_pending->fillColors.emplace_back(index, plane->GetFillColor());
}

void WWD::History::CaptureTileAttribs(int tile) {
    if (!m_pending || m_pending->planes || tile < 0 || tile >= m_parser->GetTileAttribsCount() ||
        Contains(m_pending->attribs, tile))
        return;
    m_pending->attribs.emplace_back(tile, Copy(m_parser->GetTileAttribs(tile)));
}

void WWD::History::CaptureProperties() {
    if (m_pending && !m_pending->properties) m_pending->properties = std::make_unique<Properties>(GetProperties());
}

void WWD::History::CaptureExtra() {
    if (m_pending && !m_pending->extra) m_pending->extra = std::make_unique<std::string>(m_host->SaveExtra());
}

void WWD::History::CapturePlanes() {
    if (!m_pending || m_pending->planes) return;
    auto planes = std::make_unique<Planes>();
    for (auto *plane : m_parser->m_hPlanes) planes->planes.push_back(Copy(plane));
    for (auto *attrib : m_parser->m_hTileAttribs) planes->attribs.push_back(Copy(attrib));
    // What was captured before is older than the planes now, so they take it over.
    for (auto &before : m_pending->tiles)
        std::copy(before.tiles.begin(), before.tiles.end(), planes->planes[before.plane]->m_hTiles);
    for (auto &before : m_pending->objects) {
        auto &objects = planes->planes[before.plane]->m_vObjects;
        for (auto *object : objects) delete object;
        objects.clear();
        for (auto &object : before.objects) objects.push_back(object.second.release());
    }
    for (const auto &before : m_pending->fillColors)
        planes->planes[before.first]->m_Header.m_iFillColor = before.second;
    for (auto &before : m_pending->attribs) planes->attribs[before.first] = std::move(before.second);
    m_pending->tiles.clear();
    m_pending->objects.clear();
    m_pending->fillColors.clear();
    m_pending->attribs.clear();
    m_pending->planes = std::move(planes);
}

WWD::History::ObjectsDelta WWD::History::Compare(ObjectsBefore &before, Plane *plane) {
    const auto &live = plane->m_vObjects;
    ObjectsDelta delta{before.plane, int(before.objects.size()), int(live.size()), {}, {}, {}};
    std::unordered_map<Object *, int> places;
    for (int i = 0; i < int(before.objects.size()); ++i) places.emplace(before.objects[i].first, i);

    // Objects are matched by the pointer. If one was deleted and another took its address, it's just a big change of the
    // same object. The ones that changed their order are removed from one place and added to another.
    std::vector<bool> kept(before.objects.size());
    int last = -1;
    for (int i = 0; i < int(live.size()); ++i) {
        const auto place = places.find(live[i]);
        if (place == places.end() || place->second <= last) {
            delta.added.push_back({i, nullptr});
            continue;
        }
        last = place->second;
        kept[last] = true;
        auto &copy = before.objects[last].second;
        if (!Equal(copy.get(), live[i])) delta.modified.push_back({last, i, std::move(copy)});
    }
    for (int i = 0; i < int(before.objects.size()); ++i)
        if (!kept[i]) delta.removed.push_back({i, std::move(before.objects[i].second)});
    return delta;
}

std::unique_ptr<WWD::History::Step> WWD::History::TakePending() {
    const auto pending = std::move(m_pending);
    auto step = std::make_unique<Step>();
    step->description = std::move(pending->description);

    if (pending->planes && !Equal(*pending->planes)) step->planes = std::move(pending->planes);

    for (const auto &before : pending->tiles) {
        auto *plane = m_parser->GetPlane(before.plane);
        const int count = int(before.tiles.size());
        if (!plane || plane->GetPlaneWidth() * plane->GetPlaneHeight() != count) continue;
        TilesDelta delta{before.plane, count, {}};
        for (int i = 0; i < count; ++i)
            if (!SameTile(before.tiles[i], plane->m_hTiles[i])) delta.changes.push_back({i, before.tiles[i]});
        delta.changes.shrink_to_fit();
        if (!delta.changes.empty()) step->tiles.push_back(std::move(delta));
    }
    for (auto &before : pending->objects) {
        auto *plane = m_parser->GetPlane(before.plane);
        if (!plane) continue;
        auto delta = Compare(before, plane);
        if (!delta.added.empty() || !delta.removed.empty() || !delta.modified.empty())
            step->objects.push_back(std::move(delta));
    }
    for (const auto &before : pending->fillColors) {
        auto *plane = m_parser->GetPlane(before.first);
        if (plane && plane->GetFillColor() != before.second) step->fillColors.push_back(before);
    }
    for (auto &before : pending->attribs)
        if (before.first < m_parser->GetTileAttribsCount() &&
            !Equal(before.second.get(), m_parser->GetTileAttribs(before.first)))
            step->attribs.push_back(std::move(before));
    if (pending->properties && *pending->properties != GetProperties()) step->properties = std::move(pending->properties);
    if (pending->extra && *pending->extra != m_host->SaveExtra()) step->extra = std::move(pending->extra);
    return step;
}

bool WWD::History::End() {
    if (m_session || !m_pending) return false;
    if (auto *format = m_parser->GetFormat(); format && !m_pending->tiles.empty()) format->Tidy(*m_parser);
    auto step = TakePending();
    if (step->IsEmpty()) return false;

    if (m_saved > long(m_position)) m_saved = -1;
    m_steps.resize(m_position);
    m_steps.push_back(std::move(step));
    size_t size = 0, kept = 0;
    while (kept < m_steps.size() && kept < MaxSteps) {
        size += m_steps[m_steps.size() - kept - 1]->GetSize();
        if (kept && size > MaxBytes) break; // the last step can always be undone
        ++kept;
    }
    m_saved = std::max(-1L, m_saved - long(m_steps.size() - kept));
    m_steps.erase(m_steps.begin(), m_steps.end() - kept);
    m_position = m_steps.size();
    m_host->StepAdded();
    return true;
}

void WWD::History::Cancel() {
    if (m_session || !m_pending) return;
    auto step = TakePending();
    if (!step->IsEmpty() && Fits(*step, true)) Apply(*step, true);
}

void WWD::History::BeginSession(const char *description) {
    if (m_session) return;
    Begin(description);
    m_session = true;
}

void WWD::History::FinishSession(bool accepted) {
    if (!m_session) return;
    m_session = false;
    if (accepted) End();
    else Cancel();
}

void WWD::History::MarkSaved() {
    // What is being recorded got to the file too, and may be cancelled yet.
    m_saved = m_pending ? -1 : long(m_position);
}

void WWD::History::Clear() {
    m_saved = IsSaved() ? 0 : -1;
    m_steps.clear();
    m_position = 0;
    m_pending.reset();
    m_session = false;
    m_host->Cleared();
}

bool WWD::History::Fits(const Step &step, bool undo) const {
    for (const auto &delta : step.tiles) {
        auto *plane = m_parser->GetPlane(delta.plane);
        if (!plane || plane->GetPlaneWidth() * plane->GetPlaneHeight() != delta.count) return false;
    }
    for (const auto &delta : step.objects) {
        auto *plane = m_parser->GetPlane(delta.plane);
        if (!plane || plane->GetObjectsCount() != (undo ? delta.countAfter : delta.countBefore)) return false;
    }
    for (const auto &fill : step.fillColors)
        if (!m_parser->GetPlane(fill.first)) return false;
    for (const auto &attrib : step.attribs)
        if (attrib.first >= m_parser->GetTileAttribsCount()) return false;
    return true;
}

void WWD::History::Apply(ObjectsDelta &delta, bool undo) {
    auto *plane = m_parser->GetPlane(delta.plane);
    auto &objects = plane->m_vObjects;
    auto &leaving = undo ? delta.added : delta.removed;
    auto &coming = undo ? delta.removed : delta.added;

    for (auto &modified : delta.modified) {
        auto *object = objects[undo ? modified.after : modified.before];
        SwapFields(*object, *modified.object);
        m_host->ObjectModified(object, plane);
    }
    for (auto it = leaving.rbegin(); it != leaving.rend(); ++it) {
        auto *object = objects[it->index];
        m_host->ObjectRemoving(object, plane, it->index);
        object->SetUserData(nullptr);
        objects.erase(objects.begin() + it->index);
        it->object.reset(object);
    }
    for (auto &placed : coming) {
        auto *object = placed.object.release();
        objects.insert(objects.begin() + placed.index, object);
        m_host->ObjectInserted(object, plane, placed.index);
    }
    m_host->ObjectsChanged(plane, delta.plane);
}

void WWD::History::Apply(Step &step, bool undo) {
    if (step.planes) {
        m_host->PlanesReplacing();
        auto &saved = *step.planes;
        std::vector<Plane *> planes;
        for (auto &plane : saved.planes) planes.push_back(plane.release());
        std::vector<TileAttrib *> attribs;
        for (auto &attrib : saved.attribs) attribs.push_back(attrib.release());
        planes.swap(m_parser->m_hPlanes);
        attribs.swap(m_parser->m_hTileAttribs);
        saved.planes.clear();
        for (auto *plane : planes) saved.planes.emplace_back(plane);
        saved.attribs.clear();
        for (auto *attrib : attribs) saved.attribs.emplace_back(attrib);
        m_parser->UpdateMainPlane();
    }
    if (step.properties) {
        const Properties current = GetProperties();
        SetProperties(*step.properties);
        *step.properties = current;
    }
    if (step.planes) m_host->PlanesReplaced();
    for (auto &delta : step.tiles) {
        auto *plane = m_parser->GetPlane(delta.plane);
        for (auto &change : delta.changes) std::swap(plane->m_hTiles[change.index], change.tile);
        m_host->TilesChanged(plane, delta.plane);
    }
    for (auto &fill : step.fillColors) {
        auto *plane = m_parser->GetPlane(fill.first);
        std::swap(plane->m_Header.m_iFillColor, fill.second);
        m_host->TilesChanged(plane, fill.first);
    }
    for (auto &delta : step.objects) Apply(delta, undo);
    for (auto &attrib : step.attribs) {
        auto *current = m_parser->m_hTileAttribs[attrib.first];
        m_parser->m_hTileAttribs[attrib.first] = attrib.second.release();
        attrib.second.reset(current);
    }
    if (!step.attribs.empty() || step.planes) m_host->TileAttribsChanged();
    if (step.extra) {
        std::string current = m_host->SaveExtra();
        m_host->LoadExtra(*step.extra);
        *step.extra = std::move(current);
    }
    if (step.properties) m_host->PropertiesChanged();
}

bool WWD::History::Undo() {
    if (!CanUndo()) return false;
    auto &step = *m_steps[m_position - 1];
    if (!Fits(step, true)) {
        Clear();
        MarkChanged();
        return false;
    }
    Apply(step, true);
    --m_position;
    return true;
}

bool WWD::History::Redo() {
    if (!CanRedo()) return false;
    auto &step = *m_steps[m_position];
    if (!Fits(step, false)) {
        Clear();
        MarkChanged();
        return false;
    }
    Apply(step, false);
    ++m_position;
    return true;
}
