
#include "VisualGapsSettings.hpp"
#include "MacroRecorder.hpp"
#include "MacroPlayer.hpp"

using namespace geode::prelude;

// Shared macro objects
static MacroRecorder g_recorder;
static MacroPlayer g_player;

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
    if (!Popup::init(340.f, 360.f)) {
        return false;
    }

    setTitle("Visual Gaps Settings");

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

    // Projection settings
    auto settingsMenu = CCMenu::create();
    settingsMenu->setPosition(CCPointZero);
    m_mainLayer->addChild(settingsMenu);

    for (int i = 0; i < 4; i++) {
        auto label = CCLabelBMFont::create(
            names[i],
            "bigFont.fnt"
        );

        if (label) {
            label->setScale(0.38f);
            label->setAnchorPoint(ccp(0, 0.5f));
            label->setPosition(ccp(-125, 115 - i * 35));
            m_mainLayer->addChild(label);
        }

        auto offSprite =
            CCSprite::createWithSpriteFrameName("GJ_checkOff_001.png");

        auto onSprite =
            CCSprite::createWithSpriteFrameName("GJ_checkOn_001.png");

        if (!offSprite || !onSprite) {
            continue;
        }

        auto toggle = CCMenuItemToggler::create(
            offSprite,
            onSprite,
            this,
            menu_selector(VisualGapsSettings::onToggle)
        );

        if (!toggle) {
            continue;
        }

        toggle->setTag(i);

        bool enabled =
            Mod::get()->getSavedValue<bool>(keys[i], true);

        toggle->toggle(enabled);
        toggle->setPosition(ccp(125, 115 - i * 35));

        settingsMenu->addChild(toggle);
    }

    // Macro controls
    auto macroMenu = CCMenu::create();
    macroMenu->setPosition(CCPointZero);
    m_mainLayer->addChild(macroMenu);

    auto addMacroButton = [&](const char* text,
                              SEL_MenuHandler callback,
                              float x,
                              float y) {
        auto sprite = ButtonSprite::create(text);

        auto button = CCMenuItemSpriteExtra::create(
            sprite,
            this,
            callback
        );

        if (button) {
            button->setPosition(ccp(x, y));
            macroMenu->addChild(button);
        }
    };

    addMacroButton(
        "Start Recording",
        menu_selector(VisualGapsSettings::onStartRecording),
        -80, -75
    );

    addMacroButton(
        "Stop & Save",
        menu_selector(VisualGapsSettings::onStopRecording),
        80, -75
    );

    addMacroButton(
        "Play Macro",
        menu_selector(VisualGapsSettings::onPlayMacro),
        -80, -125
    );

    addMacroButton(
        "Stop Playback",
        menu_selector(VisualGapsSettings::onStopPlayback),
        80, -125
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
    g_recorder.start(0, "Current Level");

    FLAlertLayer::create(
        "Visual Gaps",
        "Recording started.",
        "OK"
    )->show();
}

void VisualGapsSettings::onStopRecording(CCObject*) {
    g_recorder.stop();

    bool saved = g_recorder.save(MACRO_FILE);

    FLAlertLayer::create(
        "Visual Gaps",
        saved ? "Macro saved." : "Could not save macro.",
        "OK"
    )->show();
}

void VisualGapsSettings::onPlayMacro(CCObject*) {
    if (g_player.load(MACRO_FILE)) {
        g_player.start();

        FLAlertLayer::create(
            "Visual Gaps",
            "Macro loaded. Playback input integration is not finished yet.",
            "OK"
        )->show();
    }
    else {
        FLAlertLayer::create(
            "Visual Gaps",
            "No saved macro found.",
            "OK"
        )->show();
    }
}

void VisualGapsSettings::onStopPlayback(CCObject*) {
    g_player.stop();

    FLAlertLayer::create(
        "Visual Gaps",
        "Macro playback stopped.",
        "OK"
    )->show();
}
