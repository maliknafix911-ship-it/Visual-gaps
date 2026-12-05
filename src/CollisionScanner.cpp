
#include "CollisionScanner.hpp"

#include <algorithm>

// Identify known lethal Geometry Dash objects.
bool CollisionScanner::isHazardID(int objectID) const {
    switch (objectID) {
        // Original spikes and hazards.
        case 8:
        case 9:
        case 39:
        case 61:
        case 103:
        case 177:
        case 178:
        case 179:
        case 216:
        case 217:
        case 218:
        case 243:
        case 244:
        case 392:
        case 458:

        // Saw blades and spike blades.
        case 1705:
        case 1706:
        case 1707:
        case 1708:
        case 1709:
        case 1710:

        // Thorn and black hazards.
        case 1711:
        case 1712:
        case 1713:
        case 1714:
        case 1715:
        case 1716:
        case 1717:
        case 1718:
        case 1719:
        case 1720:
        case 1721:
        case 1722:
        case 1723:
        case 1724:
        case 1725:
        case 1726:
        case 1727:
        case 1728:
        case 1729:
        case 1730:
        case 1731:
        case 1732:
        case 1733:

        // Gear blades.
        case 1734:
        case 1735:
        case 1736:

        // Older black hazard variants.
        case 363:
        case 364:
        case 365:
        case 366:
        case 367:
        case 368:
        case 397:
        case 398:
        case 399:
        case 421:
        case 422:
        case 446:
        case 447:
        case 667:
        case 720:
        case 768:
        case 991:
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

    for (auto const& object : m_objects) {
        if (!object.isLethal)
            continue;

        CCRect rect(
            object.rect.getMinX() - padding,
            object.rect.getMinY() - padding,
            object.rect.size.width + padding * 2.f,
            object.rect.size.height + padding * 2.f
        );

        // Keep hazards separate.
        // Do not merge them into oversized bounding rectangles.
        regions.push_back(rect);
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
