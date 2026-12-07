#include <Geode/Geode.hpp>
#include <Geode/modify/PlayLayer.hpp>
#include <Geode/modify/GJBaseGameLayer.hpp>

#include "MacroRecorder.hpp"
#include "MacroPlayer.hpp"
#include "GapAnalyzer.hpp"
#include "Projection.hpp"
#include "CollisionScanner.hpp"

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

// Tick-sampled player collision boxes, stored in object-layer coordinates.
static std::vector<CCRect> g_tickHitboxHistory;
static constexpr std::size_t MAX_TRAIL_SAMPLES = 30;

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

    FLAlertLayer::create("Visual Gaps", message.c_str(), "OK")->show();
}

static void finishPlaybackAttempt(bool survived, bool completed) {
    auto& analyzer = getGapAnalyzer();
    if (!analyzer.isAttemptActive())
        return;

    GapResult result = analyzer.finishAttempt(survived, completed);
    showAttemptResult(result);
}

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
                    analyzer.noteClick(getMacroTick(), pos.x, pos.y);
                }

                GJBaseGameLayer::handleButton(
                    input.pressed,
                    input.button,
                    true
                );
            }

            g_macroInjecting = false;
        }

        GJBaseGameLayer::processCommands(dt, isHalfTick, isLastTick);

        // Sample after the actual simulation step, not once per rendered frame.
        if (dt > 0.f && m_player1 && !m_player1->m_isDead) {
            CCRect hitbox = m_player1->getObjectRect();

            if (hitbox.size.width > 0.f && hitbox.size.height > 0.f) {
                g_tickHitboxHistory.push_back(hitbox);

                if (g_tickHitboxHistory.size() > MAX_TRAIL_SAMPLES)
                    g_tickHitboxHistory.erase(g_tickHitboxHistory.begin());
            }
        }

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

class $modify(VisualGapsPlayLayer, PlayLayer) {
    struct Fields {
        Projection projection;
        CollisionScanner scanner;
    };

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
        m_fields->projection.clear();
        g_tickHitboxHistory.clear();

        if (restartMacro) {
            resetMacroTick();
            player.start();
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
        bool trackedAttempt = getGapAnalyzer().isAttemptActive();

        PlayLayer::levelComplete();

        if (trackedAttempt)
            finishPlaybackAttempt(true, true);
    }

    bool getPlayerProjectionRect(CCRect& result) {
        if (!m_player1 || m_player1->m_isDead || !m_objectLayer)
            return false;

        CCRect objectRect = m_player1->getObjectRect();
        if (objectRect.size.width <= 0.f || objectRect.size.height <= 0.f)
            return false;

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
            CCPoint world = m_objectLayer->convertToWorldSpace(corners[i]);
            CCPoint local = this->convertToNodeSpace(world);

            minX = std::min(minX, local.x);
            minY = std::min(minY, local.y);
            maxX = std::max(maxX, local.x);
            maxY = std::max(maxY, local.y);
        }

        result = CCRect(minX, minY, maxX - minX, maxY - minY);
        return true;
    }

    std::vector<CCRect> getTrailInPlayLayerSpace() {
        std::vector<CCRect> trail;
        if (!m_objectLayer)
            return trail;

        trail.reserve(g_tickHitboxHistory.size());

        for (auto const& objectRect : g_tickHitboxHistory) {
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
                CCPoint world = m_objectLayer->convertToWorldSpace(corners[i]);
                CCPoint local = this->convertToNodeSpace(world);
                minX = std::min(minX, local.x);
                minY = std::min(minY, local.y);
                maxX = std::max(maxX, local.x);
                maxY = std::max(maxY, local.y);
            }

            trail.emplace_back(minX, minY, maxX - minX, maxY - minY);
        }

        return trail;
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

        CCRect playerObjectRect = m_player1->getObjectRect();

        CCRect scanArea(
            playerObjectRect.getMinX() - 200.f,
            playerObjectRect.getMinY() - 400.f,
            1400.f,
            800.f
        );

        m_fields->scanner.scan(this, scanArea);

        if (m_player1->m_isDead) {
            if (getGapAnalyzer().isAttemptActive())
                finishPlaybackAttempt(false, false);

            g_tickHitboxHistory.clear();
            m_fields->projection.clear();
            return;
        }

        m_fields->projection.clear();

        // Draw the actual per-simulation-step player hitbox history.
        auto trail = getTrailInPlayLayerSpace();
        m_fields->projection.drawHitboxTrail(trail);

        // Expand hazards by the current player's complete collision half-extents.
        auto hazards = m_fields->scanner.getDangerPolygons(
            playerObjectRect.size.width * 0.5f,
            playerObjectRect.size.height * 0.5f,
            2.f
        );

        for (auto const& polygon : hazards) {
            std::vector<CCPoint> converted;
            converted.reserve(polygon.size());

            for (auto const& point : polygon) {
                CCPoint world = m_objectLayer->convertToWorldSpace(point);
                converted.push_back(this->convertToNodeSpace(world));
            }

            m_fields->projection.drawLethalPolygon(converted);
        }

        drawPlayerProjection();
    }
};
