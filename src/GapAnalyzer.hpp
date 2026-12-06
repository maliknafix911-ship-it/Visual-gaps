
#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

struct GapSample {
    // Index of the press event in MacroData::inputs. This keeps timing
    // windows separate for each input instead of mixing every click together.
    std::size_t inputIndex = static_cast<std::size_t>(-1);
    uint64_t baselineTick = 0;
    int timingOffset = 0;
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

struct InputFrameWindow {
    int firstOffset = 0;
    int lastOffset = 0;
    GapResult result = GapResult::Unverified;
    std::size_t testedSamples = 0;
};

class GapAnalyzer {
public:
    void clear();

    void beginAttempt(\n        std::size_t inputIndex = static_cast<std::size_t>(-1),\n        uint64_t baselineTick = 0,\n        int timingOffset = 0\n    );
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

    std::vector<GapSample> const& getSamples() const;\n\n    // Consecutive tested timing offsets for one recorded input. Unknown\n    // offsets are deliberately not filled in or assumed safe.\n    std::vector<InputFrameWindow> getFrameWindows(std::size_t inputIndex) const;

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
