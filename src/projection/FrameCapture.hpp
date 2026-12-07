#pragma once
#include <cstdint>
#include <vector>

namespace vg::projection {

// A sample is emitted once for each settled simulation tick. Coordinates must be
// converted to PlayLayer/object-layer coordinates before this record is created.
struct PlayerSample {
    std::uint32_t tick = 0;
    std::uint32_t branch = 0;
    float x = 0.f, y = 0.f;
    float left = 0.f, right = 0.f, bottom = 0.f, top = 0.f;
    float velocityX = 0.f, velocityY = 0.f;
    std::uint8_t mode = 0;
    bool upsideDown = false;
    bool grounded = false;
    bool alive = true;
};

enum class BranchVerdict : std::uint8_t {
    Unknown, Survived, Recovered, Died, Desynced
};

struct BranchTrace {
    std::uint32_t id = 0;
    std::uint32_t inputIndex = 0;
    std::int32_t inputFrameDelta = 0;
    BranchVerdict verdict = BranchVerdict::Unknown;
    std::vector<PlayerSample> samples;
};

// The frame-window analyzer owns branch execution. The adapter only collects
// samples while a branch is actively being tested; it must never advance physics.
class FrameCapture {
public:
    void beginBranch(std::uint32_t id, std::uint32_t inputIndex,
                     std::int32_t inputFrameDelta);
    void record(PlayerSample const& sample);
    void finishBranch(BranchVerdict verdict);
    void clear();

    bool capturing() const { return m_capturing; }
    std::vector<BranchTrace> const& branches() const { return m_branches; }

private:
    bool m_capturing = false;
    BranchTrace m_current{};
    std::vector<BranchTrace> m_branches;
};

} // namespace vg::projection
