#include "CollisionScanner.hpp"
#include "HitboxGeometry.hpp"

#include <algorithm>
#include <cmath>
#include <utility>

namespace {

CCRect paddedRect(CCRect const& rect, float padding) {
    return CCRect(
        rect.getMinX() - padding,
        rect.getMinY() - padding,
        rect.size.width + padding * 2.f,
        rect.size.height + padding * 2.f
    );
}

bool overlaps(CCRect const& a, CCRect const& b) {
    return
        a.getMinX() < b.getMaxX() &&
        a.getMaxX() > b.getMinX() &&
        a.getMinY() < b.getMaxY() &&
        a.getMaxY() > b.getMinY();
}

VGOrientedBox makeAxisAlignedBox(const CCPoint& center, float halfWidth, float halfHeight) {
    VGOrientedBox box;
    box.center = center;
    box.axisX = ccp(halfWidth, 0.f);
    box.axisY = ccp(0.f, halfHeight);
    return box;
}

void addPolygon(
    std::vector<std::vector<CCPoint>>& output,
    std::vector<CCPoint> polygon
) {
    if (polygon.size() >= 3)
        output.push_back(std::move(polygon));
}

} // namespace

bool CollisionScanner::isHazardID(int id) const {
    switch (id) {
        case 8: case 103:
        case 177: case 178: case 179:
        case 216: case 217: case 218:
        case 392: case 458:
        case 88: case 89: case 98:
        case 9: case 39: case 61:
        case 243: case 244:
        case 363: case 364: case 365: case 366:
        case 367: case 368:
        case 397: case 398: case 399:
        case 421: case 422: case 446: case 447:
        case 667: case 675: case 676: case 677:
        case 720: case 768: case 989: case 991:
        case 1705: case 1706: case 1707:
        case 1708: case 1709: case 1710:
        case 1711: case 1712: case 1713: case 1714:
        case 1715: case 1716: case 1717: case 1718:
        case 1719: case 1720: case 1721: case 1722:
        case 1723: case 1724: case 1725: case 1726:
        case 1727: case 1728: case 1729: case 1730:
        case 1731: case 1732: case 1733:
        case 1734: case 1735: case 1736:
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

    for (unsigned int i = 0; i < count; ++i) {
        auto* object = static_cast<GameObject*>(
            layer->m_objects->objectAtIndex(i)
        );

        if (!object)
            continue;

        CCRect rect = object->getObjectRect();
        if (rect.size.width <= 0.f || rect.size.height <= 0.f)
            continue;
        if (!overlaps(rect, area))
            continue;

        ScannedObject scanned;
        scanned.objectID = object->m_objectID;
        scanned.rect = rect;
        scanned.source = object;
        scanned.isLethal =
            object->m_objectType == GameObjectType::Hazard ||
            isHazardID(object->m_objectID);
        m_objects.push_back(scanned);
    }
}

void CollisionScanner::clear() {
    m_objects.clear();
}

std::vector<ScannedObject> const& CollisionScanner::getObjects() const {
    return m_objects;
}

std::vector<ScannedObject> CollisionScanner::getHazards() const {
    std::vector<ScannedObject> result;
    for (auto const& object : m_objects) {
        if (object.isLethal)
            result.push_back(object);
    }
    return result;
}

std::vector<CCRect> CollisionScanner::getDangerRegions(float padding) const {
    std::vector<CCRect> result;
    for (auto const& object : m_objects) {
        if (object.isLethal)
            result.push_back(paddedRect(object.rect, padding));
    }
    return result;
}

std::vector<std::vector<CCPoint>> CollisionScanner::getDangerPolygons(
    PlayerObject* player,
    bool fixRadiusCollision,
    float extraPadding
) const {
    std::vector<std::vector<CCPoint>> result;

    if (!player)
        return result;

    CCRect playerHitbox = player->getObjectRect();
    if (playerHitbox.size.width <= 0.f || playerHitbox.size.height <= 0.f)
        return result;

    const float halfWidth = playerHitbox.size.width * 0.5f;
    const float halfHeight = playerHitbox.size.height * 0.5f;

    VGOrientedBox playerBox = makeAxisAlignedBox(
        player->getRealPosition(), halfWidth + extraPadding,
        halfHeight + extraPadding
    );

    if (auto* playerObb = player->getOrientedBox()) {
        playerBox = VGOrientedBox::fromOBB2D(*playerObb);

        // Preserve the player's orientation while adding optional clearance.
        auto expandAxis = [extraPadding](CCPoint axis) {
            float length = std::sqrt(axis.x * axis.x + axis.y * axis.y);
            if (length > 0.000001f)
                return axis + axis / length * extraPadding;
            return axis;
        };
        playerBox.axisX = expandAxis(playerBox.axisX);
        playerBox.axisY = expandAxis(playerBox.axisY);
    }

    for (auto const& scanned : m_objects) {
        if (!scanned.isLethal || !scanned.source)
            continue;

        GameObject* object = scanned.source;

        // Hitzones' oriented outer-box path: calculate the Minkowski
        // difference between the obstacle OBB and the player's OBB.
        if (object->m_shouldUseOuterOb && object->getOrientedBox()) {
            auto obstacleBox =
                VGOrientedBox::fromOBB2D(*object->getOrientedBox());
            addPolygon(result, vgMinkowskiDifference(obstacleBox, playerBox));
            continue;
        }

        // Non-circular collision objects use their actual object rectangle,
        // expanded by the player's complete collision extents.
        if (object->m_objectRadius <= 0.f) {
            CCRect expanded(
                scanned.rect.origin - CCSize(halfWidth + extraPadding,
                                             halfHeight + extraPadding),
                scanned.rect.size + CCSize(
                    2.f * (halfWidth + extraPadding),
                    2.f * (halfHeight + extraPadding)
                )
            );
            addPolygon(result, vgRectPolygon(expanded));
            continue;
        }

        CCPoint center = object->getRealPosition();

        // Respect Geometry Dash's "Fix Radius Collision" behavior.
        if (fixRadiusCollision) {
            addPolygon(result, vgCirclePolygon(
                center,
                object->m_objectRadius + halfWidth + extraPadding
            ));
            continue;
        }

        // Legacy radius collision: the player's rectangular corners are
        // tested against the circular hazard. The point-player equivalent
        // is four offset circles plus the player's center rectangle.
        const float x = halfWidth;
        const float y = halfHeight;

        addPolygon(result, vgCirclePolygon(
            center + ccp(-x, -y), object->m_objectRadius + extraPadding));
        addPolygon(result, vgCirclePolygon(
            center + ccp(-x, y), object->m_objectRadius + extraPadding));
        addPolygon(result, vgCirclePolygon(
            center + ccp(x, -y), object->m_objectRadius + extraPadding));
        addPolygon(result, vgCirclePolygon(
            center + ccp(x, y), object->m_objectRadius + extraPadding));

        CCRect centerRect(
            center - CCPoint(x + extraPadding, y + extraPadding),
            CCSize(2.f * (x + extraPadding), 2.f * (y + extraPadding))
        );
        addPolygon(result, vgRectPolygon(centerRect));
    }

    return result;
}

std::vector<CCRect> CollisionScanner::getHazardFreeCells(
    CCRect const& area,
    float padding,
    float cellSize
) const {
    std::vector<CCRect> result;

    if (cellSize < 4.f)
        cellSize = 4.f;
    if (area.size.width <= 0.f || area.size.height <= 0.f)
        return result;

    std::vector<CCRect> hazards;
    for (auto const& object : m_objects) {
        if (object.isLethal)
            hazards.push_back(paddedRect(object.rect, padding));
    }

    int columns = static_cast<int>(std::ceil(area.size.width / cellSize));
    int rows = static_cast<int>(std::ceil(area.size.height / cellSize));
    columns = std::min(columns, 160);
    rows = std::min(rows, 100);

    for (int y = 0; y < rows; ++y) {
        for (int x = 0; x < columns; ++x) {
            float left = area.getMinX() + x * cellSize;
            float bottom = area.getMinY() + y * cellSize;

            CCRect cell(
                left, bottom,
                std::min(cellSize, area.getMaxX() - left),
                std::min(cellSize, area.getMaxY() - bottom)
            );

            bool blocked = false;
            for (auto const& hazard : hazards) {
                if (overlaps(cell, hazard)) {
                    blocked = true;
                    break;
                }
            }

            if (!blocked)
                result.push_back(cell);
        }
    }

    return result;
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
