
#pragma once

#include <Geode/Geode.hpp>
#include <cstdint>
#include <string>
#include <vector>

using namespace geode::prelude;

struct MacroInput {
    uint64_t tick = 0;
    int button = 0;
    bool pressed = false;
};

struct MacroSnapshot {
    uint64_t tick = 0;
    float x = 0.f;
    float y = 0.f;
    float yVelocity = 0.f;
    float rotation = 0.f;
    bool isDead = false;
};

struct MacroData {
    int version = 1;
    int levelID = 0;
    std::string levelName;
    std::vector<MacroInput> inputs;
    std::vector<MacroSnapshot> snapshots;
};

class MacroRecorder {
public:
    void start(int levelID, std::string levelName);
    void stop();

    void recordInput(
        uint64_t tick,
        int button,
        bool pressed
    );

    void recordSnapshot(
        uint64_t tick,
        PlayerObject* player
    );

    bool save(std::string const& filename) const;
    bool isRecording() const;

    MacroData const& getData() const;

private:
    bool m_recording = false;
    MacroData m_data;
};

// Shared recorder used by the menu and gameplay.
MacroRecorder& getMacroRecorder();
