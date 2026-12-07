#pragma once

#include <Geode/Geode.hpp>
#include <vector>

// Geometry helpers adapted from the public Hitzones technique:
// represent the player as a point and expand obstacle geometry by the
// player's oriented collision box (Minkowski difference).
struct VGOrientedBox {
    cocos2d::CCPoint center;
    cocos2d::CCPoint axisX;
    cocos2d::CCPoint axisY;

    static VGOrientedBox fromOBB2D(const OBB2D& obb);
};

std::vector<cocos2d::CCPoint> vgMinkowskiDifference(
    const VGOrientedBox& obstacle,
    const VGOrientedBox& player
);

std::vector<cocos2d::CCPoint> vgRectPolygon(const cocos2d::CCRect& rect);
std::vector<cocos2d::CCPoint> vgCirclePolygon(
    const cocos2d::CCPoint& center,
    float radius,
    unsigned int segments = 48
);
