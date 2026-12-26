#include <reflet_kits/standard/controls/range_slider.h>

namespace reflet {

  RangeSlider::ActiveThumb RangeSlider::pickThumb(float x_pos) const noexcept {
    if (bounds_.width <= 0.0f) {
      return ActiveThumb::Low;
    }
    const float lx = bounds_.x + bounds_.width * lowNormalized();
    const float hx = bounds_.x + bounds_.width * highNormalized();
    const float dl = std::abs(x_pos - lx);
    const float dh = std::abs(x_pos - hx);
    if (dl <= dh) {
      return ActiveThumb::Low;
    }
    return ActiveThumb::High;
  }

  void RangeSlider::fireChange() noexcept {
    if (on_change_) {
      on_change_(low_value_, high_value_);
    }
  }

  void RangeSlider::updateActiveFromPosition(float x_pos) noexcept {
    if (bounds_.width <= 0.0f || active_thumb_ == ActiveThumb::None) {
      return;
    }
    const float t = std::clamp((x_pos - bounds_.x) / bounds_.width, 0.0f, 1.0f);
    const float raw = snapValue(min_limit_ + t * (max_limit_ - min_limit_));

    if (active_thumb_ == ActiveThumb::Low) {
      const float clamped = std::min(raw, high_value_ - min_gap_);
      if (clamped != low_value_) {
        low_value_ = std::max(min_limit_, clamped);
        fireChange();
        redraw();
      }
    } else {
      const float clamped = std::max(raw, low_value_ + min_gap_);
      if (clamped != high_value_) {
        high_value_ = std::min(max_limit_, clamped);
        fireChange();
        redraw();
      }
    }
  }

  void RangeSlider::draw(Canvas& canvas) {
    const float track_y = bounds_.y + ((bounds_.height - track_height_) * 0.5f);
    const float alpha_scale = effectiveEnabled() ? 1.0f : 0.45f;

    Color track_col = track_color_;
    Color active_col = active_color_;
    Color low_col = low_thumb_color_;
    Color high_col = high_thumb_color_;
    if (!has_explicit_theme_) {
      if (const WindowTheme* th = Environment::find<env::ThemeKey>(this)) {
        const bool light = (th->appearance == ThemeAppearance::Light);
        track_col = th->text_primary.withAlpha(light ? 0.14f : 0.16f);
        active_col = th->accent;
        low_col = th->accent;
        high_col = th->accent;
      }
    }

    // Inactive full track
    canvas.color(track_col.withAlpha(track_col.aFloat() * alpha_scale))
        .roundedRect(Bounds(bounds_.x, track_y, bounds_.width, track_height_), track_radius_);

    const float cy = bounds_.y + (bounds_.height * 0.5f);
    const float r_low = (active_thumb_ == ActiveThumb::Low)    ? (thumb_radius_ + 1.5f)
                        : (hovered_thumb_ == ActiveThumb::Low) ? (thumb_radius_ + 0.75f)
                                                               : thumb_radius_;
    const float r_high = (active_thumb_ == ActiveThumb::High)    ? (thumb_radius_ + 1.5f)
                         : (hovered_thumb_ == ActiveThumb::High) ? (thumb_radius_ + 0.75f)
                                                                 : thumb_radius_;

    const float raw_x1 = bounds_.x + bounds_.width * lowNormalized();
    const float raw_x2 = bounds_.x + bounds_.width * highNormalized();
    const float x1 = std::clamp(raw_x1, bounds_.x + r_low, std::max(bounds_.x + r_low, bounds_.right() - r_low));
    const float x2 = std::clamp(raw_x2, bounds_.x + r_high, std::max(bounds_.x + r_high, bounds_.right() - r_high));

    // Active range segment between low and high
    if (x2 > x1) {
      canvas.color(active_col.withAlpha(active_col.aFloat() * alpha_scale))
          .roundedRect(Bounds(x1, track_y, x2 - x1, track_height_), track_radius_);
    }

    canvas.color(low_col.withAlpha(alpha_scale)).circle(Point(x1, cy), r_low);
    canvas.color(high_col.withAlpha(alpha_scale)).circle(Point(x2, cy), r_high);
  }

  void RangeSlider::onEvent(const MouseEvent& event) {
    if (!effectiveEnabled()) {
      return;
    }
    if (event.type == MouseEventType::Down) {
      active_thumb_ = pickThumb(event.position.x);
      updateActiveFromPosition(event.position.x);
    } else if (event.type == MouseEventType::Move) {
      if (active_thumb_ != ActiveThumb::None) {
        updateActiveFromPosition(event.position.x);
      } else {
        const ActiveThumb h = pickThumb(event.position.x);
        if (h != hovered_thumb_) {
          hovered_thumb_ = h;
          redraw();
        }
      }
    } else if (event.type == MouseEventType::Up) {
      active_thumb_ = ActiveThumb::None;
      redraw();
    } else if (event.type == MouseEventType::Exit) {
      hovered_thumb_ = ActiveThumb::None;
      redraw();
    }
  }

  void RangeSlider::onEvent(const TouchEvent& event) {
    if (!effectiveEnabled()) {
      return;
    }
    const Point pt = event.primaryPosition();
    if (event.type == TouchEventType::Down) {
      active_thumb_ = pickThumb(pt.x);
      updateActiveFromPosition(pt.x);
    } else if (event.type == TouchEventType::Move && active_thumb_ != ActiveThumb::None) {
      updateActiveFromPosition(pt.x);
    } else if (event.type == TouchEventType::Up || event.type == TouchEventType::Cancel) {
      active_thumb_ = ActiveThumb::None;
      redraw();
    }
  }

  void RangeSlider::onEvent(const KeyEvent& event) {
    if (!effectiveEnabled() || !isFocused() || event.type != KeyEventType::Down) {
      return;
    }
    if (event.key != Key::Left && event.key != Key::Right) {
      return;
    }
    const float delta = (step_ > 0.0f) ? step_ : (max_limit_ - min_limit_) * 0.05f;
    const float signed_delta = (event.key == Key::Right) ? delta : -delta;
    const float prev_l = low_value_;
    const float prev_h = high_value_;
    if (event.hasShift()) {
      setValues(low_value_ + signed_delta, high_value_);
    } else {
      setValues(low_value_, high_value_ + signed_delta);
    }
    if (low_value_ != prev_l || high_value_ != prev_h) {
      fireChange();
    }
    event.consumed = true;
  }

}  // namespace reflet
