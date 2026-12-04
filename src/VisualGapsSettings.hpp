
#pragma once

#include <Geode/Geode.hpp>
#include <Geode/ui/Popup.hpp>

class VisualGapsSettings : public geode::Popup {
protected:
    bool init();

    void onToggle(cocos2d::CCObject* sender);

public:
    static VisualGapsSettings* create();
};
