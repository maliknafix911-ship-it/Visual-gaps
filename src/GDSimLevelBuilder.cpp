#include "GDSimLevelBuilder.hpp"
#include "GDSimObjectKinds.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <unordered_set>
#include <vector>

using namespace geode::prelude;

namespace visualgaps::gdlevelgen {
namespace {

void addLimitation(LevelBuildReport& report, char const* text) {
    report.fullySupported = false;
    if (!report.limitations.empty()) report.limitations += ", ";
    report.limitations += text;
}

int playerMode(PlayerObject* player) {
    if (!player) return 0;
    if (player->m_isShip) return 1;
    if (player->m_isBall) return 2;
    if (player->m_isBird) return 3;
    if (player->m_isDart) return 4;
    if (player->m_isRobot) return 5;
    if (player->m_isSpider) return 6;
    if (player->m_isSwing) return 7;
    return 0;
}

bool isFlipped(GameObject* object) {
    if (!object) return false;
    double rotation = std::fmod(static_cast<double>(object->getObjectRotation()), 360.0);
    if (rotation < 0.0) rotation += 360.0;
    bool upside = std::fmod(rotation, 90.0) == 0.0
        ? std::fabs(rotation - 180.0) < 1e-6
        : rotation >= 91.0 && rotation <= 269.0;
    return upside != object->isFlipY();
}

int slopeDirection(bool flipX, bool flipY, double rotation) {
    static constexpr int directions[2][2][4] = {
        {{0, 3, 4, 5}, {1, 2, 7, 6}},
        {{2, 1, 6, 7}, {3, 0, 5, 4}}
    };
    int column = 0;
    double r = std::fmod(rotation, 360.0);
    if (r < 0.0) r += 360.0;
    if (std::fabs(r - 180.0) < 1e-6) column = 1;
    else if (std::fabs(r - 90.0) < 1e-6) column = 2;
    else if (std::fabs(r - 270.0) < 1e-6) column = 3;
    return directions[flipX ? 1 : 0][flipY ? 1 : 0][column];
}

template <class Container>
bool inList(Container const& list, GameObject* object) {
    return std::find(list.begin(), list.end(), object) != list.end();
}

void fillGeometry(ObjectRecord& record, GameObject* object) {
    auto position = object->getRealPosition();
    auto rect = object->getObjectRect();

    record.x = position.x;
    record.y = position.y;
    record.x0 = rect.getMinX();
    record.y0 = rect.getMinY();
    record.x1 = rect.getMaxX();
    record.y1 = rect.getMaxY();
    record.rotation = object->getObjectRotation();

    if (record.category == 3 && object->m_objectRadius > 0.f) {
        record.radius = static_cast<double>(object->m_objectRadius) *
            std::max(std::fabs(object->m_scaleX), std::fabs(object->m_scaleY));
        record.x0 = record.x - record.radius;
        record.y0 = record.y - record.radius;
        record.x1 = record.x + record.radius;
        record.y1 = record.y + record.radius;
    } else if (object->m_shouldUseOuterOb) {
        if (auto* oriented = object->getOrientedBox()) {
            record.hasObb = 1;
            for (std::size_t i = 0; i < 4; ++i) {
                record.obb[i * 2] = oriented->m_corners[i].x;
                record.obb[i * 2 + 1] = oriented->m_corners[i].y;
            }
        }
    }
}

void fillSettings(
    GJBaseGameLayer* layer,
    PlayerObject* player,
    SettingsRecord& settings,
    LevelBuildReport& report
) {
    auto* levelSettings = layer->m_levelSettings;
    // Read the effective spawn state after resetLevel(). A Start Position
    // can override the level header's default mode, size, gravity and speed.
    settings.startMode = playerMode(player);
    settings.startMini = player && player->m_vehicleSize != 1.f;
    settings.startUpsideDown = player && player->m_isUpsideDown;

    static constexpr double speeds[] = {0.9, 0.7, 1.1, 1.3, 1.6};
    int speedIndex = levelSettings ? static_cast<int>(levelSettings->m_startSpeed) : 0;
    double configuredSpeed = speedIndex >= 0 && speedIndex < 5
        ? speeds[speedIndex] : 0.9;
    double liveSpeed = player ? static_cast<double>(player->m_playerSpeed) : configuredSpeed;
    settings.startSpeed = liveSpeed >= 0.5 && liveSpeed <= 2.0
        ? liveSpeed : configuredSpeed;

    settings.fixGravityBug = levelSettings && levelSettings->m_fixGravityBug;
    settings.fixRadiusCollision = levelSettings && levelSettings->m_fixRadiusCollision;
    settings.spawnY = player ? player->getPosition().y : 105.0;
    settings.maxGameplayY = 2800.0;
    settings.length = std::max(0.0f, layer->m_levelLength);

    if (layer->m_isPlatformer)
        addLimitation(report, "platformer mode");
    if (layer->m_player2 || (levelSettings &&
        (levelSettings->m_startDual || levelSettings->m_twoPlayerMode)))
        addLimitation(report, "dual mode");
    if (levelSettings && levelSettings->m_dynamicLevelHeight)
        addLimitation(report, "dynamic level height");
    if (!levelSettings)
        addLimitation(report, "missing level settings");
}

bool appendObject(
    GameObject* object,
    GJBaseGameLayer* layer,
    std::vector<ObjectRecord>& records,
    std::unordered_set<GameObject*>& seen,
    LevelBuildReport& report
) {
    if (!object || !seen.insert(object).second || object->m_isNoTouch)
        return true;

    const int id = object->m_objectID;
    auto const* kind = findObjectKind(id);
    const bool isHazard = inList(layer->m_hazardCollisionObjects, object);
    const bool isSolid = inList(layer->m_solidCollisionObjects, object);

    if (object->m_isTrigger) {
        addLimitation(report, "level triggers");
        return true;
    }

    if (!kind && !isHazard && !isSolid) {
        if (typeinfo_cast<EffectGameObject*>(object) ||
            typeinfo_cast<RingObject*>(object))
            addLimitation(report, "unmapped interactive objects");
        return true;
    }

    ObjectRecord record{};
    record.index = static_cast<int32_t>(records.size());
    record.indexed = 1;
    record.flipX = object->isFlipX();
    record.flipY = object->isFlipY();
    record.flipped = isFlipped(object);
    record.passable = object->m_isPassable;
    if (auto* enhanced = typeinfo_cast<EnhancedGameObject*>(object))
        record.multiActivate = enhanced->m_isMultiActivate;

    if (kind) {
        record.category = kind->category;
        record.type = kind->type;
        record.gamemode = kind->gamemode;
        record.speed = kind->speed;
    } else if (isHazard) {
        record.category = 3;
    } else if (isSolid) {
        record.category = 1;
    }

    if (record.type == 1) {
        if (auto* effect = typeinfo_cast<EffectGameObject*>(object))
            record.freeMode = effect->m_cameraIsFreeMode;
    }
    if (record.type == 19 || record.type == 20)
        addLimitation(report, "teleport mechanics");
    if (record.type == 15)
        addLimitation(report, "custom ring settings");
    if (record.type == 26)
        addLimitation(report, "dual portal");

    fillGeometry(record, object);

    if (record.category == 2) {
        record.slopeDirection = slopeDirection(
            record.flipX != 0, record.flipY != 0, record.rotation
        );
        if (record.x1 > record.x0) {
            float ratio = static_cast<float>(
                (record.y1 - record.y0) / (record.x1 - record.x0)
            );
            record.slopeTheta = static_cast<float>(std::atan(ratio));
        }
    }

    if (record.x1 <= record.x0 || record.y1 <= record.y0)
        return true;

    records.push_back(record);
    return true;
}

} // namespace

bool LevelBuilder::build(
    GJBaseGameLayer* layer,
    PlayerObject* player,
    Simulator& simulator,
    LevelBuildReport& report
) {
    simulator.reset();
    report = LevelBuildReport{};
    report.fullySupported = true;

    if (!layer || !player || !layer->m_objects) {
        report.fullySupported = false;
        report.limitations = "missing gameplay objects or player";
        return false;
    }

    SettingsRecord settings{};
    fillSettings(layer, player, settings, report);

    std::vector<ObjectRecord> objects;
    objects.reserve(layer->m_objects->count());
    std::unordered_set<GameObject*> seen;
    seen.reserve(layer->m_objects->count());

    for (unsigned int i = 0; i < layer->m_objects->count(); ++i) {
        auto* object = typeinfo_cast<GameObject*>(layer->m_objects->objectAtIndex(i));
        appendObject(object, layer, objects, seen, report);
    }

    // The game's collision lists are authoritative. Include any collision
    // objects omitted from the general object array.
    for (auto* object : layer->m_solidCollisionObjects)
        appendObject(object, layer, objects, seen, report);
    for (auto* object : layer->m_hazardCollisionObjects)
        appendObject(object, layer, objects, seen, report);

    if (objects.empty()) {
        report.fullySupported = false;
        report.limitations = "no collidable objects found";
        return false;
    }

    report.objectCount = objects.size();
    if (settings.length <= 0.0) {
        for (auto const& object : objects)
            settings.length = std::max(settings.length, object.x1);
    }

    if (!simulator.create(objects, settings)) {
        report.fullySupported = false;
        if (!report.limitations.empty()) report.limitations += ", ";
        report.limitations += "simulator ABI unavailable";
        return false;
    }

    return true;
}

} // namespace visualgaps::gdlevelgen
