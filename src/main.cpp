
#include <Geode/Geode.hpp>
#include <Geode/modify/PlayLayer.hpp>
#include <Geode/modify/GJBaseGameLayer.hpp>

#include "MacroRecorder.hpp"
#include "MacroPlayer.hpp"
#include "GapAnalyzer.hpp"

#include <cmath>
#include <string>

using namespace geode::prelude;

// Prevent injected playback inputs from being recorded again.
static bool g_macroInjecting = false;

static void showAttemptResult(
    GapResult result
) {
    auto& analyzer = getGapAnalyzer();

    std::size_t total = analyzer.getSampleCount();
    std::size_t safe = analyzer.getSafeSamples().size();
    std::size_t lethal = analyzer.getLethalSamples().size();

    std::string message;

    if (result == GapResult::Safe) {
        message = "Playback attempt completed successfully.";
    }
    else if (result == GapResult::Lethal) {
        message = "Playback attempt ended in death.";
    }
    else {
        message = "Playback attempt ended without a verified result.";
    }

    message += "\n\nRecorded attempts: " + std::to_string(total);
    message += "\nSuccessful attempts: " + std::to_string(safe);
    message += "\nLethal attempts: " + std::to_string(lethal);
    message += "\nUnverified attempts: " +
        std::to_string(total - safe - lethal);

    message +=
        "\n\nThese results describe whole macro attempts, "
        "not individual click timings.";

    FLAlertLayer::create(
        "Gap Analyzer Results",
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
            if (recording || playbackWasActive) {
                advanceMacroTick(isHalfTick ? 1 : 2);
            }

            if (recording) {
                recorder.recordSnapshot(
                    getMacroTick(),
                    m_player1
                );
            }
        }
    }
};

class $modify(VisualGapsPlayLayer, PlayLayer) {

    struct Fields {
        CCDrawNode* safeNode = nullptr;
        CCDrawNode* hazardNode = nullptr;
        CCDrawNode* playerNode = nullptr;
        CCDrawNode* outlineNode = nullptr;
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

        auto addLayer = [&](CCDrawNode*& node, int z) {
            node = CCDrawNode::create();
            node->setZOrder(z);
            m_objectLayer->addChild(node);
        };

        addLayer(m_fields->safeNode, 9996);
        addLayer(m_fields->hazardNode, 9997);
        addLayer(m_fields->playerNode, 9998);
        addLayer(m_fields->outlineNode, 9999);

        return true;
    }

    // Reset macro playback whenever the level restarts.
    void resetLevel() {
        auto& player = getMacroPlayer();

        bool restartMacro = player.isPlaying();

        PlayLayer::resetLevel();

        if (restartMacro) {
            resetMacroTick();

            // start() resets the input cursor to the first input.
            player.start();

            // Start a fresh analyzer attempt.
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

        if (trackedAttempt) {
            finishPlaybackAttempt(false, false);
        }
    }

    void levelComplete() {
        bool trackedAttempt =
            getGapAnalyzer().isAttemptActive();

        PlayLayer::levelComplete();

        if (trackedAttempt) {
            finishPlaybackAttempt(true, true);
        }
    }

    void drawPlayer() {
        if (!m_player1 || m_player1->m_isDead)
            return;

        CCPoint pos = m_player1->getPosition();

        float angle = CC_DEGREES_TO_RADIANS(
            m_player1->getRotation()
        );

        float w =
            m_player1->getContentSize().width *
            m_player1->getScaleX() * 0.5f;

        float h =
            m_player1->getContentSize().height *
            m_player1->getScaleY() * 0.5f;

        CCPoint corners[4] = {
            ccp(-w, -h),
            ccp(-w, h),
            ccp(w, h),
            ccp(w, -h)
        };

        CCPoint points[4];

        for (int i = 0; i < 4; i++) {
            float x = corners[i].x;
            float y = corners[i].y;

            points[i] = ccp(
                pos.x + x * cosf(angle) - y * sinf(angle),
                pos.y + x * sinf(angle) + y * cosf(angle)
            );
        }

        m_fields->outlineNode->drawPolygon(
            points,
            4,
            ccc4f(0, 0, 0, 0),
            2.0f,
            ccc4f(0.0f, 0.85f, 1.0f, 1.0f)
        );

        m_fields->playerNode->drawPolygon(
            points,
            4,
            ccc4f(0.015f, 0.035f, 0.16f, 1.0f),
            0.0f,
            ccc4f(0, 0, 0, 0)
        );
    }

    void postUpdate(float dt) {
        PlayLayer::postUpdate(dt);

        if (!m_fields->playerNode)
            return;

        if (
            m_player1 &&
            m_player1->m_isDead &&
            getGapAnalyzer().isAttemptActive()
        ) {
            finishPlaybackAttempt(false, false);
        }

        m_fields->safeNode->clear();
        m_fields->hazardNode->clear();
        m_fields->playerNode->clear();
        m_fields->outlineNode->clear();

        drawPlayer();
    }
};
