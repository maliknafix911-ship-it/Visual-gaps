#include "CollisionScanner.hpp"

#include <algorithm>
#include <cmath>
#include <utility>

namespace {
CCRect paddedRect(CCRect const& rect, float padding) {
    return CCRect(
        rect.getMinX() - padding, rect.getMinY() - padding,
        rect.size.width + padding * 2.f, rect.size.height + padding * 2.f
    );
}

bool overlaps(CCRect const& a, CCRect const& b) {
    return a.getMinX() < b.getMaxX() && a.getMaxX() > b.getMinX() &&
        a.getMinY() < b.getMaxY() && a.getMaxY() > b.getMinY();
}

std::vector<CCPoint> makeHazardPolygon(ScannedObject const& object, CCSize padding) {
    // First obtain the hazard's real collision footprint.
    std::vector<CCPoint> source;
    if (object.usesCircle && object.collisionRadius > 0.f) {
        constexpr int segments = 64;
        source.reserve(segments);
        for (int i = 0; i < segments; ++i) {
            const float angle = 6.28318530718f * static_cast<float>(i) /
                                static_cast<float>(segments);
            source.push_back(ccp(
                object.circleCenter.x + std::cos(angle) * object.collisionRadius,
                object.circleCenter.y + std::sin(angle) * object.collisionRadius
            ));
        }
    } else if (object.usesOrientedBox && object.collisionPolygon.size() == 4) {
        source = object.collisionPolygon;
    } else {
        source = {
            ccp(object.rect.getMinX(), object.rect.getMinY()),
            ccp(object.rect.getMinX(), object.rect.getMaxY()),
            ccp(object.rect.getMaxX(), object.rect.getMaxY()),
            ccp(object.rect.getMaxX(), object.rect.getMinY())
        };
    }

    // Minkowski sum: every hazard point + every corner of the player's
    // axis-aligned hitbox. The resulting polygon describes forbidden PLAYER
    // CENTRE positions, not merely the original hazard's sprite/collision box.
    std::vector<CCPoint> expanded;
    expanded.reserve(source.size() * 4);
    for (auto const& point : source) {
        expanded.push_back(ccp(point.x - padding.width, point.y - padding.height));
        expanded.push_back(ccp(point.x - padding.width, point.y + padding.height));
        expanded.push_back(ccp(point.x + padding.width, point.y - padding.height));
        expanded.push_back(ccp(point.x + padding.width, point.y + padding.height));
    }

    auto cross = [](CCPoint const& origin, CCPoint const& a, CCPoint const& b) {
        return (a.x - origin.x) * (b.y - origin.y) -
               (a.y - origin.y) * (b.x - origin.x);
    };
    std::sort(expanded.begin(), expanded.end(), [](CCPoint const& a, CCPoint const& b) {
        return a.x < b.x || (a.x == b.x && a.y < b.y);
    });

    std::vector<CCPoint> hull;
    hull.reserve(expanded.size() * 2);
    for (auto const& point : expanded) {
        while (hull.size() >= 2 &&
               cross(hull[hull.size() - 2], hull.back(), point) <= 0.f)
            hull.pop_back();
        hull.push_back(point);
    }
    const std::size_t lowerSize = hull.size();
    for (auto it = expanded.rbegin() + 1; it != expanded.rend(); ++it) {
        while (hull.size() > lowerSize &&
               cross(hull[hull.size() - 2], hull.back(), *it) <= 0.f)
            hull.pop_back();
        hull.push_back(*it);
    }
    if (hull.size() > 1) hull.pop_back();
    return hull;
}
} // namespace

void CollisionScanner::scan(GJBaseGameLayer* layer, CCRect const& area) {
    m_objects.clear();
    if (!layer) return;

    // Keep the ordinary object scan for reachability/diagnostics, but do not
    // rely on m_objects alone to discover lethal geometry. Geometry Dash
    // maintains a dedicated collision list; scan it as well so hazards that
    // are omitted/deferred in the general object array are still projected.
    std::vector<GameObject*> scannedPointers;
    auto appendObject = [&](GameObject* object, bool knownLethal) {
        if (!object) return;
        if (std::find(scannedPointers.begin(), scannedPointers.end(), object) !=
            scannedPointers.end()) {
            if (knownLethal) {
                for (auto& existing : m_objects) {
                    // The object ID is not guaranteed unique for every
                    // runtime instance, so pointer deduplication above is
                    // authoritative; this fallback only upgrades the
                    // matching instance in the current scan.
                    if (existing.objectID == object->m_objectID) {
                        existing.isLethal = true;
                        break;
                    }
                }
            }
            return;
        }

        CCRect rect = object->getObjectRect();
        if (rect.size.width <= 0.f || rect.size.height <= 0.f) return;

        // Rotated boxes and circular hazards can extend beyond the basic
        // object rectangle. A modest broad-phase margin prevents them from
        // flickering at the scan boundary; their exact footprint is built
        // below from the live circle/OBB data.
        if (!overlaps(paddedRect(rect, 64.f), area)) return;

        scannedPointers.push_back(object);
        ScannedObject scanned;
        scanned.objectID = object->m_objectID;
        scanned.rect = rect;
        scanned.isLethal = knownLethal;

        scanned.collisionRadius = object->m_objectRadius;
        if (scanned.collisionRadius > 0.f) {
            scanned.collisionRadius *= std::max(object->m_scaleX, object->m_scaleY);
            scanned.circleCenter = object->getRealPosition();
            scanned.usesCircle = true;
        } else {
            scanned.usesOrientedBox = object->m_shouldUseOuterOb;
            if (scanned.usesOrientedBox) {
                if (auto* oriented = object->getOrientedBox()) {
                    for (auto const& corner : oriented->m_corners)
                        scanned.collisionPolygon.push_back(corner);
                }
            }
        }
        m_objects.push_back(std::move(scanned));
    };

    if (layer->m_objects) {
        unsigned int count = layer->m_objects->count();
        for (unsigned int i = 0; i < count; ++i) {
            auto* object = static_cast<GameObject*>(layer->m_objects->objectAtIndex(i));
            if (!object) continue;
            const bool lethal = std::find(
                layer->m_hazardCollisionObjects.begin(),
                layer->m_hazardCollisionObjects.end(),
                object
            ) != layer->m_hazardCollisionObjects.end();
            appendObject(object, lethal);
        }
    }

    // Supplemental authoritative pass over the game's live lethal-object
    // list. This catches hazard instances not present in m_objects and
    // upgrades any already-scanned instance to lethal.
    for (auto* hazard : layer->m_hazardCollisionObjects)
        appendObject(hazard, true);
}

void CollisionScanner::clear() { m_objects.clear(); }

std::vector<ScannedObject> const& CollisionScanner::getObjects() const {
    return m_objects;
}

std::vector<ScannedObject> CollisionScanner::getHazards() const {
    std::vector<ScannedObject> result;
    for (auto const& object : m_objects)
        if (object.isLethal) result.push_back(object);
    return result;
}

std::vector<CCRect> CollisionScanner::getDangerRegions(float padding) const {
    std::vector<CCRect> result;
    for (auto const& object : m_objects) {
        if (!object.isLethal) continue;
        if (object.usesCircle) {
            const float radius = object.collisionRadius + padding;
            result.emplace_back(object.circleCenter.x - radius,
                object.circleCenter.y - radius, radius * 2.f, radius * 2.f);
        } else {
            result.push_back(paddedRect(object.rect, padding));
        }
    }
    return result;
}

std::vector<std::vector<CCPoint>>
CollisionScanner::getDangerPolygons(CCSize padding) const {
    std::vector<std::vector<CCPoint>> result;
    for (auto const& object : m_objects) {
        if (!object.isLethal) continue;
        auto polygon = makeHazardPolygon(object, padding);
        if (polygon.size() >= 3) result.push_back(std::move(polygon));
    }
    return result;
}

std::vector<CCRect> CollisionScanner::getHazardFreeCells(
    CCRect const& area, float padding, float cellSize
) const {
    std::vector<CCRect> result;
    if (cellSize < 4.f) cellSize = 4.f;
    if (area.size.width <= 0.f || area.size.height <= 0.f) return result;

    std::vector<CCRect> hazards;
    for (auto const& object : m_objects) {
        if (!object.isLethal) continue;
        if (object.usesCircle) {
            const float radius = object.collisionRadius + padding;
            hazards.emplace_back(object.circleCenter.x - radius,
                object.circleCenter.y - radius, radius * 2.f, radius * 2.f);
        } else {
            hazards.push_back(paddedRect(object.rect, padding));
        }
    }

    int columns = std::min(160, static_cast<int>(std::ceil(area.size.width / cellSize)));
    int rows = std::min(100, static_cast<int>(std::ceil(area.size.height / cellSize)));
    for (int y = 0; y < rows; ++y) {
        for (int x = 0; x < columns; ++x) {
            float left = area.getMinX() + x * cellSize;
            float bottom = area.getMinY() + y * cellSize;
            CCRect cell(left, bottom,
                std::min(cellSize, area.getMaxX() - left),
                std::min(cellSize, area.getMaxY() - bottom));
            bool blocked = false;
            for (auto const& hazard : hazards) {
                if (overlaps(cell, hazard)) { blocked = true; break; }
            }
            if (!blocked) result.push_back(cell);
        }
    }
    return result;
}

std::size_t CollisionScanner::getObjectCount() const { return m_objects.size(); }

std::size_t CollisionScanner::getHazardCount() const {
    std::size_t count = 0;
    for (auto const& object : m_objects)
        if (object.isLethal) ++count;
    return count;
}
