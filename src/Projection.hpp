
#pragma once

#include <Geode/Geode.hpp>
#include <vector>

using namespace geode::prelude;

class Projection {
public:
    bool init(CCNode* parent);
    void clear();
    void clearFrame();
    void clearRegions();

    void drawLethal(CCRect const& rect);
    void drawSafe(CCRect const& rect);
    void drawPlayer(CCRect const& rect);

    void drawLethalRegions(std::vector<CCRect> const& regions);
    void drawSafeRegions(std::vector<CCRect> const& regions);

    void drawLethalPolygon(std::vector<CCPoint> const& points);
    void drawLethalPolygons(std::vector<std::vector<CCPoint>> const& polygons);
    void drawSafePolygon(std::vector<CCPoint> const& points);
    void drawSafeSamples(std::vector<CCRect> const& samples);
    void drawLethalSamples(std::vector<CCRect> const& samples);

    void drawHitboxTrail(std::vector<CCRect> const& history);

private:
    CCDrawNode* m_safeNode = nullptr;
    CCDrawNode* m_hazardNode = nullptr;
    CCDrawNode* m_playerNode = nullptr;
    CCDrawNode* m_outlineNode = nullptr;
    CCDrawNode* m_trailNode = nullptr;

    void drawRect(
        CCDrawNode* node,
        CCRect const& rect,
        ccColor4F fill,
        ccColor4F border
    );

    void drawPolygon(
        CCDrawNode* node,
        std::vector<CCPoint> const& points,
        ccColor4F fill,
        ccColor4F border
    );
};
