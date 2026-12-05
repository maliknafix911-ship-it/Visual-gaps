
#include "CollisionScanner.hpp"

bool CollisionScanner::isHazardID(int objectID) const {
    switch (objectID) {
        case 8:
        case 39:
        case 103:
        case 177:
        case 178:
        case 179:
        case 216:
        case 217:
        case 218:
        case 392:
        case 458:
        case 9:
        case 61:
        case 135:
        case 243:
        case 244:
        case 1711:
        case 1712:
        case 1713:
        case 1714:
        case 1715:
        case 1719:
        case 1720:
        case 1721:
            return true;

        default:
            return false;
    }
}

void CollisionScanner::scan(
    GJBaseGameLayer* layer,
    CCRect const& area
) {
    m_objects.clear();

    if (!layer || !layer->m_objects)
        return;

    unsigned int count = layer->m_objects->count();

    for (unsigned int i = 0; i < count; i++) {
        auto* object = static_cast<GameObject*>(
            layer->m_objects->objectAtIndex(i)
        );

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
        scanned.isLethal = isHazardID(
            object->m_objectID
        );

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

std::vector<ScannedObject>
CollisionScanner::getHazards() const {
    std::vector<ScannedObject> hazards;

    for (auto const& object : m_objects) {
        if (object.isLethal)
            hazards.push_back(object);
    }

    return hazards;
}

std::vector<CCRect> CollisionScanner::getDangerRegions(
    float padding
) const {
    std::vector<CCRect> regions;

    // Expand each hazard rectangle.
    for (auto const& object : m_objects) {
        if (!object.isLethal)
            continue;

        CCRect rect(
            object.rect.getMinX() - padding,
            object.rect.getMinY() - padding,
            object.rect.size.width + padding * 2.f,
            object.rect.size.height + padding * 2.f
        );

        regions.push_back(rect);
    }

    // Merge overlapping or nearby regions.
    bool merged = true;

    while (merged) {
        merged = false;

        for (std::size_t i = 0; i < regions.size(); i++) {
            for (
                std::size_t j = i + 1;
                j < regions.size();
                j++
            ) {
                CCRect const& a = regions[i];
                CCRect const& b = regions[j];

                bool touching =
                    a.getMinX() <= b.getMaxX() &&
                    a.getMaxX() >= b.getMinX() &&
                    a.getMinY() <= b.getMaxY() &&
                    a.getMaxY() >= b.getMinY();

                if (!touching)
                    continue;

                float minX = std::min(
                    a.getMinX(),
                    b.getMinX()
                );

                float minY = std::min(
                    a.getMinY(),
                    b.getMinY()
                );

                float maxX = std::max(
                    a.getMaxX(),
                    b.getMaxX()
                );

                float maxY = std::max(
                    a.getMaxY(),
                    b.getMaxY()
                );

                regions[i] = CCRect(
                    minX,
                    minY,
                    maxX - minX,
                    maxY - minY
                );

                regions.erase(regions.begin() + j);

                merged = true;
                break;
            }

            if (merged)
                break;
        }
    }

    return regions;
}

std::size_t CollisionScanner::getObjectCount() const {
    return m_objects.size();
}

std::size_t CollisionScanner::getHazardCount() const {
    std::size_t count = 0;

    for (auto const& object : m_objects) {
        if (object.isLethal)
            ++count;
    }

    return count;
}
