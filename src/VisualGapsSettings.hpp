#pragma once

#include <Geode/Geode.hpp>

class VisualGapsSettings : public geode::Popup<> {
protected:
    bool setup() override;
    void onToggle(cocos2d::CCObject* sender);

public:
    static VisualGapsSettings* create();
};
