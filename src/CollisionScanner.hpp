#pragma once

#include <Geode/Geode.hpp>
#include <vector>
#include <cstddef>

using namespace geode::prelude;

struct ScannedObject {
    int objectID = 0;
    CCRect rect;
    std::vector<CCPoint> collisionPolygon;
    CCPoint circleCenter = CCPointZero;
    float collisionRadius = 0.f;
    bool usesCircle = false;
    bool usesOrientedBox = false;
    bool isLethal = false;
};

class CollisionScanner {
public:
    void scan(GJBaseGameLayer* layer, CCRect const& area);
    void clear();

    std::vector<ScannedObject> const& getObjects() const;
    std::vector<ScannedObject> getHazards() const;

    std::vector<CCRect> getDangerRegions(
        float padding = 24.f
    ) const;

    std::vector<std::vector<CCPoint>> getDangerPolygons(
        CCSize padding = CCSize(12.f, 12.f)
    ) const;

    // Approximate hazard-free cells, not verified safe ground.
    std::vector<CCRect> getHazardFreeCells(
        CCRect const& area,
        float padding = 12.f,
        float cellSize = 16.f
    ) const;

    std::size_t getObjectCount() const;
    std::size_t getHazardCount() const;

private:
    std::vector<ScannedObject> m_objects;
};
