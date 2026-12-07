#include "HitboxGeometry.hpp"

#include <cmath>

using namespace geode::prelude;

namespace {
CCPoint safeNormalize(const CCPoint& point) {
    float length = std::sqrt(point.x * point.x + point.y * point.y);
    if (length <= 0.000001f)
        return CCPoint(0.f, 0.f);
    return point / length;
}

void addMinkowskiCorner(
    const VGOrientedBox& player,
    const CCPoint& obstacleCenter,
    const CCPoint& obstacleCornerX,
    const CCPoint& obstacleCornerY,
    std::vector<CCPoint>& output
) {
    CCPoint normal = safeNormalize(
        safeNormalize(obstacleCornerX) +
        safeNormalize(obstacleCornerY)
    );

    CCPoint unitX = player.axisX;
    CCPoint unitY = player.axisY;

    if (normal.dot(unitX) < 0.f)
        unitX = -unitX;
    if (normal.dot(unitY) < 0.f)
        unitY = -unitY;

    float dotX = std::fabs(normal.dot(safeNormalize(player.axisX)));
    float dotY = std::fabs(normal.dot(safeNormalize(player.axisY)));

    CCPoint cornerPosition =
        obstacleCenter + obstacleCornerX + obstacleCornerY;
    CCPoint normalPerpendicular = ccpPerp(normal);

    bool positiveFirst = dotX > dotY
        ? normalPerpendicular.dot(unitY) >= 0.f
        : normalPerpendicular.dot(unitX) >= 0.f;

    bool onePoint = std::fabs(dotX - dotY) < 0.0001f;
    CCPoint positivePoint = cornerPosition + unitX + unitY;

    if (onePoint || positiveFirst)
        output.push_back(positivePoint);

    if (onePoint)
        return;

    if (dotX > dotY)
        output.push_back(cornerPosition + unitX - unitY);
    else
        output.push_back(cornerPosition - unitX + unitY);

    if (!positiveFirst)
        output.push_back(positivePoint);
}
}

VGOrientedBox VGOrientedBox::fromOBB2D(const OBB2D& obb) {
    VGOrientedBox result;
    result.center = obb.m_center;
    result.axisX = (obb.m_corners[1] - obb.m_corners[0]) / 2.f;
    result.axisY = (obb.m_corners[3] - obb.m_corners[0]) / 2.f;
    return result;
}

std::vector<CCPoint> vgMinkowskiDifference(
    const VGOrientedBox& obstacle,
    const VGOrientedBox& player
) {
    std::vector<CCPoint> points;
    points.reserve(12);

    addMinkowskiCorner(player, obstacle.center,
        -obstacle.axisX, -obstacle.axisY, points);
    addMinkowskiCorner(player, obstacle.center,
        -obstacle.axisX, obstacle.axisY, points);
    addMinkowskiCorner(player, obstacle.center,
        obstacle.axisX, obstacle.axisY, points);
    addMinkowskiCorner(player, obstacle.center,
        obstacle.axisX, -obstacle.axisY, points);

    return points;
}

std::vector<CCPoint> vgRectPolygon(const CCRect& rect) {
    return {
        ccp(rect.getMinX(), rect.getMinY()),
        ccp(rect.getMinX(), rect.getMaxY()),
        ccp(rect.getMaxX(), rect.getMaxY()),
        ccp(rect.getMaxX(), rect.getMinY())
    };
}

std::vector<CCPoint> vgCirclePolygon(
    const CCPoint& center,
    float radius,
    unsigned int segments
) {
    std::vector<CCPoint> points;
    if (radius <= 0.f || segments < 3)
        return points;

    points.reserve(segments);
    constexpr float tau = 6.2831853071795864769f;

    for (unsigned int i = 0; i < segments; ++i) {
        float angle = tau * static_cast<float>(i) /
            static_cast<float>(segments);
        points.push_back(center + ccp(std::cos(angle), std::sin(angle)) * radius);
    }

    return points;
}
