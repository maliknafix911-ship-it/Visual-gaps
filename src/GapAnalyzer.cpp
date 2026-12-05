
#include "GapAnalyzer.hpp"

#include <algorithm>

void GapAnalyzer::clear() {
    m_samples.clear();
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
    return sample.survived &&
           sample.returnedToRoute;
}

GapResult GapAnalyzer::classify(
    GapSample const& sample
) const {
    if (sample.survived && sample.returnedToRoute) {
        return GapResult::Safe;
    }

    if (!sample.survived || !sample.returnedToRoute) {
        return GapResult::Lethal;
    }

    return GapResult::Unverified;
}

std::vector<GapSample> GapAnalyzer::getSafeSamples() const {
    std::vector<GapSample> result;

    for (auto const& sample : m_samples) {
        if (classify(sample) == GapResult::Safe) {
            result.push_back(sample);
        }
    }

    return result;
}

std::vector<GapSample> GapAnalyzer::getLethalSamples() const {
    std::vector<GapSample> result;

    for (auto const& sample : m_samples) {
        if (classify(sample) == GapResult::Lethal) {
            result.push_back(sample);
        }
    }

    return result;
}

bool GapAnalyzer::getTestedTickRange(
    uint64_t& firstTick,
    uint64_t& lastTick
) const {
    if (m_samples.empty())
        return false;

    firstTick = m_samples.front().clickTick;
    lastTick = m_samples.back().clickTick;

    return true;
}

size_t GapAnalyzer::getSampleCount() const {
    return m_samples.size();
}
