
#pragma once

#include <Geode/Geode.hpp>
#include <vector>

using namespace geode::prelude;

class Projection {
public:
    bool init(CCNode* parent);

    void clear();

    // Existing rectangle drawing.
    void drawLethal(CCRect const& rect);
    void drawSafe(CCRect const& rect);
    void drawPlayer(CCRect const& rect);

    // Existing region drawing.
    void drawLethalRegions(
        std::vector<CCRect> const& regions
    );

    void drawSafeRegions(
        std::vector<CCRect> const& regions
    );

    // New polygon-based hazard drawing.
    void drawLethalPolygon(
        std::vector<CCPoint> const& points
    );

    // New polygon-based safe-region drawing.
    void drawSafePolygon(
        std::vector<CCPoint> const& points
    );

private:
    CCDrawNode* m_safeNode = nullptr;
    CCDrawNode* m_hazardNode = nullptr;
    CCDrawNode* m_playerNode = nullptr;
    CCDrawNode* m_outlineNode = nullptr;

    void drawRect(
        CCDrawNode* node,
        CCRect const& rect,
        ccColor4F fill,
        ccColor4F border
    );

    // Shared polygon renderer.
    void drawPolygon(
        CCDrawNode* node,
        std::vector<CCPoint> const& points,
        ccColor4F fill,
        ccColor4F border
    );
};
