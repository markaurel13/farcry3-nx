#pragma once

#include <cstdint>

namespace fc3::dunia_tweaks {

// Inspects Dunia's global CRenderConfig singleton (0x83F8136C) once initialized,
// logs its Xbox 360 default properties if fc3_dunia_log_props is enabled, and
// applies any active fc3_dunia_* overrides. Safe to call frequently.
void Tick(uint8_t* base);

}  // namespace fc3::dunia_tweaks
