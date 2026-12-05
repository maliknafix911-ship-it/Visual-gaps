
#include "CollisionScanner.hpp"

void CollisionScanner::scan(
    GJBaseGameLayer* layer,
    CCRect const& area
) {
    m_objects.clear();

    if (!layer)
        return;

    for (auto* object : layer->m_objects) {
        if (!object)
            continue;

        CCRect rect = object->getObjectRect();

        if (
            rect.size.width <= 0.f ||
            rect.size.height <= 0.f
        ) {
            continue;
        }

        bool overlaps =
            rect.getMaxX() >= area.getMinX() &&
            rect.getMinX() <= area.getMaxX() &&
            rect.getMaxY() >= area.getMinY() &&
            rect.getMinY() <= area.getMaxY();

        if (!overlaps)
            continue;

        ScannedObject scanned;

        scanned.objectID = object->m_objectID;
        scanned.rect = rect;

        m_objects.push_back(scanned);
    }
}

void CollisionScanner::clear() {
    m_objects.clear();
}

std::vector<ScannedObject> const&
CollisionScanner::getObjects() const {
    return m_objects;
}

std::size_t CollisionScanner::getObjectCount() const {
    return m_objects.size();
}

