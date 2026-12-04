#pragma once

#include <Geode/Geode.hpp>

class VisualGapsSettings : public geode::FLAlertLayer {
public:
    static VisualGapsSettings* create();

    bool init();

    void onToggle(CCObject* sender);
};
