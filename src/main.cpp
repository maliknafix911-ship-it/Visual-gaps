#include <Geode/Geode.hpp>
#include <Geode/modify/PlayLayer.hpp>
#include <Geode/modify/GJBaseGameLayer.hpp>

#include "Projection.hpp"
#include "GDSimLevelBuilder.hpp"
#include "TickSimulationProjection.hpp"

#include <algorithm>
#include <cmath>
#include <vector>

using namespace geode::prelude;

// The simulator follows live player input. No input recording, replay,
// imported macro, timing sweep, or macro-derived classification remains.
static visualgaps::gdlevelgen::Simulator g_gdSimulator;
static visualgaps::gdlevelgen::LevelBuildReport g_gdBuildReport;
static visualgaps::gdlevelgen::TickSimulationProjection g_tickSimulationProjection;
static void* g_gdSimulatorState = nullptr;
static bool g_gdSimulatorHeld = false;
static unsigned int g_gdPendingSteps = 0;
static uint64_t g_gdSimulatorTicks = 0;
static float g_gdSimulatorMaxPositionError = 0.f;

static void markGDSimulatorUnsupported(char const* reason) {
    g_gdBuildReport.fullySupported = false;
    if (g_gdBuildReport.limitations.find(reason) == std::string::npos) {
        if (!g_gdBuildReport.limitations.empty())
            g_gdBuildReport.limitations += ", ";
        g_gdBuildReport.limitations += reason;
    }
}

// This hook only forwards actual player input to the physics simulator.
// It does not store or replay inputs.
class $modify(VisualGapsBaseLayer, GJBaseGameLayer) {
    void handleButton(bool down, int button, bool isPlayer1) {
        GJBaseGameLayer::handleButton(down, button, isPlayer1);
        if (!isPlayer1)
            return;

        if (button == 1)
            g_gdSimulatorHeld = down;
        else
            markGDSimulatorUnsupported("unmodeled button input");
    }

    void processCommands(float dt, bool isHalfTick, bool isLastTick) {
        GJBaseGameLayer::processCommands(dt, isHalfTick, isLastTick);

        // Match the simulator step count to the game's actual physics ticks.
        if (dt > 0.f && g_gdSimulatorState)
            g_gdPendingSteps += isHalfTick ? 1u : 2u;
    }
};

class $modify(VisualGapsPlayLayer, PlayLayer) {
    struct Fields {
        Projection projection;
        std::vector<CCRect> hitboxHistory;
        unsigned int regionRefreshCounter = 0;
    };

    // Keep a substantial portion of the current attempt visible (about 30 seconds at 60 FPS).
    static constexpr std::size_t MAX_TRAIL_SAMPLES = 1800;

    bool init(GJGameLevel* level, bool useReplay, bool dontCreateObjects) {
        if (!PlayLayer::init(level, useReplay, dontCreateObjects))
            return false;

        if (!m_fields->projection.init(this))
            log::error("Visual Gaps: projection initialization failed");

        return true;
    }

    void resetLevel() {
        PlayLayer::resetLevel();

        if (g_gdSimulatorState) {
            g_gdSimulator.freeState(g_gdSimulatorState);
            g_gdSimulatorState = nullptr;
        }

        g_gdSimulator.reset();
        g_tickSimulationProjection.clear();
        g_gdBuildReport = {};
        g_gdSimulatorHeld = false;
        g_gdPendingSteps = 0;
        g_gdSimulatorTicks = 0;
        g_gdSimulatorMaxPositionError = 0.f;

        if (visualgaps::gdlevelgen::LevelBuilder::build(
            this, m_player1, g_gdSimulator, g_gdBuildReport
        )) {
            g_gdSimulatorState = g_gdSimulator.initialState();

            if (g_gdBuildReport.fullySupported) {
                bool generated = g_tickSimulationProjection.build(
                    g_gdSimulator,
                    static_cast<double>(m_levelLength),
                    g_gdBuildReport.fullySupported,
                    12000, 900, 0.22, 60000
                );
                log::info(
                    "Visual Gaps tick simulation: generated={}, ticks={}, frontierPeak={}, safeRegions={}, lethalRegions={}, complete={}",
                    generated,
                    g_tickSimulationProjection.ticksSimulated(),
                    g_tickSimulationProjection.frontierPeak(),
                    g_tickSimulationProjection.safeRegions().size(),
                    g_tickSimulationProjection.lethalRegions().size(),
                    g_tickSimulationProjection.completed()
                );
            }

            if (!g_gdSimulatorState)
                g_gdBuildReport.fullySupported = false;

            log::info(
                "Visual Gaps gd-levelgen: {} objects, supported={}, limitations={}",
                g_gdBuildReport.objectCount,
                g_gdBuildReport.fullySupported,
                g_gdBuildReport.limitations
            );
        } else {
            log::warn(
                "Visual Gaps gd-levelgen: could not construct level simulator ({})",
                g_gdBuildReport.limitations
            );
        }

        m_fields->hitboxHistory.clear();
        m_fields->regionRefreshCounter = 0;
        m_fields->projection.clear();
    }

    CCPoint objectPointToPlayLayer(CCPoint point) {
        if (!m_objectLayer)
            return point;
        CCPoint world = m_objectLayer->convertToWorldSpace(point);
        return this->convertToNodeSpace(world);
    }

    CCRect objectRectToPlayLayer(CCRect const& rect) {
        CCPoint corners[4] = {
            objectPointToPlayLayer(ccp(rect.getMinX(), rect.getMinY())),
            objectPointToPlayLayer(ccp(rect.getMinX(), rect.getMaxY())),
            objectPointToPlayLayer(ccp(rect.getMaxX(), rect.getMaxY())),
            objectPointToPlayLayer(ccp(rect.getMaxX(), rect.getMinY()))
        };

        float minX = corners[0].x;
        float maxX = corners[0].x;
        float minY = corners[0].y;
        float maxY = corners[0].y;
        for (int i = 1; i < 4; ++i) {
            minX = std::min(minX, corners[i].x);
            maxX = std::max(maxX, corners[i].x);
            minY = std::min(minY, corners[i].y);
            maxY = std::max(maxY, corners[i].y);
        }
        return CCRect(minX, minY, maxX - minX, maxY - minY);
    }

    bool getPlayerProjectionRect(CCRect& result) {
        if (!m_player1 || m_player1->m_isDead || !m_objectLayer)
            return false;

        auto rect = m_player1->getObjectRect();
        if (rect.size.width <= 0.f || rect.size.height <= 0.f)
            return false;

        result = objectRectToPlayLayer(rect);
        return true;
    }

    void updateHitboxHistory() {
        if (!m_player1 || !m_objectLayer || m_player1->m_isDead)
            return;

        // Keep the real hitbox history in object-layer coordinates so camera
        // movement does not distort the blue trail.
        m_fields->hitboxHistory.push_back(m_player1->getObjectRect());
        if (m_fields->hitboxHistory.size() > MAX_TRAIL_SAMPLES)
            m_fields->hitboxHistory.erase(m_fields->hitboxHistory.begin());
    }

    void drawPlayerProjection() {
        CCRect rect;
        if (getPlayerProjectionRect(rect))
            m_fields->projection.drawPlayer(rect);
    }

    void postUpdate(float dt) {
        PlayLayer::postUpdate(dt);

        if (g_gdSimulatorState && g_gdPendingSteps > 0) {
            unsigned int steps = g_gdPendingSteps;
            g_gdPendingSteps = 0;

            for (unsigned int i = 0; i < steps; ++i) {
                void* next = g_gdSimulator.step(
                    g_gdSimulatorState, g_gdSimulatorHeld
                );
                if (!next) {
                    g_gdSimulator.freeState(g_gdSimulatorState);
                    g_gdSimulatorState = nullptr;
                    log::warn("Visual Gaps gd-levelgen stopped producing states");
                    break;
                }
                g_gdSimulator.freeState(g_gdSimulatorState);
                g_gdSimulatorState = next;
                ++g_gdSimulatorTicks;
            }

            if (g_gdSimulatorState && m_player1 &&
                g_gdSimulatorTicks > 0 && g_gdSimulatorTicks % 60 == 0) {
                visualgaps::gdlevelgen::StateView simulated{};
                if (g_gdSimulator.readState(g_gdSimulatorState, simulated)) {
                    auto actual = m_player1->getPosition();
                    float error = std::hypot(
                        static_cast<float>(simulated.x - actual.x),
                        static_cast<float>(simulated.y - actual.y)
                    );
                    g_gdSimulatorMaxPositionError =
                        std::max(g_gdSimulatorMaxPositionError, error);

                    if (g_gdSimulatorTicks % 240 == 0) {
                        log::info(
                            "Visual Gaps simulator check: tick={}, position error={:.3f}, max={:.3f}, supported={}",
                            g_gdSimulatorTicks, error,
                            g_gdSimulatorMaxPositionError,
                            g_gdBuildReport.fullySupported
                        );
                    }
                }
            }
        }

        if (!m_objectLayer || !m_player1)
            return;

        m_fields->projection.clearFrame();

        if (m_player1->m_isDead) {
            m_fields->hitboxHistory.clear();
            return;
        }

        updateHitboxHistory();

        // Both overlays are derived from the same tick-by-tick branch search:
        // alive states form the green corridor; collision/death states form red.
        const bool refreshRegions =
            (++m_fields->regionRefreshCounter % 3u) == 0u;
        if (refreshRegions) {
            m_fields->projection.clearRegions();

            std::vector<CCRect> safeRects;
            safeRects.reserve(g_tickSimulationProjection.safeRegions().size());
            for (auto const& rect : g_tickSimulationProjection.safeRegions())
                safeRects.push_back(objectRectToPlayLayer(rect));

            std::vector<CCRect> lethalRects;
            lethalRects.reserve(g_tickSimulationProjection.lethalRegions().size());
            for (auto const& rect : g_tickSimulationProjection.lethalRegions())
                lethalRects.push_back(objectRectToPlayLayer(rect));

            m_fields->projection.drawSafeSamples(safeRects);
            m_fields->projection.drawLethalSamples(lethalRects);
        }

        std::vector<CCRect> trail;
        trail.reserve(m_fields->hitboxHistory.size());
        for (auto const& objectRect : m_fields->hitboxHistory)
            trail.push_back(objectRectToPlayLayer(objectRect));
        m_fields->projection.drawHitboxTrail(trail);

        // Keep the fixed blue player box and historical blue hitbox trail separate.
        drawPlayerProjection();
    }
};
