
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
    snapshot.yVelocity = static_cast<float>(player->m_yVelocity);
    snapshot.xVelocity = static_cast<float>(player->getCurrentXVelocity());
    snapshot.rotation = player->getRotation();

    auto hitbox = player->getObjectRect();
    snapshot.hitboxX = hitbox.origin.x;
    snapshot.hitboxY = hitbox.origin.y;
    snapshot.hitboxWidth = hitbox.size.width;
    snapshot.hitboxHeight = hitbox.size.height;

    if (player->m_isShip) snapshot.mode = 1;
    else if (player->m_isBall) snapshot.mode = 2;
    else if (player->m_isBird) snapshot.mode = 3;
    else if (player->m_isDart) snapshot.mode = 4;
    else if (player->m_isRobot) snapshot.mode = 5;
    else if (player->m_isSpider) snapshot.mode = 6;
    else if (player->m_isSwing) snapshot.mode = 7;
    else snapshot.mode = 0;

    snapshot.upsideDown = player->m_isUpsideDown;
    snapshot.mini = player->m_vehicleSize != 1.f;
    snapshot.onGround = player->m_isOnGround;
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

    file << "VGAPSM2\n";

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
             << snapshot.xVelocity << " "
             << snapshot.rotation << " "
             << snapshot.hitboxX << " "
             << snapshot.hitboxY << " "
             << snapshot.hitboxWidth << " "
             << snapshot.hitboxHeight << " "
             << snapshot.mode << " "
             << snapshot.upsideDown << " "
             << snapshot.mini << " "
             << snapshot.onGround << " "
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
