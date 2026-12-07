#include "MacroPlayer.hpp"
#include "GDRImporter.hpp"

#include <algorithm>
#include <fstream>
#include <iomanip>
#include <limits>
#include <sstream>
#include <utility>

MacroPlayer& getMacroPlayer() {
    static MacroPlayer player;
    return player;
}

bool MacroPlayer::load(std::string const& filename) {
    stop();

    if (filename.empty())
        return false;

    auto path = geode::Mod::get()->getSaveDir() / filename;
    std::ifstream file(path.string(), std::ios::binary);

    if (!file.is_open())
        return false;

    MacroData loaded;
    std::string line;

    if (!std::getline(file, line))
        return false;

    const bool version2 = line == "VGAPSM2";
    if (!version2 && line != "VGAPSM1") {
        // Non-Visual-Gaps files are treated as xdBot MessagePack .gdr files.
        file.clear();
        file.seekg(0);
        if (!importXdBotGDR(file, loaded))
            return false;
        m_data = std::move(loaded);
        rebuildSchedule();
        m_nextInput = 0;
        m_playing = false;
        return true;
    }

    loaded.version = version2 ? 2 : 1;
    bool foundLevel = false;

    while (std::getline(file, line)) {
        std::istringstream stream(line);
        char type = 0;

        if (!(stream >> type))
            continue;

        if (type == 'L') {
            if (!(stream >> loaded.levelID
                        >> std::quoted(loaded.levelName))) {
                return false;
            }
            foundLevel = true;
        }
        else if (type == 'I') {
            MacroInput input;
            if (!(stream >> input.tick >> input.button >> input.pressed))
                return false;
            loaded.inputs.push_back(input);
        }
        else if (type == 'S') {
            MacroSnapshot snapshot;
            if (!(stream >> snapshot.tick
                        >> snapshot.x
                        >> snapshot.y
                        >> snapshot.yVelocity)) {
                return false;
            }

            if (version2) {
                if (!(stream >> snapshot.xVelocity
                            >> snapshot.rotation
                            >> snapshot.hitboxX
                            >> snapshot.hitboxY
                            >> snapshot.hitboxWidth
                            >> snapshot.hitboxHeight
                            >> snapshot.mode
                            >> snapshot.upsideDown
                            >> snapshot.mini
                            >> snapshot.onGround
                            >> snapshot.isDead)) {
                    return false;
                }
            }
            else if (!(stream >> snapshot.rotation >> snapshot.isDead)) {
                return false;
            }
            loaded.snapshots.push_back(snapshot);
        }
    }

    if (file.bad() || !foundLevel || loaded.inputs.empty())
        return false;

    std::stable_sort(
        loaded.inputs.begin(),
        loaded.inputs.end(),
        [](MacroInput const& a, MacroInput const& b) {
            return a.tick < b.tick;
        }
    );

    m_data = std::move(loaded);
    rebuildSchedule();
    m_nextInput = 0;
    m_playing = false;
    return true;
}

void MacroPlayer::rebuildSchedule() {
    m_scheduledInputs = m_data.inputs;

    auto shiftTick = [this](uint64_t tick) -> uint64_t {
        if (m_tickOffset < 0) {
            // Widen before negating so INT_MIN is safe.
            uint64_t advance = static_cast<uint64_t>(
                -static_cast<int64_t>(m_tickOffset)
            );
            return tick > advance ? tick - advance : 0;
        }

        uint64_t delay = static_cast<uint64_t>(m_tickOffset);
        if (tick > std::numeric_limits<uint64_t>::max() - delay)
            return std::numeric_limits<uint64_t>::max();
        return tick + delay;
    };

    if (m_perturbInputIndex < m_scheduledInputs.size()) {
        m_scheduledInputs[m_perturbInputIndex].tick =
            shiftTick(m_scheduledInputs[m_perturbInputIndex].tick);
    }
    if (m_perturbReleaseIndex < m_scheduledInputs.size()) {
        m_scheduledInputs[m_perturbReleaseIndex].tick =
            shiftTick(m_scheduledInputs[m_perturbReleaseIndex].tick);
    }

    // A delayed event must never hold up later events from the original
    // recording. Sort the complete adjusted schedule, preserving tie order.
    std::stable_sort(
        m_scheduledInputs.begin(),
        m_scheduledInputs.end(),
        [](MacroInput const& a, MacroInput const& b) {
            return a.tick < b.tick;
        }
    );
}

void MacroPlayer::start() {
    m_perturbInputIndex = static_cast<size_t>(-1);
    m_perturbReleaseIndex = static_cast<size_t>(-1);
    m_tickOffset = 0;
    rebuildSchedule();
    m_nextInput = 0;
    m_playing = !m_scheduledInputs.empty();
}

void MacroPlayer::startPerturbed(size_t inputIndex, int tickOffset) {
    m_perturbInputIndex = static_cast<size_t>(-1);
    m_perturbReleaseIndex = static_cast<size_t>(-1);
    m_tickOffset = tickOffset;

    if (inputIndex < m_data.inputs.size() && tickOffset != 0) {
        size_t pressIndex = inputIndex;

        // If the caller selected a release, locate its matching press.
        if (!m_data.inputs[pressIndex].pressed) {
            for (size_t i = pressIndex; i > 0; --i) {
                auto const& candidate = m_data.inputs[i - 1];
                if (candidate.button == m_data.inputs[pressIndex].button &&
                    candidate.pressed) {
                    pressIndex = i - 1;
                    break;
                }
            }
        }

        if (m_data.inputs[pressIndex].pressed) {
            m_perturbInputIndex = pressIndex;

            // Move the matching release by the same amount so the hold
            // duration is preserved rather than stretching the button hold.
            for (size_t i = pressIndex + 1; i < m_data.inputs.size(); ++i) {
                auto const& candidate = m_data.inputs[i];
                if (candidate.button == m_data.inputs[pressIndex].button &&
                    !candidate.pressed) {
                    m_perturbReleaseIndex = i;
                    break;
                }
            }
        }
    }

    rebuildSchedule();
    m_nextInput = 0;
    m_playing = !m_scheduledInputs.empty() &&
        m_perturbInputIndex < m_data.inputs.size();
}

void MacroPlayer::restart() {
    m_nextInput = 0;
    m_playing = !m_scheduledInputs.empty();
}

void MacroPlayer::stop() {
    m_playing = false;
    m_nextInput = 0;
    m_perturbInputIndex = static_cast<size_t>(-1);
    m_perturbReleaseIndex = static_cast<size_t>(-1);
    m_tickOffset = 0;
    m_scheduledInputs.clear();
}

bool MacroPlayer::isPlaying() const {
    return m_playing;
}

std::vector<MacroInput> MacroPlayer::consumeInputsAtTick(uint64_t tick) {
    std::vector<MacroInput> result;

    if (!m_playing)
        return result;

    while (m_nextInput < m_scheduledInputs.size()) {
        auto const& input = m_scheduledInputs[m_nextInput];
        if (input.tick > tick)
            break;

        result.push_back(input);
        ++m_nextInput;
    }

    // Keep replay alive through the recorded route, even after the final
    // input, so snapshot verification can observe a genuine route rejoin.
    uint64_t finalTick = m_scheduledInputs.empty()
        ? 0
        : m_scheduledInputs.back().tick;
    if (!m_data.snapshots.empty())
        finalTick = std::max(finalTick, m_data.snapshots.back().tick);

    if (m_nextInput >= m_scheduledInputs.size() && tick >= finalTick)
        m_playing = false;

    return result;
}

MacroData const& MacroPlayer::getData() const {
    return m_data;
}

size_t MacroPlayer::getConsumedInputCount() const {
    return m_nextInput;
}

uint64_t MacroPlayer::getPerturbedClickTick() const {
    if (m_perturbInputIndex >= m_data.inputs.size())
        return std::numeric_limits<uint64_t>::max();

    const uint64_t original = m_data.inputs[m_perturbInputIndex].tick;
    if (m_tickOffset < 0) {
        const uint64_t advance = static_cast<uint64_t>(
            -static_cast<int64_t>(m_tickOffset)
        );
        return original > advance ? original - advance : 0;
    }

    const uint64_t delay = static_cast<uint64_t>(m_tickOffset);
    if (original > std::numeric_limits<uint64_t>::max() - delay)
        return std::numeric_limits<uint64_t>::max();
    return original + delay;
}

int MacroPlayer::getPerturbedClickButton() const {
    if (m_perturbInputIndex >= m_data.inputs.size())
        return -1;
    return m_data.inputs[m_perturbInputIndex].button;
}

