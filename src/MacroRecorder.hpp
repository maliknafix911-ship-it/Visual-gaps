
#pragma once

#include <Geode/Geode.hpp>
#include <vector>
#include <string>
#include <cstdint>

using namespace geode::prelude;

struct MacroInput {
    uint64_t tick = 0;
    int button = 0;
    bool pressed = false;
};

struct MacroSnapshot {
    uint64_t tick = 0;

    float x = 0.0f;
    float y = 0.0f;

    float xVelocity = 0.0f;
    float yVelocity = 0.0f;

    float rotation = 0.0f;

    bool isDead = false;
};

struct MacroData {
    int version = 1;

    int levelID = 0;

    std::string levelName;
    std::string gameMode;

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

    bool save(std::string const& filename);

    bool isRecording() const;

    MacroData const& getData() const;

private:
    bool m_recording = false;
    MacroData m_data;
};
