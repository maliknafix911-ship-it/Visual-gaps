# Frame-counter-driven spatial projections

## Goal

The Anticroom-derived frame-window analyzer is the authority for *which input
timings are tested*. Visual Gaps must collect the spatial player states produced
by those tests. Do not generate geometry by expanding frame-window widths into
arbitrary rectangles.

## Evidence from the upstream implementations

- GucciBot's pinned analyzer exposes `FrameWindowAnalyzer::tick(PlayLayer*)`,
  `render(PlayLayer*)`, `FrameWindowMark::position`, and time-based /
  recovery-range algorithms. The mark position is a UI anchor, not a full
  trajectory.
- The compatibility shim states that the analyzer's trail buffer records
  per-frame player hitboxes, collisions, spider dashes and kills.
- GucciBot's updater calls `TrailBuffer::saveTick(pl)` once per settled frame
  while alive. This is a real-run trail capture, not automatically a complete
  per-branch projection feed.
- gdsolver's DP state contains position/velocity/mode/held/grounded/gravity
  state, but its current exposed bridge is oriented around its own solver
  session/checkpoints and is not a drop-in callback that yields every branch's
  player rectangle.

## Implemented analyzer-side capture patch

A pinned, modified source copy is now stored at
`third_party/guccibot-framewindow/`. Its `FrameWindowAnalyzer::stepToward`
records the actual player state immediately after each completed physics step.
The patch writes both players' positions and hitbox rectangles to a per-run CSV
inside the Geode save directory:

`frame-projections/frame-counter-positions-<timestamp>.csv`

The CSV includes run generation, analyzer leg, stage, phase, shift mode, input
index and original input frame, signed shift slots, sub-tick resolution, target
frame, current tick, player slot, position, hitbox edges, velocity, gamemode,
gravity orientation, grounded/alive state and mini-size state.

To avoid gaps in the projected path, the patched analyzer disables batched
physics stepping while trace capture is enabled. This deliberately trades
analysis speed for one sample per simulated tick. The stream is flushed every
512 player samples and closed on every analyzer finish/cancel path.

Stage values are the analyzer's enum order: Idle, Capture, ResolveSetup,
Advance, Snapshot, Probe, Recover, Rewind, Dependent, Suggest, Finish.
Phase values: Nominal, Earlier, Later, Subframe.
Shift mode values: Retime, Buffer, Steer.

This is an actual source modification to the pinned analyzer copy. It is not
yet part of a buildable Visual Gaps binary: the current Visual Gaps branch does
not yet contain the Geode project scaffold or the GucciBot/Silicate runtime
dependencies needed to compile this upstream analyzer. The capture patch must
be integrated with those runtime APIs before it can run in-game.

## Required renderer integration seam

1. Hook the analyzer at the exact point each timing branch starts, advances one
   settled physics tick, and ends. Assign a stable branch id and record the
   tested input index plus signed frame/subtick offset.
2. During each branch tick, read the actual simulated PlayerObject state after
   physics and collision resolution. Emit one `PlayerSample` with world position,
   actual hitbox edges, velocity, mode, gravity, grounded/alive flags and tick.
3. Do not collect only the live attempt's TrailBuffer. Analyzer branches must
   be tagged separately; otherwise samples from different retimings are mixed.
4. Mark branch verdict only after the analyzer's own test completes. Keep
   `Survived` distinct from `Recovered`: green requires the analyzer's
   recovery-range criterion (or equivalent verified return to the baseline
   continuation), not merely staying alive for a short horizon.
5. Convert captured rectangles into the same PlayLayer/object-layer coordinate
   system used by the projection renderer. Preserve tick and branch identity.
6. For each level-space cell/tick, aggregate all tested branches:
   - green: at least one verified surviving-and-recovering branch reaches it;
   - red: tested branch occupancy is lethal, or the analyzer proves the tested
     timing cannot recover; do not paint untested space red;
   - unknown: not tested / insufficient evidence; leave transparent.
7. Keep the blue trail separate: it is the real player's historical hitbox
   samples during the current attempt. Clear it on death/attempt reset.

## Important limitation

The analyzer's `FrameWindowMark` remains a timing-window result, not a full
trajectory. The patched analyzer now saves the actual per-tick states for each
simulation leg. The next missing step is to consume the CSV (or expose the same
records directly in memory) in Visual Gaps' renderer, associate each leg with
its final survival/recovery verdict, and verify the coordinate transform in a
real level.

## gdsolver's role

Treat gdsolver as a separate candidate backend for reachable-state exploration,
not as the source of Anticroom's timing windows. First validate its model and
bridge against the target GD version and game modes. If it is used, adapt its
state output into the same `PlayerSample` contract; avoid running two
independent physics engines for the same branch.
