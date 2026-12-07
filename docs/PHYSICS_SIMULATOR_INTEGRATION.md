# Physics simulator integration

Visual Gaps now vendors the C++ simulator core from
[kholkink/gd-levelgen](https://github.com/kholkink/gd-levelgen), under its MIT
license. The original upstream source is preserved at
`src/third_party/gdlevelgen/gdsim.cpp`; the upstream license is included in
`THIRD_PARTY_LICENSES/gd-levelgen-MIT.txt`.

## What is integrated

- The upstream GD 2.2081 C++ physics and path-search implementation is part of
  the Geode shared-library build.
- `gdsim.h` declares the upstream packed C ABI records.
- `PhysicsSimulator` provides RAII ownership and a typed path-search wrapper.
- The simulator translation unit is compiled with floating-point contraction
  disabled and fast-math disabled, matching the upstream determinism requirement.

## What is not complete yet

This is the native engine integration layer, not yet the finished in-game
projection. The next required piece is a verified adapter from Geometry Dash's
loaded `GameObject` instances and level start settings into the upstream
`VGSimObjectRecord` / `VGSimSettingsRecord` structures. The upstream
preparation logic normally lives in Python and uses its extracted 2.2081 object
metadata table; Visual Gaps must port that conversion to C++ before using the
simulator output to draw reachable corridors.

The upstream simulator models all eight classic game modes, but its README
also documents unsupported modern object transformations and trigger types.
Visual Gaps must not label those areas as verified-safe until that coverage is
implemented and validated against real gameplay traces.
