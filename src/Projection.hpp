
#pragma once

#include <Geode/Geode.hpp>
#include <vector>

using namespace geode::prelude;

class Projection {
public:
    bool init(CCNode* parent);

    void clear();

    void drawLethal(CCRect const& rect);
    void drawSafe(CCRect const& rect);
    void drawPlayer(CCRect const& rect);

    // Draw multiple detected lethal regions.
    void drawLethalRegions(
        std::vector<CCRect> const& regions
    );

    // Draw multiple safe regions.
    void drawSafeRegions(
        std::vector<CCRect> const& regions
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
};
