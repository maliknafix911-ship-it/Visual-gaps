
#include "MacroPlayer.hpp"

#include <fstream>
#include <iomanip>
#include <sstream>

bool MacroPlayer::load(
    std::string const& filename
) {
    stop();

    auto path = Mod::get()->getSaveDir() / filename;
    std::ifstream file(path.string());

    if (!file.is_open())
        return false;

    MacroData loaded;
    std::string line;

    if (!std::getline(file, line) || line != "VGAPSM1")
        return false;

    while (std::getline(file, line)) {
        std::istringstream stream(line);
        char type = 0;

        if (!(stream >> type))
            continue;

        if (type == 'L') {
            stream >> loaded.levelID
                   >> std::quoted(loaded.levelName);
        }
        else if (type == 'I') {
            MacroInput input;

            if (stream >> input.tick
                       >> input.button
                       >> input.pressed) {
                loaded.inputs.push_back(input);
            }
        }
        else if (type == 'S') {
            MacroSnapshot snapshot;

            if (stream >> snapshot.tick
                       >> snapshot.x
                       >> snapshot.y
                       >> snapshot.yVelocity
                       >> snapshot.rotation
                       >> snapshot.isDead) {
                loaded.snapshots.push_back(snapshot);
            }
        }
    }

    if (file.bad())
        return false;

    m_data = std::move(loaded);
    return true;
}

void MacroPlayer::start() {
    m_nextInput = 0;
    m_playing = !m_data.inputs.empty();
}

void MacroPlayer::stop() {
    m_playing = false;
    m_nextInput = 0;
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

        if (input.tick > tick)
            break;

        if (input.tick == tick)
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
