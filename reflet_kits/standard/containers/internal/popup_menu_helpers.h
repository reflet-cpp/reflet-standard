#pragma once

#include <reflet_graphics/animation/easing.h>
#include <reflet_graphics/canvas/canvas.h>
#include <reflet_kits/foundation/primitives/control_event_utils.h>
#include <reflet_kits/foundation/primitives/frame_slot_utils.h>
#include <reflet_ui/frame/frame.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstring>
#include <string_view>

namespace reflet::detail {

  /// @brief Copies @p src into fixed-size NUL-terminated buffer @p dst with truncation at @p cap - 1.
  inline void copyFixedString(char* dst, std::size_t cap, std::size_t& out_len, std::string_view src) noexcept {
    if (dst == nullptr || cap == 0u) {
      out_len = 0u;
      return;
    }
    out_len = std::min(src.size(), cap - 1u);
    if (out_len > 0u) {
      std::memcpy(dst, src.data(), out_len);
    }
    dst[out_len] = '\0';
  }

  /// @brief Advances hover highlight fade and vertical pill slide for popup menus.
  /// @return true while either the fade or vertical slide animation is still active.
  [[nodiscard]] inline bool stepHoverSlide(bool has_hover,
                                           float dt,
                                           float target_y,
                                           float& hover_alpha,
                                           float& hover_y,
                                           bool& hover_pos_init,
                                           bool& needs_redraw) noexcept {
    if (dt <= 0.0f) {
      return false;
    }
    bool animating = stepHoverFade(has_hover, dt, 20.0f, hover_alpha, hover_pos_init, needs_redraw);

    if (has_hover) {
      if (!hover_pos_init || hover_alpha < 0.05f) {
        hover_y = target_y;
        hover_pos_init = true;
      } else {
        const float y_diff = target_y - hover_y;
        if (std::abs(y_diff) <= 0.2f) {
          hover_y = target_y;
        } else {
          const float y_factor = reflet::expDecayAlpha(24.0f, dt);
          hover_y += y_diff * y_factor;
          animating = true;
        }
      }
    }

    if (animating) {
      needs_redraw = true;
    }
    return animating;
  }

  /// @brief Draws a two-segment checkmark glyph centered around (@p cx, @p cy).
  inline void drawCheckmarkStroke(Canvas& canvas,
                                  float cx,
                                  float cy,
                                  float size,
                                  Color color,
                                  float thickness = 1.8f) noexcept {
    canvas.noShadow()
        .color(color)
        .line(Point(cx - 0.47f * size, cy), Point(cx - 0.14f * size, cy + 0.35f * size), thickness)
        .line(Point(cx - 0.14f * size, cy + 0.35f * size), Point(cx + 0.53f * size, cy - 0.38f * size), thickness);
  }

}  // namespace reflet::detail
