#pragma once

namespace hud_defaults {

  // Backlight brightness defaults (0.0f .. 1.0f)
  constexpr float BRIGHT_DAY       = 0.85f; // 85% daytime brightness
  constexpr float BRIGHT_NIGHT_MAX = 0.48f; // 48% night max brightness (rheostat at 100%)
  constexpr float BRIGHT_NIGHT_MIN = 0.32f; // 32% night min brightness (rheostat <= 50%)

} // namespace hud_defaults
