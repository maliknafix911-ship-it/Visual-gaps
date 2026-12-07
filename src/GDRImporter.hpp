#pragma once

#include "MacroRecorder.hpp"

#include <istream>

// Reads xdBot's MessagePack .gdr format into Visual Gaps' macro timeline.
// The format contains inputs but may not contain verification snapshots.
bool importXdBotGDR(std::istream& stream, MacroData& output);
