#include "GDSimCore.hpp"

#include <utility>
#include <limits>

extern "C" {
int gd_abi_version();
int gd_obj_rec_size();
int gd_state_view_size();
void* gd_level_new(void const* objects, int count, void const* settings);
void gd_level_set_engine(
    void* level, void const* triggers, int triggerCount,
    int32_t const* triggerGroups, int32_t const* triggerOffsets,
    void const* sets, int setCount, int32_t const* setGroups,
    int32_t const* setGroupOffsets, int32_t const* setObjects,
    int32_t const* setObjectOffsets
);
void gd_level_free(void* level);
void* gd_initial(void* level);
void* gd_step(void* level, void* state, int held);
int gd_reachability(void* level, double goalX, int maxTicks, int maxFrontier, double timeLimit, void* output, int outputCapacity, int* outputCount, int* ticksSimulated, int* frontierPeak, int* completed);
void gd_state_free(void* state);
int gd_state_view(void* level, void* state, void* output);
int gd_find_path(
    void* level, double goalX, int maxTicks, int inputPeriod,
    int maxFrontier, double timeLimit, int useBuckets,
    void* output, uint8_t* inputs, int inputCapacity
);
}

namespace visualgaps::gdlevelgen {

static_assert(sizeof(ObjectRecord) == 296, "gd-levelgen ObjRec ABI mismatch");
static_assert(sizeof(SettingsRecord) == 56, "gd-levelgen SettingsRec ABI mismatch");
static_assert(sizeof(TriggerRecord) == 80, "gd-levelgen TrigRec ABI mismatch");
static_assert(sizeof(SetRecord) == 24, "gd-levelgen SetRec ABI mismatch");
static_assert(sizeof(StateView) == 2488, "gd-levelgen StateView ABI mismatch");

Simulator::~Simulator() { reset(); }

Simulator::Simulator(Simulator&& other) noexcept : m_level(other.m_level) {
    other.m_level = nullptr;
}

Simulator& Simulator::operator=(Simulator&& other) noexcept {
    if (this != &other) {
        reset();
        m_level = other.m_level;
        other.m_level = nullptr;
    }
    return *this;
}

bool Simulator::isAvailable() {
    return gd_abi_version() == 2 &&
        gd_obj_rec_size() == static_cast<int>(sizeof(ObjectRecord)) &&
        gd_state_view_size() == static_cast<int>(sizeof(StateView));
}

bool Simulator::create(
    std::vector<ObjectRecord> const& objects,
    SettingsRecord const& settings
) {
    reset();
    if (!isAvailable() || objects.size() > static_cast<size_t>(std::numeric_limits<int>::max()))
        return false;
    m_level = gd_level_new(
        objects.empty() ? nullptr : objects.data(),
        static_cast<int>(objects.size()), &settings
    );
    return m_level != nullptr;
}

void Simulator::setTriggerEngine(
    std::vector<TriggerRecord> const& triggers,
    std::vector<int32_t> const& triggerGroups,
    std::vector<int32_t> const& triggerOffsets,
    std::vector<SetRecord> const& sets,
    std::vector<int32_t> const& setGroups,
    std::vector<int32_t> const& setGroupOffsets,
    std::vector<int32_t> const& setObjects,
    std::vector<int32_t> const& setObjectOffsets
) {
    if (!m_level) return;
    gd_level_set_engine(
        m_level, triggers.empty() ? nullptr : triggers.data(),
        static_cast<int>(triggers.size()),
        triggerGroups.empty() ? nullptr : triggerGroups.data(),
        triggerOffsets.empty() ? nullptr : triggerOffsets.data(),
        sets.empty() ? nullptr : sets.data(), static_cast<int>(sets.size()),
        setGroups.empty() ? nullptr : setGroups.data(),
        setGroupOffsets.empty() ? nullptr : setGroupOffsets.data(),
        setObjects.empty() ? nullptr : setObjects.data(),
        setObjectOffsets.empty() ? nullptr : setObjectOffsets.data()
    );
}

void* Simulator::initialState() const {
    return m_level ? gd_initial(m_level) : nullptr;
}

void* Simulator::step(void* state, bool held) const {
    return m_level && state ? gd_step(m_level, state, held ? 1 : 0) : nullptr;
}

bool Simulator::readState(void* state, StateView& output) const {
    return m_level && state && gd_state_view(m_level, state, &output) == 0;
}

bool Simulator::simulateReachability(
    double goalX, int maxTicks, int maxFrontier, double timeLimit,
    int maxSamples, std::vector<ReachabilitySample>& samples,
    int& ticksSimulated, int& frontierPeak, bool& completed
) const {
    samples.clear();
    ticksSimulated = 0;
    frontierPeak = 0;
    completed = false;
    if (!m_level || maxTicks <= 0 || maxFrontier <= 0 || maxSamples <= 0)
        return false;

    samples.resize(static_cast<size_t>(maxSamples));
    int count = 0;
    int finished = 0;
    int result = gd_reachability(
        m_level, goalX, maxTicks, maxFrontier, timeLimit,
        samples.data(), maxSamples, &count, &ticksSimulated,
        &frontierPeak, &finished
    );
    if (result != 0 || count < 0 || count > maxSamples) {
        samples.clear();
        return false;
    }
    samples.resize(static_cast<size_t>(count));
    completed = finished != 0;
    return true;
}

bool Simulator::findPath(
    double goalX, int maxTicks, int inputPeriod, int maxFrontier,
    double timeLimit, bool useBuckets, SearchOutput& output,
    std::vector<uint8_t>& inputs
) const {
    if (!m_level || maxTicks <= 0 || inputPeriod <= 0 || maxFrontier <= 0)
        return false;
    inputs.assign(static_cast<size_t>(maxTicks) + 1, 0);
    int overflow = gd_find_path(
        m_level, goalX, maxTicks, inputPeriod, maxFrontier, timeLimit,
        useBuckets ? 1 : 0, &output, inputs.data(),
        static_cast<int>(inputs.size())
    );
    if (overflow) return false;
    inputs.resize(static_cast<size_t>(output.inputCount));
    return true;
}

void Simulator::freeState(void* state) const {
    if (state) gd_state_free(state);
}

void Simulator::reset() {
    if (m_level) gd_level_free(m_level);
    m_level = nullptr;
}

} // namespace visualgaps::gdlevelgen
