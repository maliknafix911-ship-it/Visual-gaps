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

## Required integration seam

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

The analyzer's visible `FrameWindowMark` gives timing bands and a position
anchor. It does not by itself expose every simulated position for every
retimed branch. The branch capture hook is the essential missing integration.
Do not claim full spatial projections until this hook is wired into the
analyzer's simulation loop and verified against a recorded run.

## gdsolver's role

Treat gdsolver as a separate candidate backend for reachable-state exploration,
not as the source of Anticroom's timing windows. First validate its model and
bridge against the target GD version and game modes. If it is used, adapt its
state output into the same `PlayerSample` contract; avoid running two
independent physics engines for the same branch.
