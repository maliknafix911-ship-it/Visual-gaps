
#include <Geode/Geode.hpp>
#include <Geode/modify/PlayLayer.hpp>
#include <Geode/modify/GJBaseGameLayer.hpp>

#include "MacroRecorder.hpp"
#include "MacroPlayer.hpp"
#include "GapAnalyzer.hpp"
#include "Projection.hpp"
#include "CollisionScanner.hpp"
#include "PhysicsState.hpp"
#include "ReachabilityEngine.hpp"

#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

using namespace geode::prelude;

static bool g_macroInjecting = false;

static size_t g_verificationIndex = 0;
static size_t g_verifiedSnapshots = 0;
static size_t g_mismatchedSnapshots = 0;

static float g_maxPositionError = 0.f;
static float g_maxVelocityError = 0.f;
static float g_maxRotationError = 0.f;

static bool g_verificationStarted = false;

static void resetVerification() {
    g_verificationIndex = 0;
    g_verifiedSnapshots = 0;
    g_mismatchedSnapshots = 0;
    g_maxPositionError = 0.f;
    g_maxVelocityError = 0.f;
    g_maxRotationError = 0.f;
    g_verificationStarted = false;
}

static void verifySnapshot(uint64_t tick, PlayerObject* player) {
    if (!player)
        return;

    auto const& snapshots = getMacroPlayer().getData().snapshots;

    while (g_verificationIndex < snapshots.size()) {
        auto const& expected = snapshots[g_verificationIndex];

        if (expected.tick > tick)
            break;

        if (expected.tick < tick) {
            ++g_mismatchedSnapshots;
            ++g_verificationIndex;
            continue;
        }

        auto position = player->getPosition();

        // A perturbed replay is considered recovered only when its live
        // position, vertical velocity and rotation converge on a later
        // point of the recorded baseline route (not merely because it is alive).
        auto& gapAnalyzer = getGapAnalyzer();
        if (gapAnalyzer.isAttemptActive() &&
            tick > gapAnalyzer.getCurrentClickTick() + 6) {
            for (auto const& routePoint : snapshots) {
                if (routePoint.tick <= gapAnalyzer.getCurrentClickTick() + 6)
                    continue;
                float rx = position.x - routePoint.x;
                float ry = position.y - routePoint.y;
                float routePositionError = std::sqrt(rx * rx + ry * ry);
                float routeVelocityError =
                    std::fabs(player->m_yVelocity - routePoint.yVelocity);
                float routeRotationError =
                    std::fabs(player->getRotation() - routePoint.rotation);
                if (routePositionError <= 2.0f &&
                    routeVelocityError <= 5.0f &&
                    routeRotationError <= 5.0f) {
                    gapAnalyzer.markRouteRecovered();
                    break;
                }
            }
        }

        float dx = position.x - expected.x;
        float dy = position.y - expected.y;

        float positionError = std::sqrt(dx * dx + dy * dy);
        float velocityError =
            std::fabs(player->m_yVelocity - expected.yVelocity);
        float rotationError =
            std::fabs(player->getRotation() - expected.rotation);

        g_maxPositionError =
            std::max(g_maxPositionError, positionError);

        g_maxVelocityError =
            std::max(g_maxVelocityError, velocityError);

        g_maxRotationError =
            std::max(g_maxRotationError, rotationError);

        ++g_verifiedSnapshots;

        if (
            positionError > 0.5f ||
            velocityError > 0.5f ||
            rotationError > 1.f
        ) {
            ++g_mismatchedSnapshots;
        }

        ++g_verificationIndex;
    }
}

static void showAttemptResult(GapResult result) {
    auto& analyzer = getGapAnalyzer();

    std::string message;

    if (result == GapResult::Safe)
        message = "Playback completed successfully.";
    else if (result == GapResult::Lethal)
        message = "Playback ended in death.";
    else
        message = "Playback ended without a verified result.";

    message += "\n\nAttempts: " +
        std::to_string(analyzer.getSampleCount());

    message += " | Safe: " +
        std::to_string(analyzer.getSafeSamples().size());

    message += " | Lethal: " +
        std::to_string(analyzer.getLethalSamples().size());

    message += "\n\n--- Verification ---";

    message += "\nSnapshots: " +
        std::to_string(g_verifiedSnapshots);

    message += " | Mismatches: " +
        std::to_string(g_mismatchedSnapshots);

    message += "\nMax errors (position / velocity / rotation):";

    message += "\n" + std::to_string(g_maxPositionError);
    message += " / " + std::to_string(g_maxVelocityError);
    message += " / " + std::to_string(g_maxRotationError);

    FLAlertLayer::create(
        "Visual Gaps",
        message.c_str(),
        "OK"
    )->show();
}

static void finishPlaybackAttempt(bool survived, bool completed) {
    auto& analyzer = getGapAnalyzer();

    if (!analyzer.isAttemptActive())
        return;

    GapResult result = analyzer.finishAttempt(survived, completed);

    showAttemptResult(result);
}

// ============================================================
// Macro recording and playback
// ============================================================

class $modify(VisualGapsBaseLayer, GJBaseGameLayer) {
    void handleButton(bool down, int button, bool isPlayer1) {
        GJBaseGameLayer::handleButton(down, button, isPlayer1);

        if (
            isPlayer1 &&
            !g_macroInjecting &&
            getMacroRecorder().isRecording()
        ) {
            getMacroRecorder().recordInput(
                getMacroTick(),
                button,
                down
            );
        }
    }

    void processCommands(float dt, bool isHalfTick, bool isLastTick) {
        auto& recorder = getMacroRecorder();
        auto& player = getMacroPlayer();
        auto& analyzer = getGapAnalyzer();

        bool recording = recorder.isRecording();
        bool playbackWasActive = player.isPlaying();

        if (playbackWasActive) {
            if (
                getMacroTick() == 0 &&
                player.getConsumedInputCount() == 0 &&
                !g_verificationStarted
            ) {
                resetVerification();
                g_verificationStarted = true;
            }

            auto inputs = player.consumeInputsAtTick(getMacroTick());

            g_macroInjecting = true;

            for (auto const& input : inputs) {
                if (
                    input.pressed &&
                    analyzer.isAttemptActive() &&
                    m_player1
                ) {
                    auto pos = m_player1->getPosition();

                    analyzer.noteClick(
                        getMacroTick(),
                        pos.x,
                        pos.y
                    );
                }

                GJBaseGameLayer::handleButton(
                    input.pressed,
                    input.button,
                    true
                );
            }

            g_macroInjecting = false;
        }

        GJBaseGameLayer::processCommands(
            dt,
            isHalfTick,
            isLastTick
        );

        if (dt > 0.f) {
            if (recording || playbackWasActive)
                advanceMacroTick(isHalfTick ? 1 : 2);

            if (recording)
                recorder.recordSnapshot(getMacroTick(), m_player1);

            if (playbackWasActive)
                verifySnapshot(getMacroTick(), m_player1);
        }
    }
};

// ============================================================
// Visual Gaps rendering
// ============================================================

class $modify(VisualGapsPlayLayer, PlayLayer) {
    struct Fields {
        Projection projection;
        CollisionScanner scanner;
        ReachabilityEngine reachability;
        ReachabilityEngine reachability2;
        std::vector<CCRect> hitboxHistory;
        VisualGapsPlayerState player1State;
        VisualGapsPlayerState player2State;
    };

    static constexpr std::size_t MAX_TRAIL_SAMPLES = 30;

    bool init(
        GJGameLevel* level,
        bool useReplay,
        bool dontCreateObjects
    ) {
        if (!PlayLayer::init(level, useReplay, dontCreateObjects))
            return false;

        if (!m_fields->projection.init(this))
            log::error("Visual Gaps: projection initialization failed");

        return true;
    }

    void resetLevel() {
        auto& player = getMacroPlayer();

        bool restartMacro = player.isPlaying();

        PlayLayer::resetLevel();

        m_fields->scanner.clear();
        m_fields->reachability.clear();
        m_fields->reachability2.clear();
        m_fields->hitboxHistory.clear();
        m_fields->projection.clear();

        if (restartMacro) {
            resetMacroTick();
            player.restart();
            resetVerification();

            auto& analyzer = getGapAnalyzer();

            analyzer.cancelAttempt();
            analyzer.beginAttempt();
        }
    }

    void destroyPlayer(PlayerObject* player, GameObject* object) {
        bool trackedAttempt =
            player == m_player1 &&
            getGapAnalyzer().isAttemptActive();

        PlayLayer::destroyPlayer(player, object);

        if (trackedAttempt)
            finishPlaybackAttempt(false, false);
    }

    void levelComplete() {
        bool trackedAttempt =
            getGapAnalyzer().isAttemptActive();

        PlayLayer::levelComplete();

        if (trackedAttempt)
            finishPlaybackAttempt(true, true);
    }

    CCPoint objectPointToPlayLayer(CCPoint point) {
        if (!m_objectLayer)
            return point;

        CCPoint world =
            m_objectLayer->convertToWorldSpace(point);

        return this->convertToNodeSpace(world);
    }

    // Get the player's collision rectangle and convert it
    // from object-layer coordinates into PlayLayer coordinates.
    bool getPlayerProjectionRect(CCRect& result) {
        if (
            !m_player1 ||
            m_player1->m_isDead ||
            !m_objectLayer
        ) {
            return false;
        }

        CCRect objectRect = m_player1->getObjectRect();

        if (
            objectRect.size.width <= 0.f ||
            objectRect.size.height <= 0.f
        ) {
            return false;
        }

        CCPoint corners[4] = {
            ccp(objectRect.getMinX(), objectRect.getMinY()),
            ccp(objectRect.getMinX(), objectRect.getMaxY()),
            ccp(objectRect.getMaxX(), objectRect.getMaxY()),
            ccp(objectRect.getMaxX(), objectRect.getMinY())
        };

        float minX = 999999.f;
        float minY = 999999.f;
        float maxX = -999999.f;
        float maxY = -999999.f;

        for (int i = 0; i < 4; ++i) {
            CCPoint world =
                m_objectLayer->convertToWorldSpace(corners[i]);

            CCPoint local =
                this->convertToNodeSpace(world);

            minX = std::min(minX, local.x);
            minY = std::min(minY, local.y);
            maxX = std::max(maxX, local.x);
            maxY = std::max(maxY, local.y);
        }

        result = CCRect(
            minX,
            minY,
            maxX - minX,
            maxY - minY
        );

        return true;
    }

    void updateHitboxHistory() {
        CCRect currentRect;

        if (!getPlayerProjectionRect(currentRect))
            return;

        // Keep samples in object-layer coordinates. The camera moves the
        // player on screen, so storing PlayLayer/screen coordinates makes
        // the history collapse into a vertical stack.
        m_fields->hitboxHistory.push_back(m_player1->getObjectRect());

        if (
            m_fields->hitboxHistory.size() >
            MAX_TRAIL_SAMPLES
        ) {
            m_fields->hitboxHistory.erase(
                m_fields->hitboxHistory.begin()
            );
        }
    }

    void drawPlayerProjection() {
        CCRect rect;

        if (getPlayerProjectionRect(rect))
            m_fields->projection.drawPlayer(rect);
    }

    void postUpdate(float dt) {
        PlayLayer::postUpdate(dt);

        if (!m_objectLayer || !m_player1)
            return;

        CCRect playerObjectRect =
            m_player1->getObjectRect();

        float scanMinX = playerObjectRect.getMinX();
        float scanMinY = playerObjectRect.getMinY();
        float scanMaxX = playerObjectRect.getMaxX();
        float scanMaxY = playerObjectRect.getMaxY();

        // In dual mode include the second player's region in the scan window.
        if (m_player2 && !m_player2->m_isDead) {
            CCRect secondRect = m_player2->getObjectRect();
            scanMinX = std::min(scanMinX, secondRect.getMinX());
            scanMinY = std::min(scanMinY, secondRect.getMinY());
            scanMaxX = std::max(scanMaxX, secondRect.getMaxX());
            scanMaxY = std::max(scanMaxY, secondRect.getMaxY());
        }

        CCRect scanArea(
            scanMinX - 200.f,
            scanMinY - 400.f,
            (scanMaxX - scanMinX) + 1400.f,
            (scanMaxY - scanMinY) + 800.f
        );

        m_fields->scanner.scan(this, scanArea);

        if (
            m_player1->m_isDead &&
            getGapAnalyzer().isAttemptActive()
        ) {
            finishPlaybackAttempt(false, false);
        }

        m_fields->projection.clear();

        if (m_player1->m_isDead) {
            m_fields->hitboxHistory.clear();
            return;
        }

        // Capture both active player states for the upcoming multi-mode,
        // mini-size and dual-mode reachability simulator.
        m_fields->player1State =
            VisualGapsPlayerState::capture(m_player1);
        m_fields->player2State =
            VisualGapsPlayerState::capture(m_player2);

        updateHitboxHistory();

        // Short-horizon branching estimate; lethal-overlapping branches are rejected.
        m_fields->reachability.project(
            m_fields->player1State,
            playerObjectRect,
            m_fields->scanner,
            1.f / 60.f,
            12
        );

        // Convert all surviving sample hitboxes, then draw their geometric
        // union as merged scanline spans instead of overlapping cyan blocks.
        std::vector<CCRect> reachableRects;
        auto collectReachableSamples = [this, &reachableRects](std::vector<ReachableSample> const& samples) {
            for (auto const& sample : samples) {
                CCRect const& r = sample.hitbox;
                CCPoint corners[4] = {
                    objectPointToPlayLayer(ccp(r.getMinX(), r.getMinY())),
                    objectPointToPlayLayer(ccp(r.getMinX(), r.getMaxY())),
                    objectPointToPlayLayer(ccp(r.getMaxX(), r.getMaxY())),
                    objectPointToPlayLayer(ccp(r.getMaxX(), r.getMinY()))
                };
                float minX = corners[0].x, maxX = corners[0].x;
                float minY = corners[0].y, maxY = corners[0].y;
                for (int i = 1; i < 4; ++i) {
                    minX = std::min(minX, corners[i].x);
                    maxX = std::max(maxX, corners[i].x);
                    minY = std::min(minY, corners[i].y);
                    maxY = std::max(maxY, corners[i].y);
                }
                reachableRects.emplace_back(minX, minY, maxX - minX, maxY - minY);
            }
        };
        collectReachableSamples(m_fields->reachability.getSamples());

        // Project the second player independently when dual mode is active.
        // This visualizes its own survivable branches; combined dual-state
        // validation still needs a synchronized two-player simulation.
        if (m_player2 && !m_player2->m_isDead) {
            m_fields->reachability2.project(
                m_fields->player2State,
                m_player2->getObjectRect(),
                m_fields->scanner,
                1.f / 60.f,
                12
            );
            collectReachableSamples(m_fields->reachability2.getSamples());
        } else {
            m_fields->reachability2.clear();
        }

        m_fields->projection.drawSafeSamples(reachableRects);

        // Draw the historical player hitbox trail.
        std::vector<CCRect> trailInPlayLayer;
        trailInPlayLayer.reserve(m_fields->hitboxHistory.size());
        for (auto const& objectRect : m_fields->hitboxHistory) {
            CCPoint corners[4] = {
                objectPointToPlayLayer(ccp(objectRect.getMinX(), objectRect.getMinY())),
                objectPointToPlayLayer(ccp(objectRect.getMinX(), objectRect.getMaxY())),
                objectPointToPlayLayer(ccp(objectRect.getMaxX(), objectRect.getMaxY())),
                objectPointToPlayLayer(ccp(objectRect.getMaxX(), objectRect.getMinY()))
            };
            float minX = corners[0].x, maxX = corners[0].x;
            float minY = corners[0].y, maxY = corners[0].y;
            for (int i = 1; i < 4; ++i) {
                minX = std::min(minX, corners[i].x);
                maxX = std::max(maxX, corners[i].x);
                minY = std::min(minY, corners[i].y);
                maxY = std::max(maxY, corners[i].y);
            }
            trailInPlayLayer.emplace_back(
                minX, minY, maxX - minX, maxY - minY
            );
        }
        m_fields->projection.drawHitboxTrail(trailInPlayLayer);

        // Draw individual lethal shapes.
        auto dangerPolygons =
            m_fields->scanner.getDangerPolygons(0.75f);

        for (auto const& polygon : dangerPolygons) {
            std::vector<CCPoint> converted;

            converted.reserve(polygon.size());

            for (auto const& point : polygon) {
                converted.push_back(
                    objectPointToPlayLayer(point)
                );
            }

            m_fields->projection.drawLethalPolygon(converted);
        }

        // Draw the fixed player box and outline.
        drawPlayerProjection();
    }
};
