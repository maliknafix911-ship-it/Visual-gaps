
#pragma once

#include "MacroRecorder.hpp"

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

class MacroPlayer {
public:
    bool load(std::string const& filename);

    void start();
    void startPerturbed(size_t inputIndex, int tickOffset);
    void restart();
    void stop();

    bool isPlaying() const;

    std::vector<MacroInput> consumeInputsAtTick(uint64_t tick);

    MacroData const& getData() const;

    size_t getConsumedInputCount() const;
    uint64_t getPerturbedClickTick() const;
    int getPerturbedClickButton() const;

private:
    MacroData m_data;
    void rebuildSchedule();

    size_t m_nextInput = 0;
    bool m_playing = false;
    size_t m_perturbInputIndex = static_cast<size_t>(-1);
    size_t m_perturbReleaseIndex = static_cast<size_t>(-1);
    int m_tickOffset = 0;
    std::vector<MacroInput> m_scheduledInputs;
};

MacroPlayer& getMacroPlayer();
