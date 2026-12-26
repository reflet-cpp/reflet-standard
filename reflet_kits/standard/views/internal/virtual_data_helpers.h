#pragma once

#include <reflet_graphics/canvas/canvas.h>
#include <reflet_graphics/color/theme.h>
#include <reflet_graphics/typography/font/font.h>
#include <reflet_graphics/typography/text.h>
#include <reflet_kits/foundation/scrolling/scroll_bar.h>
#include <reflet_ui/input/events.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <optional>
#include <vector>

namespace reflet::detail {

  struct VisibleRowRange {
    std::size_t first{0};
    std::size_t last{0};
  };

  [[nodiscard]] inline VisibleRowRange computeVisibleRowRange(std::size_t row_count,
                                                              float row_height,
                                                              float viewport_h,
                                                              double scroll_y) noexcept {
    if (row_count == 0 || row_height <= 0.0f || viewport_h <= 0.0f) {
      return VisibleRowRange{};
    }
    const double rh = static_cast<double>(row_height);
    const double sy = std::max(0.0, scroll_y);
    const double first_d = std::floor(sy / rh);
    if (first_d >= static_cast<double>(row_count)) {
      return VisibleRowRange{row_count, row_count};
    }
    const std::size_t first = static_cast<std::size_t>(first_d);
    const double end_d = std::ceil((sy + static_cast<double>(viewport_h)) / rh);
    const std::size_t last = (end_d >= static_cast<double>(row_count)) ? row_count : static_cast<std::size_t>(end_d);
    return VisibleRowRange{first, std::max(first, last)};
  }

  [[nodiscard]] inline float computeMaxScrollY(std::size_t row_count, float row_height, float viewport_h) noexcept {
    const float view_h = std::max(0.0f, viewport_h);
    const float total_h = static_cast<float>(static_cast<double>(row_count) * static_cast<double>(row_height));
    return (total_h > view_h) ? (total_h - view_h) : 0.0f;
  }

  inline void applyVirtualDataTheme(const WindowTheme& th,
                                    Color& bg,
                                    Color& hover_bg,
                                    Color& selected_bg,
                                    Color& accent,
                                    Color& border,
                                    Color& text,
                                    Color& selected_text) noexcept {
    const bool light = (th.appearance == ThemeAppearance::Light);
    bg = light ? th.window_bg.interpolateWith(Color(255, 255, 255, 255), 0.65f)
               : th.window_bg.interpolateWith(Color(16, 16, 20, 255), 0.35f);
    hover_bg = th.text_primary.withAlpha(light ? 0.06f : 0.07f);
    selected_bg = th.accent.withAlpha(light ? 0.16f : 0.22f);
    accent = th.accent;
    border = th.text_primary.withAlpha(light ? 0.12f : 0.10f);
    text = th.text_primary;
    selected_text = light ? th.text_primary : Color(255, 255, 255, 255);
  }

  template <std::size_t N>
  inline void ensureInlineOverflowRowCacheCapacity(std::size_t visible_rows,
                                                   std::size_t& row_cache_slots,
                                                   std::array<TextCacheHandle, N>& inline_caches,
                                                   std::vector<TextCacheHandle>& overflow_caches) noexcept {
    if (visible_rows == 0 || row_cache_slots >= visible_rows) {
      return;
    }
    inline_caches.fill(TextCacheHandle{});
    if (visible_rows > N) {
      overflow_caches.assign(visible_rows - N, TextCacheHandle{});
    } else {
      overflow_caches.clear();
    }
    row_cache_slots = visible_rows;
  }

  [[nodiscard]] inline float computeScrollToRowY(std::size_t index,
                                                 std::size_t count,
                                                 float row_height,
                                                 float view_height,
                                                 float cur_scroll_y) noexcept {
    if (count == 0 || index >= count || view_height <= 0.0f) {
      return cur_scroll_y;
    }
    const double rh = static_cast<double>(row_height);
    const double row_top = static_cast<double>(index) * rh;
    const double row_bottom = row_top + rh;
    const double view_h = static_cast<double>(view_height);
    const double cur_y = static_cast<double>(cur_scroll_y);
    if (row_top < cur_y) {
      return static_cast<float>(row_top);
    }
    if (row_bottom > cur_y + view_h) {
      return static_cast<float>(row_bottom - view_h);
    }
    return cur_scroll_y;
  }

  [[nodiscard]] inline std::optional<std::size_t> virtualRowIndexAt(const Bounds& bounds,
                                                                    std::size_t count,
                                                                    float row_height,
                                                                    float scroll_y,
                                                                    float content_width,
                                                                    bool v_scroll_active,
                                                                    Point pt) noexcept {
    if (!bounds.contains(pt) || count == 0 || row_height <= 0.0f) {
      return std::nullopt;
    }
    if (v_scroll_active && pt.x >= bounds.x + content_width) {
      return std::nullopt;
    }
    const double rel_y = static_cast<double>(pt.y - bounds.y) + static_cast<double>(scroll_y);
    if (rel_y < 0.0) {
      return std::nullopt;
    }
    const double idx_d = std::floor(rel_y / static_cast<double>(row_height));
    if (idx_d >= static_cast<double>(count)) {
      return std::nullopt;
    }
    return static_cast<std::size_t>(idx_d);
  }

  [[nodiscard]] inline bool beginVirtualDataDraw(bool visible,
                                                 Canvas& canvas,
                                                 Font& font,
                                                 const Bounds& bounds,
                                                 float corner_radius,
                                                 Color bg_color,
                                                 Color border_color,
                                                 float border_width,
                                                 bool& out_use_clip) noexcept {
    if (!visible || bounds.width <= 0.0f || bounds.height <= 0.0f) {
      return false;
    }
    if (font.atlas() == nullptr && canvas.fontAtlas() != nullptr) {
      font.setAtlas(canvas.fontAtlas());
    }
    canvas.panel(bounds, corner_radius, bg_color, border_color, border_width);
    out_use_clip = canvas.isInitialized();
    if (out_use_clip) {
      canvas.pushClip(bounds);
    }
    return true;
  }

  template <typename ScrollAndHoverFn>
  [[nodiscard]] inline bool handleVirtualWheelEvent(bool visible,
                                                    const MouseEvent& event,
                                                    const Bounds& bounds,
                                                    float max_scroll_y,
                                                    float scroll_y,
                                                    float row_height,
                                                    ScrollAndHoverFn&& on_wheel) noexcept {
    if (!visible) {
      return true;
    }
    if (event.type == MouseEventType::Wheel) {
      if (bounds.contains(event.position) && event.wheel_delta != 0.0f && max_scroll_y > 0.0f) {
        on_wheel(scroll_y + event.wheel_delta * row_height * 2.0f);
        event.consumed = true;
      }
      return true;
    }
    return false;
  }

  inline void drawVirtualRowSelectionHighlight(Canvas& canvas,
                                               const Bounds& row_bounds,
                                               bool selected,
                                               bool hovered,
                                               Color selected_bg_color,
                                               Color accent_color,
                                               Color hover_bg_color,
                                               float accent_inset_y = 3.0f) noexcept {
    if (selected) {
      canvas.noBorder().noShadow().color(selected_bg_color).rect(row_bounds);
      const Bounds accent_bar(row_bounds.x, row_bounds.y + accent_inset_y, 3.0f,
                              std::max(0.0f, row_bounds.height - accent_inset_y * 2.0f));
      canvas.color(accent_color).roundedRect(accent_bar, 1.5f);
    } else if (hovered) {
      canvas.noBorder().noShadow().color(hover_bg_color).rect(row_bounds);
    }
  }

  [[nodiscard]] inline bool routeScrollBarMouseEvent(ScrollBar& bar, Frame& owner, const MouseEvent& event) noexcept {
    if (bar.isActive() && (bar.isDragging() || bar.bounds().contains(event.position))) {
      if (event.type == MouseEventType::Down) {
        owner.setFocused(true);
      }
      bar.onEvent(event);
      event.consumed = true;
      return true;
    }
    return false;
  }

}  // namespace reflet::detail
