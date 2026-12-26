#include <reflet_kits/standard/controls/internal/color_picker_internal.h>

#include <reflet_graphics/animation/easing.h>

namespace reflet {

  using namespace color_picker_detail;

  ColorPicker::ColorPicker() noexcept {
    accessibleRole(AccessibleRole::Container);
    bounds_ = {0.0f, 0.0f, 200.0f, 200.0f};
    hex_editor_.setPlaceholder("#RRGGBBAA")
        .setBackgroundColor(Color(20, 22, 28, 255), Color(26, 29, 38, 255))
        .setOnTextChange(TextEditor::TextChangeCallback::bind<&ColorPicker::onHexTextChanged>(this))
        .visible(false);
    mode_dropdown_.addItems("Presets", "Last Colors")
        .selected(0)
        .dualChevrons(true)
        .setRadius(6.0f)
        .setColors(Color(20, 22, 28, 255), Color(28, 31, 40, 255), Color(18, 20, 26, 255), palette::kTextPrimary)
        .onChange(Dropdown::ChangeCallback::bind<&ColorPicker::onModeDropdownChanged>(this))
        .visible(false);
    format_dropdown_.addItems("Hex", "RGB", "HSL", "HSV")
        .selected(0)
        .dualChevrons(true)
        .setRadius(6.0f)
        .setColors(Color(20, 22, 28, 255), Color(28, 31, 40, 255), Color(18, 20, 26, 255), palette::kTextPrimary)
        .onChange(Dropdown::ChangeCallback::bind<&ColorPicker::onFormatDropdownChanged>(this))
        .visible(false);
    addChildren(&hex_editor_, &mode_dropdown_, &format_dropdown_);
    updateCurrentColor(true);
  }

  void ColorPicker::onFormatDropdownChanged(std::size_t index, std::string_view /*label*/) {
    color_format_ = static_cast<ColorFormat>(std::min<std::size_t>(index, 3));
    syncHexEditorText();
    redraw();
  }

  void ColorPicker::onModeDropdownChanged(std::size_t index, std::string_view /*label*/) {
    show_recents_ = (index == 1);
    redraw();
  }

  void ColorPicker::recordRecentColor(Color c) noexcept {
    // Avoid duplicates by RGB+A
    for (std::size_t i = 0; i < recent_count_; ++i) {
      if (recent_colors_[i].r() == c.r() && recent_colors_[i].g() == c.g() && recent_colors_[i].b() == c.b() &&
          recent_colors_[i].a() == c.a()) {
        if (i == 0) {
          return;
        }
        for (std::size_t j = i; j > 0; --j) {
          recent_colors_[j] = recent_colors_[j - 1];
        }
        recent_colors_[0] = c;
        return;
      }
    }
    const std::size_t move_end = std::min(recent_count_, recent_colors_.size() - 1);
    for (std::size_t j = move_end; j > 0; --j) {
      recent_colors_[j] = recent_colors_[j - 1];
    }
    recent_colors_[0] = c;
    if (recent_count_ < recent_colors_.size()) {
      ++recent_count_;
    }
  }

  void ColorPicker::onHexTextChanged(std::string_view text) {
    if (syncing_hex_) {
      return;
    }
    if (color_format_ == ColorFormat::Hex) {
      Color parsed{};
      if (parseHexColor(text, alpha_enabled_, parsed)) {
        rgbToHsv(parsed, hue_, saturation_, value_);
        alpha_ = alpha_enabled_ ? (static_cast<float>(parsed.a()) / 255.0f) : 1.0f;
        updateCurrentColor(false);
        recordRecentColor(current_color_);
      }
      return;
    }
    std::array<int, 3> vals{};
    if (!parseTriplet(text, vals)) {
      return;
    }
    if (color_format_ == ColorFormat::Rgb) {
      const Color parsed(static_cast<uint8_t>(std::clamp(vals[0], 0, 255)),
                         static_cast<uint8_t>(std::clamp(vals[1], 0, 255)),
                         static_cast<uint8_t>(std::clamp(vals[2], 0, 255)), current_color_.a());
      rgbToHsv(parsed, hue_, saturation_, value_);
    } else if (color_format_ == ColorFormat::Hsl) {
      const float h = static_cast<float>(std::clamp(vals[0], 0, 360)) / 360.0f;
      const float s = static_cast<float>(std::clamp(vals[1], 0, 100)) / 100.0f;
      const float l = static_cast<float>(std::clamp(vals[2], 0, 100)) / 100.0f;
      hue_ = h;
      hslToHsv(h, s, l, saturation_, value_);
    } else if (color_format_ == ColorFormat::Hsv) {
      hue_ = static_cast<float>(std::clamp(vals[0], 0, 360)) / 360.0f;
      saturation_ = static_cast<float>(std::clamp(vals[1], 0, 100)) / 100.0f;
      value_ = static_cast<float>(std::clamp(vals[2], 0, 100)) / 100.0f;
    }
    updateCurrentColor(false);
    recordRecentColor(current_color_);
  }

  void ColorPicker::syncHexEditorText() noexcept {
    std::array<char, 24> buf{};
    std::size_t len = 0;
    switch (color_format_) {
      case ColorFormat::Hex:
        len = formatHexColor(buf.data(), buf.size(), current_color_, alpha_enabled_);
        hex_editor_.setPlaceholder(alpha_enabled_ ? "#RRGGBBAA" : "#RRGGBB");
        break;
      case ColorFormat::Rgb:
        len = formatRgb(buf.data(), buf.size(), current_color_);
        hex_editor_.setPlaceholder("R, G, B");
        break;
      case ColorFormat::Hsl: {
        float hs = 0.0f;
        float hl = 0.0f;
        hsvToHsl(hue_, saturation_, value_, hs, hl);
        len = formatThreeIntsPercent(buf.data(), buf.size(), static_cast<int>(std::round(hue_ * 360.0f)),
                                     static_cast<int>(std::round(hs * 100.0f)),
                                     static_cast<int>(std::round(hl * 100.0f)));
        hex_editor_.setPlaceholder("H, S%, L%");
        break;
      }
      case ColorFormat::Hsv:
        len = formatThreeIntsPercent(buf.data(), buf.size(), static_cast<int>(std::round(hue_ * 360.0f)),
                                     static_cast<int>(std::round(saturation_ * 100.0f)),
                                     static_cast<int>(std::round(value_ * 100.0f)));
        hex_editor_.setPlaceholder("H, S%, V%");
        break;
    }
    syncing_hex_ = true;
    hex_editor_.setText(std::string_view(buf.data(), len));
    syncing_hex_ = false;
  }

  void ColorPicker::updateFormattedCaches() noexcept {
    const int pct = static_cast<int>(std::round(alpha_ * 100.0f));
    cached_alpha_pct_len_ = formatPercent(cached_alpha_pct_.data(), cached_alpha_pct_.size(), pct);
    cached_header_label_len_ = formatHeaderLabel(cached_header_label_.data(), cached_header_label_.size(),
                                                 current_color_, alpha_enabled_, pct);
  }

  ColorPicker& ColorPicker::setColor(Color c) noexcept {
    rgbToHsv(c, hue_, saturation_, value_);
    alpha_ = alpha_enabled_ ? (static_cast<float>(c.a()) / 255.0f) : 1.0f;
    current_color_ = alpha_enabled_ ? c : c.withAlpha(1.0f);
    pure_hue_ = hsvToRgb(hue_, 1.0f, 1.0f, 1.0f);
    opaque_rgb_ = hsvToRgb(hue_, saturation_, value_, 1.0f);
    updateFormattedCaches();
    syncHexEditorText();
    redraw();
    if (callback_) {
      callback_(current_color_);
    }
    return *this;
  }

  ColorPicker& ColorPicker::setHue(float h) noexcept {
    hue_ = std::clamp(h, 0.0f, 1.0f);
    updateCurrentColor();
    return *this;
  }

  ColorPicker& ColorPicker::setSaturation(float s) noexcept {
    saturation_ = std::clamp(s, 0.0f, 1.0f);
    updateCurrentColor();
    return *this;
  }

  ColorPicker& ColorPicker::setValue(float v) noexcept {
    value_ = std::clamp(v, 0.0f, 1.0f);
    updateCurrentColor();
    return *this;
  }

  ColorPicker& ColorPicker::setAlpha(float a) noexcept {
    alpha_ = std::clamp(a, 0.0f, 1.0f);
    updateCurrentColor();
    return *this;
  }

  ColorPicker& ColorPicker::open() noexcept {
    if (!popup_mode_ || is_open_) {
      return *this;
    }
    is_open_ = true;
    panel_layout_dirty_ = true;
    onLayout();
    redraw();
    return *this;
  }

  ColorPicker& ColorPicker::close() noexcept {
    if (!is_open_) {
      return *this;
    }
    is_open_ = false;
    dragging_sv_ = false;
    dragging_hue_ = false;
    dragging_alpha_ = false;
    hex_editor_.setFocused(false);
    mode_dropdown_.close();
    format_dropdown_.close();
    redraw();
    return *this;
  }

  ColorPicker& ColorPicker::togglePopup() noexcept {
    if (is_open_) {
      close();
    } else {
      open();
    }
    return *this;
  }

  bool ColorPicker::onTick(float dt) noexcept {
    bool animating = false;
    if (hex_editor_.isVisible()) {
      hex_editor_.tick(dt);
      if (hex_editor_.isFocused()) {
        animating = true;
      }
    }
    if (mode_dropdown_.isVisible() && mode_dropdown_.tick(dt)) {
      animating = true;
    }
    if (format_dropdown_.isVisible() && format_dropdown_.tick(dt)) {
      animating = true;
    }
    if (!popup_mode_ || dt <= 0.0f) {
      return animating;
    }
    const float clamped_dt = std::min(dt, 0.05f);
    const float target = is_open_ ? 1.0f : 0.0f;
    const float diff = target - popup_anim_;
    if (std::abs(diff) <= 0.004f) {
      const bool changed = (popup_anim_ != target);
      popup_anim_ = target;
      if (popup_anim_ <= 0.01f) {
        hex_editor_.visible(false);
        mode_dropdown_.visible(false);
        format_dropdown_.visible(false);
      }
      if (changed) {
        redraw();
      }
      return animating;
    }
    const float factor = reflet::expDecayAlpha(kPopupAnimSpeed, clamped_dt);
    popup_anim_ += diff * factor;
    redraw();
    return true;
  }

  void ColorPicker::updateCurrentColor(bool sync_hex) noexcept {
    pure_hue_ = hsvToRgb(hue_, 1.0f, 1.0f, 1.0f);
    opaque_rgb_ = hsvToRgb(hue_, saturation_, value_, 1.0f);
    current_color_ = alpha_enabled_ ? opaque_rgb_.withAlpha(alpha_) : opaque_rgb_;
    updateFormattedCaches();
    if (sync_hex) {
      syncHexEditorText();
    }
    redraw();
    if (callback_) {
      callback_(current_color_);
    }
  }

  Color ColorPicker::hsvToRgb(float h, float s, float v, float a) noexcept {
    const float c = v * s;
    const float hp = h * 6.0f;
    const float x = c * (1.0f - std::abs(std::fmod(hp, 2.0f) - 1.0f));
    const float m = v - c;

    float r = 0.0f, g = 0.0f, b = 0.0f;
    if (hp < 1.0f) {
      r = c;
      g = x;
    } else if (hp < 2.0f) {
      r = x;
      g = c;
    } else if (hp < 3.0f) {
      g = c;
      b = x;
    } else if (hp < 4.0f) {
      g = x;
      b = c;
    } else if (hp < 5.0f) {
      r = x;
      b = c;
    } else {
      r = c;
      b = x;
    }

    return Color(static_cast<uint8_t>(std::clamp((r + m) * 255.0f, 0.0f, 255.0f)),
                 static_cast<uint8_t>(std::clamp((g + m) * 255.0f, 0.0f, 255.0f)),
                 static_cast<uint8_t>(std::clamp((b + m) * 255.0f, 0.0f, 255.0f)),
                 static_cast<uint8_t>(std::clamp(a * 255.0f, 0.0f, 255.0f)));
  }

  void ColorPicker::rgbToHsv(Color c, float& h, float& s, float& v) noexcept {
    const float r = c.r() / 255.0f;
    const float g = c.g() / 255.0f;
    const float b = c.b() / 255.0f;

    const float max_c = std::max({r, g, b});
    const float min_c = std::min({r, g, b});
    const float delta = max_c - min_c;

    v = max_c;
    s = (max_c > 1e-5f) ? (delta / max_c) : 0.0f;

    if (delta < 1e-5f) {
      h = 0.0f;
    } else if (max_c == r) {
      h = std::fmod((g - b) / delta, 6.0f) / 6.0f;
      if (h < 0.0f)
        h += 1.0f;
    } else if (max_c == g) {
      h = (((b - r) / delta) + 2.0f) / 6.0f;
    } else {
      h = (((r - g) / delta) + 4.0f) / 6.0f;
    }
  }

}  // namespace reflet
