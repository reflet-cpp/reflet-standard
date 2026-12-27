#include <reflet_kits/standard/controls/numeric_input.h>

#include <algorithm>
#include <charconv>
#include <cmath>
#include <cstring>
#include <utility>

namespace reflet {

  namespace {
    constexpr float kDragThresholdPx = 3.0f;
    constexpr float kMinWidthForButtons = 56.0f;
    constexpr float kStepBtnMinWidth = 18.0f;
    constexpr float kStepBtnMaxWidth = 28.0f;
    constexpr float kTextPadX = 6.0f;

    [[nodiscard]] Key resolveNumericKey(const KeyEvent& event) noexcept {
      if (event.key != Key::Unknown) {
        return event.key;
      }
      switch (event.key_code) {
        case 8:
          return Key::Backspace;
        case 13:
          return Key::Enter;
        case 27:
          return Key::Escape;
        case 38:
          return Key::Up;
        case 40:
          return Key::Down;
        default:
          return Key::Unknown;
      }
    }
  }  // namespace

  NumericInput::NumericInput() noexcept {
    accessibleRole(AccessibleRole::TextInput);
    bounds_ = Bounds(0.0f, 0.0f, 140.0f, 30.0f);
  }

  double NumericInput::clampAndNormalize(double val) const noexcept {
    double clamped = std::clamp(val, min_val_, max_val_);
    if (integer_mode_) {
      clamped = std::round(clamped);
      clamped = std::clamp(clamped, min_val_, max_val_);
    }
    if (std::abs(clamped) < 1e-12) {
      clamped = 0.0;
    }
    return clamped;
  }

  NumericInput& NumericInput::setValue(double val) noexcept {
    const double next = clampAndNormalize(val);
    if (value_ != next) {
      value_ = next;
      display_dirty_ = true;
      redraw();
    }
    return *this;
  }

  void NumericInput::setValueAndNotify(double val) noexcept {
    const double next = clampAndNormalize(val);
    if (value_ != next) {
      value_ = next;
      display_dirty_ = true;
      redraw();
      if (on_value_changed_) {
        on_value_changed_(value_);
      }
    }
  }

  NumericInput& NumericInput::setRange(double min_val, double max_val) noexcept {
    min_val_ = min_val;
    max_val_ = std::max(min_val, max_val);
    const double next = clampAndNormalize(value_);
    if (value_ != next) {
      value_ = next;
      display_dirty_ = true;
    }
    redraw();
    return *this;
  }

  NumericInput& NumericInput::setStep(double step) noexcept {
    step_ = std::max(0.0, step);
    return *this;
  }

  NumericInput& NumericInput::setDragSensitivity(double units_per_px) noexcept {
    drag_sensitivity_ = std::max(1e-6, units_per_px);
    return *this;
  }

  NumericInput& NumericInput::setPrecision(uint8_t decimals) noexcept {
    const uint8_t clamped = std::min<uint8_t>(decimals, 12);
    if (precision_ != clamped) {
      precision_ = clamped;
      display_dirty_ = true;
      redraw();
    }
    return *this;
  }

  NumericInput& NumericInput::setIntegerMode(bool integer_mode) noexcept {
    if (integer_mode_ != integer_mode) {
      integer_mode_ = integer_mode;
      value_ = clampAndNormalize(value_);
      display_dirty_ = true;
      redraw();
    }
    return *this;
  }

  NumericInput& NumericInput::setPrefix(std::string_view prefix) noexcept {
    if (prefix_ != prefix) {
      prefix_ = prefix;
      display_dirty_ = true;
      redraw();
    }
    return *this;
  }

  NumericInput& NumericInput::setSuffix(std::string_view suffix) noexcept {
    if (suffix_ != suffix) {
      suffix_ = suffix;
      display_dirty_ = true;
      redraw();
    }
    return *this;
  }

  NumericInput& NumericInput::setShowStepButtons(bool show) noexcept {
    if (show_step_buttons_ != show) {
      show_step_buttons_ = show;
      redraw();
    }
    return *this;
  }

  NumericInput& NumericInput::setCornerRadius(float radius) noexcept {
    const float next = std::max(0.0f, radius);
    if (corner_radius_ != next) {
      corner_radius_ = next;
      redraw();
    }
    return *this;
  }

  NumericInput& NumericInput::setEnabled(bool enabled) noexcept {
    if (enabled_ != enabled) {
      enabled_ = enabled;
      if (!enabled_) {
        is_editing_ = false;
        is_scrubbing_ = false;
        pressed_zone_ = Zone::None;
        hovered_zone_ = Zone::None;
      }
      redraw();
    }
    return *this;
  }

  NumericInput& NumericInput::setOnValueChanged(ValueChangedCallback cb) noexcept {
    on_value_changed_ = std::move(cb);
    return *this;
  }

  NumericInput& NumericInput::setFont(const Font& font) noexcept {
    if (font_override_) {
      *font_override_ = font;
    } else {
      static_cast<void>(font_override_.ensure(font));
    }
    redraw();
    return *this;
  }

  NumericInput& NumericInput::setTheme(const WindowTheme& th) noexcept {
    const bool light = (th.appearance == ThemeAppearance::Light);
    constexpr Color kWhite(255, 255, 255, 255);
    bg_color_ =
        light ? th.window_bg.interpolateWith(kWhite, 0.72f) : th.window_bg.interpolateWith(th.text_primary, 0.06f);
    hover_color_ =
        light ? th.window_bg.interpolateWith(kWhite, 0.88f) : th.window_bg.interpolateWith(th.text_primary, 0.09f);
    button_bg_color_ = th.text_primary.withAlpha(light ? 0.06f : 0.08f);
    button_hover_color_ = th.text_primary.withAlpha(light ? 0.12f : 0.14f);
    button_pressed_color_ = th.text_primary.withAlpha(light ? 0.18f : 0.20f);
    border_color_ = th.text_primary.withAlpha(light ? 0.14f : 0.12f);
    focused_border_color_ = th.accent;
    text_color_ = th.text_primary;
    muted_text_color_ = th.text_muted;
    edit_selection_color_ = th.accent.withAlpha(0.24f);
    redraw();
    return *this;
  }

  void NumericInput::onThemeChanged(const WindowTheme& theme) noexcept {
    setTheme(theme);
  }

  Point NumericInput::preferredSize() const noexcept {
    return Point(140.0f, 30.0f);
  }

  Bounds NumericInput::minusButtonBounds() const noexcept {
    if (!show_step_buttons_ || bounds_.width < kMinWidthForButtons || bounds_.height <= 0.0f) {
      return Bounds{};
    }
    const float bw = std::clamp(bounds_.height * 0.85f, kStepBtnMinWidth, kStepBtnMaxWidth);
    return Bounds(bounds_.x, bounds_.y, bw, bounds_.height);
  }

  Bounds NumericInput::plusButtonBounds() const noexcept {
    if (!show_step_buttons_ || bounds_.width < kMinWidthForButtons || bounds_.height <= 0.0f) {
      return Bounds{};
    }
    const float bw = std::clamp(bounds_.height * 0.85f, kStepBtnMinWidth, kStepBtnMaxWidth);
    return Bounds(bounds_.right() - bw, bounds_.y, bw, bounds_.height);
  }

  Bounds NumericInput::centerBounds() const noexcept {
    if (!show_step_buttons_ || bounds_.width < kMinWidthForButtons || bounds_.height <= 0.0f) {
      return bounds_;
    }
    const float bw = std::clamp(bounds_.height * 0.85f, kStepBtnMinWidth, kStepBtnMaxWidth);
    return Bounds(bounds_.x + bw, bounds_.y, std::max(0.0f, bounds_.width - bw * 2.0f), bounds_.height);
  }

  NumericInput::Zone NumericInput::hitZone(Point pt) const noexcept {
    if (!bounds_.contains(pt)) {
      return Zone::None;
    }
    if (show_step_buttons_ && bounds_.width >= kMinWidthForButtons) {
      if (minusButtonBounds().contains(pt)) {
        return Zone::Minus;
      }
      if (plusButtonBounds().contains(pt)) {
        return Zone::Plus;
      }
    }
    return Zone::Center;
  }

  CursorStyle NumericInput::cursorAt(Point pt) const noexcept {
    if (!isVisible() || !bounds_.contains(pt)) {
      return CursorStyle::Default;
    }
    if (!enabled_) {
      return CursorStyle::NotAllowed;
    }
    if (is_scrubbing_) {
      return CursorStyle::ResizeH;
    }
    const Zone z = hitZone(pt);
    if (z == Zone::Minus || z == Zone::Plus) {
      return CursorStyle::Pointer;
    }
    return is_editing_ ? CursorStyle::Text : CursorStyle::ResizeH;
  }

  std::size_t NumericInput::formatNumber(double val, char* out, std::size_t cap) const noexcept {
    if (cap == 0) {
      return 0;
    }
    const double normalized = (std::abs(val) < 1e-12) ? 0.0 : val;
    if (integer_mode_ || precision_ == 0) {
      const long long iv = std::llround(normalized);
      const auto res = std::to_chars(out, out + cap, iv);
      return (res.ec == std::errc{}) ? static_cast<std::size_t>(res.ptr - out) : 0;
    }
    const auto res = std::to_chars(out, out + cap, normalized, std::chars_format::fixed, static_cast<int>(precision_));
    return (res.ec == std::errc{}) ? static_cast<std::size_t>(res.ptr - out) : 0;
  }

  std::size_t NumericInput::formatDisplay(char* out, std::size_t cap) const noexcept {
    std::size_t pos = 0;
    if (!prefix_.empty() && pos < cap) {
      const std::size_t n = std::min(prefix_.size(), cap - pos);
      std::memcpy(out + pos, prefix_.data(), n);
      pos += n;
    }
    if (pos < cap) {
      pos += formatNumber(value_, out + pos, cap - pos);
    }
    if (!suffix_.empty() && pos < cap) {
      const std::size_t n = std::min(suffix_.size(), cap - pos);
      std::memcpy(out + pos, suffix_.data(), n);
      pos += n;
    }
    return pos;
  }

  void NumericInput::beginEdit() noexcept {
    edit_len_ = formatNumber(value_, edit_buf_.data(), edit_buf_.size() - 1);
    edit_buf_[edit_len_] = '\0';
    is_editing_ = true;
    edit_replace_all_ = true;
    redraw();
  }

  void NumericInput::commitEdit() noexcept {
    if (!is_editing_) {
      return;
    }
    double parsed = value_;
    if (edit_len_ > 0) {
      const char* begin = edit_buf_.data();
      const char* end = begin + edit_len_;
      const auto res = std::from_chars(begin, end, parsed);
      if (res.ec == std::errc{} && res.ptr == end && std::isfinite(parsed)) {
        is_editing_ = false;
        edit_replace_all_ = false;
        setValueAndNotify(parsed);
        redraw();
        return;
      }
    }
    is_editing_ = false;
    edit_replace_all_ = false;
    redraw();
  }

  void NumericInput::cancelEdit() noexcept {
    if (!is_editing_) {
      return;
    }
    is_editing_ = false;
    edit_replace_all_ = false;
    edit_len_ = 0;
    redraw();
  }

  void NumericInput::appendEditChar(char ch) noexcept {
    const bool is_digit = (ch >= '0' && ch <= '9');
    const bool is_minus = (ch == '-');
    const bool is_dot = (ch == '.' && !integer_mode_);
    if (!is_digit && !is_minus && !is_dot) {
      return;
    }

    if (edit_replace_all_) {
      edit_len_ = 0;
      edit_replace_all_ = false;
    }

    if (is_minus && edit_len_ > 0) {
      return;
    }
    if (is_dot) {
      for (std::size_t i = 0; i < edit_len_; ++i) {
        if (edit_buf_[i] == '.') {
          return;
        }
      }
    }

    if (edit_len_ + 1 < edit_buf_.size()) {
      edit_buf_[edit_len_++] = ch;
      edit_buf_[edit_len_] = '\0';
      redraw();
    }
  }

  void NumericInput::draw(Canvas& canvas) {
    if (bounds_.width <= 0.0f || bounds_.height <= 0.0f) {
      return;
    }

    const float alpha_scale = enabled_ ? 1.0f : 0.45f;
    const Color bg = (hovered_zone_ == Zone::Center || is_scrubbing_) ? hover_color_ : bg_color_;
    const Color border = (isFocused() || is_editing_ || is_scrubbing_) ? focused_border_color_ : border_color_;

    canvas.noShadow()
        .borderColor(border.withAlpha(border.aFloat() * alpha_scale), 1.0f)
        .color(bg.withAlpha(bg.aFloat() * alpha_scale))
        .roundedRect(bounds_, corner_radius_)
        .noBorder();

    const bool has_buttons = show_step_buttons_ && bounds_.width >= kMinWidthForButtons;
    const Bounds cb = centerBounds();

    if (has_buttons) {
      const Bounds mb = minusButtonBounds();
      const Bounds pb = plusButtonBounds();

      const Color minus_bg = (pressed_zone_ == Zone::Minus)
                                 ? button_pressed_color_
                                 : ((hovered_zone_ == Zone::Minus) ? button_hover_color_ : button_bg_color_);
      const Color plus_bg = (pressed_zone_ == Zone::Plus)
                                ? button_pressed_color_
                                : ((hovered_zone_ == Zone::Plus) ? button_hover_color_ : button_bg_color_);

      canvas.color(minus_bg.withAlpha(minus_bg.aFloat() * alpha_scale))
          .roundedRect(mb, CornerRadii(corner_radius_, 0.0f, 0.0f, corner_radius_));
      canvas.color(plus_bg.withAlpha(plus_bg.aFloat() * alpha_scale))
          .roundedRect(pb, CornerRadii(0.0f, corner_radius_, corner_radius_, 0.0f));

      // Divider lines between buttons and center
      const Color div_col = border_color_.withAlpha(border_color_.aFloat() * alpha_scale);
      canvas.color(div_col)
          .rect(Bounds(mb.right(), mb.y + 2.0f, 1.0f, std::max(0.0f, mb.height - 4.0f)))
          .rect(Bounds(pb.x - 1.0f, pb.y + 2.0f, 1.0f, std::max(0.0f, pb.height - 4.0f)));

      // '-' glyph
      const Color icon_col = muted_text_color_.withAlpha(muted_text_color_.aFloat() * alpha_scale);
      const float mcx = mb.x + mb.width * 0.5f;
      const float mcy = mb.y + mb.height * 0.5f;
      canvas.color(icon_col).line(Point(mcx - 3.5f, mcy), Point(mcx + 3.5f, mcy), 1.5f);

      // '+' glyph
      const float pcx = pb.x + pb.width * 0.5f;
      const float pcy = pb.y + pb.height * 0.5f;
      canvas.color(icon_col)
          .line(Point(pcx - 3.5f, pcy), Point(pcx + 3.5f, pcy), 1.5f)
          .line(Point(pcx, pcy - 3.5f), Point(pcx, pcy + 3.5f), 1.5f);
    }

    const Bounds text_bounds(cb.x + kTextPadX, cb.y, std::max(0.0f, cb.width - kTextPadX * 2.0f), cb.height);
    if (is_editing_ && edit_replace_all_ && edit_len_ > 0) {
      canvas.color(edit_selection_color_).roundedRect(text_bounds.reduced(1.0f, 4.0f), radii::kMicro);
    }

    std::string_view display_sv;
    if (is_editing_) {
      display_sv = std::string_view(edit_buf_.data(), edit_len_);
    } else {
      if (display_dirty_) {
        display_len_ = formatDisplay(display_buf_.data(), display_buf_.size());
        display_dirty_ = false;
      }
      display_sv = std::string_view(display_buf_.data(), display_len_);
    }

    Font active_font = font_override_ ? *font_override_ : Font{13.0f};
    canvas.color(text_color_.withAlpha(text_color_.aFloat() * alpha_scale))
        .pooledText(text_cache_, display_sv, active_font, text_bounds, Alignment::Center, WrapMode::None, true,
                    VerticalAlignment::Center);
  }

  void NumericInput::onEvent(const MouseEvent& event) {
    if (!enabled_) {
      return;
    }

    if (event.type == MouseEventType::Exit) {
      if (hovered_zone_ != Zone::None) {
        hovered_zone_ = Zone::None;
        redraw();
      }
      return;
    }

    if (event.type == MouseEventType::Move) {
      if (pressed_zone_ == Zone::Center && !is_editing_) {
        const float dx = event.position.x - drag_start_x_;
        if (!did_drag_ && std::abs(dx) >= kDragThresholdPx) {
          did_drag_ = true;
          is_scrubbing_ = true;
        }
        if (is_scrubbing_) {
          setValueAndNotify(drag_start_value_ + static_cast<double>(dx) * drag_sensitivity_);
          event.consumed = true;
          return;
        }
      }
      const Zone next_hover = hitZone(event.position);
      if (hovered_zone_ != next_hover) {
        hovered_zone_ = next_hover;
        redraw();
      }
      return;
    }

    if (event.type == MouseEventType::Down && bounds_.contains(event.position)) {
      setFocused(true);
      const Zone z = hitZone(event.position);
      pressed_zone_ = z;
      if (z == Zone::Center) {
        drag_start_x_ = event.position.x;
        drag_start_value_ = value_;
        did_drag_ = false;
        is_scrubbing_ = false;
      } else if (is_editing_) {
        commitEdit();
      }
      event.consumed = true;
      redraw();
      return;
    }

    if (event.type == MouseEventType::Up) {
      if (pressed_zone_ == Zone::Minus) {
        if (minusButtonBounds().contains(event.position)) {
          setValueAndNotify(value_ - step_);
        }
      } else if (pressed_zone_ == Zone::Plus) {
        if (plusButtonBounds().contains(event.position)) {
          setValueAndNotify(value_ + step_);
        }
      } else if (pressed_zone_ == Zone::Center) {
        if (!did_drag_ && centerBounds().contains(event.position) && !is_editing_) {
          beginEdit();
        }
      }
      pressed_zone_ = Zone::None;
      is_scrubbing_ = false;
      did_drag_ = false;
      hovered_zone_ = hitZone(event.position);
      redraw();
    }
  }

  void NumericInput::onEvent(const TouchEvent& event) {
    if (!enabled_ || event.count == 0) {
      return;
    }
    const Point pt = event.primaryPosition();
    if (event.type == TouchEventType::Down && bounds_.contains(pt)) {
      setFocused(true);
      const Zone z = hitZone(pt);
      pressed_zone_ = z;
      if (z == Zone::Center) {
        drag_start_x_ = pt.x;
        drag_start_value_ = value_;
        did_drag_ = false;
        is_scrubbing_ = false;
      }
      event.consumed = true;
      redraw();
    } else if (event.type == TouchEventType::Move && pressed_zone_ == Zone::Center && !is_editing_) {
      const float dx = pt.x - drag_start_x_;
      if (!did_drag_ && std::abs(dx) >= kDragThresholdPx) {
        did_drag_ = true;
        is_scrubbing_ = true;
      }
      if (is_scrubbing_) {
        setValueAndNotify(drag_start_value_ + static_cast<double>(dx) * drag_sensitivity_);
        event.consumed = true;
      }
    } else if (event.type == TouchEventType::Up) {
      if (pressed_zone_ == Zone::Minus && minusButtonBounds().contains(pt)) {
        setValueAndNotify(value_ - step_);
      } else if (pressed_zone_ == Zone::Plus && plusButtonBounds().contains(pt)) {
        setValueAndNotify(value_ + step_);
      } else if (pressed_zone_ == Zone::Center && !did_drag_ && centerBounds().contains(pt) && !is_editing_) {
        beginEdit();
      }
      pressed_zone_ = Zone::None;
      is_scrubbing_ = false;
      did_drag_ = false;
      event.consumed = true;
      redraw();
    } else if (event.type == TouchEventType::Cancel) {
      pressed_zone_ = Zone::None;
      is_scrubbing_ = false;
      did_drag_ = false;
      redraw();
    }
  }

  void NumericInput::onEvent(const KeyEvent& event) {
    if (!enabled_ || !isFocused()) {
      return;
    }

    if (event.type == KeyEventType::TextInput) {
      const int ch = event.unicode_char;
      if ((ch >= '0' && ch <= '9') || ch == '-' || (ch == '.' && !integer_mode_)) {
        if (!is_editing_) {
          beginEdit();
        }
        appendEditChar(static_cast<char>(ch));
        event.consumed = true;
      }
      return;
    }

    if (event.type != KeyEventType::Down) {
      return;
    }

    const Key k = resolveNumericKey(event);
    if (is_editing_) {
      if (k == Key::Backspace) {
        if (edit_replace_all_) {
          edit_len_ = 0;
          edit_replace_all_ = false;
        } else if (edit_len_ > 0) {
          --edit_len_;
          edit_buf_[edit_len_] = '\0';
        }
        redraw();
        event.consumed = true;
        return;
      }
      if (k == Key::Enter) {
        commitEdit();
        event.consumed = true;
        return;
      }
      if (k == Key::Escape) {
        cancelEdit();
        event.consumed = true;
        return;
      }
      if (k == Key::Up) {
        commitEdit();
        setValueAndNotify(value_ + step_);
        event.consumed = true;
        return;
      }
      if (k == Key::Down) {
        commitEdit();
        setValueAndNotify(value_ - step_);
        event.consumed = true;
        return;
      }
      return;
    }

    if (k == Key::Enter) {
      beginEdit();
      event.consumed = true;
    } else if (k == Key::Up) {
      setValueAndNotify(value_ + step_);
      event.consumed = true;
    } else if (k == Key::Down) {
      setValueAndNotify(value_ - step_);
      event.consumed = true;
    }
  }

  void NumericInput::onFocusChanged(bool focused) noexcept {
    if (!focused && is_editing_) {
      commitEdit();
    }
    redraw();
  }

}  // namespace reflet
