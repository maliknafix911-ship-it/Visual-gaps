#include "VisualGapsSettings.hpp"

using namespace geode::prelude;

VisualGapsSettings* VisualGapsSettings::create() {
    auto ret = new VisualGapsSettings();

    if (ret && ret->init()) {
        ret->autorelease();
        return ret;
    }

    CC_SAFE_DELETE(ret);
    return nullptr;
}

bool VisualGapsSettings::init() {
    if (!FLAlertLayer::init(
        nullptr,
        "Visual Gaps Settings",
        "Configure your projections and macros.",
        "Close",
        nullptr,
        340.f,
        false,
        220.f,
        1.f
    )) {
        return false;
    }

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

    auto menu = CCMenu::create();
    menu->setPosition(CCPointZero);
    m_mainLayer->addChild(menu);

    for (int i = 0; i < 4; i++) {
        auto label = CCLabelBMFont::create(
            names[i],
            "bigFont.fnt"
        );

        label->setScale(0.38f);
        label->setAnchorPoint(ccp(0, 0.5f));
        label->setPosition(ccp(-125, 65 - i * 45));
        m_mainLayer->addChild(label);

        auto offSprite = CCSprite::createWithSpriteFrameName(
            "GJ_checkOff_001.png"
        );

        auto onSprite = CCSprite::createWithSpriteFrameName(
            "GJ_checkOn_001.png"
        );

        if (!offSprite || !onSprite)
            continue;

        auto toggle = CCMenuItemToggler::create(
            offSprite,
            onSprite,
            this,
            menu_selector(VisualGapsSettings::onToggle)
        );

        toggle->setTag(i);

        bool enabled = Mod::get()->getSavedValue<bool>(
            keys[i],
            true
        );

        toggle->toggle(enabled);
        toggle->setPosition(ccp(125, 65 - i * 45));

        menu->addChild(toggle);
    }

    return true;
}

void VisualGapsSettings::onToggle(cocos2d::CCObject* sender) {
    auto toggle = static_cast<CCMenuItemToggler*>(sender);

    const char* keys[] = {
        "enable-projections",
        "show-safe-zones",
        "show-lethal-zones",
        "show-player-projection"
    };

    int index = toggle->getTag();

    if (index < 0 || index >= 4)
        return;

    Mod::get()->setSavedValue<bool>(
        keys[index],
        toggle->isToggled()
    );
}
