#include <Geode/Geode.hpp>
#include <Geode/modify/PlayLayer.hpp>
#include <vector>
#include <deque>
#include <unordered_map>
#include <cmath>
#include <algorithm>

using namespace geode::prelude;

struct LevelObjectData {
    CCRect rect;
    GameObjectType type;
    int objectID;
};

struct SimState {
    float x, y;
    float yVel;
    int gamemode; // 0 = Cube, 4 = Wave
    bool upsideDown;
    bool isGrounded;
    bool wasHolding;
    std::vector<int> parents;
    bool aliveToGoal = false;
};

struct FrameSlice {
    float x;
    float minY = 999999.f;
    float maxY = -999999.f;
    bool hasSafePath = false;
};

class $modify(FrameGapPlayLayer, PlayLayer) {
    struct Fields {
        CCDrawNode* m_gapNode = nullptr;
        std::vector<FrameSlice> m_safeSlices;
        std::deque<CCRect> m_playerTrail;
        std::unordered_map<int, std::vector<LevelObjectData>> m_spatialGrid;
    };

    void buildSpatialGrid() {
        m_fields->m_spatialGrid.clear();
        CCArrayExt<GameObject*> objects = m_objects;
        for (auto* obj : objects) {
            if (!obj) continue;
            bool isRelevant = (obj->m_objectType == GameObjectType::Hazard ||
                               obj->m_objectType == GameObjectType::Solid ||
                               obj->m_objectID == 660 || obj->m_objectID == 12 ||
                               obj->m_objectID == 11 || obj->m_objectID == 10);
            if (isRelevant) {
                CCRect r = obj->getObjectRect();
                int startChunk = static_cast<int>(std::floor(r.getMinX() / 100.0f));
                int endChunk   = static_cast<int>(std::floor(r.getMaxX() / 100.0f));

                for (int c = startChunk; c <= endChunk; ++c) {
                    m_fields->m_spatialGrid[c].push_back({ r, obj->m_objectType, obj->m_objectID });
                }
            }
        }
    }

    uint64_t makeBucketKey(const SimState& s) {
        uint64_t yBucket   = static_cast<uint64_t>(std::round(s.y * 4.0f)) & 0xFFFFF;
        uint64_t velBucket = static_cast<uint64_t>(std::round((s.yVel + 500.f) * 2.0f)) & 0xFFFF;
        uint64_t flags     = (s.gamemode & 0x7) | ((s.upsideDown ? 1 : 0) << 3) | ((s.isGrounded ? 1 : 0) << 4);
        return (yBucket << 24) | (velBucket << 8) | flags;
    }

    bool stepPhysics(SimState& s, bool holding, float dt) {
        const float xSpeed = 311.58f;
        const float gravDir = s.upsideDown ? -1.0f : 1.0f;

        s.x += xSpeed * dt;

        if (s.gamemode == 0) { // Cube
            if (holding && s.isGrounded) {
                s.yVel = 536.64f * gravDir;
                s.isGrounded = false;
            }
            s.yVel -= 2793.8f * gravDir * dt;
            s.y += s.yVel * dt;
        } else if (s.gamemode == 4) { // Wave
            float waveVel = (holding ? 311.58f : -311.58f) * gravDir;
            s.y += waveVel * dt;
            s.yVel = waveVel;
        }

        s.wasHolding = holding;

        float radius = (s.gamemode == 4) ? 5.0f : 15.0f;
        CCRect playerBox(s.x - radius, s.y - radius, radius * 2.f, radius * 2.f);

        int chunk = static_cast<int>(std::floor(s.x / 100.0f));
        for (const auto& obj : m_fields->m_spatialGrid[chunk]) {
            if (!playerBox.intersectsRect(obj.rect)) continue;

            if (obj.type == GameObjectType::Hazard) return false;
            if (obj.type == GameObjectType::Solid) {
                if (s.gamemode == 4) return false;
                if (gravDir > 0 && s.yVel <= 0 && (playerBox.getMinY() >= obj.rect.getMaxY() - 6.0f)) {
                    s.y = obj.rect.getMaxY() + radius;
                    s.yVel = 0.0f;
                    s.isGrounded = true;
                } else {
                    return false;
                }
            }
            if (obj.objectID == 660) s.gamemode = 4;
            if (obj.objectID == 12)  s.gamemode = 0;
            if (obj.objectID == 11)  s.upsideDown = true;
            if (obj.objectID == 10)  s.upsideDown = false;
        }

        if (s.y - radius <= 0.0f) {
            if (s.gamemode == 4) return false;
            s.y = radius;
            s.yVel = 0.0f;
            s.isGrounded = true;
        }

        return true;
    }

    void computeFrameGaps(int totalTicks) {
        buildSpatialGrid();
        m_fields->m_safeSlices.clear();

        const float dt = 1.0f / 240.0f;
        std::vector<std::vector<SimState>> timeline(totalTicks);

        auto* p = m_player1;
        if (!p) return;

        timeline[0].push_back({
            p->getPositionX(), p->getPositionY(), 0.0f,
            p->m_isDart ? 4 : 0, p->m_isUpsideDown, p->m_isOnGround, false, {}, false
        });

        // 1. Forward Pass
        for (int t = 0; t < totalTicks - 1; ++t) {
            std::unordered_map<uint64_t, int> bucketToIndex;
            for (size_t i = 0; i < timeline[t].size(); ++i) {
                for (bool holding : { false, true }) {
                    SimState next = timeline[t][i];
                    if (!stepPhysics(next, holding, dt)) continue;

                    uint64_t key = makeBucketKey(next);
                    auto it = bucketToIndex.find(key);
                    if (it == bucketToIndex.end()) {
                        next.parents.push_back(static_cast<int>(i));
                        int newIdx = static_cast<int>(timeline[t + 1].size());
                        timeline[t + 1].push_back(next);
                        bucketToIndex[key] = newIdx;
                    } else {
                        timeline[t + 1][it->second].parents.push_back(static_cast<int>(i));
                    }
                }
            }
            if (timeline[t + 1].empty()) break;
        }

        // 2. Backward Pass
        int endTick = totalTicks - 1;
        while (endTick > 0 && timeline[endTick].empty()) endTick--;

        for (auto& state : timeline[endTick]) state.aliveToGoal = true;

        for (int t = endTick; t > 0; --t) {
            for (const auto& state : timeline[t]) {
                if (!state.aliveToGoal) continue;
                for (int parentIdx : state.parents) {
                    timeline[t - 1][parentIdx].aliveToGoal = true;
                }
            }
        }

        // 3. Build Green Envelope Slices
        for (int t = 0; t <= endTick; ++t) {
            FrameSlice slice;
            for (const auto& s : timeline[t]) {
                if (!s.aliveToGoal) continue;
                float radius = (s.gamemode == 4) ? 5.0f : 15.0f;
                slice.x = s.x;
                slice.minY = std::min(slice.minY, s.y - radius);
                slice.maxY = std::max(slice.maxY, s.y + radius);
                slice.hasSafePath = true;
            }
            if (slice.hasSafePath) m_fields->m_safeSlices.push_back(slice);
        }
    }

    void setupHasCompleted() {
        PlayLayer::setupHasCompleted();
        computeFrameGaps(2400);
    }

    void update(float dt) {
        PlayLayer::update(dt);

        if (!m_fields->m_gapNode) {
            m_fields->m_gapNode = CCDrawNode::create();
            m_objectLayer->addChild(m_fields->m_gapNode, 999);
        }

        m_fields->m_gapNode->clear();

        // Draw Green Safe-Zone Ribbon
        for (size_t i = 0; i + 1 < m_fields->m_safeSlices.size(); ++i) {
            const auto& s1 = m_fields->m_safeSlices[i];
            const auto& s2 = m_fields->m_safeSlices[i + 1];

            CCPoint quad[4] = {
                ccp(s1.x, s1.minY),
                ccp(s1.x, s1.maxY),
                ccp(s2.x, s2.maxY),
                ccp(s2.x, s2.minY)
            };
            m_fields->m_gapNode->drawPolygon(quad, 4, ccc4f(0.45f, 0.85f, 0.45f, 0.85f), 0.f, ccc4f(0, 0, 0, 0));
            m_fields->m_gapNode->drawSegment(ccp(s1.x, s1.maxY), ccp(s2.x, s2.maxY), 1.f, ccc4f(0.15f, 0.45f, 0.15f, 1.f));
            m_fields->m_gapNode->drawSegment(ccp(s1.x, s1.minY), ccp(s2.x, s2.minY), 1.f, ccc4f(0.15f, 0.45f, 0.15f, 1.f));
        }

        // Draw Blue Player Trail & Current Hitbox
        if (m_player1) {
            CCRect pRect = m_player1->getObjectRect();
            m_fields->m_playerTrail.push_back(pRect);
            if (m_fields->m_playerTrail.size() > 150) m_fields->m_playerTrail.pop_front();

            for (size_t i = 0; i + 1 < m_fields->m_playerTrail.size(); ++i) {
                const auto& r1 = m_fields->m_playerTrail[i];
                const auto& r2 = m_fields->m_playerTrail[i + 1];
                CCPoint trailQuad[4] = {
                    ccp(r1.getMinX(), r1.getMaxY()),
                    ccp(r2.getMinX(), r2.getMaxY()),
                    ccp(r2.getMaxX(), r2.getMinY()),
                    ccp(r1.getMaxX(), r1.getMinY())
                };
                m_fields->m_gapNode->drawPolygon(trailQuad, 4, ccc4f(0.20f, 0.65f, 0.95f, 1.0f), 0.f, ccc4f(0, 0, 0, 0));
            }

            CCPoint curBox[4] = {
                ccp(pRect.getMinX(), pRect.getMinY()),
                ccp(pRect.getMinX(), pRect.getMaxY()),
                ccp(pRect.getMaxX(), pRect.getMaxY()),
                ccp(pRect.getMaxX(), pRect.getMinY())
            };
            m_fields->m_gapNode->drawPolygon(curBox, 4, ccc4f(0.35f, 0.60f, 0.90f, 0.85f), 1.5f, ccc4f(0.9f, 0.15f, 0.15f, 1.f));
        }
    }

    void resetLevel() {
        PlayLayer::resetLevel();
        m_fields->m_playerTrail.clear();
    }
};
