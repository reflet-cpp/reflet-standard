#include <reflet_kits/standard/controls/internal/color_picker_internal.h>

namespace reflet::color_picker_detail {

  constexpr void writeHexByte(char* dst, uint8_t v) noexcept {
    constexpr char kHex[] = "0123456789ABCDEF";
    dst[0] = kHex[(v >> 4) & 0x0Fu];
    dst[1] = kHex[v & 0x0Fu];
  }

  char* appendInt(char* cur, char* end, int val) noexcept {
    const auto res = std::to_chars(cur, end, val);
    return res.ptr;
  }

  char* appendLiteral(char* cur, char* end, std::string_view lit) noexcept {
    const std::size_t n = std::min(lit.size(), static_cast<std::size_t>(end - cur));
    for (std::size_t i = 0; i < n; ++i) {
      cur[i] = lit[i];
    }
    return cur + n;
  }

  std::size_t formatHexColor(char* buf, std::size_t cap, Color c, bool include_alpha) noexcept {
    const std::size_t needed = include_alpha ? 9u : 7u;
    if (cap <= needed) {
      return 0;
    }
    buf[0] = '#';
    writeHexByte(buf + 1, c.r());
    writeHexByte(buf + 3, c.g());
    writeHexByte(buf + 5, c.b());
    if (include_alpha) {
      writeHexByte(buf + 7, c.a());
    }
    buf[needed] = '\0';
    return needed;
  }

  std::size_t formatPercent(char* buf, std::size_t cap, int pct) noexcept {
    if (cap < 2) {
      return 0;
    }
    char* end = buf + cap - 1;
    char* cur = appendInt(buf, end, pct);
    cur = appendLiteral(cur, end, "%");
    *cur = '\0';
    return static_cast<std::size_t>(cur - buf);
  }

  std::size_t formatHeaderLabel(char* buf, std::size_t cap, Color c, bool alpha_enabled, int pct) noexcept {
    if (cap < 8) {
      return 0;
    }
    const std::size_t hex_len = formatHexColor(buf, cap, c, false);
    char* end = buf + cap - 1;
    char* cur = buf + hex_len;
    if (alpha_enabled) {
      cur = appendLiteral(cur, end, "  ");
      cur = appendInt(cur, end, pct);
      cur = appendLiteral(cur, end, "%");
    }
    *cur = '\0';
    return static_cast<std::size_t>(cur - buf);
  }

  std::size_t formatRgb(char* buf, std::size_t cap, Color c) noexcept {
    if (cap < 2) {
      return 0;
    }
    char* end = buf + cap - 1;
    char* cur = appendInt(buf, end, static_cast<int>(c.r()));
    cur = appendLiteral(cur, end, ", ");
    cur = appendInt(cur, end, static_cast<int>(c.g()));
    cur = appendLiteral(cur, end, ", ");
    cur = appendInt(cur, end, static_cast<int>(c.b()));
    *cur = '\0';
    return static_cast<std::size_t>(cur - buf);
  }

  std::size_t formatThreeIntsPercent(char* buf, std::size_t cap, int a, int b, int c) noexcept {
    if (cap < 2) {
      return 0;
    }
    char* end = buf + cap - 1;
    char* cur = appendInt(buf, end, a);
    cur = appendLiteral(cur, end, ", ");
    cur = appendInt(cur, end, b);
    cur = appendLiteral(cur, end, "%, ");
    cur = appendInt(cur, end, c);
    cur = appendLiteral(cur, end, "%");
    *cur = '\0';
    return static_cast<std::size_t>(cur - buf);
  }

  constexpr int hexDigitValue(char ch) noexcept {
    if (ch >= '0' && ch <= '9') {
      return ch - '0';
    }
    if (ch >= 'a' && ch <= 'f') {
      return 10 + (ch - 'a');
    }
    if (ch >= 'A' && ch <= 'F') {
      return 10 + (ch - 'A');
    }
    return -1;
  }

  bool parseHexColor(std::string_view text, bool alpha_enabled, Color& out_color) noexcept {
    if (!text.empty() && text.front() == '#') {
      text.remove_prefix(1);
    }
    if (text.size() != 6 && text.size() != 8) {
      return false;
    }
    std::array<uint8_t, 4> bytes{0, 0, 0, 255};
    const std::size_t byte_count = text.size() / 2;
    for (std::size_t i = 0; i < byte_count; ++i) {
      const int hi = hexDigitValue(text[i * 2]);
      const int lo = hexDigitValue(text[i * 2 + 1]);
      if (hi < 0 || lo < 0) {
        return false;
      }
      bytes[i] = static_cast<uint8_t>((hi << 4) | lo);
    }
    if (!alpha_enabled) {
      bytes[3] = 255;
    }
    out_color = Color(bytes[0], bytes[1], bytes[2], bytes[3]);
    return true;
  }

  bool parseTriplet(std::string_view text, std::array<int, 3>& out_vals) noexcept {
    std::size_t idx = 0;
    std::size_t count = 0;
    while (idx < text.size() && count < 3) {
      while (idx < text.size() && (text[idx] == ' ' || text[idx] == ',' || text[idx] == '%' || text[idx] == '\t')) {
        ++idx;
      }
      if (idx >= text.size()) {
        break;
      }
      if (text[idx] < '0' || text[idx] > '9') {
        return false;
      }
      int val = 0;
      while (idx < text.size() && text[idx] >= '0' && text[idx] <= '9') {
        val = val * 10 + (text[idx] - '0');
        if (val > 360) {
          break;
        }
        ++idx;
      }
      out_vals[count++] = val;
      while (idx < text.size() && (text[idx] == '%' || text[idx] == ' ')) {
        ++idx;
      }
    }
    return count == 3;
  }

  void drawCheckerboard(Canvas& canvas,
                        const Bounds& rect,
                        float cell_size,
                        float radius,
                        float alpha_scale,
                        Color dark_c = Color(26, 28, 34, 255),
                        Color light_c = Color(48, 52, 62, 255)) noexcept {
    if (rect.width <= 0.0f || rect.height <= 0.0f) {
      return;
    }
    const Color dark_cell = dark_c.withAlpha(alpha_scale);
    const Color light_cell = light_c.withAlpha(alpha_scale);

    canvas.noBorder().noShadow().color(dark_cell).roundedRect(rect, radius);

    // Keep interior checkerboard strictly inside straight bounds so ShapeBatcher never flushes
    // a scissor clip per checkerboard.
    const float inset_y = std::min(1.5f, rect.height * 0.12f);
    const float inset_x = std::max(inset_y, radius * 0.42f);
    const Bounds inner(rect.x + inset_x, rect.y + inset_y, std::max(0.0f, rect.width - inset_x * 2.0f),
                       std::max(0.0f, rect.height - inset_y * 2.0f));
    if (inner.width <= 0.0f || inner.height <= 0.0f) {
      return;
    }

    const int cols = static_cast<int>(std::ceil(inner.width / cell_size));
    const int rows = static_cast<int>(std::ceil(inner.height / cell_size));
    canvas.color(light_cell);
    for (int r = 0; r < rows; ++r) {
      const float cy = inner.y + static_cast<float>(r) * cell_size;
      const float ch = std::min(cell_size, inner.bottom() - cy);
      for (int c = 0; c < cols; ++c) {
        if (((r + c) & 1) == 0) {
          continue;
        }
        const float cx = inner.x + static_cast<float>(c) * cell_size;
        const float cw = std::min(cell_size, inner.right() - cx);
        canvas.rect(Bounds(cx, cy, cw, ch));
      }
    }
  }

  void drawSleekThumb(Canvas& canvas, Point center, float radius, Color fill_color, float alpha_scale) noexcept {
    // Adaptive contrast ring: light (#E6ECF5) on dark colors, dark (#14161C) on bright colors.
    const float r_n = static_cast<float>(fill_color.r()) / 255.0f;
    const float g_n = static_cast<float>(fill_color.g()) / 255.0f;
    const float b_n = static_cast<float>(fill_color.b()) / 255.0f;
    const float a_n = static_cast<float>(fill_color.a()) / 255.0f;
    const float rgb_lum = 0.299f * r_n + 0.587f * g_n + 0.114f * b_n;
    const float lum = rgb_lum * a_n + 0.14f * (1.0f - a_n);
    // High-contrast switch (never muddy gray on medium tones)
    const Color ring_col = (lum < 0.58f) ? Color(244, 247, 255, 250) : Color(18, 20, 26, 250);

    canvas.noShadow()
        .color(fill_color.withAlpha(alpha_scale))
        .borderColor(ring_col.withAlpha(alpha_scale), 2.4f)
        .circle(center, radius)
        .noBorder();
  }

}  // namespace reflet::color_picker_detail

namespace reflet {

  using namespace color_picker_detail;

  void ColorPicker::drawPickerBody(Canvas& canvas,
                                   const Bounds& area,
                                   bool with_footer,
                                   float alpha_scale) const noexcept {
    const PanelLayout& l = getLayout(area, with_footer);

    // 1. 1-instance GPU per-pixel 2D Saturation/Value gradient pad (concentric corner < outer kCard)
    const Color pure_hue = pure_hue_.withAlpha(alpha_scale);
    canvas.noBorder().noShadow().svPadRect(l.sv_rect, pure_hue, radii::kControl);

    // SV thumb (larger radius, luminance-adaptive ring, zero shadow)
    const float cursor_x = std::clamp(l.sv_rect.x + saturation_ * l.sv_rect.width, l.sv_rect.x + kSvThumbMargin,
                                      l.sv_rect.right() - kSvThumbMargin);
    const float cursor_y = std::clamp(l.sv_rect.y + (1.0f - value_) * l.sv_rect.height, l.sv_rect.y + kSvThumbMargin,
                                      l.sv_rect.bottom() - kSvThumbMargin);
    const Color opaque_rgb = opaque_rgb_;
    drawSleekThumb(canvas, Point(cursor_x, cursor_y), kSvThumbRadius, opaque_rgb, alpha_scale);

    // 2. 1-instance GPU per-pixel Rainbow Hue spectrum bar
    const float hue_r = l.hue_rect.height * 0.5f;
    canvas.noBorder().noShadow().hueBarRect(l.hue_rect, hue_r, alpha_scale);

    const float hue_thumb_r = hue_r + kBarThumbMargin;
    const float hue_cx = std::clamp(l.hue_rect.x + hue_ * l.hue_rect.width, l.hue_rect.x + hue_thumb_r,
                                    l.hue_rect.right() - hue_thumb_r);
    const float hue_cy = l.hue_rect.y + l.hue_rect.height * 0.5f;
    drawSleekThumb(canvas, Point(hue_cx, hue_cy), hue_thumb_r, pure_hue, alpha_scale);

    // 3. Alpha checkerboard + 1-instance GPU per-pixel gradient bar
    if (alpha_enabled_ && l.alpha_rect.width > 0.0f) {
      const float alpha_r = l.alpha_rect.height * 0.5f;
      drawCheckerboard(canvas, l.alpha_rect, kCheckerSizeAlpha, alpha_r, alpha_scale);
      canvas.noBorder().noShadow().linearGradientRect(l.alpha_rect, opaque_rgb.withAlpha(0.0f),
                                                      opaque_rgb.withAlpha(alpha_scale), alpha_r);

      const float a_thumb_r = alpha_r + kBarThumbMargin;
      const float a_cx = std::clamp(l.alpha_rect.x + alpha_ * l.alpha_rect.width, l.alpha_rect.x + a_thumb_r,
                                    l.alpha_rect.right() - a_thumb_r);
      const float a_cy = l.alpha_rect.y + l.alpha_rect.height * 0.5f;
      drawSleekThumb(canvas, Point(a_cx, a_cy), a_thumb_r, current_color_, alpha_scale);
    }

    // 4. Swatch, [Hex] [TextEditor] [100%] pills, [Last Colors / Presets] pill, and 2x6 true squares
    if (with_footer) {
      if (l.swatch_rect.width > 0.0f && l.swatch_rect.height > 0.0f) {
        drawCheckerboard(canvas, l.swatch_rect, kCheckerSizeSwatch, kSwatchRadius, alpha_scale, checker_dark_,
                         checker_light_);
        canvas.noBorder()
            .noShadow()
            .color(current_color_.withAlpha(alpha_scale))
            .roundedRect(l.swatch_rect, kSwatchRadius);
      }

      const Color pill_bg = pill_bg_color_.withAlpha(alpha_scale);

      if (alpha_enabled_ && l.alpha_tag_rect.width > 0.0f) {
        canvas.panel(l.alpha_tag_rect, 6.0f, pill_bg);
        if (font_override_) {
          canvas.label(std::string_view(cached_alpha_pct_.data(), cached_alpha_pct_len_), *font_override_,
                       l.alpha_tag_rect, text_color_.withAlpha(alpha_scale), Alignment::Center,
                       VerticalAlignment::Center);
        }
      }

      // mode_dropdown_ renders as a real child Dropdown widget (see drawHierarchy / drawPopup)

      for (std::size_t i = 0; i < kPresetColors.size(); ++i) {
        const std::size_t row = i / kPresetColumns;
        const std::size_t col = i % kPresetColumns;
        const float px = l.preset_start_x + static_cast<float>(col) * l.preset_step_x;
        const float py = l.preset_y + static_cast<float>(row) * l.preset_step_y;
        const Bounds tile(px, py, l.preset_tile_w, l.preset_tile_h);

        if (show_recents_ && i >= recent_count_) {
          canvas.borderColor(border_color_.withAlpha(alpha_scale), 1.0f)
              .color(panel_bg_color_.withAlpha(alpha_scale))
              .roundedRect(tile, kPresetTileRadius);
          continue;
        }

        const Color swatch_col = show_recents_ ? recent_colors_[i] : kPresetColors[i];
        const bool active = (swatch_col.r() == current_color_.r() && swatch_col.g() == current_color_.g() &&
                             swatch_col.b() == current_color_.b());
        if (active) {
          canvas.borderColor(text_color_.withAlpha(0.88f * alpha_scale), 1.5f);
        } else {
          canvas.noBorder();
        }
        canvas.color(swatch_col.withAlpha(alpha_scale)).roundedRect(tile, kPresetTileRadius);
      }
      canvas.noBorder();
    }
  }

  void ColorPicker::drawTriggerHeader(Canvas& canvas) const noexcept {
    const float sw_sz = std::max(16.0f, bounds_.height - 12.0f);
    const Bounds swatch(bounds_.x + 6.0f, bounds_.y + (bounds_.height - sw_sz) * 0.5f, sw_sz, sw_sz);
    drawCheckerboard(canvas, swatch, kCheckerSizeHeader, kHeaderSwatchRadius, 1.0f, checker_dark_, checker_light_);
    canvas.noBorder().color(current_color_).roundedRect(swatch, kHeaderSwatchRadius);

    if (font_override_) {
      canvas.label(std::string_view(cached_header_label_.data(), cached_header_label_len_), *font_override_,
                   Bounds(swatch.right() + 10.0f, bounds_.y, std::max(40.0f, bounds_.right() - swatch.right() - 28.0f),
                          bounds_.height),
                   text_color_, Alignment::Left, VerticalAlignment::Center);
    }

    const float cx = bounds_.right() - spacing::kMdLg;
    const float cy = bounds_.y + bounds_.height * 0.5f;
    const Color chev_col = text_color_.withAlpha(0.72f);
    const float sz = 3.5f;
    const float prog = std::clamp(popup_anim_, 0.0f, 1.0f);
    const float dir = 1.0f - 2.0f * prog;
    canvas.color(chev_col)
        .line(Point(cx - sz, cy - sz * 0.5f * dir), Point(cx, cy + sz * 0.5f * dir), 1.5f)
        .line(Point(cx, cy + sz * 0.5f * dir), Point(cx + sz, cy - sz * 0.5f * dir), 1.5f);
  }

  void ColorPicker::draw(Canvas& canvas) {
    if (!popup_mode_) {
      canvas.panel(bounds_, radii::kCard, surface_bg_color_, border_color_, 1.0f);
      drawPickerBody(canvas, bounds_, footer_visible_, 1.0f);
      return;
    }

    if (isPopupVisible()) {
      return;
    }

    // Sleek borderless trigger pill with checkerboard-backed color swatch + hex + alpha%
    const Color bg = (is_open_ || is_hovered_) ? hover_bg_color_ : surface_bg_color_;
    canvas.panel(bounds_, radii::kControl, bg, border_color_, 1.0f);
    drawTriggerHeader(canvas);
  }

  void ColorPicker::drawPopup(Canvas& canvas) noexcept {
    if (!isPopupVisible()) {
      return;
    }
    const Bounds full_pop = popupBounds();
    const float a = std::clamp(popup_anim_, 0.0f, 1.0f);
    const float anim_h = full_pop.height * a;
    if (anim_h <= 1.0f) {
      return;
    }

    // Unified Dropdown-style expansion: trigger + popup share one seamless opaque container,
    // while contents sit at full opacity inside an expanding scissor clip.
    const Bounds expanded_rect(bounds_.x, bounds_.y, full_pop.width, bounds_.height + anim_h);
    canvas.pushClip(expanded_rect.expanded(2.0f, 2.0f));
    canvas.noBorder().noShadow().color(surface_bg_color_.withAlpha(1.0f)).roundedRect(expanded_rect, radii::kControl);
    drawTriggerHeader(canvas);

    const Bounds clip_area(full_pop.x, full_pop.y, full_pop.width, anim_h);
    canvas.pushClip(clip_area);
    drawPickerBody(canvas, full_pop, true, 1.0f);
    if (hex_editor_.isVisible()) {
      hex_editor_.draw(canvas);
    }
    if (mode_dropdown_.isVisible()) {
      mode_dropdown_.draw(canvas);
    }
    if (format_dropdown_.isVisible()) {
      format_dropdown_.draw(canvas);
    }
    canvas.popClip();
    canvas.popClip();
  }

}  // namespace reflet
