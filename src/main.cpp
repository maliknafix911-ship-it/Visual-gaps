
#include <Geode/Geode.hpp>
#include <Geode/modify/PlayLayer.hpp>
#include <Geode/modify/GJBaseGameLayer.hpp>

#include "MacroRecorder.hpp"
#include "MacroPlayer.hpp"

#include <cmath>

using namespace geode::prelude;

// Prevent injected playback inputs from being recorded again.
static bool g_macroInjecting = false;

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

        bool recording = recorder.isRecording();
        bool playbackWasActive = player.isPlaying();

        // Inject inputs at the recorded tick before
        // the game's normal command processing.
        if (playbackWasActive) {
            auto inputs = player.consumeInputsAtTick(
                getMacroTick()
            );

            g_macroInjecting = true;

            for (auto const& input : inputs) {
                GJBaseGameLayer::handleButton(
                    input.pressed,
                    input.button,
                    true
                );
            }

            g_macroInjecting = false;
        }

        // Let Geometry Dash process its normal commands.
        GJBaseGameLayer::processCommands(
            dt,
            isHalfTick,
            isLastTick
        );

        // Advance our tick counter in step with the game.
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

        m_fields->safeNode->clear();
        m_fields->hazardNode->clear();
        m_fields->playerNode->clear();
        m_fields->outlineNode->clear();

        drawPlayer();
    }
};
