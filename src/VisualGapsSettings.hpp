#pragma once

#include <Geode/Geode.hpp>

class VisualGapsSettings : public geode::Popup {
public:
    static VisualGapsSettings* create();

protected:
    bool init();

    void onToggle(CCObject* sender);
};
