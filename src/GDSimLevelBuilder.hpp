#pragma once

#include "GDSimCore.hpp"

#include <Geode/Geode.hpp>
#include <string>

namespace visualgaps::gdlevelgen {

struct LevelBuildReport {
    bool fullySupported = false;
    std::size_t objectCount = 0;
    std::string limitations;
};

// Converts the live 2.2081 level objects into gd-levelgen's physics records.
// The core can still be constructed for unsupported levels, but its results
// must not be used to label those levels safe.
class LevelBuilder {
public:
    static bool build(
        GJBaseGameLayer* layer,
        PlayerObject* player,
        Simulator& simulator,
        LevelBuildReport& report
    );
};

} // namespace visualgaps::gdlevelgen
