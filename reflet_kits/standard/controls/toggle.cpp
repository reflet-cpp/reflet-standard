#include <reflet_kits/foundation/primitives/control_event_utils.h>
#include <reflet_kits/standard/controls/toggle.h>

namespace reflet {

  Point Toggle::preferredSize() const noexcept {
    const float ctrl_w = (style_ == ToggleStyle::Checkbox) ? body_h_ : body_w_;
    if (label_.empty()) {
      return Point(ctrl_w, body_h_);
    }
    Font active_font = resolvedFont();
    const float tw = detail::measureControlLabelWidth(label_, active_font);
    return Point(ctrl_w + spacing::kSm + tw, std::max(body_h_, active_font.size() * 1.25f));
  }

  void Toggle::notifyToggleChanged() noexcept {
    if (on_change_) {
      on_change_(state_.isChecked());
    }
    redraw();
  }

  void Toggle::draw(Canvas& canvas) {
    const bool enabled = effectiveEnabled();
    const float alpha_scale = enabled ? 1.0f : 0.45f;
    const float ctrl_w = (style_ == ToggleStyle::Checkbox) ? body_h_ : body_w_;
    const float ctrl_x = bounds_.x;
    const float ctrl_y = bounds_.y + (bounds_.height - body_h_) * 0.5f;
    const Bounds body(ctrl_x, ctrl_y, ctrl_w, body_h_);
    const float anim_t = state_.progress();

    Color on_col = on_color_;
    Color off_col = off_color_;
    Color thumb_col = thumb_color_;
    Color text_col = text_color_;
    if (!has_explicit_theme_) {
      if (const WindowTheme* th = Environment::find<env::ThemeKey>(this)) {
        const bool light = (th->appearance == ThemeAppearance::Light);
        on_col = th->accent;
        off_col = th->text_primary.withAlpha(light ? 0.18f : 0.16f);
        thumb_col = (style_ == ToggleStyle::CutoutSwitch) ? th->window_bg : Color(255, 255, 255, 255);
        text_col = th->text_primary;
      }
    }

    Color bg = off_col.interpolateWith(on_col, anim_t);
    if (state_.pressable().isHovered() && enabled) {
      bg = bg.interpolateWith(text_col, 0.08f);
    }

    if (style_ == ToggleStyle::CutoutSwitch) {
      // Outer rounded rect (radius 5px)
      canvas.color(bg.withAlpha(bg.aFloat() * alpha_scale)).roundedRect(body, body_radius_);

      // Inner rounded-square cutout thumb (radius 2px, 5px inset)
      const float thumb_sz = std::max(4.0f, body_h_ - thumb_inset_ * 2.0f);
      const float x_off = ctrl_x + thumb_inset_;
      const float x_on = ctrl_x + ctrl_w - thumb_inset_ - thumb_sz;
      const float tx = x_off + (x_on - x_off) * anim_t;
      const float ty = ctrl_y + thumb_inset_;
      const Color inner_col = palette::kTextMuted.interpolateWith(thumb_col, anim_t);
      canvas.color(inner_col.withAlpha(inner_col.aFloat() * alpha_scale))
          .roundedRect(Bounds(tx, ty, thumb_sz, thumb_sz), thumb_radius_);
    } else if (style_ == ToggleStyle::PillSwitch) {
      const float pill_r = body_h_ * 0.5f;
      canvas.color(bg.withAlpha(bg.aFloat() * alpha_scale)).roundedRect(body, pill_r);

      const float r = std::max(3.0f, pill_r - thumb_inset_ * 0.6f);
      const float x_off = ctrl_x + pill_r;
      const float x_on = ctrl_x + ctrl_w - pill_r;
      const float cx = x_off + (x_on - x_off) * anim_t;
      const float cy = ctrl_y + pill_r;
      canvas.color(palette::kTextBright.withAlpha(alpha_scale)).circle(Point(cx, cy), r);
    } else {
      // Checkbox
      canvas.color(bg.withAlpha(bg.aFloat() * alpha_scale))
          .borderColor(state_.isChecked() ? on_col : text_col.withAlpha(0.24f), 1.0f)
          .roundedRect(body, body_radius_)
          .noBorder();

      if (anim_t > 0.05f) {
        const float cx = body.x + body.width * 0.5f;
        const float cy = body.y + body.height * 0.5f;
        const float s = body.width * 0.24f;
        canvas.color(palette::kTextBright.withAlpha(anim_t * alpha_scale))
            .line(Point(cx - s, cy), Point(cx - s * 0.2f, cy + s * 0.8f), 2.0f)
            .line(Point(cx - s * 0.2f, cy + s * 0.8f), Point(cx + s * 1.1f, cy - s * 0.7f), 2.0f);
      }
    }

    if (!label_.empty()) {
      const float tx = ctrl_x + ctrl_w + spacing::kSm;
      const Bounds tb(tx, bounds_.y, std::max(0.0f, bounds_.right() - tx), bounds_.height);
      Font active_font = resolvedFont();
      canvas.color(text_col.withAlpha(alpha_scale))
          .pooledText(label_cache_, label_, active_font, tb, Alignment::Left, WrapMode::None, true,
                      VerticalAlignment::Center);
    }
  }

  void Toggle::onEvent(const MouseEvent& event) {
    if (!effectiveEnabled()) {
      return;
    }
    const ToggleableResult res = state_.handleMouse(event, bounds_);
    if (res.consumed) {
      event.consumed = true;
    }
    if (res.toggled) {
      notifyToggleChanged();
    } else if (res.visual_changed) {
      redraw();
    }
  }

  void Toggle::onEvent(const TouchEvent& event) {
    if (!effectiveEnabled()) {
      return;
    }
    const ToggleableResult res = state_.handleTouch(event, bounds_);
    if (res.consumed) {
      event.consumed = true;
    }
    if (res.toggled) {
      notifyToggleChanged();
    } else if (res.visual_changed) {
      redraw();
    }
  }

  void Toggle::onEvent(const KeyEvent& event) {
    const ToggleableResult res = state_.handleKey(event, effectiveEnabled() && isFocused());
    if (res.consumed) {
      event.consumed = true;
    }
    if (res.toggled) {
      notifyToggleChanged();
    }
  }

}  // namespace reflet
