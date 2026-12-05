
#pragma once

#include <Geode/Geode.hpp>
#include <vector>

using namespace geode::prelude;

struct ScannedObject {
    int objectID = 0;
    CCRect rect;
};

class CollisionScanner {
public:
    void scan(
        GJBaseGameLayer* layer,
        CCRect const& area
    );

    void clear();

    std::vector<ScannedObject> const& getObjects() const;

    std::size_t getObjectCount() const;

private:
    std::vector<ScannedObject> m_objects;
};


