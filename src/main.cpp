
#include <Geode/Geode.hpp>
#include <Geode/modify/PlayLayer.hpp>
#include <Geode/modify/GJBaseGameLayer.hpp>

#include "MacroRecorder.hpp"
#include "MacroPlayer.hpp"
#include "GapAnalyzer.hpp"
#include "Projection.hpp"
#include "CollisionScanner.hpp"
#include "PhysicsState.hpp"
#include "SimulationTrace.hpp"
#include "ReachabilityEngine.hpp"
#include "GDSimLevelBuilder.hpp"
#include "SimulatorPathProjection.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <string>
#include <vector>

using namespace geode::prelude;

static bool g_macroInjecting = false;

// Embedded gd-levelgen simulator. It is advanced alongside the real game and
// compared against live player states before its results are trusted.
static visualgaps::gdlevelgen::Simulator g_gdSimulator;
static visualgaps::gdlevelgen::LevelBuildReport g_gdBuildReport;
static visualgaps::gdlevelgen::SimulatorPathProjection g_simulatorPathProjection;
static void* g_gdSimulatorState = nullptr;
static bool g_gdSimulatorHeld = false;
static unsigned int g_gdPendingSteps = 0;
static uint64_t g_gdSimulatorTicks = 0;
static float g_gdSimulatorMaxPositionError = 0.f;
static uint64_t g_gdSimulatorComparisons = 0;

static void markGDSimulatorUnsupported(char const* reason) {
    g_gdBuildReport.fullySupported = false;
    if (g_gdBuildReport.limitations.find(reason) == std::string::npos) {
        if (!g_gdBuildReport.limitations.empty())
            g_gdBuildReport.limitations += ", ";
        g_gdBuildReport.limitations += reason;
    }
}
static SimulationTrace g_simulationTrace;
static constexpr char const* LAST_MACRO_FILE = "visual-gaps-last-run.vgaps";
static constexpr char const* GDR_IMPORT_FILE = "xdBot-import.gdr";
static bool g_useGDRImport = false;

static bool loadSelectedMacro(MacroPlayer& player) {
    return g_useGDRImport
        ? player.load(GDR_IMPORT_FILE)
        : player.load(LAST_MACRO_FILE);
}
static size_t g_selectedClickOrdinal = 0;
static bool g_autoSweepActive = false;
static bool g_autoSweepPending = false;
static std::vector<size_t> g_autoSweepClicks;
static size_t g_autoSweepClickCursor = 0;
static int g_autoSweepOffset = -3;
static size_t g_currentTimingInputIndex = static_cast<size_t>(-1);
static uint64_t g_currentBaselineInputTick = 0;
static int g_currentTimingOffset = 0;
// Test a wider bounded timing window on both sides of each recorded press.
// The zero-offset baseline is omitted because the recording itself is the reference.
static constexpr int AUTO_SWEEP_MAX_OFFSET = 12;
static void saveLastMacro() {
    auto& recorder = getMacroRecorder();
    if (recorder.isRecording()) recorder.stop();
    if (!recorder.getData().inputs.empty() && !recorder.save(LAST_MACRO_FILE))
        log::warn("Visual Gaps: could not save replay macro");
}
static size_t firstRecordedPress(MacroData const& data) {
    for (size_t i = 0; i < data.inputs.size(); ++i)
        if (data.inputs[i].pressed) return i;
    return static_cast<size_t>(-1);
}

static size_t g_verificationIndex = 0;
static size_t g_verifiedSnapshots = 0;
static size_t g_mismatchedSnapshots = 0;

static float g_maxPositionError = 0.f;
static float g_maxVelocityError = 0.f;
static float g_maxRotationError = 0.f;

static bool g_verificationStarted = false;

// Route recovery must follow consecutive, forward-moving baseline samples.
// This prevents a repeated position elsewhere in the level from being
// mistaken for a genuine rejoin.
static size_t g_routeRecoveryIndex = 0;
static unsigned int g_routeRecoveryStreak = 0;
static uint64_t g_lastRouteRecoveryTick = 0;
static bool g_routeSearchInitialized = false;

static void resetVerification() {
    g_verificationIndex = 0;
    g_verifiedSnapshots = 0;
    g_mismatchedSnapshots = 0;
    g_maxPositionError = 0.f;
    g_maxVelocityError = 0.f;
    g_maxRotationError = 0.f;
    g_verificationStarted = false;
    g_routeRecoveryIndex = 0;
    g_routeRecoveryStreak = 0;
    g_lastRouteRecoveryTick = 0;
    g_routeSearchInitialized = false;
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

        // Require three consecutive matches against later baseline samples.
        // Candidate indices only move forward, so repeated positions elsewhere
        // in the level cannot falsely mark a route rejoin.
        auto& gapAnalyzer = getGapAnalyzer();
        if (gapAnalyzer.isAttemptActive() &&
            tick > gapAnalyzer.getCurrentClickTick() + 6) {
            // Start the route search immediately after the perturbed click.
            // Without this lower_bound, clicks later than the first 24
            // recording samples could never reach the search window.
            if (!g_routeSearchInitialized) {
                auto firstRouteSample = std::upper_bound(
                    snapshots.begin(), snapshots.end(),
                    gapAnalyzer.getCurrentClickTick() + 6,
                    [](uint64_t targetTick, MacroSnapshot const& sample) {
                        return targetTick < sample.tick;
                    }
                );
                g_routeRecoveryIndex = static_cast<size_t>(
                    std::distance(snapshots.begin(), firstRouteSample)
                );
                g_routeSearchInitialized = true;
            }

            bool matchedForwardSample = false;
            // Keep recovery matching local to the next portion of the
            // baseline route. Searching the entire remaining level can
            // mistake a later repeated position for an immediate rejoin.
            size_t routeSearchEnd = std::min(
                snapshots.size(), g_routeRecoveryIndex + 24
            );
            for (size_t routeIndex = g_routeRecoveryIndex;
                 routeIndex < routeSearchEnd; ++routeIndex) {
                auto const& routePoint = snapshots[routeIndex];
                if (routePoint.tick <= gapAnalyzer.getCurrentClickTick() + 6 ||
                    routePoint.tick <= g_lastRouteRecoveryTick)
                    continue;

                float rx = position.x - routePoint.x;
                float ry = position.y - routePoint.y;
                float routePositionError = std::sqrt(rx * rx + ry * ry);
                float routeVelocityError =
                    std::fabs(player->m_yVelocity - routePoint.yVelocity);
                float routeRotationError =
                    std::fabs(player->getRotation() - routePoint.rotation);
                float routeXVelocityError =
                    std::fabs(player->getCurrentXVelocity() - routePoint.xVelocity);

                auto liveHitbox = player->getObjectRect();
                float hitboxError = std::max({
                    std::fabs(liveHitbox.origin.x - routePoint.hitboxX),
                    std::fabs(liveHitbox.origin.y - routePoint.hitboxY),
                    std::fabs(liveHitbox.size.width - routePoint.hitboxWidth),
                    std::fabs(liveHitbox.size.height - routePoint.hitboxHeight)
                });

                int liveMode = 0;
                if (player->m_isShip) liveMode = 1;
                else if (player->m_isBall) liveMode = 2;
                else if (player->m_isBird) liveMode = 3;
                else if (player->m_isDart) liveMode = 4;
                else if (player->m_isRobot) liveMode = 5;
                else if (player->m_isSpider) liveMode = 6;
                else if (player->m_isSwing) liveMode = 7;

                bool samePlayerState =
                    liveMode == routePoint.mode &&
                    player->m_isUpsideDown == routePoint.upsideDown &&
                    (player->m_vehicleSize != 1.f) == routePoint.mini;

                if (routePositionError <= 3.0f &&
                    routeVelocityError <= 8.0f &&
                    routeXVelocityError <= 8.0f &&
                    routeRotationError <= 8.0f &&
                    hitboxError <= 2.0f &&
                    samePlayerState) {
                    g_routeRecoveryIndex = routeIndex + 1;
                    g_lastRouteRecoveryTick = routePoint.tick;
                    ++g_routeRecoveryStreak;
                    matchedForwardSample = true;
                    if (g_routeRecoveryStreak >= 3)
                        gapAnalyzer.markRouteRecovered();
                    break;
                }
            }
            if (!matchedForwardSample)
                g_routeRecoveryStreak = 0;
        }

        float dx = position.x - expected.x;
        float dy = position.y - expected.y;

        float positionError = std::sqrt(dx * dx + dy * dy);
        float velocityError =
            std::fabs(player->m_yVelocity - expected.yVelocity);
        float rotationError =
            std::fabs(player->getRotation() - expected.rotation);
        float xVelocityError =
            std::fabs(player->getCurrentXVelocity() - expected.xVelocity);
        auto liveHitbox = player->getObjectRect();
        float hitboxError = std::max({
            std::fabs(liveHitbox.origin.x - expected.hitboxX),
            std::fabs(liveHitbox.origin.y - expected.hitboxY),
            std::fabs(liveHitbox.size.width - expected.hitboxWidth),
            std::fabs(liveHitbox.size.height - expected.hitboxHeight)
        });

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
            xVelocityError > 0.5f ||
            rotationError > 1.f ||
            hitboxError > 0.5f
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
    else if (result == GapResult::Diverged)
        message = "Player survived, but did not rejoin the recorded route.";
    else
        message = "Playback ended without a verified result.";

    message += "\n\nAttempts: " +
        std::to_string(analyzer.getSampleCount());

    message += " | Safe: " +
        std::to_string(analyzer.getSafeSamples().size());

    message += " | Dead: " +
        std::to_string(analyzer.getLethalSamples().size());

    message += " | Diverged: " +
        std::to_string(analyzer.getUnsafeSamples().size() - analyzer.getLethalSamples().size());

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

    auto outcome = result == GapResult::Safe
        ? SimulationLegOutcome::Recovered
        : result == GapResult::Lethal
            ? SimulationLegOutcome::Dead
            : result == GapResult::Diverged
                ? SimulationLegOutcome::Diverged
                : SimulationLegOutcome::Unverified;
    g_simulationTrace.finishLeg(outcome);

    // During AUTO, never open a modal after each experiment: doing so
    // would interrupt the unattended sweep and require manual dismissal.
    if (!g_autoSweepActive)
        showAttemptResult(result);

    if (g_autoSweepActive)
        g_autoSweepPending = true;
}

// ============================================================
// Macro recording and playback
// ============================================================

class $modify(VisualGapsBaseLayer, GJBaseGameLayer) {
    void handleButton(bool down, int button, bool isPlayer1) {
        GJBaseGameLayer::handleButton(down, button, isPlayer1);

        if (isPlayer1) {
            if (button == 1)
                g_gdSimulatorHeld = down;
            else
                markGDSimulatorUnsupported("unmodeled button input");
        }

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
        // processCommands belongs to GJBaseGameLayer and is called by its
        // update loop. Ignore editor/other derived layers; only PlayLayer
        // should drive Visual Gaps macro recording and playback.
        if (!typeinfo_cast<PlayLayer*>(this)) {
            GJBaseGameLayer::processCommands(dt, isHalfTick, isLastTick);
            return;
        }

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
                if (input.button == 1)
                    g_gdSimulatorHeld = input.pressed;
                else
                    markGDSimulatorUnsupported("unmodeled button input");

                if (
                    input.pressed &&
                    analyzer.isAttemptActive() &&
                    m_player1 &&
                    getMacroTick() == player.getPerturbedClickTick() &&
                    input.button == player.getPerturbedClickButton()
                ) {
                    auto pos = m_player1->getPosition();
                    analyzer.noteClick(getMacroTick(), pos.x, pos.y);
                    // Start the captured leg at the exact click whose timing
                    // was shifted, not at an earlier unchanged click.
                    g_simulationTrace.beginLeg(
                        getMacroTick(), pos, g_currentTimingInputIndex,
                        g_currentBaselineInputTick, g_currentTimingOffset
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

        GJBaseGameLayer::processCommands(dt, isHalfTick, isLastTick);

        // The game advances its command index only for positive-dt steps.
        // Keep macro time and snapshots aligned with those real physics steps.
        if (dt > 0.f) {
            if (g_gdSimulatorState)
                g_gdPendingSteps += isHalfTick ? 1u : 2u;

            if (recording || playbackWasActive)
                advanceMacroTick(isHalfTick ? 1 : 2);

            if (recording)
                recorder.recordSnapshot(getMacroTick(), m_player1);

            if (playbackWasActive && m_player1)
                g_simulationTrace.capture(getMacroTick(), m_player1);

            if (playbackWasActive) {
                verifySnapshot(getMacroTick(), m_player1);
                if (!player.isPlaying() && analyzer.isAttemptActive())
                    finishPlaybackAttempt(true, false);
            }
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
        unsigned int regionRefreshCounter = 0;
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

        auto winSize = CCDirector::sharedDirector()->getWinSize();
        auto controls = CCMenu::create();
        controls->setPosition(CCPointZero);
        auto addControl = [this, controls](char const* label, float x, SEL_MenuHandler callback) {
            auto item = CCMenuItemSpriteExtra::create(ButtonSprite::create(label), this, callback);
            item->setScale(0.48f);
            item->setPosition(ccp(x, 48.f));
            controls->addChild(item);
        };
        addControl("GDR", winSize.width - 315.f, menu_selector(VisualGapsPlayLayer::onVGGDRImport));
        addControl("AUTO", winSize.width - 270.f, menu_selector(VisualGapsPlayLayer::onVGAuto));
        addControl("NEXT", winSize.width - 225.f, menu_selector(VisualGapsPlayLayer::onVGNextClick));
        addControl("REC", winSize.width - 180.f, menu_selector(VisualGapsPlayLayer::onVGRecord));
        addControl("PLAY", winSize.width - 135.f, menu_selector(VisualGapsPlayLayer::onVGPlay));
        addControl("-1F", winSize.width - 90.f, menu_selector(VisualGapsPlayLayer::onVGEarlier));
        addControl("+1F", winSize.width - 45.f, menu_selector(VisualGapsPlayLayer::onVGLater));
        this->addChild(controls, 1000);
        return true;
    }

    void beginNextAutoSweep() {
        if (!g_autoSweepActive)
            return;

        if (g_autoSweepClickCursor >= g_autoSweepClicks.size()) {
            g_autoSweepActive = false;
            g_autoSweepPending = false;
            getMacroPlayer().stop();
            FLAlertLayer::create("Visual Gaps",
                "Automatic timing sweep finished. The tested safe and lethal samples are now displayed.",
                "OK")->show();
            return;
        }

        auto& player = getMacroPlayer();
        if (!loadSelectedMacro(player)) {
            g_autoSweepActive = false;
            g_autoSweepPending = false;
            FLAlertLayer::create("Visual Gaps", "Could not reload the saved recording.", "OK")->show();
            return;
        }

        size_t clickIndex = g_autoSweepClicks[g_autoSweepClickCursor];
        int offset = g_autoSweepOffset;
        g_currentTimingInputIndex = clickIndex;
        g_currentBaselineInputTick = player.getData().inputs[clickIndex].tick;
        g_currentTimingOffset = offset;
        player.startPerturbed(clickIndex, offset);
        if (!player.isPlaying()) {
            g_autoSweepActive = false;
            g_autoSweepPending = false;
            FLAlertLayer::create("Visual Gaps", "Could not start the automatic replay test.", "OK")->show();
            return;
        }

        // Advance the sweep cursor before this replay starts.
        if (g_autoSweepOffset == -1)
            g_autoSweepOffset = 1;
        else if (g_autoSweepOffset < AUTO_SWEEP_MAX_OFFSET)
            ++g_autoSweepOffset;
        else {
            g_autoSweepOffset = -AUTO_SWEEP_MAX_OFFSET;
            ++g_autoSweepClickCursor;
        }

        g_autoSweepPending = false;
        resetMacroTick();
        this->resetLevel();
    }

    void onVGAuto(CCObject*) {
        if (g_autoSweepActive) {
            g_autoSweepActive = false;
            g_autoSweepPending = false;
            getMacroPlayer().stop();
            getGapAnalyzer().cancelAttempt();
            FLAlertLayer::create("Visual Gaps", "Automatic analysis stopped.", "OK")->show();
            return;
        }

        if (getMacroRecorder().isRecording())
            saveLastMacro();

        auto& player = getMacroPlayer();
        if (!loadSelectedMacro(player)) {
            FLAlertLayer::create("Visual Gaps", "Record a run first using REC.", "OK")->show();
            return;
        }

        g_autoSweepClicks.clear();
        auto const& inputs = player.getData().inputs;
        for (size_t i = 0; i < inputs.size(); ++i)
            if (inputs[i].pressed)
                g_autoSweepClicks.push_back(i);

        if (g_autoSweepClicks.empty()) {
            FLAlertLayer::create("Visual Gaps", "The recording contains no clicks to test.", "OK")->show();
            return;
        }

        getGapAnalyzer().clear();
        g_simulationTrace.clear();
        g_autoSweepClickCursor = 0;
        g_autoSweepOffset = -AUTO_SWEEP_MAX_OFFSET;
        g_autoSweepActive = true;
        g_autoSweepPending = true;
        beginNextAutoSweep();
    }

    void onVGGDRImport(CCObject*) {
        auto& player = getMacroPlayer();
        if (!player.load(GDR_IMPORT_FILE)) {
            FLAlertLayer::create(
                "Visual Gaps",
                "Copy your xdBot macro into the Geode save folder and name it xdBot-import.gdr, then press GDR again.",
                "OK"
            )->show();
            return;
        }
        g_useGDRImport = true;
        getGapAnalyzer().clear();
        g_simulationTrace.clear();
        player.start();
        resetMacroTick();
        this->resetLevel();
        FLAlertLayer::create(
            "Visual Gaps",
            "xdBot macro imported. Playback started. This file contains inputs only, so route verification still needs to be recorded in-game.",
            "OK"
        )->show();
    }

    void onVGRecord(CCObject*) {
        g_useGDRImport = false;
        auto& recorder = getMacroRecorder();
        if (recorder.isRecording()) {
            saveLastMacro();
            FLAlertLayer::create("Visual Gaps", "Recording saved. Press PLAY to replay it.", "OK")->show();
            return;
        }
        getMacroPlayer().stop();
        getGapAnalyzer().clear();
        g_simulationTrace.clear();
        recorder.start(0, "Recorded Geometry Dash run");
        resetMacroTick();
        this->resetLevel();
        FLAlertLayer::create("Visual Gaps", "Recording started. Play the section, then press REC again to save.", "OK")->show();
    }
    void onVGPlay(CCObject*) {
        if (getMacroRecorder().isRecording()) saveLastMacro();
        auto& player = getMacroPlayer();
        if (!loadSelectedMacro(player)) {
            FLAlertLayer::create("Visual Gaps", "No saved recording found. Press REC and record a run first.", "OK")->show();
            return;
        }
        getGapAnalyzer().clear();
        player.start();
        resetMacroTick();
        this->resetLevel();
    }
    void startVGTimingTest(int offset) {
        if (getMacroRecorder().isRecording()) saveLastMacro();
        auto& player = getMacroPlayer();
        if (!loadSelectedMacro(player)) {
            FLAlertLayer::create("Visual Gaps", "Record a run first using REC.", "OK")->show();
            return;
        }
        size_t clickIndex = static_cast<size_t>(-1);
        size_t ordinal = 0;
        for (size_t i = 0; i < player.getData().inputs.size(); ++i) {
            if (!player.getData().inputs[i].pressed)
                continue;
            if (ordinal++ == g_selectedClickOrdinal) {
                clickIndex = i;
                break;
            }
        }
        if (clickIndex == static_cast<size_t>(-1)) {
            g_selectedClickOrdinal = 0;
            clickIndex = firstRecordedPress(player.getData());
        }
        if (clickIndex == static_cast<size_t>(-1)) {
            FLAlertLayer::create("Visual Gaps", "The recording contains no player press events.", "OK")->show();
            return;
        }
        g_currentTimingInputIndex = clickIndex;
        g_currentBaselineInputTick = player.getData().inputs[clickIndex].tick;
        g_currentTimingOffset = offset;
        player.startPerturbed(clickIndex, offset);
        resetMacroTick();
        this->resetLevel();
    }
    void onVGNextClick(CCObject*) {
        auto& player = getMacroPlayer();
        if (!loadSelectedMacro(player)) {
            FLAlertLayer::create("Visual Gaps", "Record a run first using REC.", "OK")->show();
            return;
        }
        size_t count = 0;
        for (auto const& input : player.getData().inputs)
            if (input.pressed) ++count;
        if (count > 0) g_selectedClickOrdinal = (g_selectedClickOrdinal + 1) % count;
        std::string selectionMessage =
            "Selected click " + std::to_string(g_selectedClickOrdinal + 1) +
            " of " + std::to_string(count);
        FLAlertLayer::create("Visual Gaps", selectionMessage.c_str(), "OK")->show();
    }
    void onVGEarlier(CCObject*) { startVGTimingTest(-1); }
    void onVGLater(CCObject*) { startVGTimingTest(1); }

    void resetLevel() {
        auto& player = getMacroPlayer();

        bool restartMacro = player.isPlaying();

        PlayLayer::resetLevel();

        if (g_gdSimulatorState) {
            g_gdSimulator.freeState(g_gdSimulatorState);
            g_gdSimulatorState = nullptr;
        }
        g_gdSimulator.reset();
        g_simulatorPathProjection.clear();
        g_gdBuildReport = {};
        g_gdSimulatorHeld = false;
        g_gdPendingSteps = 0;
        g_gdSimulatorTicks = 0;
        g_gdSimulatorMaxPositionError = 0.f;
        g_gdSimulatorComparisons = 0;

        if (visualgaps::gdlevelgen::LevelBuilder::build(
            this, m_player1, g_gdSimulator, g_gdBuildReport
        )) {
            g_gdSimulatorState = g_gdSimulator.initialState();
            if (g_gdBuildReport.fullySupported && m_player1) {
                auto hitbox = m_player1->getObjectRect();
                bool pathFound = g_simulatorPathProjection.build(
                    g_gdSimulator, static_cast<double>(m_levelLength),
                    hitbox.size, g_gdBuildReport.fullySupported
                );
                log::info("Visual Gaps simulator path: passed={}, samples={}",
                    pathFound, g_simulatorPathProjection.samples().size());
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
            log::warn("Visual Gaps gd-levelgen: could not construct level simulator ({})",
                g_gdBuildReport.limitations);
        }

        m_fields->scanner.clear();
        m_fields->reachability.clear();
        m_fields->reachability2.clear();
        m_fields->hitboxHistory.clear();
        m_fields->projection.clearFrame();

        if (restartMacro) {
            resetMacroTick();
            player.restart();
            resetVerification();

            auto& analyzer = getGapAnalyzer();

            analyzer.cancelAttempt();
            analyzer.beginAttempt(
                g_currentTimingInputIndex,
                g_currentBaselineInputTick,
                g_currentTimingOffset
            );
        }
    }

    void destroyPlayer(PlayerObject* player, GameObject* object) {
        bool trackedPlayer = player == m_player1;
        bool trackedAttempt =
            trackedPlayer && getGapAnalyzer().isAttemptActive();
        PlayLayer::destroyPlayer(player, object);

        if (trackedAttempt) {
            getMacroPlayer().stop();
            finishPlaybackAttempt(false, false);
        }
        // Keep the recording session active after death. The REC button
        // is the explicit stop-and-save action, as its on-screen prompt says.
        // Auto-saving here used to stop recording before the user could press
        // REC again, so the next press accidentally started a fresh recording.
    }

    void levelComplete() {
        bool trackedAttempt =
            getGapAnalyzer().isAttemptActive();

        PlayLayer::levelComplete();

        if (trackedAttempt) {
            getMacroPlayer().stop();
            finishPlaybackAttempt(true, true);
        }
        // Do not silently stop/save a manual recording on completion.
        // Let the user press REC again to finish and save it.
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

            if (g_gdSimulatorState && m_player1 && g_gdSimulatorTicks > 0 &&
                g_gdSimulatorTicks % 60 == 0) {
                visualgaps::gdlevelgen::StateView simulated{};
                if (g_gdSimulator.readState(g_gdSimulatorState, simulated)) {
                    auto actual = m_player1->getPosition();
                    float error = std::hypot(
                        static_cast<float>(simulated.x - actual.x),
                        static_cast<float>(simulated.y - actual.y)
                    );
                    g_gdSimulatorMaxPositionError =
                        std::max(g_gdSimulatorMaxPositionError, error);
                    ++g_gdSimulatorComparisons;

                    if (g_gdSimulatorTicks % 240 == 0) {
                        log::info(
                            "Visual Gaps gd-levelgen check: tick={}, position error={:.3f}, max={:.3f}, supported={}",
                            g_gdSimulatorTicks, error,
                            g_gdSimulatorMaxPositionError,
                            g_gdBuildReport.fullySupported
                        );
                    }
                }
            }
        }

        if (g_autoSweepActive && g_autoSweepPending) {
            beginNextAutoSweep();
            return;
        }

        if (!m_objectLayer || !m_player1)
            return;

        CCRect playerObjectRect =
            m_player1->getObjectRect();

        // Scan the actual visible playfield in object-layer coordinates,
        // then extend the scan ahead of the camera. A player-centred scan can
        // miss visible hazards during camera offsets, dual mode and vertical
        // sections.
        auto winSize = CCDirector::sharedDirector()->getWinSize();
        CCPoint viewport[4] = {
            ccp(0.f, 0.f), ccp(0.f, winSize.height),
            ccp(winSize.width, winSize.height), ccp(winSize.width, 0.f)
        };
        float scanMinX = std::numeric_limits<float>::max();
        float scanMinY = std::numeric_limits<float>::max();
        float scanMaxX = std::numeric_limits<float>::lowest();
        float scanMaxY = std::numeric_limits<float>::lowest();
        for (auto const& corner : viewport) {
            CCPoint world = this->convertToWorldSpace(corner);
            CCPoint objectPoint = m_objectLayer->convertToNodeSpace(world);
            scanMinX = std::min(scanMinX, objectPoint.x);
            scanMinY = std::min(scanMinY, objectPoint.y);
            scanMaxX = std::max(scanMaxX, objectPoint.x);
            scanMaxY = std::max(scanMaxY, objectPoint.y);
        }

        // Include both players even if one is temporarily outside the view.
        if (m_player2 && !m_player2->m_isDead) {
            CCRect secondRect = m_player2->getObjectRect();
            scanMinX = std::min(scanMinX, secondRect.getMinX());
            scanMinY = std::min(scanMinY, secondRect.getMinY());
            scanMaxX = std::max(scanMaxX, secondRect.getMaxX());
            scanMaxY = std::max(scanMaxY, secondRect.getMaxY());
        }

        CCRect scanArea(
            scanMinX - 120.f,
            scanMinY - 120.f,
            (scanMaxX - scanMinX) + 920.f,
            (scanMaxY - scanMinY) + 240.f
        );

        m_fields->scanner.scan(this, scanArea);

        if (
            m_player1->m_isDead &&
            getGapAnalyzer().isAttemptActive()
        ) {
            finishPlaybackAttempt(false, false);
        }

        // Clear only live-frame geometry; keep the last verified region mesh
        // visible until the next scheduled region refresh.
        m_fields->projection.clearFrame();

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

        // Rebuild expensive safe/lethal geometry every third frame. The
        // live player box and historical trail remain responsive every frame.
        const bool refreshRegions = (++m_fields->regionRefreshCounter % 3u) == 0u;
        if (refreshRegions) {
            m_fields->projection.clearRegions();
        std::vector<CCRect> replaySafeRects;
        std::vector<CCRect> replayLethalRects;
        auto addTraceHitbox = [this](
            CCRect const& objectRect, std::vector<CCRect>& output
        ) {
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
            output.emplace_back(minX, minY, maxX - minX, maxY - minY);
        };

        // Only completed real-engine replay traces are eligible for colored
        // regions. A merely reachable approximation must never be green.
        for (auto const& leg : g_simulationTrace.getLegs()) {
            auto* destination = leg.outcome == SimulationLegOutcome::Recovered
                ? &replaySafeRects
                : (leg.outcome == SimulationLegOutcome::Dead ||
                   leg.outcome == SimulationLegOutcome::Diverged)
                    ? &replayLethalRects : nullptr;
            if (!destination) continue;
            for (auto const& point : leg.points)
                addTraceHitbox(point.hitbox, *destination);
        }

        m_fields->projection.drawLethalSamples(replayLethalRects);

        // Convert the simulator-validated route from object-layer coordinates
        // into PlayLayer coordinates before drawing it as a continuous green
        // hitbox corridor. It never replaces the blue historical trail.
        if (g_simulatorPathProjection.passed()) {
            for (auto const& objectRect : g_simulatorPathProjection.samples()) {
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
                replaySafeRects.emplace_back(minX, minY, maxX - minX, maxY - minY);
            }
        }
        m_fields->projection.drawSafeSamples(replaySafeRects);

        }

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

        if (refreshRegions) {
        // Red is the forbidden player-centre region: each hazard is expanded
        // by the player's full live hitbox via a Minkowski sum. Any player
        // centre inside red would cause its hitbox to overlap a lethal hazard.
        const CCSize playerCollisionMargin(
            playerObjectRect.size.width * 0.5f + 1.0f,
            playerObjectRect.size.height * 0.5f + 1.0f
        );
        auto dangerPolygons =
            m_fields->scanner.getDangerPolygons(playerCollisionMargin);

        std::vector<std::vector<CCPoint>> convertedDangerPolygons;
        convertedDangerPolygons.reserve(dangerPolygons.size());
        for (auto const& polygon : dangerPolygons) {
            std::vector<CCPoint> converted;
            converted.reserve(polygon.size());
            for (auto const& point : polygon)
                converted.push_back(objectPointToPlayLayer(point));
            convertedDangerPolygons.push_back(std::move(converted));
        }
        m_fields->projection.drawLethalPolygons(convertedDangerPolygons);

        }

        // Draw the fixed player box and outline.
        drawPlayerProjection();
    }
};
