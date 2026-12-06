
#include "MacroPlayer.hpp"

#include <algorithm>
#include <fstream>
#include <iomanip>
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
    std::ifstream file(path.string());

    if (!file.is_open())
        return false;

    MacroData loaded;
    std::string line;

    if (!std::getline(file, line) || line != "VGAPSM1")
        return false;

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

            if (!(stream >> input.tick
                        >> input.button
                        >> input.pressed)) {
                return false;
            }

            loaded.inputs.push_back(input);
        }
        else if (type == 'S') {
            MacroSnapshot snapshot;

            if (!(stream >> snapshot.tick
                        >> snapshot.x
                        >> snapshot.y
                        >> snapshot.yVelocity
                        >> snapshot.rotation
                        >> snapshot.isDead)) {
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
    m_nextInput = 0;
    m_playing = false;

    return true;
}

void MacroPlayer::start() {
    m_perturbInputIndex = static_cast<size_t>(-1);
    m_tickOffset = 0;
    m_nextInput = 0;
    m_playing = !m_data.inputs.empty();
}

void MacroPlayer::startPerturbed(size_t inputIndex, int tickOffset) {
    m_nextInput = 0;
    m_perturbInputIndex = inputIndex;
    m_tickOffset = tickOffset;
    m_playing = !m_data.inputs.empty() &&
        inputIndex < m_data.inputs.size() && tickOffset != 0;
}

void MacroPlayer::restart() {
    m_nextInput = 0;
    m_playing = !m_data.inputs.empty();
}

void MacroPlayer::stop() {
    m_playing = false;
    m_nextInput = 0;
    m_perturbInputIndex = static_cast<size_t>(-1);
    m_tickOffset = 0;
}

bool MacroPlayer::isPlaying() const {
    return m_playing;
}

std::vector<MacroInput> MacroPlayer::consumeInputsAtTick(
    uint64_t tick
) {
    std::vector<MacroInput> result;

    if (!m_playing)
        return result;

    while (m_nextInput < m_data.inputs.size()) {
        auto const& input = m_data.inputs[m_nextInput];

        uint64_t scheduledTick = input.tick;
        if (m_nextInput == m_perturbInputIndex) {
            if (m_tickOffset < 0) {
                const uint64_t advance = static_cast<uint64_t>(-m_tickOffset);
                scheduledTick = scheduledTick > advance ? scheduledTick - advance : 0;
            } else {
                scheduledTick += static_cast<uint64_t>(m_tickOffset);
            }
        }

        if (scheduledTick > tick)
            break;

        result.push_back(input);
        ++m_nextInput;
    }

    if (m_nextInput >= m_data.inputs.size())
        m_playing = false;

    return result;
}

MacroData const& MacroPlayer::getData() const {
    return m_data;
}

size_t MacroPlayer::getConsumedInputCount() const {
    return m_nextInput;
}
