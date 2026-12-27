#include <reflet_kits/standard/controls/selectable_tile.h>

#include <algorithm>
#include <cstring>

namespace reflet {

  namespace {

    inline constexpr uint64_t kDoubleClickWindowMs = 450;
    inline constexpr float kDoubleClickDistSq = 64.0f;
    inline constexpr float kDoubleTapDistSq = 576.0f;

  }  // namespace

  SelectableTile::SelectableTile() noexcept {
    accessibleRole(AccessibleRole::ListItem);
    bounds_ = Bounds(0.0f, 0.0f, 116.0f, 108.0f);
    selectable(true);
  }

  SelectableTile::SelectableTile(std::string_view title_sv, TileIconKind kind, std::string_view subtitle_sv) noexcept
      : icon_kind_(kind) {
    accessibleRole(AccessibleRole::ListItem);
    bounds_ = Bounds(0.0f, 0.0f, 116.0f, 108.0f);
    selectable(true);
    assignText(title_, title_len_, title_sv);
    assignText(subtitle_, subtitle_len_, subtitle_sv);
  }

  void SelectableTile::assignText(std::array<char, kMaxTextLen>& dst,
                                  std::size_t& dst_len,
                                  std::string_view src) noexcept {
    const std::size_t copy_len = std::min(src.size(), kMaxTextLen);
    if (copy_len > 0) {
      std::memcpy(dst.data(), src.data(), copy_len);
    }
    if (copy_len < kMaxTextLen) {
      dst[copy_len] = '\0';
    }
    dst_len = copy_len;
  }

  SelectableTile& SelectableTile::title(std::string_view title_sv) noexcept {
    if (title() != title_sv) {
      assignText(title_, title_len_, title_sv);
      redraw();
    }
    return *this;
  }

  SelectableTile& SelectableTile::subtitle(std::string_view subtitle_sv) noexcept {
    if (subtitle() != subtitle_sv) {
      assignText(subtitle_, subtitle_len_, subtitle_sv);
      redraw();
    }
    return *this;
  }

  SelectableTile& SelectableTile::setTheme(const WindowTheme& theme) noexcept {
    light_theme_ = (theme.appearance == ThemeAppearance::Light);
    accent_color_ = theme.accent;
    hover_bg_ = light_theme_ ? Color(0, 0, 0, 14) : Color(255, 255, 255, 18);
    hover_border_ = light_theme_ ? Color(0, 0, 0, 28) : Color(255, 255, 255, 36);
    selected_bg_ = theme.accent.withAlpha(light_theme_ ? 0.15f : 0.22f);
    selected_border_ = theme.accent.withAlpha(0.92f);
    title_color_ = theme.text_primary;
    subtitle_color_ = theme.text_muted;
    checkbox_bg_ = light_theme_ ? Color(255, 255, 255, 225) : Color(22, 22, 26, 210);
    checkbox_border_ = light_theme_ ? Color(0, 0, 0, 100) : Color(255, 255, 255, 110);
    redraw();
    return *this;
  }

  Point SelectableTile::preferredSize() const noexcept {
    if (layout_params_.width_mode == SizeMode::Fixed && layout_params_.width_value > 0.0f &&
        layout_params_.height_mode == SizeMode::Fixed && layout_params_.height_value > 0.0f) {
      return Point(layout_params_.width_value, layout_params_.height_value);
    }
    return Point(116.0f, subtitle_len_ > 0 ? 114.0f : 104.0f);
  }

  Color SelectableTile::resolvedBadgeColor() const noexcept {
    if (has_custom_badge_color_) {
      return badge_color_;
    }
    switch (icon_kind_) {
      case TileIconKind::App:
        return accent_color_;
      case TileIconKind::Folder:
        return Color(245, 184, 65, 255);
      case TileIconKind::Document:
        return Color(96, 165, 250, 255);
      case TileIconKind::Terminal:
        return Color(46, 204, 113, 255);
      case TileIconKind::Widget:
        return Color(168, 85, 247, 255);
      case TileIconKind::Media:
        return Color(255, 107, 129, 255);
      case TileIconKind::Custom:
        return accent_color_;
    }
    return accent_color_;
  }

  void SelectableTile::drawIconBadge(Canvas& canvas, const Bounds& b) const noexcept {
    if (icon_kind_ == TileIconKind::Custom && icon_painter_) {
      icon_painter_(canvas, b);
      return;
    }

    const Color badge = resolvedBadgeColor();
    const float w = b.width;
    const float h = b.height;

    switch (icon_kind_) {
      case TileIconKind::App: {
        const float r = w * 0.24f;
        canvas.color(badge).borderColor(Color(255, 255, 255, 48), 1.0f).roundedRect(b, r).noBorder();
        const float cell = w * 0.22f;
        const float gap = w * 0.10f;
        const float start_x = b.x + (w - (cell * 2.0f + gap)) * 0.5f;
        const float start_y = b.y + (h - (cell * 2.0f + gap)) * 0.5f;
        const float cr = std::max(1.5f, cell * 0.28f);
        const Color fg(255, 255, 255, 232);
        canvas.color(fg)
            .roundedRect(Bounds(start_x, start_y, cell, cell), cr)
            .roundedRect(Bounds(start_x + cell + gap, start_y, cell, cell), cr)
            .roundedRect(Bounds(start_x, start_y + cell + gap, cell, cell), cr)
            .color(fg.withAlpha(0.70f))
            .roundedRect(Bounds(start_x + cell + gap, start_y + cell + gap, cell, cell), cr);
        break;
      }
      case TileIconKind::Folder: {
        const Color back_col = badge.interpolateWith(Color(0, 0, 0, 255), 0.24f);
        const Bounds tab(b.x + w * 0.06f, b.y + h * 0.14f, w * 0.42f, h * 0.24f);
        const Bounds body(b.x + w * 0.06f, b.y + h * 0.24f, w * 0.88f, h * 0.62f);
        canvas.color(back_col).roundedRect(tab, w * 0.09f);
        canvas.color(badge).borderColor(Color(255, 255, 255, 45), 1.0f).roundedRect(body, w * 0.12f).noBorder();
        canvas.color(Color(255, 255, 255, 55))
            .roundedRect(Bounds(body.x + w * 0.08f, body.y + h * 0.08f, body.width - w * 0.16f, h * 0.08f), w * 0.04f);
        break;
      }
      case TileIconKind::Document: {
        const Bounds page(b.x + w * 0.14f, b.y + h * 0.06f, w * 0.72f, h * 0.88f);
        const Color paper = light_theme_ ? Color(255, 255, 255, 255) : Color(36, 40, 50, 255);
        const Color line_col = light_theme_ ? Color(148, 163, 184, 210) : Color(180, 190, 210, 180);
        canvas.color(paper).borderColor(badge.withAlpha(0.75f), 1.25f).roundedRect(page, w * 0.12f).noBorder();
        canvas.color(badge).roundedRect(
            Bounds(page.x + page.width * 0.18f, page.y + page.height * 0.18f, page.width * 0.42f, h * 0.09f), 2.0f);
        for (int row = 0; row < 3; ++row) {
          const float ly = page.y + page.height * (0.40f + static_cast<float>(row) * 0.17f);
          const float lw = (row == 2) ? (page.width * 0.44f) : (page.width * 0.64f);
          canvas.color(line_col).roundedRect(Bounds(page.x + page.width * 0.18f, ly, lw, std::max(2.0f, h * 0.06f)),
                                             1.5f);
        }
        break;
      }
      case TileIconKind::Terminal: {
        const Bounds frame(b.x + w * 0.06f, b.y + h * 0.12f, w * 0.88f, h * 0.76f);
        canvas.color(Color(18, 20, 26, 255))
            .borderColor(badge.withAlpha(0.85f), 1.5f)
            .roundedRect(frame, w * 0.14f)
            .noBorder();
        const float px = frame.x + frame.width * 0.22f;
        const float py = frame.y + frame.height * 0.50f;
        const float arm = frame.width * 0.16f;
        const float stroke = std::max(1.8f, w * 0.055f);
        canvas.color(badge)
            .segment(Point(px, py - arm * 0.7f), Point(px + arm, py), stroke)
            .segment(Point(px + arm, py), Point(px, py + arm * 0.7f), stroke)
            .roundedRect(Bounds(px + arm * 1.45f, py + arm * 0.42f, arm * 1.35f, stroke), 1.0f);
        break;
      }
      case TileIconKind::Widget: {
        canvas.color(badge.withAlpha(0.22f))
            .borderColor(badge.withAlpha(0.75f), 1.25f)
            .roundedRect(b, w * 0.22f)
            .noBorder();
        const float pad = w * 0.16f;
        const float gap = w * 0.08f;
        const float inner_w = w - pad * 2.0f - gap;
        const float inner_h = h - pad * 2.0f - gap;
        const float half_w = inner_w * 0.5f;
        const float half_h = inner_h * 0.5f;
        const float cr = std::max(2.0f, w * 0.08f);
        canvas.color(badge)
            .roundedRect(Bounds(b.x + pad, b.y + pad, half_w, inner_h + gap), cr)
            .color(badge.interpolateWith(Color(255, 255, 255, 255), 0.35f))
            .roundedRect(Bounds(b.x + pad + half_w + gap, b.y + pad, half_w, half_h), cr)
            .roundedRect(Bounds(b.x + pad + half_w + gap, b.y + pad + half_h + gap, half_w, half_h), cr);
        break;
      }
      case TileIconKind::Media: {
        const Bounds frame(b.x + w * 0.06f, b.y + h * 0.12f, w * 0.88f, h * 0.76f);
        canvas.color(badge.withAlpha(0.20f))
            .borderColor(badge.withAlpha(0.85f), 1.4f)
            .roundedRect(frame, w * 0.18f)
            .noBorder();
        const Point c = frame.center();
        const float cr = std::min(frame.width, frame.height) * 0.30f;
        canvas.color(badge).circle(c, cr);
        const float tri = cr * 0.48f;
        const float stroke = std::max(1.8f, w * 0.045f);
        const Point p0(c.x - tri * 0.45f, c.y - tri * 0.75f);
        const Point p1(c.x + tri * 0.85f, c.y);
        const Point p2(c.x - tri * 0.45f, c.y + tri * 0.75f);
        canvas.color(Color(255, 255, 255, 240)).segment(p0, p1, stroke).segment(p1, p2, stroke).segment(p2, p0, stroke);
        break;
      }
      case TileIconKind::Custom: {
        canvas.color(badge).roundedRect(b, w * 0.22f);
        break;
      }
    }
  }

  void SelectableTile::drawSelectionCheckbox(Canvas& canvas) const noexcept {
    if (!isSelectable() || (!hovered_ && !isSelected())) {
      return;
    }
    const float cb_size = std::clamp(std::min(bounds_.width, bounds_.height) * 0.19f, 14.0f, 18.0f);
    const Bounds cb(bounds_.right() - cb_size - 7.0f, bounds_.y + 7.0f, cb_size, cb_size);
    const float radius = 4.0f;

    if (isSelected()) {
      canvas.color(accent_color_)
          .borderColor(Color(255, 255, 255, 210), 1.0f)
          .noShadow()
          .roundedRect(cb, radius)
          .noBorder();
      const float cx = cb.x + cb.width * 0.5f;
      const float cy = cb.y + cb.height * 0.5f;
      const float s = cb.width * 0.24f;
      canvas.color(Color(255, 255, 255, 255))
          .segment(Point(cx - s, cy), Point(cx - s * 0.2f, cy + s * 0.8f), 1.8f)
          .segment(Point(cx - s * 0.2f, cy + s * 0.8f), Point(cx + s * 1.1f, cy - s * 0.7f), 1.8f);
    } else {
      canvas.color(checkbox_bg_).borderColor(checkbox_border_, 1.25f).noShadow().roundedRect(cb, radius).noBorder();
    }
  }

  void SelectableTile::draw(Canvas& canvas) {
    if (!visible_ || bounds_.width <= 0.0f || bounds_.height <= 0.0f) {
      return;
    }

    Font title_font = title_font_override_ ? *title_font_override_ : Font{13.0f};
    Font subtitle_font = subtitle_font_override_ ? *subtitle_font_override_ : Font{11.0f};
    if (title_font.atlas() == nullptr && canvas.fontAtlas() != nullptr) {
      title_font.setAtlas(canvas.fontAtlas());
    }
    if (subtitle_font.atlas() == nullptr && canvas.fontAtlas() != nullptr) {
      subtitle_font.setAtlas(canvas.fontAtlas());
    }

    const bool sel = isSelected();
    if (sel || hovered_) {
      Color bg = sel ? selected_bg_ : hover_bg_;
      if (sel && hovered_) {
        bg = selected_bg_.interpolateWith(hover_bg_, 0.25f);
      }
      const Color border = sel ? selected_border_ : hover_border_;
      const float border_w = sel ? 1.5f : 1.0f;
      canvas.color(bg).borderColor(border, border_w).noShadow().roundedRect(bounds_, corner_radius_).noBorder();
    }

    const float pad_x = 8.0f;
    const float top_pad = std::clamp(bounds_.height * 0.11f, 8.0f, 14.0f);
    const float text_block_h = (subtitle_len_ > 0) ? 34.0f : 22.0f;
    const float icon_area_h = std::max(16.0f, bounds_.height - top_pad - text_block_h - 8.0f);
    const float icon_sz = std::clamp(std::min(bounds_.width - pad_x * 2.0f, icon_area_h), 20.0f, 48.0f);
    const Bounds icon_bounds(bounds_.x + (bounds_.width - icon_sz) * 0.5f,
                             bounds_.y + top_pad + (icon_area_h - icon_sz) * 0.5f, icon_sz, icon_sz);
    drawIconBadge(canvas, icon_bounds);
    drawSelectionCheckbox(canvas);

    const float text_w = std::max(0.0f, bounds_.width - pad_x * 2.0f);
    if (title_len_ > 0 && text_w > 0.0f) {
      const float title_y = bounds_.bottom() - text_block_h - 4.0f;
      const float title_h = (subtitle_len_ > 0) ? 18.0f : 20.0f;
      const Bounds title_bounds(bounds_.x + pad_x, title_y, text_w, title_h);
      canvas.noBorder()
          .noShadow()
          .color(title_color_)
          .pooledText(title_cache_, title(), title_font, title_bounds, Alignment::Center, WrapMode::None, true,
                      VerticalAlignment::Center);
    }

    if (subtitle_len_ > 0 && text_w > 0.0f) {
      const Bounds sub_bounds(bounds_.x + pad_x, bounds_.bottom() - 20.0f, text_w, 16.0f);
      canvas.noBorder()
          .noShadow()
          .color(subtitle_color_)
          .pooledText(subtitle_cache_, subtitle(), subtitle_font, sub_bounds, Alignment::Center, WrapMode::None, true,
                      VerticalAlignment::Center);
    }
  }

  void SelectableTile::onEvent(const MouseEvent& event) {
    if (!visible_) {
      return;
    }

    if (event.type == MouseEventType::Enter) {
      if (!hovered_) {
        hovered_ = true;
        redraw();
      }
    } else if (event.type == MouseEventType::Exit) {
      if (hovered_) {
        hovered_ = false;
        redraw();
      }
    } else if (event.type == MouseEventType::Move) {
      const bool inside = bounds_.contains(event.position);
      if (hovered_ != inside) {
        hovered_ = inside;
        redraw();
      }
    } else if (event.type == MouseEventType::Down && event.button == 0 && bounds_.contains(event.position)) {
      const bool has_mod = ((event.modifiers & (key_mod::kCtrl | key_mod::kShift)) != 0);
      if (!has_mod) {
        const auto now = std::chrono::steady_clock::now();
        const float dx = event.position.x - last_click_pos_.x;
        const float dy = event.position.y - last_click_pos_.y;
        const auto elapsed_ms = std::chrono::duration_cast<std::chrono::milliseconds>(now - last_click_time_).count();
        const bool is_double = has_last_click_ && elapsed_ms >= 0 &&
                               static_cast<uint64_t>(elapsed_ms) <= kDoubleClickWindowMs &&
                               ((dx * dx) + (dy * dy)) <= kDoubleClickDistSq;
        if (is_double) {
          has_last_click_ = false;
          activate();
        } else {
          has_last_click_ = true;
          last_click_time_ = now;
          last_click_pos_ = event.position;
        }
      } else {
        has_last_click_ = false;
      }
    }
  }

  void SelectableTile::onEvent(const TouchEvent& event) {
    if (!visible_ || event.count == 0) {
      return;
    }
    const Point pos = event.primaryPosition();
    if (event.type == TouchEventType::Down && bounds_.contains(pos)) {
      const auto now = std::chrono::steady_clock::now();
      const float dx = pos.x - last_touch_pos_.x;
      const float dy = pos.y - last_touch_pos_.y;
      const auto elapsed_ms = std::chrono::duration_cast<std::chrono::milliseconds>(now - last_touch_time_).count();
      const bool is_double = has_last_touch_ && elapsed_ms >= 0 &&
                             static_cast<uint64_t>(elapsed_ms) <= kDoubleClickWindowMs &&
                             ((dx * dx) + (dy * dy)) <= kDoubleTapDistSq;
      if (is_double) {
        has_last_touch_ = false;
        activate();
      } else {
        has_last_touch_ = true;
        last_touch_time_ = now;
        last_touch_pos_ = pos;
      }
    }
  }

  void SelectableTile::onSelectionChanged(bool /*selected*/) noexcept {
    redraw();
  }

  void SelectableTile::onThemeChanged(const WindowTheme& theme) noexcept {
    setTheme(theme);
  }

}  // namespace reflet
