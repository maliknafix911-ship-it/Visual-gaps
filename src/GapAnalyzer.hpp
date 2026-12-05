
#pragma once

#include <cstdint>
#include <vector>

struct GapSample {
    uint64_t clickTick = 0;

    float x = 0.f;
    float y = 0.f;

    bool survived = false;
    bool returnedToRoute = false;
};

enum class GapResult {
    Unverified,
    Safe,
    Lethal
};

class GapAnalyzer {
public:
    void clear();

    void addSample(GapSample const& sample);

    std::vector<GapSample> const& getSamples() const;

    bool isSafe(GapSample const& sample) const;

    GapResult classify(GapSample const& sample) const;

    std::vector<GapSample> getSafeSamples() const;

    std::vector<GapSample> getLethalSamples() const;

    bool getTestedTickRange(
        uint64_t& firstTick,
        uint64_t& lastTick
    ) const;

    size_t getSampleCount() const;

private:
    std::vector<GapSample> m_samples;
};
