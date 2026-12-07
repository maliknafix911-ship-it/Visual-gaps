#pragma once

#include <Geode/Geode.hpp>
#include <vector>
#include <cstddef>

using namespace geode::prelude;

struct ScannedObject {
    int objectID = 0;
    CCRect rect;
    GameObject* source = nullptr; // borrowed from the active level object array
    bool isLethal = false;
};

class CollisionScanner {
public:
    void scan(GJBaseGameLayer* layer, CCRect const& area);
    void clear();

    std::vector<ScannedObject> const& getObjects() const;
    std::vector<ScannedObject> getHazards() const;

    std::vector<CCRect> getDangerRegions(float padding = 24.f) const;

    // Hitzones-style point-player projection using the real player OBB,
    // object OBBs, and Geometry Dash circle collision settings.
    std::vector<std::vector<CCPoint>> getDangerPolygons(
        PlayerObject* player,
        bool fixRadiusCollision,
        float extraPadding = 0.f
    ) const;

    std::vector<CCRect> getHazardFreeCells(
        CCRect const& area,
        float padding = 12.f,
        float cellSize = 16.f
    ) const;

    std::size_t getObjectCount() const;
    std::size_t getHazardCount() const;

private:
    std::vector<ScannedObject> m_objects;

    bool isHazardID(int objectID) const;
};
