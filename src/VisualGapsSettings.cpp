#include <Geode/Geode.hpp>

using namespace geode::prelude;

class VisualGapsSettings : public FLAlertLayer {
public:
    static VisualGapsSettings* create() {
        auto ret = new VisualGapsSettings();

        if (ret && ret->init()) {
            ret->autorelease();
            return ret;
        }

        CC_SAFE_DELETE(ret);
        return nullptr;
    }

    bool init() {
        if (!FLAlertLayer::init(
            nullptr,
            "Visual Gaps Settings",
            "Close",
            nullptr,
            300.f
        )) {
            return false;
        }

        auto winSize = CCDirector::sharedDirector()->getWinSize();

        auto label = CCLabelBMFont::create(
            "Projection and Macro Settings",
            "goldFont.fnt"
        );

        label->setScale(0.45f);
        label->setPosition(
            ccp(winSize.width / 2, winSize.height / 2 + 45)
        );

        m_mainLayer->addChild(label);

        auto info = CCLabelBMFont::create(
            "Settings controls are being developed!",
            "bigFont.fnt"
        );

        info->setScale(0.35f);
        info->setPosition(
            ccp(winSize.width / 2, winSize.height / 2)
        );

        m_mainLayer->addChild(info);

        return true;
    }
};
