
#include "GapAnalyzer.hpp"

void GapAnalyzer::clear() {
    m_samples.clear();
}

void GapAnalyzer::addSample(
    GapSample const& sample
) {
    m_samples.push_back(sample);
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
