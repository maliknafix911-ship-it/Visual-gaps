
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
    void stop();

    bool isPlaying() const;

    std::vector<MacroInput> consumeInputsAtTick(uint64_t tick);

    MacroData const& getData() const;

    size_t getConsumedInputCount() const;

private:
    MacroData m_data;
    size_t m_nextInput = 0;
    bool m_playing = false;
};

MacroPlayer& getMacroPlayer();
