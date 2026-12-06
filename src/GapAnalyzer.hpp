
#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

struct GapSample {
    uint64_t clickTick = 0;

    float x = 0.f;
    float y = 0.f;

    bool survived = false;
    bool returnedToRoute = false;

    // True only after an attempt has a final outcome.
    bool tested = false;

    // True when a first injected press was observed.
    bool hasClick = false;

    // True when the whole level was completed.
    bool completed = false;
};

enum class GapResult {
    Unverified,
    Safe,
    Lethal,
    Diverged
};

class GapAnalyzer {
public:
    void clear();

    void beginAttempt();
    void cancelAttempt();

    void noteClick(
        uint64_t tick,
        float x,
        float y
    );

    GapResult finishAttempt(
        bool survived,
        bool completed
    );

    bool isAttemptActive() const;
    bool hasClick() const;
    uint64_t getCurrentClickTick() const;
    void markRouteRecovered();

    void addSample(GapSample const& sample);

    std::vector<GapSample> const& getSamples() const;

    bool isSafe(GapSample const& sample) const;

    GapResult classify(GapSample const& sample) const;

    std::vector<GapSample> getSafeSamples() const;

    std::vector<GapSample> getLethalSamples() const;
    std::vector<GapSample> getUnsafeSamples() const;

    bool getTestedTickRange(
        uint64_t& firstTick,
        uint64_t& lastTick
    ) const;

    std::size_t getSampleCount() const;

private:
    std::vector<GapSample> m_samples;

    GapSample m_currentAttempt;

    bool m_attemptActive = false;
    bool m_hasClick = false;
    bool m_routeRecovered = false;
};

GapAnalyzer& getGapAnalyzer();
