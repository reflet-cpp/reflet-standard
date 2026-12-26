#include <reflet_graphics/animation/easing.h>
#include <reflet_kits/standard/controls/dropdown.h>
#include <reflet_kits/foundation/primitives/control_event_utils.h>

#include <cmath>

namespace reflet {

  bool Dropdown::tick(float dt) noexcept {
    external_tick_ = true;
    return stepAnimation(dt);
  }

  bool Dropdown::stepAnimation(float dt) noexcept {
    if (dt <= 0.0f) {
      return false;
    }
    bool animating = false;
    const bool open = selection_.isOpen();
    const std::size_t hovered = selection_.highlightedIndex();
    if (!open_animated_) {
      open_progress_ = open ? 1.0f : 0.0f;
      open_animated_ = true;
    }
    const float target = open ? 1.0f : 0.0f;
    const float diff = target - open_progress_;
    if (std::abs(diff) <= 0.005f) {
      if (open_progress_ != target) {
        open_progress_ = target;
        redraw();
      }
    } else {
      const float factor = reflet::expDecayAlpha(20.0f, dt);
      open_progress_ += diff * factor;
      animating = true;
    }

    // Smooth hover pill fade + vertical glide across options
    const bool has_hover = open && hovered < option_count_;
    bool needs_redraw = false;
    if (detail::stepHoverFade(has_hover, dt, 18.0f, hover_alpha_, hover_pos_init_, needs_redraw)) {
      animating = true;
    }
    if (needs_redraw) {
      redraw();
    }

    if (has_hover) {
      const Bounds pb = popupBounds();
      const float target_y = pb.y + spacing::kXs + static_cast<float>(hovered) * item_height_;
      if (!hover_pos_init_ || hover_alpha_ < 0.05f) {
        hover_y_ = target_y;
        hover_pos_init_ = true;
      } else {
        const float y_diff = target_y - hover_y_;
        if (std::abs(y_diff) <= 0.2f) {
          hover_y_ = target_y;
        } else {
          const float y_factor = reflet::expDecayAlpha(22.0f, dt);
          hover_y_ += y_diff * y_factor;
          animating = true;
        }
      }
    }

    if (animating) {
      redraw();
    }
    return animating;
  }

  Bounds Dropdown::popupBounds() const noexcept {
    const float h = static_cast<float>(option_count_) * item_height_ + spacing::kXs * 2.0f;
    return Bounds(bounds_.x, bounds_.bottom(), bounds_.width, h);
  }

  bool Dropdown::hitTest(Point pt) const noexcept {
    if (!visible_) {
      return false;
    }
    if (bounds_.contains(pt)) {
      return true;
    }
    return selection_.isOpen() && option_count_ > 0 && popupBounds().contains(pt);
  }

  void Dropdown::selectOption(std::size_t idx) noexcept {
    if (idx >= option_count_) {
      return;
    }
    const bool changed = selection_.setSelected(idx);
    static_cast<void>(selection_.setOpen(false));
    if (changed && on_change_) {
      on_change_(selection_.selectedIndex(), optionAt(selection_.selectedIndex()));
    }
    redraw();
  }

  void Dropdown::draw(Canvas& canvas) {
    const bool open = selection_.isOpen();
    const std::size_t selected_idx = selection_.selectedIndex();
    const std::size_t hovered_idx = selection_.highlightedIndex();
    if (!external_tick_) {
      const float open_target = open ? 1.0f : 0.0f;
      const bool has_hover = open && hovered_idx < option_count_;
      const float hover_target = has_hover ? 1.0f : 0.0f;
      const bool needs_step = !open_animated_ || (open_progress_ != open_target) || (hover_alpha_ != hover_target) ||
                              (has_hover && hover_pos_init_);
      if (needs_step) {
        constexpr float kFallbackFrameDt = 1.0f / 60.0f;
        if (stepAnimation(kFallbackFrameDt)) {
          redraw();
        }
      }
    }

    Color bg_col = bg_color_;
    Color hover_col = hover_color_;
    Color popup_bg_col = popup_bg_color_;
    Color text_col = text_color_;
    Color accent_col = accent_color_;
    Color border_col = border_color_;
    float border_w = border_width_;
    if (!has_explicit_theme_) {
      if (const WindowTheme* th = Environment::find<env::ThemeKey>(this)) {
        const bool light = (th->appearance == ThemeAppearance::Light);
        constexpr Color kWhite(255, 255, 255, 255);
        bg_col = light ? th->window_bg.interpolate(kWhite, 0.72f) : th->window_bg.interpolate(th->text_primary, 0.07f);
        hover_col = light ? th->window_bg.interpolate(th->text_primary, 0.08f)
                          : th->window_bg.interpolate(th->text_primary, 0.13f);
        popup_bg_col = light ? kWhite : th->window_bg.interpolate(th->text_primary, 0.05f);
        text_col = th->text_primary;
        accent_col = th->accent;
        border_col = th->text_primary.withAlpha(light ? 0.12f : 0.10f);
        border_w = 1.0f;
      }
    }
    Font& active_font = resolvedFont();

    const float prog = open_animated_ ? open_progress_ : (open ? 1.0f : 0.0f);
    const Bounds pb = popupBounds();
    const float anim_h = (prog > 0.01f && option_count_ > 0) ? (pb.height * prog) : 0.0f;
    const Bounds expanded_rect(bounds_.x, bounds_.y, bounds_.width, bounds_.height + anim_h);

    const bool is_open_anim = (anim_h > 1.0f && option_count_ > 0);
    if (is_open_anim) {
      // Flush underlying shapes + glyph batches so sibling text cannot bleed
      // through the expanded dropdown background.
      canvas.pushClip(expanded_rect.expanded(2.0f, 2.0f));
    }

    const Color bg = is_open_anim ? popup_bg_col : (is_hovered_ ? hover_col : bg_col);
    if (border_w > 0.0f) {
      canvas.borderColor(border_col, border_w);
    }
    canvas.noShadow().color(bg).roundedRect(expanded_rect, radius_).noBorder();

    // Selected text (compact padding on narrow selector pills like Hex/RGB)
    const bool compact = bounds_.width < 90.0f;
    const float left_pad = compact ? spacing::kSm : spacing::kMd;
    const float chev_x = bounds_.right() - (compact ? 11.0f : spacing::kMdLg);
    const float right_reserve = compact ? 20.0f : spacing::kLg;
    const Bounds tb(bounds_.x + left_pad, bounds_.y, std::max(0.0f, bounds_.width - left_pad - right_reserve),
                    bounds_.height);
    const float alpha_scale = effectiveEnabled() ? 1.0f : 0.45f;
    canvas.color(text_col.withAlpha(alpha_scale))
        .pooledText(selected_cache_, selectedLabel(), active_font, tb, Alignment::Left, WrapMode::None, true,
                    VerticalAlignment::Center);

    // Animated chevron vector icon(s) on the right
    const float cx = chev_x;
    const float cy = bounds_.y + bounds_.height * 0.5f;
    const Color chev_col = text_col.withAlpha(0.72f * alpha_scale);
    if (dual_chevrons_) {
      const float sz = 2.4f;
      const float h_arm = 1.2f;
      const float up_y = cy - 2.9f;
      const float dn_y = cy + 2.9f;
      canvas.color(chev_col)
          .line(Point(cx - sz, up_y + h_arm), Point(cx, up_y - h_arm), 1.25f)
          .line(Point(cx, up_y - h_arm), Point(cx + sz, up_y + h_arm), 1.25f)
          .line(Point(cx - sz, dn_y - h_arm), Point(cx, dn_y + h_arm), 1.25f)
          .line(Point(cx, dn_y + h_arm), Point(cx + sz, dn_y - h_arm), 1.25f);
    } else {
      const float sz = 3.5f;
      const float dir = 1.0f - 2.0f * prog;
      canvas.color(chev_col)
          .line(Point(cx - sz, cy - sz * 0.5f * dir), Point(cx, cy + sz * 0.5f * dir), 1.5f)
          .line(Point(cx, cy + sz * 0.5f * dir), Point(cx + sz, cy - sz * 0.5f * dir), 1.5f);
    }

    // Expanding scissor reveal: items sit at full opacity inside the stretching container
    if (anim_h > 1.0f && option_count_ > 0) {
      const Bounds clip_area(bounds_.x, bounds_.bottom(), bounds_.width, anim_h);
      canvas.pushClip(clip_area);

      const float r_base = radii::kPill;
      float above_prox = 0.0f;
      float below_prox = 0.0f;
      const bool has_sel = selected_idx < option_count_;
      const float sy = pb.y + spacing::kXs + static_cast<float>(selected_idx) * item_height_;

      if (has_sel && hover_alpha_ > 0.01f && hover_pos_init_) {
        const float dist = hover_y_ - sy;
        if (dist < 0.0f) {
          above_prox =
              std::clamp(1.0f - std::abs(dist + item_height_) / (item_height_ * 0.85f), 0.0f, 1.0f) * hover_alpha_;
        } else if (dist > 0.0f) {
          below_prox =
              std::clamp(1.0f - std::abs(dist - item_height_) / (item_height_ * 0.85f), 0.0f, 1.0f) * hover_alpha_;
        }
      }

      if (has_sel) {
        const Bounds sel_b(pb.x + spacing::kXs, sy, std::max(0.0f, pb.width - spacing::kSm), item_height_);
        const float sel_top_r = r_base * (1.0f - above_prox);
        const float sel_bot_r = r_base * (1.0f - below_prox);
        canvas.color(accent_col.withAlpha(0.18f))
            .roundedRect(sel_b, CornerRadii(sel_top_r, sel_top_r, sel_bot_r, sel_bot_r));
      }

      if (hover_alpha_ > 0.01f && hover_pos_init_) {
        const Bounds hov_b(pb.x + spacing::kXs, hover_y_, std::max(0.0f, pb.width - spacing::kSm), item_height_);
        const float hov_top_r = r_base * (1.0f - below_prox);
        const float hov_bot_r = r_base * (1.0f - above_prox);
        canvas.color(hover_col.withAlpha(hover_alpha_))
            .roundedRect(hov_b, CornerRadii(hov_top_r, hov_top_r, hov_bot_r, hov_bot_r));
      }

      for (std::size_t i = 0; i < option_count_; ++i) {
        const float iy = pb.y + spacing::kXs + static_cast<float>(i) * item_height_;
        const Bounds item_b(pb.x + spacing::kXs, iy, std::max(0.0f, pb.width - spacing::kSm), item_height_);
        const Bounds itb(item_b.x + spacing::kSm, item_b.y, std::max(0.0f, item_b.width - spacing::kMd), item_b.height);
        const Color item_text = (i == selected_idx || i == hovered_idx) ? text_col : text_col.withAlpha(0.68f);
        canvas.color(item_text).pooledText(optionCacheAt(i), optionAt(i), active_font, itb, Alignment::Left,
                                           WrapMode::None, true, VerticalAlignment::Center);
      }
      canvas.popClip();
    }
    if (is_open_anim) {
      canvas.popClip();
    }
  }

  void Dropdown::onEvent(const MouseEvent& event) {
    if (!effectiveEnabled()) {
      return;
    }
    if (event.type == MouseEventType::Down) {
      if (bounds_.contains(event.position)) {
        static_cast<void>(selection_.setOpen(!selection_.isOpen()));
        static_cast<void>(selection_.setHighlighted(kNoHover));
        event.consumed = true;
        redraw();
        return;
      }
      if (selection_.isOpen()) {
        const Bounds pb = popupBounds();
        const std::size_t idx = selection_.itemIndexAt(event.position, pb, item_height_, spacing::kXs);
        if (idx != kNoHover) {
          selectOption(idx);
          event.consumed = true;
          return;
        }
        close();
        event.consumed = true;
      }
    } else if (event.type == MouseEventType::Move) {
      if (selection_.isOpen()) {
        const Bounds pb = popupBounds();
        const std::size_t next_h = selection_.itemIndexAt(event.position, pb, item_height_, spacing::kXs);
        if (selection_.setHighlighted(next_h)) {
          redraw();
        }
      }
    } else if (event.type == MouseEventType::Enter) {
      is_hovered_ = true;
      redraw();
    } else if (event.type == MouseEventType::Exit) {
      is_hovered_ = false;
      static_cast<void>(selection_.setHighlighted(kNoHover));
      redraw();
    }
  }

  void Dropdown::onEvent(const TouchEvent& event) {
    if (!effectiveEnabled() || event.type != TouchEventType::Down) {
      return;
    }
    const Point pt = event.primaryPosition();
    if (bounds_.contains(pt)) {
      static_cast<void>(selection_.setOpen(!selection_.isOpen()));
      redraw();
    } else if (selection_.isOpen()) {
      const Bounds pb = popupBounds();
      const std::size_t idx = selection_.itemIndexAt(pt, pb, item_height_, spacing::kXs);
      if (idx != kNoHover) {
        selectOption(idx);
        return;
      }
      close();
    }
  }

  void Dropdown::onEvent(const KeyEvent& event) {
    const std::size_t prev_selected = selection_.selectedIndex();
    const SelectionKeyResult res = selection_.handleKey(event, effectiveEnabled(), isFocused(), true);
    if (!res.consumed) {
      return;
    }
    event.consumed = true;
    if (res.action == SelectionKeyAction::Committed && res.index != prev_selected && on_change_) {
      on_change_(res.index, optionAt(res.index));
    }
    redraw();
  }

}  // namespace reflet
