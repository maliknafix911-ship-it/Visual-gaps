
#pragma once

#include <Geode/Geode.hpp>
#include <cstdint>
#include <vector>

struct GapSample {
    uint64_t clickTick = 0;

    float x = 0.f;
    float y = 0.f;

    bool survived = false;
    bool returnedToRoute = false;
};

class GapAnalyzer {
public:
    void clear();

    void addSample(GapSample const& sample);

    std::vector<GapSample> const& getSamples() const;

    bool isSafe(GapSample const& sample) const;

private:
    std::vector<GapSample> m_samples;
};
