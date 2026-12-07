# Anticroom frame-window analyzer: Visual Gaps position capture patch

This directory contains a pinned copy of GucciBot's Anticroom-derived frame-window analyzer, modified for Visual Gaps to persist the player states produced by the analyzer's own simulation.

Upstream: https://github.com/Nigelx1/GucciBot
Pinned upstream commit: e7e1d9aef3b621792f3986a6d6199005f9ea74d9
Original analyzer attribution: anticroom (Silicate analyzer source ported near-verbatim by GucciBot)
License: GPL-3.0 (see LICENSE)

## What this patch changes

- Adds a CSV trace under the Geode mod save directory: `frame-projections/frame-counter-positions-<timestamp>.csv`.
- Records both players after each completed physics step, not just one center point per click.
- Saves tick/frame, player position, actual `getObjectRect()` hitbox edges, velocity, mode, gravity orientation, grounded/alive state, input index, signed timing shift, sub-tick resolution, analyzer stage, phase and leg ID.
- Records the capture pass and every timing-test leg that goes through `stepToward`.
- Forces the analyzer to step one physics tick at a time while trace recording is enabled. Without this, batched probe steps would save only the end of a batch and would not provide a true tick-by-tick spatial path.
- Flushes periodically and closes the file on every analyzer finish/cancel path.

## Important interpretation

Each `leg` is an analyzer simulation leg. `stage`, `phase`, `input_index`, `shift_slots` and `subtick_slots_per_frame` identify what timing experiment produced the samples. A leg's final survival/recovery verdict still comes from the analyzer state machine; the CSV does not invent one.

This is a source-level integration patch, not yet a compiled Visual Gaps mod. The copied analyzer depends on GucciBot's surrounding Geode/Silicate compatibility layer and is intentionally isolated under `third_party` until those APIs are integrated into the Visual Gaps runtime.

## CSV coordinates

The rectangle edges are read directly from `PlayerObject::getObjectRect()` after physics. They are game-world coordinates. The Visual Gaps renderer must apply the same layer transform as the level objects before drawing.
