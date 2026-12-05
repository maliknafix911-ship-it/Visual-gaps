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

using namespace geode::prelude;

// Prevent playback inputs from being recorded again.
static bool g_macroInjecting = false;

// Playback verification data.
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

// Compare actual player state against recorded snapshots.
static void verifySnapshot(
    uint64_t tick,
    PlayerObject* player
) {
    if (!player)
        return;

    auto const& snapshots =
        getMacroPlayer().getData().snapshots;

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

        float positionError = std::sqrt(
            dx * dx + dy * dy
        );

        float velocityError = std::fabs(
            player->m_yVelocity - expected.yVelocity
        );

        float rotationError = std::fabs(
            player->getRotation() - expected.rotation
        );

        g_maxPositionError = std::max(
            g_maxPositionError,
            positionError
        );

        g_maxVelocityError = std::max(
            g_maxVelocityError,
            velocityError
        );

        g_maxRotationError = std::max(
            g_maxRotationError,
            rotationError
        );

        ++g_verifiedSnapshots;

        bool mismatch =
            positionError > 0.5f ||
            velocityError > 0.5f ||
            rotationError > 1.0f;

        if (mismatch)
            ++g_mismatchedSnapshots;

        ++g_verificationIndex;
    }
}

// Display compact attempt and verification results.
static void showAttemptResult(GapResult result) {
    auto& analyzer = getGapAnalyzer();

    std::size_t total = analyzer.getSampleCount();
    std::size_t safe = analyzer.getSafeSamples().size();
    std::size_t lethal = analyzer.getLethalSamples().size();

    std::string message;

    if (result == GapResult::Safe) {
        message = "Playback completed successfully.";
    }
    else if (result == GapResult::Lethal) {
        message = "Playback ended in death.";
    }
    else {
        message = "Playback ended without a verified result.";
    }

    message += "\n\nAttempts: " + std::to_string(total);
    message += " | Safe: " + std::to_string(safe);
    message += " | Lethal: " + std::to_string(lethal);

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

static void finishPlaybackAttempt(
    bool survived,
    bool completed
) {
    auto& analyzer = getGapAnalyzer();

    if (!analyzer.isAttemptActive())
        return;

    GapResult result = analyzer.finishAttempt(
        survived,
        completed
    );

    showAttemptResult(result);
}

class $modify(VisualGapsBaseLayer, GJBaseGameLayer) {

    void handleButton(
        bool down,
        int button,
        bool isPlayer1
    ) {
        GJBaseGameLayer::handleButton(
            down,
            button,
            isPlayer1
        );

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

    void processCommands(
        float dt,
        bool isHalfTick,
        bool isLastTick
    ) {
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

            auto inputs = player.consumeInputsAtTick(
                getMacroTick()
            );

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

            if (recording) {
                recorder.recordSnapshot(
                    getMacroTick(),
                    m_player1
                );
            }

            if (playbackWasActive) {
                verifySnapshot(
                    getMacroTick(),
                    m_player1
                );
            }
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
        if (!PlayLayer::init(
            level,
            useReplay,
            dontCreateObjects
        )) {
            return false;
        }

        if (!m_fields->projection.init(m_objectLayer))
            return false;

        return true;
    }

    // Restart macro playback when the level restarts.
    void resetLevel() {
        auto& player = getMacroPlayer();
        bool restartMacro = player.isPlaying();

        PlayLayer::resetLevel();

        m_fields->scanner.clear();

        if (restartMacro) {
            resetMacroTick();
            player.start();

            resetVerification();

            auto& analyzer = getGapAnalyzer();
            analyzer.cancelAttempt();
            analyzer.beginAttempt();
        }
    }

    void destroyPlayer(
        PlayerObject* player,
        GameObject* object
    ) {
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

    // Draw a fixed, non-rotating player projection in object-layer coordinates.
    void drawPlayerProjection() {
        if (
            !m_player1 ||
            m_player1->m_isDead ||
            !m_objectLayer
        ) {
            return;
        }

        CCNode* playerParent = m_player1->getParent();

        if (!playerParent)
            return;

        CCPoint pos = m_player1->getPosition();

        float width =
            m_player1->getContentSize().width *
            m_player1->getScaleX();

        float height =
            m_player1->getContentSize().height *
            m_player1->getScaleY();

        CCPoint corners[4] = {
            ccp(pos.x - width * 0.5f, pos.y - height * 0.5f),
            ccp(pos.x - width * 0.5f, pos.y + height * 0.5f),
            ccp(pos.x + width * 0.5f, pos.y + height * 0.5f),
            ccp(pos.x + width * 0.5f, pos.y - height * 0.5f)
        };

        float minX = 999999.f;
        float minY = 999999.f;
        float maxX = -999999.f;
        float maxY = -999999.f;

        for (int i = 0; i < 4; i++) {
            CCPoint world =
                playerParent->convertToWorldSpace(corners[i]);

            CCPoint local =
                m_objectLayer->convertToNodeSpace(world);

            minX = std::min(minX, local.x);
            minY = std::min(minY, local.y);
            maxX = std::max(maxX, local.x);
            maxY = std::max(maxY, local.y);
        }

        CCRect playerRect(
            minX,
            minY,
            maxX - minX,
            maxY - minY
        );

        m_fields->projection.drawPlayer(playerRect);
    }

    void postUpdate(float dt) {
        PlayLayer::postUpdate(dt);

        if (!m_objectLayer || !m_player1)
            return;

        // Scan a region around and ahead of the player.
        CCRect playerRect = m_player1->getObjectRect();

        CCRect scanArea(
            playerRect.getMinX() - 200.f,
            playerRect.getMinY() - 400.f,
            1400.f,
            800.f
        );

        m_fields->scanner.scan(this, scanArea);

        if (
            m_player1->m_isDead &&
            getGapAnalyzer().isAttemptActive()
        ) {
            finishPlaybackAttempt(false, false);
        }

        m_fields->projection.clear();
        drawPlayerProjection();
    }
};
d postUpdate(float dt) {
        PlayLayer::postUpdate(dt);

        if (!m_objectLayer || !m_player1)
            return;

        // Scan a region around and ahead of the player.
        CCRect playerRect = m_player1->getObjectRect();

        CCRect scanArea(
            playerRect.getMinX() - 200.f,
            playerRect.getMinY() - 400.f,
            1400.f,
            800.f
        );

        m_fields->scanner.scan(this, scanArea);

        if (
            m_player1->m_isDead &&
            getGapAnalyzer().isAttemptActive()
        ) {
            finishPlaybackAttempt(false, false);
        }

        m_fields->projection.clear();
        drawPlayerProjection();
    }
};

            maxY = std::max(maxY, local.y);
        }

        CCRect playerRect(
            minX,
            minY,
            maxX - minX,
            maxY - minY
        );

        m_fields->projection.drawPlayer(playerRect);
    }

    void postUpdate(float dt) {
        PlayLayer::postUpdate(dt);

        if (!m_objectLayer)
            return;

        if (
            m_player1 &&
            m_player1->m_isDead &&
            getGapAnalyzer().isAttemptActive()
        ) {
            finishPlaybackAttempt(false, false);
        }

        m_fields->projection.clear();

        drawPlayerProjection();
    }
};
