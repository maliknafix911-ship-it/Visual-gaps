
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
    float xVelocity = 0.f;
    float rotation = 0.f;
    float hitboxX = 0.f;
    float hitboxY = 0.f;
    float hitboxWidth = 0.f;
    float hitboxHeight = 0.f;
    int mode = 0;
    bool upsideDown = false;
    bool mini = false;
    bool onGround = false;
    bool isDead = false;
};

struct MacroData {
    int version = 2;
    int levelID = 0;
    std::string levelName;
    std::vector<MacroInput> inputs;
    std::vector<MacroSnapshot> snapshots;
};

class MacroRecorder {
public:
    void start(int levelID, std::string levelName);
    void stop();

    void recordInput(uint64_t tick, int button, bool pressed);
    void recordSnapshot(uint64_t tick, PlayerObject* player);

    bool save(std::string const& filename) const;
    bool isRecording() const;
    MacroData const& getData() const;

private:
    bool m_recording = false;
    MacroData m_data;
};

MacroRecorder& getMacroRecorder();

uint64_t getMacroTick();
void resetMacroTick();
void advanceMacroTick(uint64_t amount);
