#pragma once

#include <Geode/Geode.hpp>
#include <vector>
#include <cstddef>

using namespace geode::prelude;

struct ScannedObject {
    int objectID = 0;
    CCRect rect;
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

    // Expand each obstacle by the player's half-width/half-height.
    // This is a Minkowski sum: collision testing can then use the
    // player's center while accounting for the complete player hitbox.
    std::vector<std::vector<CCPoint>> getDangerPolygons(
        float playerHalfWidth,
        float playerHalfHeight,
        float extraPadding = 0.f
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

    bool isHazardID(int objectID) const;
};
