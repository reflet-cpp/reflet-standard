#include <reflet_kits/standard/controls/internal/color_picker_internal.h>

namespace reflet {

  using namespace color_picker_detail;

  Bounds ColorPicker::popupBounds() const noexcept {
    const float pw = std::max(popup_width_, bounds_.width);
    const float full_h = std::max(popup_height_, 344.0f);
    return Bounds(bounds_.x, bounds_.bottom(), pw, full_h);
  }

  ColorPicker::PanelLayout ColorPicker::computeLayout(const Bounds& area, bool with_footer) const noexcept {
    PanelLayout l{};
    if (!with_footer && !alpha_enabled_) {
      const float sv_h = std::max(24.0f, area.height - 28.0f);
      l.sv_rect = Bounds(area.x, area.y, area.width, sv_h);
      l.hue_rect = Bounds(area.x, area.y + sv_h + 4.0f, area.width, 20.0f);
      return l;
    }

    const float pad = 12.0f;
    const float inner_x = area.x + pad;
    const float inner_w = std::max(40.0f, area.width - pad * 2.0f);
    const float bar_h = 11.0f;
    const float bar_gap = 8.0f;
    const float gap = 10.0f;

    if (!with_footer) {
      const float bars_total = bar_h + (alpha_enabled_ ? (bar_gap + bar_h) : 0.0f);
      const float sv_h = std::max(56.0f, area.height - pad * 2.0f - bars_total - gap);
      l.sv_rect = Bounds(inner_x, area.y + pad, inner_w, sv_h);
      l.hue_rect = Bounds(inner_x, l.sv_rect.bottom() + gap, inner_w, bar_h);
      if (alpha_enabled_) {
        l.alpha_rect = Bounds(inner_x, l.hue_rect.bottom() + bar_gap, inner_w, bar_h);
      }
      return l;
    }

    // Reference-inspired layout with uniform 10px vertical rhythm & exact 12px outer padding:
    //   1. Large rounded SV Pad
    //   2. Swatch on left + Hue & Alpha bars stacked on right
    //   3. [Hex] [TextEditor] [100%] pill row
    //   4. Real Dropdown [Presets / Last Colors  ^v]
    //   5. 2x8 true-square swatch grid (equal horizontal and vertical spacing)
    const float controls_row_h = 28.0f;
    const float bars_row_h = popup_mode_ ? (alpha_enabled_ ? (bar_h * 2.0f + bar_gap) : 14.0f)
                                         : (alpha_enabled_ ? (bar_h * 2.0f + bar_gap) : 24.0f);
    constexpr int kCols = 8;
    const float grid_gap = 8.0f;
    const float tile_w =
        std::max(14.0f, (inner_w - grid_gap * static_cast<float>(kCols - 1)) / static_cast<float>(kCols));
    const float tile_h = std::clamp(std::floor(tile_w * 0.72f), 20.0f, 34.0f);
    const float grid_row_gap = grid_gap;
    const float presets_h = tile_h * 2.0f + grid_row_gap;
    const float row_overhead = popup_mode_ ? (bars_row_h + controls_row_h + presets_h + gap * 3.0f)
                                           : (bars_row_h + 26.0f + 26.0f + presets_h + gap * 4.0f);
    const float sv_h = std::max(56.0f, area.height - pad * 2.0f - row_overhead);

    l.sv_rect = Bounds(inner_x, area.y + pad, inner_w, sv_h);

    const float mid_y = l.sv_rect.bottom() + gap;
    if (popup_mode_) {
      l.swatch_rect = Bounds{};
      if (alpha_enabled_) {
        l.hue_rect = Bounds(inner_x, mid_y, inner_w, bar_h);
        l.alpha_rect = Bounds(inner_x, mid_y + bar_h + bar_gap, inner_w, bar_h);
      } else {
        l.hue_rect = Bounds(inner_x, mid_y, inner_w, bars_row_h);
      }

      const float ctrl_y = mid_y + bars_row_h + gap;
      const float tag_w = 62.0f;
      const float mode_w = std::clamp(inner_w * 0.30f, 92.0f, 118.0f);
      const float pct_w = alpha_enabled_ ? 40.0f : 0.0f;
      const float pct_gap = alpha_enabled_ ? 6.0f : 0.0f;
      l.hex_tag_rect = Bounds(inner_x, ctrl_y, tag_w, controls_row_h);
      l.mode_pill_rect = Bounds(inner_x + inner_w - mode_w, ctrl_y, mode_w, controls_row_h);
      const float hex_x = l.hex_tag_rect.right() + 6.0f;
      const float hex_w = std::max(56.0f, l.mode_pill_rect.x - 6.0f - pct_w - pct_gap - hex_x);
      l.hex_rect = Bounds(hex_x, ctrl_y, hex_w, controls_row_h);
      if (alpha_enabled_) {
        l.alpha_tag_rect = Bounds(l.hex_rect.right() + 6.0f, ctrl_y, pct_w, controls_row_h);
      }

      l.preset_tile_w = tile_w;
      l.preset_tile_h = tile_h;
      l.preset_step_x = tile_w + grid_gap;
      l.preset_step_y = tile_h + grid_row_gap;
      l.preset_start_x = inner_x;
      l.preset_y = ctrl_y + controls_row_h + gap;
      return l;
    }

    const float sw_sz = bars_row_h;
    l.swatch_rect = Bounds(inner_x, mid_y, sw_sz, sw_sz);
    const float bars_x = l.swatch_rect.right() + 10.0f;
    const float bars_w = std::max(40.0f, inner_x + inner_w - bars_x);
    if (alpha_enabled_) {
      l.hue_rect = Bounds(bars_x, mid_y, bars_w, bar_h);
      l.alpha_rect = Bounds(bars_x, mid_y + bar_h + bar_gap, bars_w, bar_h);
    } else {
      l.hue_rect = Bounds(bars_x, mid_y + (sw_sz - bar_h) * 0.5f, bars_w, bar_h);
    }

    const float hex_row_h = 26.0f;
    const float mode_row_h = 26.0f;
    const float hex_y = mid_y + bars_row_h + gap;
    const float tag_w = (inner_w < 200.0f) ? std::clamp(inner_w * 0.30f, 48.0f, 64.0f) : 64.0f;
    const float pct_w =
        alpha_enabled_ ? ((inner_w < 200.0f) ? std::clamp(inner_w * 0.20f, 36.0f, 42.0f) : 42.0f) : 0.0f;
    const float pct_gap = alpha_enabled_ ? 6.0f : 0.0f;
    l.hex_tag_rect = Bounds(inner_x, hex_y, tag_w, hex_row_h);
    l.hex_rect = Bounds(l.hex_tag_rect.right() + 6.0f, hex_y, std::max(60.0f, inner_w - tag_w - 6.0f - pct_w - pct_gap),
                        hex_row_h);
    if (alpha_enabled_) {
      l.alpha_tag_rect = Bounds(l.hex_rect.right() + 6.0f, hex_y, pct_w, hex_row_h);
    }

    const float mode_y = hex_y + hex_row_h + gap;
    l.mode_pill_rect = Bounds(inner_x, mode_y, inner_w, mode_row_h);

    l.preset_tile_w = tile_w;
    l.preset_tile_h = tile_h;
    l.preset_step_x = tile_w + grid_gap;
    l.preset_step_y = tile_h + grid_row_gap;
    l.preset_start_x = inner_x;
    l.preset_y = mode_y + mode_row_h + gap;
    return l;
  }

  const ColorPicker::PanelLayout& ColorPicker::getLayout(const Bounds& area, bool with_footer) const noexcept {
    if (panel_layout_dirty_ || cached_layout_area_.x != area.x || cached_layout_area_.y != area.y ||
        cached_layout_area_.width != area.width || cached_layout_area_.height != area.height ||
        cached_layout_footer_ != with_footer || cached_layout_alpha_ != alpha_enabled_) {
      cached_layout_ = computeLayout(area, with_footer);
      cached_layout_area_ = area;
      cached_layout_footer_ = with_footer;
      cached_layout_alpha_ = alpha_enabled_;
      panel_layout_dirty_ = false;
    }
    return cached_layout_;
  }

  std::optional<std::size_t> ColorPicker::hitTestPresetSwatch(const PanelLayout& l,
                                                              Point pt,
                                                              std::size_t count) noexcept {
    if (count == 0 || l.preset_step_x <= 0.0f || l.preset_step_y <= 0.0f) {
      return std::nullopt;
    }
    const float dx = pt.x - l.preset_start_x;
    const float dy = pt.y - l.preset_y;
    if (dx < 0.0f || dy < 0.0f) {
      return std::nullopt;
    }
    const std::size_t col = static_cast<std::size_t>(dx / l.preset_step_x);
    const std::size_t row = static_cast<std::size_t>(dy / l.preset_step_y);
    if (col >= kPresetColumns || row >= kPresetRows) {
      return std::nullopt;
    }
    const float local_x = dx - static_cast<float>(col) * l.preset_step_x;
    const float local_y = dy - static_cast<float>(row) * l.preset_step_y;
    if (local_x > l.preset_tile_w || local_y > l.preset_tile_h) {
      return std::nullopt;
    }
    const std::size_t idx = row * kPresetColumns + col;
    return (idx < count) ? std::optional<std::size_t>(idx) : std::nullopt;
  }

  void ColorPicker::onLayout() noexcept {
    panel_layout_dirty_ = true;
    const bool show_footer = popup_mode_ ? is_open_ : footer_visible_;
    if (!show_footer) {
      hex_editor_.visible(false);
      mode_dropdown_.visible(false);
      format_dropdown_.visible(false);
      return;
    }
    const Bounds area = popup_mode_ ? popupBounds() : bounds_;
    const PanelLayout& l = getLayout(area, true);
    hex_editor_.visible(true);
    hex_editor_.bounds(l.hex_rect);
    mode_dropdown_.visible(true);
    mode_dropdown_.bounds(l.mode_pill_rect);
    format_dropdown_.visible(true);
    format_dropdown_.bounds(l.hex_tag_rect);
  }

  void ColorPicker::updateFromPanelPoint(Point pt, const Bounds& area, bool with_footer, bool sync_hex) noexcept {
    const PanelLayout& l = getLayout(area, with_footer);
    if (dragging_sv_ && l.sv_rect.width > 0.0f && l.sv_rect.height > 0.0f) {
      saturation_ = std::clamp((pt.x - l.sv_rect.x) / l.sv_rect.width, 0.0f, 1.0f);
      value_ = std::clamp(1.0f - ((pt.y - l.sv_rect.y) / l.sv_rect.height), 0.0f, 1.0f);
      updateCurrentColor(sync_hex);
    } else if (dragging_hue_ && l.hue_rect.width > 0.0f) {
      hue_ = std::clamp((pt.x - l.hue_rect.x) / l.hue_rect.width, 0.0f, 1.0f);
      updateCurrentColor(sync_hex);
    } else if (dragging_alpha_ && alpha_enabled_ && l.alpha_rect.width > 0.0f) {
      alpha_ = std::clamp((pt.x - l.alpha_rect.x) / l.alpha_rect.width, 0.0f, 1.0f);
      updateCurrentColor(sync_hex);
    }
  }

  void ColorPicker::beginDragAt(Point pt, const Bounds& area, bool with_footer) noexcept {
    const PanelLayout& l = getLayout(area, with_footer);
    dragging_sv_ = false;
    dragging_hue_ = false;
    dragging_alpha_ = false;

    if (with_footer) {
      if (l.hex_rect.contains(pt) || l.mode_pill_rect.contains(pt)) {
        return;
      }
      const std::size_t count = show_recents_ ? recent_count_ : kPresetColors.size();
      if (const auto hit = hitTestPresetSwatch(l, pt, count)) {
        Color chosen = show_recents_ ? recent_colors_[*hit] : kPresetColors[*hit];
        if (!show_recents_ && alpha_enabled_) {
          chosen = chosen.withAlpha(alpha_);
        }
        setColor(chosen);
        recordRecentColor(current_color_);
        return;
      }
    }

    const Bounds alpha_hit = l.alpha_rect.expanded(4.0f, 4.0f);
    const Bounds hue_hit = l.hue_rect.expanded(4.0f, 4.0f);
    const Bounds sv_hit = l.sv_rect.expanded(4.0f, 4.0f);

    if (alpha_enabled_ && l.alpha_rect.width > 0.0f && alpha_hit.contains(pt)) {
      dragging_alpha_ = true;
    } else if (l.hue_rect.width > 0.0f && hue_hit.contains(pt)) {
      dragging_hue_ = true;
    } else if (l.sv_rect.width > 0.0f && sv_hit.contains(pt)) {
      dragging_sv_ = true;
    }

    if (dragging_sv_ || dragging_hue_ || dragging_alpha_) {
      updateFromPanelPoint(pt, area, with_footer, false);
    }
  }

  bool ColorPicker::hitTest(Point pt) const noexcept {
    if (!visible_) {
      return false;
    }
    if (bounds_.contains(pt)) {
      return true;
    }
    const bool footer_active = (!popup_mode_ && footer_visible_) || (popup_mode_ && is_open_);
    if (footer_active) {
      if (format_dropdown_.isVisible() && format_dropdown_.hitTest(pt)) {
        return true;
      }
      if (mode_dropdown_.isVisible() && mode_dropdown_.hitTest(pt)) {
        return true;
      }
    }
    if (popup_mode_ && is_open_) {
      return popupBounds().contains(pt);
    }
    return false;
  }

  Frame* ColorPicker::frameAtPoint(Point pt) noexcept {
    if (!visible_) {
      return nullptr;
    }
    const bool footer_active = (!popup_mode_ && footer_visible_) || (popup_mode_ && is_open_);
    if (footer_active) {
      if (format_dropdown_.isVisible() && (format_dropdown_.isOpen() || format_dropdown_.hitTest(pt))) {
        if (format_dropdown_.hitTest(pt)) {
          return &format_dropdown_;
        }
      }
      if (mode_dropdown_.isVisible() && (mode_dropdown_.isOpen() || mode_dropdown_.hitTest(pt))) {
        if (mode_dropdown_.hitTest(pt)) {
          return &mode_dropdown_;
        }
      }
      if (hex_editor_.isVisible() && hex_editor_.bounds().contains(pt)) {
        return &hex_editor_;
      }
    }
    if (hitTest(pt) || isDragging()) {
      return this;
    }
    return nullptr;
  }

  CursorStyle ColorPicker::cursorAt(Point pt) const noexcept {
    if (!visible_ || (!hitTest(pt) && !isDragging())) {
      return CursorStyle::Default;
    }
    const bool footer_active = (!popup_mode_ && footer_visible_) || (popup_mode_ && is_open_);
    if (footer_active) {
      if (format_dropdown_.isVisible() && format_dropdown_.hitTest(pt)) {
        return CursorStyle::Pointer;
      }
      if (mode_dropdown_.isVisible() && mode_dropdown_.hitTest(pt)) {
        return CursorStyle::Pointer;
      }
      if (hex_editor_.isVisible() && hex_editor_.bounds().contains(pt)) {
        return CursorStyle::Text;
      }
    }
    if (bounds_.contains(pt) && popup_mode_) {
      return CursorStyle::Pointer;
    }
    const Bounds area = popup_mode_ ? popupBounds() : bounds_;
    const PanelLayout& l = getLayout(area, footer_active);
    if (l.sv_rect.expanded(4.0f, 4.0f).contains(pt) || l.hue_rect.expanded(4.0f, 4.0f).contains(pt) ||
        (alpha_enabled_ && l.alpha_rect.expanded(4.0f, 4.0f).contains(pt))) {
      return CursorStyle::Pointer;
    }
    if (footer_active) {
      const std::size_t count = show_recents_ ? recent_count_ : kPresetColors.size();
      if (hitTestPresetSwatch(l, pt, count).has_value()) {
        return CursorStyle::Pointer;
      }
    }
    return CursorStyle::Default;
  }

  bool ColorPicker::consumesTouchAt(Point pt) const noexcept {
    return hitTest(pt);
  }

  bool ColorPicker::dispatchMouseEvent(MouseEvent& event) noexcept {
    if (!visible_) {
      return false;
    }
    const bool footer_active = (!popup_mode_ && footer_visible_) || (popup_mode_ && is_open_);
    if (footer_active && format_dropdown_.isVisible()) {
      if (format_dropdown_.hitTest(event.position)) {
        if (format_dropdown_.dispatchMouseEvent(event)) {
          return true;
        }
      } else if (format_dropdown_.isOpen()) {
        if (event.type == MouseEventType::Down) {
          format_dropdown_.close();
          return true;
        }
        if (format_dropdown_.dispatchMouseEvent(event)) {
          return true;
        }
      }
    }
    if (footer_active && mode_dropdown_.isVisible()) {
      if (mode_dropdown_.hitTest(event.position)) {
        if (mode_dropdown_.dispatchMouseEvent(event)) {
          return true;
        }
      } else if (mode_dropdown_.isOpen()) {
        if (event.type == MouseEventType::Down) {
          mode_dropdown_.close();
          return true;
        }
        if (mode_dropdown_.dispatchMouseEvent(event)) {
          return true;
        }
      }
    }
    if (footer_active && hex_editor_.isVisible()) {
      if (event.type == MouseEventType::Down && !hex_editor_.bounds().contains(event.position)) {
        hex_editor_.setFocused(false);
      }
      if (hex_editor_.bounds().contains(event.position) || hex_editor_.isFocused()) {
        if (hex_editor_.dispatchMouseEvent(event)) {
          return true;
        }
      }
    }
    if (hitTest(event.position) || dragging_sv_ || dragging_hue_ || dragging_alpha_) {
      onEvent(event);
      return true;
    }
    return false;
  }

  void ColorPicker::onEvent(const MouseEvent& event) {
    if (popup_mode_) {
      if (event.type == MouseEventType::Enter || event.type == MouseEventType::Move) {
        const bool hov = bounds_.contains(event.position);
        if (hov != is_hovered_) {
          is_hovered_ = hov;
          redraw();
        }
      } else if (event.type == MouseEventType::Exit) {
        if (is_hovered_) {
          is_hovered_ = false;
          redraw();
        }
      }

      const Bounds pop = popupBounds();
      if (event.type == MouseEventType::Down) {
        if (bounds_.contains(event.position)) {
          togglePopup();
          return;
        }
        if (is_open_ && pop.contains(event.position)) {
          beginDragAt(event.position, pop, true);
          return;
        }
        if (is_open_) {
          close();
        }
        return;
      }
      if (event.type == MouseEventType::Move && (dragging_sv_ || dragging_hue_ || dragging_alpha_)) {
        updateFromPanelPoint(event.position, pop, true, false);
        return;
      }
      if (event.type == MouseEventType::Up) {
        if (dragging_sv_ || dragging_hue_ || dragging_alpha_) {
          syncHexEditorText();
          recordRecentColor(current_color_);
        }
        dragging_sv_ = false;
        dragging_hue_ = false;
        dragging_alpha_ = false;
      }
      return;
    }

    if (event.type == MouseEventType::Down) {
      beginDragAt(event.position, bounds_, footer_visible_);
    } else if (event.type == MouseEventType::Move && (dragging_sv_ || dragging_hue_ || dragging_alpha_)) {
      updateFromPanelPoint(event.position, bounds_, footer_visible_, false);
    } else if (event.type == MouseEventType::Up) {
      if (dragging_sv_ || dragging_hue_ || dragging_alpha_) {
        syncHexEditorText();
        recordRecentColor(current_color_);
      }
      dragging_sv_ = false;
      dragging_hue_ = false;
      dragging_alpha_ = false;
    }
  }

  void ColorPicker::onEvent(const TouchEvent& event) {
    const Point pt = event.primaryPosition();
    if (popup_mode_) {
      const Bounds pop = popupBounds();
      if (event.type == TouchEventType::Down) {
        if (bounds_.contains(pt)) {
          togglePopup();
          return;
        }
        if (is_open_ && pop.contains(pt)) {
          beginDragAt(pt, pop, true);
          return;
        }
        if (is_open_) {
          close();
        }
        return;
      }
      if (event.type == TouchEventType::Move && (dragging_sv_ || dragging_hue_ || dragging_alpha_)) {
        updateFromPanelPoint(pt, pop, true);
        return;
      }
      if (event.type == TouchEventType::Up || event.type == TouchEventType::Cancel) {
        if (dragging_sv_ || dragging_hue_ || dragging_alpha_) {
          recordRecentColor(current_color_);
        }
        dragging_sv_ = false;
        dragging_hue_ = false;
        dragging_alpha_ = false;
      }
      return;
    }

    if (event.type == TouchEventType::Down) {
      beginDragAt(pt, bounds_, footer_visible_);
    } else if (event.type == TouchEventType::Move && (dragging_sv_ || dragging_hue_ || dragging_alpha_)) {
      updateFromPanelPoint(pt, bounds_, footer_visible_);
    } else if (event.type == TouchEventType::Up || event.type == TouchEventType::Cancel) {
      if (dragging_sv_ || dragging_hue_ || dragging_alpha_) {
        recordRecentColor(current_color_);
      }
      dragging_sv_ = false;
      dragging_hue_ = false;
      dragging_alpha_ = false;
    }
  }

  void ColorPicker::onEvent(const KeyEvent& event) {
    if (hex_editor_.isVisible() && hex_editor_.isFocused()) {
      hex_editor_.onEvent(event);
      if (event.consumed) {
        return;
      }
    }
    if (!isFocused() || event.type != KeyEventType::Down) {
      return;
    }
    if (popup_mode_) {
      if (event.key == Key::Enter || event.key == Key::Space) {
        togglePopup();
        event.consumed = true;
      } else if (event.key == Key::Escape && is_open_) {
        close();
        event.consumed = true;
      }
    }
  }

}  // namespace reflet
