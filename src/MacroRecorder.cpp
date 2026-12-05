
#include "MacroRecorder.hpp"

#include <fstream>
#include <iomanip>
#include <limits>
#include <utility>

static uint64_t g_macroTick = 0;

MacroRecorder& getMacroRecorder() {
    static MacroRecorder recorder;
    return recorder;
}

uint64_t getMacroTick() {
    return g_macroTick;
}

void resetMacroTick() {
    g_macroTick = 0;
}

void advanceMacroTick(uint64_t amount) {
    g_macroTick += amount;
}

void MacroRecorder::start(
    int levelID,
    std::string levelName
) {
    m_data = MacroData{};
    m_data.levelID = levelID;
    m_data.levelName = std::move(levelName);

    resetMacroTick();
    m_recording = true;
}

void MacroRecorder::stop() {
    m_recording = false;
}

void MacroRecorder::recordInput(
    uint64_t tick,
    int button,
    bool pressed
) {
    if (!m_recording)
        return;

    m_data.inputs.push_back({
        tick,
        button,
        pressed
    });
}

void MacroRecorder::recordSnapshot(
    uint64_t tick,
    PlayerObject* player
) {
    if (!m_recording || !player)
        return;

    auto pos = player->getPosition();

    MacroSnapshot snapshot;
    snapshot.tick = tick;
    snapshot.x = pos.x;
    snapshot.y = pos.y;
    snapshot.yVelocity = player->m_yVelocity;
    snapshot.rotation = player->getRotation();
    snapshot.isDead = player->m_isDead;

    m_data.snapshots.push_back(snapshot);
}

bool MacroRecorder::save(
    std::string const& filename
) const {
    if (m_recording || filename.empty())
        return false;

    auto path = Mod::get()->getSaveDir() / filename;

    std::ofstream file(path.string());

    if (!file.is_open())
        return false;

    file << "VGAPSM1\n";

    file << "L "
         << m_data.levelID << " "
         << std::quoted(m_data.levelName)
         << "\n";

    for (auto const& input : m_data.inputs) {
        file << "I "
             << input.tick << " "
             << input.button << " "
             << input.pressed << "\n";
    }

    // Preserve enough digits to reconstruct each float accurately.
    file << std::setprecision(
        std::numeric_limits<float>::max_digits10
    );

    for (auto const& snapshot : m_data.snapshots) {
        file << "S "
             << snapshot.tick << " "
             << snapshot.x << " "
             << snapshot.y << " "
             << snapshot.yVelocity << " "
             << snapshot.rotation << " "
             << snapshot.isDead << "\n";
    }

    file.flush();

    if (!file.good())
        return false;

    file.close();
    return !file.fail();
}

bool MacroRecorder::isRecording() const {
    return m_recording;
}

MacroData const& MacroRecorder::getData() const {
    return m_data;
}
