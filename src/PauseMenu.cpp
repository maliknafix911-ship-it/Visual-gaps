#include <Geode/Geode.hpp>
#include <Geode/modify/PauseLayer.hpp>

#include "VisualGapsSettings.hpp"

using namespace geode::prelude;

class $modify(VisualGapsPauseLayer, PauseLayer) {

    void customSetup() {
        PauseLayer::customSetup();

        auto winSize = CCDirector::sharedDirector()->getWinSize();

        auto sprite = ButtonSprite::create("Visual Gaps");

        auto button = CCMenuItemSpriteExtra::create(
            sprite,
            this,
            menu_selector(VisualGapsPauseLayer::onVisualGaps)
        );

        auto menu = CCMenu::create();
        menu->addChild(button);

        menu->setPosition(
            ccp(winSize.width / 2, winSize.height / 2 - 90)
        );

        this->addChild(menu, 100);
    }

    void onVisualGaps(CCObject*) {
        auto popup = VisualGapsSettings::create();

        if (popup) {
            CCDirector::sharedDirector()
                ->getRunningScene()
                ->addChild(popup, 100);
        }
    }
};
