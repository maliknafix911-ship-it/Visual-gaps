
#include "VisualGapsSettings.hpp"
#include "MacroRecorder.hpp"
#include "MacroPlayer.hpp"
#include "GapAnalyzer.hpp"

#include <Geode/binding/PlayLayer.hpp>

using namespace geode::prelude;

static const char* MACRO_FILE = "visual-gaps-macro.txt";

VisualGapsSettings* VisualGapsSettings::create() {
    auto ret = new VisualGapsSettings();

    if (ret && ret->init()) {
        ret->autorelease();
        return ret;
    }

    delete ret;
    return nullptr;
}

bool VisualGapsSettings::init() {
    if (!Popup::init(300.f, 280.f))
        return false;

    setTitle("Visual Gaps Settings");

    auto menu = CCMenu::create();
    menu->setPosition(m_mainLayer->getContentSize() / 2);
    m_mainLayer->addChild(menu);

    const char* names[] = {
        "Enable projections",
        "Show green safe zones",
        "Show red lethal zones",
        "Show blue player projection"
    };

    const char* keys[] = {
        "enable-projections",
        "show-safe-zones",
        "show-lethal-zones",
        "show-player-projection"
    };

    for (int i = 0; i < 4; i++) {
        float y = 78.f - i * 32.f;

        auto label = CCLabelBMFont::create(
            names[i],
            "bigFont.fnt"
        );

        if (label) {
            label->setScale(0.27f);
            label->setAnchorPoint(ccp(0, 0.5f));
            label->setPosition(ccp(-130.f, y));
            menu->addChild(label);
        }

        auto offSprite =
            CCSprite::createWithSpriteFrameName("GJ_checkOff_001.png");

        auto onSprite =
            CCSprite::createWithSpriteFrameName("GJ_checkOn_001.png");

        if (!offSprite || !onSprite)
            continue;

        auto toggle = CCMenuItemToggler::create(
            offSprite,
            onSprite,
            this,
            menu_selector(VisualGapsSettings::onToggle)
        );

        if (!toggle)
            continue;

        toggle->setTag(i);
        toggle->toggle(
            Mod::get()->getSavedValue<bool>(keys[i], true)
        );

        toggle->setPosition(ccp(120.f, y));
        menu->addChild(toggle);
    }

    auto addButton = [&](
        const char* name,
        SEL_MenuHandler callback,
        float x,
        float y
    ) {
        auto sprite = ButtonSprite::create(name);
        if (!sprite)
            return;

        sprite->setScale(0.60f);

        auto button = CCMenuItemSpriteExtra::create(
            sprite,
            this,
            callback
        );

        if (button) {
            button->setPosition(ccp(x, y));
            menu->addChild(button);
        }
    };

    addButton(
        "Start Recording",
        menu_selector(VisualGapsSettings::onStartRecording),
        -75.f, -70.f
    );

    addButton(
        "Stop & Save",
        menu_selector(VisualGapsSettings::onStopRecording),
        75.f, -70.f
    );

    addButton(
        "Play Macro",
        menu_selector(VisualGapsSettings::onPlayMacro),
        -75.f, -110.f
    );

    addButton(
        "Stop Playback",
        menu_selector(VisualGapsSettings::onStopPlayback),
        75.f, -110.f
    );

    return true;
}

void VisualGapsSettings::onToggle(CCObject* sender) {
    auto toggle = static_cast<CCMenuItemToggler*>(sender);

    const char* keys[] = {
        "enable-projections",
        "show-safe-zones",
        "show-lethal-zones",
        "show-player-projection"
    };

    int index = toggle->getTag();

    if (index >= 0 && index < 4) {
        Mod::get()->setSavedValue<bool>(
            keys[index],
            toggle->isToggled()
        );
    }
}

void VisualGapsSettings::onStartRecording(CCObject*) {
    auto layer = PlayLayer::get();

    if (!layer) {
        FLAlertLayer::create(
            "Visual Gaps",
            "You must be inside a level to start recording.",
            "OK"
        )->show();
        return;
    }

    auto& recorder = getMacroRecorder();
    auto& player = getMacroPlayer();
    auto& analyzer = getGapAnalyzer();

    if (player.isPlaying())
        player.stop();

    if (recorder.isRecording())
        recorder.stop();

    analyzer.cancelAttempt();

    // Restart the current level first.
    layer->resetLevel();

    // Begin recording from the new attempt's beginning.
    recorder.start(0, "Current Level");

    FLAlertLayer::create(
        "Visual Gaps",
        "Level restarted. Recording started from the beginning!",
        "OK"
    )->show();
}

void VisualGapsSettings::onStopRecording(CCObject*) {
    auto& recorder = getMacroRecorder();

    recorder.stop();

    auto const& data = recorder.getData();

    bool saved = recorder.save(MACRO_FILE);

    std::string message =
        "Recorded inputs: " +
        std::to_string(data.inputs.size()) +
        "\nPlayer snapshots: " +
        std::to_string(data.snapshots.size()) +
        "\n\n";

    message += saved
        ? "Macro saved successfully."
        : "Could not save macro.";

    FLAlertLayer::create(
        "Recording Results",
        message.c_str(),
        "OK"
    )->show();
}

void VisualGapsSettings::onPlayMacro(CCObject*) {
    auto& recorder = getMacroRecorder();
    auto& player = getMacroPlayer();
    auto& analyzer = getGapAnalyzer();

    if (recorder.isRecording()) {
        FLAlertLayer::create(
            "Visual Gaps",
            "Stop recording before starting playback.",
            "OK"
        )->show();
        return;
    }

    player.stop();
    analyzer.cancelAttempt();

    if (!player.load(MACRO_FILE)) {
        FLAlertLayer::create(
            "Visual Gaps",
            "Could not load the macro. Record and save one first.",
            "OK"
        )->show();
        return;
    }

    resetMacroTick();
    player.start();

    if (!player.isPlaying()) {
        FLAlertLayer::create(
            "Visual Gaps",
            "The macro contains no playable inputs.",
            "OK"
        )->show();
        return;
    }

    analyzer.beginAttempt();

    FLAlertLayer::create(
        "Visual Gaps",
        "Macro loaded! Analysis started. Resume gameplay to begin playback.",
        "OK"
    )->show();
}

void VisualGapsSettings::onStopPlayback(CCObject*) {
    getMacroPlayer().stop();
    getGapAnalyzer().cancelAttempt();

    FLAlertLayer::create(
        "Visual Gaps",
        "Macro playback stopped. This incomplete attempt was not classified.",
        "OK"
    )->show();
}
