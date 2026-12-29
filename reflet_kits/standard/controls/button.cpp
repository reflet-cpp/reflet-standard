#include <reflet_kits/foundation/primitives/control_event_utils.h>
#include <reflet_kits/standard/controls/button.h>

#if !REFLET_BUTTON_HAS_STATE_MACHINE
#include <array>
#endif

namespace reflet {

  namespace {
#if REFLET_BUTTON_HAS_STATE_MACHINE
    inline constexpr std::array<StateTransition<Button::ButtonState, Button::ButtonEvent>, 11> kButtonTransitions{{
        {Button::ButtonState::Idle, Button::ButtonEvent::PointerEnter, Button::ButtonState::Hovered},
        {Button::ButtonState::Idle, Button::ButtonEvent::PressDown, Button::ButtonState::Pressed},
        {Button::ButtonState::Idle, Button::ButtonEvent::Disable, Button::ButtonState::Disabled},
        {Button::ButtonState::Hovered, Button::ButtonEvent::PointerExit, Button::ButtonState::Idle},
        {Button::ButtonState::Hovered, Button::ButtonEvent::PressDown, Button::ButtonState::Pressed},
        {Button::ButtonState::Hovered, Button::ButtonEvent::Disable, Button::ButtonState::Disabled},
        {Button::ButtonState::Pressed, Button::ButtonEvent::PointerExit, Button::ButtonState::Idle},
        {Button::ButtonState::Pressed, Button::ButtonEvent::ReleaseUp, Button::ButtonState::Idle},
        {Button::ButtonState::Pressed, Button::ButtonEvent::Cancel, Button::ButtonState::Idle},
        {Button::ButtonState::Pressed, Button::ButtonEvent::Disable, Button::ButtonState::Disabled},
        {Button::ButtonState::Disabled, Button::ButtonEvent::Enable, Button::ButtonState::Idle},
    }};
#else
    struct ButtonTransitionRow {
      uint8_t from;
      uint8_t event;
      uint8_t to;
    };

    // Declarative Boost.SML-style state transition table (0 heap allocs, 1-byte state).
    inline constexpr std::array<ButtonTransitionRow, 11> kButtonTransitionTable{{
        {0u, 0u, 1u},  // Idle + PointerEnter -> Hovered
        {0u, 2u, 2u},  // Idle + PressDown    -> Pressed
        {0u, 6u, 3u},  // Idle + Disable      -> Disabled
        {1u, 1u, 0u},  // Hovered + PointerExit -> Idle
        {1u, 2u, 2u},  // Hovered + PressDown   -> Pressed
        {1u, 6u, 3u},  // Hovered + Disable     -> Disabled
        {2u, 1u, 0u},  // Pressed + PointerExit -> Idle
        {2u, 3u, 0u},  // Pressed + ReleaseUp   -> Idle (hover updated via bounds)
        {2u, 4u, 0u},  // Pressed + Cancel      -> Idle
        {2u, 6u, 3u},  // Pressed + Disable     -> Disabled
        {3u, 5u, 0u},  // Disabled + Enable     -> Idle
    }};
#endif
  }  // namespace

  void Button::syncStateFromPressable() noexcept {
    if (!pressable_.isEnabled()) {
      state_ = ButtonState::Disabled;
    } else if (pressable_.isPressed()) {
      state_ = ButtonState::Pressed;
    } else if (pressable_.isHovered()) {
      state_ = ButtonState::Hovered;
    } else {
      state_ = ButtonState::Idle;
    }
  }

  void Button::applyStateEvent(ButtonEvent ev) noexcept {
#if REFLET_BUTTON_HAS_STATE_MACHINE
    FlatStateMachine<ButtonState, ButtonEvent, kButtonTransitions.size()> sm(state_, kButtonTransitions);
    static_cast<void>(sm.process(ev));
    state_ = sm.state();
#else
    const uint8_t cur = static_cast<uint8_t>(state_);
    const uint8_t e = static_cast<uint8_t>(ev);
    for (const auto& row : kButtonTransitionTable) {
      if (row.from == cur && row.event == e) {
        state_ = static_cast<ButtonState>(row.to);
        break;
      }
    }
#endif
    switch (ev) {
      case ButtonEvent::Enable:
        static_cast<void>(pressable_.setEnabled(true));
        break;
      case ButtonEvent::Disable:
        static_cast<void>(pressable_.setEnabled(false));
        break;
      case ButtonEvent::PointerEnter:
        static_cast<void>(pressable_.setHovered(true));
        break;
      case ButtonEvent::PointerExit:
        static_cast<void>(pressable_.setHovered(false));
        break;
      case ButtonEvent::Cancel:
      case ButtonEvent::ReleaseUp:
        pressable_.resetInteraction();
        break;
      case ButtonEvent::PressDown:
        break;
    }
    syncStateFromPressable();
  }

  Button& Button::style(ButtonStyle style) noexcept {
    style_ = style;
    switch (style) {
      case ButtonStyle::Primary:
        bg_color_ = palette::kAccentPrimary;
        hover_color_ = palette::kAccentPrimaryHover;
        pressed_color_ = palette::kAccentPrimaryPressed;
        text_color_ = palette::kTextBright;
        border_color_ = palette::kTransparent;
        border_width_ = 0.0f;
        break;
      case ButtonStyle::Flat:
        bg_color_ = palette::kSurfaceBtn;
        hover_color_ = palette::kSurfaceChip;
        pressed_color_ = palette::kSurfaceDeep;
        text_color_ = palette::kTextPrimary;
        border_color_ = palette::kTransparent;
        border_width_ = 0.0f;
        break;
      case ButtonStyle::Secondary:
        bg_color_ = palette::kSurfaceChip;
        hover_color_ = palette::kSurfaceHover;
        pressed_color_ = palette::kSurfacePanel;
        text_color_ = palette::kTextPrimary;
        border_color_ = palette::kTransparent;
        border_width_ = 0.0f;
        break;
      case ButtonStyle::Outline:
        bg_color_ = palette::kSurfacePanel;
        hover_color_ = palette::kSurfaceSelected;
        pressed_color_ = palette::kSurfaceDeep;
        text_color_ = palette::kTextPrimary;
        border_color_ = palette::kBorderSubtle;
        border_width_ = 1.0f;
        break;
      case ButtonStyle::Ghost:
        bg_color_ = palette::kTransparent;
        hover_color_ = palette::kSurfaceChip;
        pressed_color_ = palette::kSurfacePanel;
        text_color_ = palette::kTextSecondary;
        border_color_ = palette::kTransparent;
        border_width_ = 0.0f;
        break;
      case ButtonStyle::Danger:
        bg_color_ = palette::kDanger;
        hover_color_ = palette::kDanger.interpolateWith(palette::kTextBright, 0.14f);
        pressed_color_ = palette::kDanger.interpolateWith(palette::kSurfaceDeep, 0.25f);
        text_color_ = palette::kTextBright;
        border_color_ = palette::kTransparent;
        border_width_ = 0.0f;
        break;
    }
    redraw();
    return *this;
  }

  Point Button::preferredSize() const noexcept {
    if (layout_params_.width_mode == SizeMode::Fixed && layout_params_.width_value > 0.0f &&
        layout_params_.height_mode == SizeMode::Fixed && layout_params_.height_value > 0.0f) {
      return Point(layout_params_.width_value, layout_params_.height_value);
    }
    Font active_font = resolvedFont();
    const float tw = detail::measureControlLabelWidth(label_, active_font);
    const float th = active_font.size() * 1.25f;
    return Point(tw + padding_.horizontal(), th + padding_.vertical());
  }

  bool Button::onTick(float dt) noexcept {
    const bool animating = pressable_.step(dt);
    if (animating) {
      redraw();
    }
    return animating;
  }

  void Button::fireClick() noexcept {
    if (on_click_) {
      on_click_();
    }
  }

  void Button::draw(Canvas& canvas) {
    Color active_bg = bg_color_;
    Color active_hover = hover_color_;
    Color active_press = pressed_color_;
    Color active_fg = text_color_;
    Color active_border = border_color_;
    float active_border_w = border_width_;

    if (!has_explicit_theme_) {
      if (const WindowTheme* th = Environment::find<env::ThemeKey>(this)) {
        const bool light = (th->appearance == ThemeAppearance::Light);
        constexpr Color kWhite(255, 255, 255, 255);
        if (style_ == ButtonStyle::Primary) {
          active_bg = th->accent;
          active_hover = th->accent.interpolateWith(kWhite, 0.14f);
          active_press = th->accent.interpolateWith(Color(0, 0, 0, 255), 0.16f);
          active_fg = kWhite;
          active_border_w = 0.0f;
        } else if (style_ == ButtonStyle::Outline) {
          active_bg = Color(0, 0, 0, 0);
          active_hover = th->text_primary.withAlpha(light ? 0.06f : 0.08f);
          active_press = th->text_primary.withAlpha(light ? 0.11f : 0.14f);
          active_fg = th->text_primary;
          active_border = th->text_primary.withAlpha(light ? 0.16f : 0.14f);
          active_border_w = 1.0f;
        } else if (style_ == ButtonStyle::Ghost) {
          active_bg = Color(0, 0, 0, 0);
          active_hover = th->text_primary.withAlpha(light ? 0.07f : 0.09f);
          active_press = th->text_primary.withAlpha(light ? 0.12f : 0.15f);
          active_fg = th->text_primary.interpolateWith(th->text_muted, 0.35f);
          active_border_w = 0.0f;
        } else if (style_ != ButtonStyle::Danger) {
          active_bg = light ? th->window_bg.interpolateWith(th->text_primary, 0.06f)
                            : th->window_bg.interpolateWith(th->text_primary, 0.08f);
          active_hover = light ? th->window_bg.interpolateWith(th->text_primary, 0.11f)
                               : th->window_bg.interpolateWith(th->text_primary, 0.14f);
          active_press = light ? th->window_bg.interpolateWith(th->text_primary, 0.16f)
                               : th->window_bg.interpolateWith(th->text_primary, 0.20f);
          active_fg = th->text_primary;
          active_border = th->text_primary.withAlpha(light ? 0.10f : 0.08f);
          active_border_w = 1.0f;
        }
      }
    }

    if (is_active_ && has_active_colors_) {
      active_bg = active_bg_color_;
      active_fg = active_text_color_;
    }

    const bool enabled = effectiveEnabled();
    if (!enabled) {
      active_bg = active_bg.withAlpha(0.45f);
      active_fg = active_fg.withAlpha(0.45f);
    } else if (isStatePressed()) {
      active_bg = active_press;
    } else if (isStateHovered()) {
      active_bg = active_hover;
    }

    const Bounds text_bounds = (align_ == Alignment::Center) ? bounds_ : padding_.inset(bounds_);

    const bool drew_material = drawSurfaceMaterial(canvas, bounds_, radii_, active_bg, pressable_.hoverProgress(),
                                                   pressable_.pressProgress(), isFocused() ? 1.0f : 0.0f);
    if (!drew_material) {
      if (active_border_w > 0.0f) {
        canvas.borderColor(active_border, active_border_w);
      }
      if (shadow_spread_ > 0.0f) {
        canvas.shadow(isStatePressed() ? shadow_spread_ * 0.35f : shadow_spread_, shadow_color_);
      }

      if (active_bg.a() > 0 || active_border_w > 0.0f) {
        canvas.color(active_bg).roundedRect(bounds_, radii_);
      }
    }

    Font active_font = resolvedFont();
    canvas.noBorder().noShadow().color(active_fg).pooledText(label_cache_, label_, active_font, text_bounds, align_,
                                                             WrapMode::None, true, valign_);
  }

  void Button::onEvent(const MouseEvent& event) {
    if (!effectiveEnabled()) {
      return;
    }
    const PressableResult res = pressable_.handleMouse(event, bounds_);
    syncStateFromPressable();
    if (res.consumed) {
      event.consumed = true;
    }
    if (res.activated) {
      fireClick();
    }
    if (res.visual_changed) {
      redraw();
    }
  }

  void Button::onEvent(const TouchEvent& event) {
    if (!effectiveEnabled()) {
      return;
    }
    const PressableResult res = pressable_.handleTouch(event, bounds_);
    syncStateFromPressable();
    if (res.consumed) {
      event.consumed = true;
    }
    if (res.activated) {
      fireClick();
    }
    if (res.visual_changed) {
      redraw();
    }
  }

  void Button::onEvent(const KeyEvent& event) {
    const PressableResult res = pressable_.handleKey(event, effectiveEnabled() && isFocused());
    if (res.consumed) {
      event.consumed = true;
    }
    if (res.activated) {
      fireClick();
    }
  }

}  // namespace reflet
