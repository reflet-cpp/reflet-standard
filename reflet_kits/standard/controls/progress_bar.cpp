#include <reflet_kits/standard/controls/progress_bar.h>

#include <algorithm>
#include <charconv>
#include <cmath>

namespace reflet {

  namespace {
    constexpr float kIndeterminateSpeed = 0.85f;
    constexpr float kIndeterminatePulseRatio = 0.35f;
    constexpr float kDefaultTrackHeight = 8.0f;
    constexpr float kPctReserveWidth = 42.0f;
  }  // namespace

  ProgressBar::ProgressBar() noexcept {
    accessibleRole(AccessibleRole::Container);
    bounds_ = Bounds(0.0f, 0.0f, 220.0f, 16.0f);
  }

  ProgressBar& ProgressBar::setValue(float progress) noexcept {
    const float clamped = std::clamp(progress, 0.0f, 1.0f);
    if (value_ != clamped) {
      value_ = clamped;
      pct_dirty_ = true;
      redraw();
    }
    return *this;
  }

  ProgressBar& ProgressBar::setIndeterminate(bool indeterminate) noexcept {
    if (indeterminate_ != indeterminate) {
      indeterminate_ = indeterminate;
      if (!indeterminate_) {
        indeterminate_phase_ = 0.0f;
      }
      redraw();
    }
    return *this;
  }

  ProgressBar& ProgressBar::setShowPercentage(bool show) noexcept {
    if (show_percentage_ != show) {
      show_percentage_ = show;
      if (show_percentage_) {
        pct_dirty_ = true;
      }
      redraw();
    }
    return *this;
  }

  ProgressBar& ProgressBar::setLabel(std::string_view label) noexcept {
    if (label_ != label) {
      label_ = label;
      redraw();
    }
    return *this;
  }

  ProgressBar& ProgressBar::setSegmentCount(uint8_t segments) noexcept {
    if (segment_count_ != segments) {
      segment_count_ = segments;
      redraw();
    }
    return *this;
  }

  ProgressBar& ProgressBar::setCornerRadius(float radius) noexcept {
    const float next = std::max(0.0f, radius);
    if (corner_radius_ != next) {
      corner_radius_ = next;
      redraw();
    }
    return *this;
  }

  ProgressBar& ProgressBar::setColors(Color track, Color fill, Color text) noexcept {
    track_color_ = track;
    fill_color_ = fill;
    text_color_ = text;
    has_explicit_theme_ = true;
    redraw();
    return *this;
  }

  ProgressBar& ProgressBar::setTheme(const WindowTheme& th) noexcept {
    const bool light = (th.appearance == ThemeAppearance::Light);
    track_color_ = th.text_primary.withAlpha(light ? 0.14f : 0.16f);
    fill_color_ = th.accent;
    text_color_ = th.text_primary;
    has_explicit_theme_ = true;
    redraw();
    return *this;
  }

  void ProgressBar::onThemeChanged(const WindowTheme& theme) noexcept {
    setTheme(theme);
  }

  ProgressBar& ProgressBar::setFont(const Font& font) noexcept {
    if (font_override_) {
      *font_override_ = font;
    } else {
      static_cast<void>(font_override_.ensure(font));
    }
    redraw();
    return *this;
  }

  bool ProgressBar::onTick(float dt) noexcept {
    if (!indeterminate_ || dt <= 0.0f) {
      return false;
    }
    indeterminate_phase_ = std::fmod(indeterminate_phase_ + dt * kIndeterminateSpeed, 1.0f);
    if (indeterminate_phase_ < 0.0f) {
      indeterminate_phase_ += 1.0f;
    }
    redraw();
    return true;
  }

  Point ProgressBar::preferredSize() const noexcept {
    if (!label_.empty()) {
      return Point(220.0f, 28.0f);
    }
    if (show_percentage_) {
      return Point(220.0f, 18.0f);
    }
    return Point(220.0f, 10.0f);
  }

  void ProgressBar::draw(Canvas& canvas) {
    if (bounds_.width <= 0.0f || bounds_.height <= 0.0f) {
      return;
    }

    Color track_col = track_color_;
    Color fill_col = fill_color_;
    Color text_col = text_color_;
    if (!has_explicit_theme_) {
      if (const WindowTheme* th = Environment::find<env::ThemeKey>(this)) {
        const bool light = (th->appearance == ThemeAppearance::Light);
        track_col = th->text_primary.withAlpha(light ? 0.14f : 0.16f);
        fill_col = th->accent;
        text_col = th->text_primary;
      }
    }
    Font active_font = resolvedFont();

    canvas.noBorder().noShadow();

    Bounds bar_bounds = bounds_;
    const bool draw_pct = show_percentage_ && !indeterminate_;
    const bool has_header_row = !label_.empty() && bounds_.height >= 22.0f;

    std::string_view pct_sv{};
    if (draw_pct) {
      if (pct_dirty_) {
        const int pct = static_cast<int>(std::lround(value_ * 100.0f));
        const auto res = std::to_chars(pct_buf_.data(), pct_buf_.data() + pct_buf_.size() - 1, pct);
        if (res.ec == std::errc{}) {
          *res.ptr = '%';
          pct_len_ = static_cast<std::size_t>(res.ptr - pct_buf_.data() + 1);
        } else {
          pct_len_ = 0;
        }
        pct_dirty_ = false;
      }
      pct_sv = std::string_view(pct_buf_.data(), pct_len_);
    }

    if (has_header_row) {
      const float row_h = std::min(16.0f, bounds_.height * 0.58f);
      const float label_w = draw_pct ? std::max(0.0f, bounds_.width - kPctReserveWidth) : bounds_.width;
      const Bounds label_bounds(bounds_.x, bounds_.y, label_w, row_h);
      canvas.color(text_col).pooledText(label_cache_, label_, active_font, label_bounds, Alignment::Left,
                                        WrapMode::None, true, VerticalAlignment::Center);
      if (draw_pct && !pct_sv.empty()) {
        const Bounds pct_bounds(bounds_.right() - kPctReserveWidth, bounds_.y, kPctReserveWidth, row_h);
        canvas.color(text_col).pooledText(pct_cache_, pct_sv, active_font, pct_bounds, Alignment::Right, WrapMode::None,
                                          true, VerticalAlignment::Center);
      }
      const float track_h = std::min(kDefaultTrackHeight, std::max(4.0f, bounds_.height - row_h - 4.0f));
      bar_bounds = Bounds(bounds_.x, bounds_.bottom() - track_h, bounds_.width, track_h);
    } else if (draw_pct && bounds_.width >= kPctReserveWidth + 24.0f) {
      const float track_h = std::min(kDefaultTrackHeight, bounds_.height);
      const float track_y = bounds_.y + (bounds_.height - track_h) * 0.5f;
      bar_bounds = Bounds(bounds_.x, track_y, bounds_.width - kPctReserveWidth, track_h);
      if (!pct_sv.empty()) {
        const Bounds pct_bounds(bounds_.right() - kPctReserveWidth, bounds_.y, kPctReserveWidth, bounds_.height);
        canvas.color(text_col).pooledText(pct_cache_, pct_sv, active_font, pct_bounds, Alignment::Right, WrapMode::None,
                                          true, VerticalAlignment::Center);
      }
    } else {
      const float track_h = std::min(12.0f, bounds_.height);
      const float track_y = bounds_.y + (bounds_.height - track_h) * 0.5f;
      bar_bounds = Bounds(bounds_.x, track_y, bounds_.width, track_h);
    }

    const float radius = std::min(corner_radius_, bar_bounds.height * 0.5f);

    if (segment_count_ == 0) {
      canvas.color(track_col).roundedRect(bar_bounds, radius);

      if (indeterminate_) {
        const float pulse_w = std::max(8.0f, bar_bounds.width * kIndeterminatePulseRatio);
        const float travel = bar_bounds.width + pulse_w;
        const float raw_left = bar_bounds.x - pulse_w + indeterminate_phase_ * travel;
        const float raw_right = raw_left + pulse_w;
        const float clamped_left = std::max(bar_bounds.x, raw_left);
        const float clamped_right = std::min(bar_bounds.right(), raw_right);
        const float clamped_w = clamped_right - clamped_left;
        if (clamped_w > 0.0f) {
          const float pulse_r = std::min(radius, clamped_w * 0.5f);
          canvas.color(fill_col).roundedRect(Bounds(clamped_left, bar_bounds.y, clamped_w, bar_bounds.height), pulse_r);
        }
      } else if (value_ > 0.0f) {
        const float fill_w = bar_bounds.width * value_;
        const float fill_r = std::min(radius, fill_w * 0.5f);
        canvas.color(fill_col).roundedRect(Bounds(bar_bounds.x, bar_bounds.y, fill_w, bar_bounds.height), fill_r);
      }
      return;
    }

    const std::size_t n = segment_count_;
    const float gap = std::min(4.0f, bar_bounds.width / (static_cast<float>(n) * 4.0f));
    const float seg_w = std::max(1.0f, (bar_bounds.width - gap * static_cast<float>(n - 1)) / static_cast<float>(n));
    const float seg_r = std::min(radius, std::min(seg_w, bar_bounds.height) * 0.5f);
    const float indet_pos = indeterminate_phase_ * static_cast<float>(n);

    for (std::size_t i = 0; i < n; ++i) {
      const float sx = bar_bounds.x + static_cast<float>(i) * (seg_w + gap);
      const Bounds seg(sx, bar_bounds.y, seg_w, bar_bounds.height);

      if (indeterminate_) {
        float dist = std::abs(static_cast<float>(i) - indet_pos);
        dist = std::min(dist, static_cast<float>(n) - dist);
        const float intensity = std::clamp(1.0f - dist * 0.5f, 0.0f, 1.0f);
        const Color col = track_col.interpolateWith(fill_col, intensity);
        canvas.color(col).roundedRect(seg, seg_r);
      } else {
        const float seg_start = static_cast<float>(i) / static_cast<float>(n);
        const float seg_end = static_cast<float>(i + 1) / static_cast<float>(n);
        if (value_ >= seg_end) {
          canvas.color(fill_col).roundedRect(seg, seg_r);
        } else if (value_ > seg_start) {
          canvas.color(track_col).roundedRect(seg, seg_r);
          const float frac = (value_ - seg_start) / (seg_end - seg_start);
          const float part_w = seg.width * frac;
          const float part_r = std::min(seg_r, part_w * 0.5f);
          canvas.color(fill_col).roundedRect(Bounds(seg.x, seg.y, part_w, seg.height), part_r);
        } else {
          canvas.color(track_col).roundedRect(seg, seg_r);
        }
      }
    }
  }

}  // namespace reflet
