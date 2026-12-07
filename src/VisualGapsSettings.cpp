#include "VisualGapsSettings.hpp"

using namespace geode::prelude;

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
    if (!Popup::init(300.f, 210.f))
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
        float y = 60.f - i * 32.f;

        auto label = CCLabelBMFont::create(names[i], "bigFont.fnt");
        if (label) {
            label->setScale(0.27f);
            label->setAnchorPoint(ccp(0, 0.5f));
            label->setPosition(ccp(-130.f, y));
            menu->addChild(label);
        }

        auto offSprite = CCSprite::createWithSpriteFrameName("GJ_checkOff_001.png");
        auto onSprite = CCSprite::createWithSpriteFrameName("GJ_checkOn_001.png");
        if (!offSprite || !onSprite)
            continue;

        auto toggle = CCMenuItemToggler::create(
            offSprite, onSprite, this,
            menu_selector(VisualGapsSettings::onToggle)
        );
        if (!toggle)
            continue;

        toggle->setTag(i);
        toggle->toggle(Mod::get()->getSavedValue<bool>(keys[i], true));
        toggle->setPosition(ccp(120.f, y));
        menu->addChild(toggle);
    }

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
        Mod::get()->setSavedValue<bool>(keys[index], toggle->isToggled());
    }
}
