#include <reflet_kits/standard/controls/slider.h>

#include <reflet_graphics/animation/easing.h>

#include <cmath>

namespace reflet {

  bool Slider::tick(float dt) noexcept {
    if (dt <= 0.0f) {
      return false;
    }
    if (!display_animated_) {
      display_norm_ = normalizedValue();
      display_animated_ = true;
    }

    const float target_norm = normalizedValue();
    const float target_roff = track_.isDragging() ? 1.5f : (track_.isHovered() ? 0.75f : 0.0f);
    const float factor_val = reflet::expDecayAlpha(24.0f, dt);
    const float factor_rad = reflet::expDecayAlpha(18.0f, dt);

    bool animating = false;
    if (std::abs(target_norm - display_norm_) > 0.0008f) {
      display_norm_ += (target_norm - display_norm_) * factor_val;
      animating = true;
    } else {
      display_norm_ = target_norm;
    }

    if (std::abs(target_roff - display_radius_offset_) > 0.01f) {
      display_radius_offset_ += (target_roff - display_radius_offset_) * factor_rad;
      animating = true;
    } else {
      display_radius_offset_ = target_roff;
    }

    if (animating) {
      redraw();
    }
    return animating;
  }

  void Slider::draw(Canvas& canvas) {
    const float track_y = bounds_.y + ((bounds_.height - track_height_) * 0.5f);
    const Bounds track_bounds(bounds_.x, track_y, bounds_.width, track_height_);
    const float alpha_scale = effectiveEnabled() ? 1.0f : 0.45f;

    Color track_col = track_color_;
    Color active_col = active_color_;
    Color thumb_col = thumb_color_;
    Color thumb_border_col = thumb_border_color_;
    float thumb_border_w = thumb_border_width_;
    if (!has_explicit_theme_) {
      if (const WindowTheme* th = Environment::find<env::ThemeKey>(this)) {
        const bool light = (th->appearance == ThemeAppearance::Light);
        track_col = th->text_primary.withAlpha(light ? 0.14f : 0.16f);
        active_col = th->accent;
        thumb_col = Color(255, 255, 255, 255);
        thumb_border_col = th->accent;
        thumb_border_w = 2.0f;
      }
    }

    // Background track
    canvas.color(track_col.withAlpha(track_col.aFloat() * alpha_scale)).roundedRect(track_bounds, track_radius_);

    // Active track fill
    const float norm = display_animated_ ? display_norm_ : normalizedValue();
    const float active_w = bounds_.width * norm;
    if (active_w > 0.0f) {
      canvas.color(active_col.withAlpha(active_col.aFloat() * alpha_scale))
          .roundedRect(Bounds(bounds_.x, track_y, active_w, track_height_), track_radius_);
    }

    if (thumb_style_ == SliderThumbStyle::None) {
      return;
    }

    // Draggable thumb with smooth hover/drag expansion & interpolated position
    const float r_off =
        display_animated_ ? display_radius_offset_ : (track_.isDragging() ? 1.5f : (track_.isHovered() ? 0.75f : 0.0f));
    const float r = thumb_radius_ + r_off;
    const float thumb_cx =
        std::clamp(bounds_.x + active_w, bounds_.x + r, std::max(bounds_.x + r, bounds_.right() - r));
    const float thumb_cy = bounds_.y + (bounds_.height * 0.5f);

    if (thumb_border_w > 0.0f) {
      canvas.borderColor(thumb_border_col, thumb_border_w);
    }
    if (shadow_spread_ > 0.0f) {
      canvas.shadow(track_.isDragging() ? shadow_spread_ * 1.5f : shadow_spread_, shadow_color_);
    }

    canvas.color(thumb_col.withAlpha(alpha_scale));
    if (thumb_style_ == SliderThumbStyle::Circle) {
      canvas.circle(Point(thumb_cx, thumb_cy), r);
    } else {
      canvas.roundedRect(Bounds(thumb_cx - r, thumb_cy - r, r * 2.0f, r * 2.0f), radii::kMicro);
    }
    canvas.noBorder().noShadow();
  }

  void Slider::onEvent(const MouseEvent& event) {
    const RangeTrackResult res = track_.handleMouse(event, bounds_, effectiveEnabled());
    if (res.consumed) {
      event.consumed = true;
    }
    if (res.value_changed) {
      fireChange();
    }
    if (res.visual_changed) {
      redraw();
    }
  }

  void Slider::onEvent(const TouchEvent& event) {
    const RangeTrackResult res = track_.handleTouch(event, bounds_, effectiveEnabled());
    if (res.consumed) {
      event.consumed = true;
    }
    if (res.value_changed) {
      fireChange();
    }
    if (res.visual_changed) {
      redraw();
    }
  }

  void Slider::onEvent(const KeyEvent& event) {
    const RangeTrackResult res = track_.handleKey(event, effectiveEnabled(), isFocused());
    if (res.consumed) {
      event.consumed = true;
    }
    if (res.value_changed) {
      fireChange();
      redraw();
    }
  }

}  // namespace reflet
