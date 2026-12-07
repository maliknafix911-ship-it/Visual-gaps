
#include "GapAnalyzer.hpp"

#include <algorithm>

GapAnalyzer& getGapAnalyzer() {
    static GapAnalyzer analyzer;
    return analyzer;
}

void GapAnalyzer::clear() {
    m_samples.clear();
    m_currentAttempt = GapSample{};
    m_attemptActive = false;
    m_hasClick = false;
    m_routeRecovered = false;
}

void GapAnalyzer::beginAttempt(
    std::size_t inputIndex, uint64_t baselineTick, int timingOffset
) {
    m_currentAttempt = GapSample{};
    m_currentAttempt.inputIndex = inputIndex;
    m_currentAttempt.baselineTick = baselineTick;
    m_currentAttempt.timingOffset = timingOffset;
    m_attemptActive = true;
    m_hasClick = false;
    m_routeRecovered = false;
}

void GapAnalyzer::cancelAttempt() {
    m_attemptActive = false;
    m_hasClick = false;
    m_routeRecovered = false;
    m_currentAttempt = GapSample{};
}

void GapAnalyzer::noteClick(
    uint64_t tick,
    float x,
    float y
) {
    if (!m_attemptActive || m_hasClick)
        return;

    m_currentAttempt.clickTick = tick;
    m_currentAttempt.x = x;
    m_currentAttempt.y = y;

    m_currentAttempt.hasClick = true;
    m_hasClick = true;
}

GapResult GapAnalyzer::finishAttempt(
    bool survived,
    bool completed
) {
    if (!m_attemptActive)
        return GapResult::Unverified;

    m_currentAttempt.tested = true;
    m_currentAttempt.survived = survived;
    m_currentAttempt.completed = completed;

    // A completed run is a successful whole-level attempt.
    // Route-return analysis will be handled separately.
    m_currentAttempt.returnedToRoute = m_routeRecovered;

    GapResult result = classify(m_currentAttempt);

    addSample(m_currentAttempt);

    m_attemptActive = false;
    m_hasClick = false;
    m_currentAttempt = GapSample{};

    return result;
}

bool GapAnalyzer::isAttemptActive() const {
    return m_attemptActive;
}

bool GapAnalyzer::hasClick() const {
    return m_hasClick;
}

uint64_t GapAnalyzer::getCurrentClickTick() const {
    return m_currentAttempt.clickTick;
}

void GapAnalyzer::markRouteRecovered() {
    if (m_attemptActive && m_hasClick)
        m_routeRecovered = true;
}

void GapAnalyzer::addSample(
    GapSample const& sample
) {
    m_samples.push_back(sample);

    std::stable_sort(
        m_samples.begin(),
        m_samples.end(),
        [](GapSample const& a, GapSample const& b) {
            return a.clickTick < b.clickTick;
        }
    );
}

std::vector<GapSample> const& GapAnalyzer::getSamples() const {
    return m_samples;
}

bool GapAnalyzer::isSafe(
    GapSample const& sample
) const {
    return classify(sample) == GapResult::Safe;
}

GapResult GapAnalyzer::classify(
    GapSample const& sample
) const {
    if (!sample.tested || !sample.hasClick)
        return GapResult::Unverified;

    if (!sample.survived)
        return GapResult::Lethal;

    // Survival alone is not enough: a shifted click is green only after
    // the replay demonstrably rejoins the recorded baseline route.
    if (sample.returnedToRoute)
        return GapResult::Safe;

    // Surviving without rejoining the baseline is not safe for the route.
    // Keep it distinct from a death in the data, but render it red as an
    // unrecoverable timing variation.
    return GapResult::Diverged;
}

std::vector<GapSample> GapAnalyzer::getSafeSamples() const {
    std::vector<GapSample> result;

    for (auto const& sample : m_samples) {
        if (classify(sample) == GapResult::Safe)
            result.push_back(sample);
    }

    return result;
}

std::vector<GapSample> GapAnalyzer::getLethalSamples() const {
    std::vector<GapSample> result;

    for (auto const& sample : m_samples) {
        if (classify(sample) == GapResult::Lethal)
            result.push_back(sample);
    }

    return result;
}

std::vector<GapSample> GapAnalyzer::getUnsafeSamples() const {
    std::vector<GapSample> result;

    for (auto const& sample : m_samples) {
        auto resultType = classify(sample);
        if (resultType == GapResult::Lethal || resultType == GapResult::Diverged)
            result.push_back(sample);
    }

    return result;
}

bool GapAnalyzer::getTestedTickRange(
    uint64_t& firstTick,
    uint64_t& lastTick
) const {
    bool found = false;

    for (auto const& sample : m_samples) {
        if (!sample.tested || !sample.hasClick)
            continue;

        if (!found) {
            firstTick = sample.clickTick;
            lastTick = sample.clickTick;
            found = true;
        }
        else {
            firstTick = std::min(firstTick, sample.clickTick);
            lastTick = std::max(lastTick, sample.clickTick);
        }
    }

    return found;
}

std::vector<InputFrameWindow> GapAnalyzer::getFrameWindows(
    std::size_t inputIndex
) const {
    std::vector<GapSample> ordered;
    for (auto const& sample : m_samples) {
        if (sample.inputIndex == inputIndex && sample.tested && sample.hasClick)
            ordered.push_back(sample);
    }
    std::stable_sort(ordered.begin(), ordered.end(),
        [](GapSample const& a, GapSample const& b) {
            return a.timingOffset < b.timingOffset;
        });

    std::vector<InputFrameWindow> windows;
    for (auto const& sample : ordered) {
        const GapResult result = classify(sample);
        if (!windows.empty() && windows.back().result == result &&
            sample.timingOffset <= windows.back().lastOffset + 1) {
            windows.back().lastOffset = std::max(
                windows.back().lastOffset, sample.timingOffset
            );
            ++windows.back().testedSamples;
        } else {
            windows.push_back({sample.timingOffset, sample.timingOffset, result, 1});
        }
    }
    return windows;
}

std::size_t GapAnalyzer::getSampleCount() const {
    return m_samples.size();
}
