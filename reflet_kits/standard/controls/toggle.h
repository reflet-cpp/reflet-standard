#pragma once

/// @file toggle.h
/// @brief Zero-allocation animated toggle switch and checkbox widget.
/// @ingroup reflet_widgets_controls

#include <reflet_base/base/callback.h>
#include <reflet_base/memory/lazy_slot.h>
#include <reflet_graphics/animation/easing.h>
#include <reflet_graphics/color/color.h>
#include <reflet_graphics/color/theme.h>
#include <reflet_graphics/typography/font/font.h>
#include <reflet_graphics/typography/text.h>
#include <reflet_kits/foundation/primitives/toggleable.h>
#include <reflet_ui/context/environment.h>
#include <reflet_ui/frame/frame.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <string_view>
#include <utility>

namespace reflet {

  /// @brief Visual style for Toggle / Checkbox widget.
  /// @ingroup reflet_widgets_controls
  enum class ToggleStyle : uint8_t {
    CutoutSwitch = 0,  ///< 42x22 rounded rect (r=5), #0286ff, dark cutout square (r=2, 5px inset)
    PillSwitch = 1,    ///< Classic capsule switch with circular thumb
    Checkbox = 2       ///< Rounded square checkbox with checkmark / fill
  };

  /// @brief Fluent, zero-allocation Toggle / Checkbox widget with smooth animation & custom styles.
  /// @ingroup reflet_widgets_controls
  class Toggle final : public Frame {
   public:
    /// @brief Callback invoked when the toggle checked state changes.
    using ChangeCallback = reflet::Callback<void(bool checked)>;

    /// @brief Constructs a Toggle with initial checked state and presentation style.
    explicit Toggle(bool checked = false, ToggleStyle style = ToggleStyle::CutoutSwitch) noexcept
        : state_(checked), style_(style) {
      accessibleRole(AccessibleRole::Toggle);
    }

    /// @brief Returns the compile-time static memory budget contribution.
    [[nodiscard]] static consteval BudgetContribution memoryContribution() noexcept {
      return StaticText::memoryContribution();
    }

    /// @brief Returns the widget type name for diagnostics.
    REFLET_DEBUG_TYPE_NAME("Toggle")

    /// @brief Sets the checked state, optionally animating the transition.
    Toggle& checked(bool checked, bool animate = false) noexcept {
      if (state_.setChecked(checked, animate)) {
        redraw();
      }
      return *this;
    }
    /// @brief Returns true if the toggle is currently checked.
    [[nodiscard]] bool isChecked() const noexcept {
      return state_.isChecked();
    }

    /// @brief Sets the visual presentation style (CutoutSwitch, PillSwitch, or Checkbox).
    Toggle& style(ToggleStyle style) noexcept {
      if (style_ != style) {
        style_ = style;
        redraw();
      }
      return *this;
    }

    /// @brief Sets an optional label displayed next to the toggle (non-owning view).
    Toggle& label(std::string_view label) noexcept {
      if (label_ != label) {
        label_ = label;
        redraw();
      }
      return *this;
    }

    /// @brief Returns the optional label text view.
    [[nodiscard]] std::string_view label() const noexcept {
      return label_;
    }

    /// @brief Sets the font used for the optional adjacent label.
    Toggle& font(const Font& font) noexcept {
      if (font_override_) {
        *font_override_ = font;
      } else {
        static_cast<void>(font_override_.ensure(font));
      }
      redraw();
      return *this;
    }

    /// @brief Sets custom active track, inactive track, thumb/cutout, and label colors.
    Toggle& setColors(Color on_bg, Color off_bg, Color cutout_or_thumb, Color text = palette::kTextPrimary) noexcept {
      on_color_ = on_bg;
      off_color_ = off_bg;
      thumb_color_ = cutout_or_thumb;
      text_color_ = text;
      has_explicit_theme_ = true;
      redraw();
      return *this;
    }

    /// @brief Applies system theme colors to the toggle track, thumb, and label.
    Toggle& setTheme(const WindowTheme& th) noexcept {
      const bool light = (th.appearance == ThemeAppearance::Light);
      on_color_ = th.accent;
      off_color_ = th.text_primary.withAlpha(light ? 0.18f : 0.16f);
      thumb_color_ = (style_ == ToggleStyle::CutoutSwitch) ? th.window_bg : Color(255, 255, 255, 255);
      text_color_ = th.text_primary;
      has_explicit_theme_ = true;
      redraw();
      return *this;
    }

    /// @brief Configures toggle body dimensions, corner radii, and thumb inset in pixels.
    Toggle& setGeometry(float body_width,
                        float body_height,
                        float body_radius = radii::kSmall,
                        float thumb_radius = radii::kMicro,
                        float thumb_inset = 5.0f) noexcept {
      body_w_ = std::max(12.0f, body_width);
      body_h_ = std::max(12.0f, body_height);
      body_radius_ = std::max(0.0f, body_radius);
      thumb_radius_ = std::max(0.0f, thumb_radius);
      thumb_inset_ = std::max(1.0f, thumb_inset);
      redraw();
      return *this;
    }

    /// @brief Enables or disables user interaction on the toggle.
    Toggle& enabled(bool enabled) noexcept {
      if (state_.pressable().setEnabled(enabled)) {
        redraw();
      }
      return *this;
    }
    /// @brief Returns true if the toggle accepts user input.
    [[nodiscard]] bool isEnabled() const noexcept {
      return state_.pressable().isEnabled();
    }

    /// @brief Registers a callback invoked when the checked state changes.
    Toggle& onChange(ChangeCallback cb) noexcept {
      on_change_ = std::move(cb);
      return *this;
    }

    /// @brief Binds a member function pointer as the state change callback.
    template <auto Method, typename T>
    Toggle& onChange(T* instance) noexcept {
      return onChange(ChangeCallback::bind<Method>(instance));
    }

    /// @brief Advances the smooth checked/unchecked transition animation.
    bool onTick(float dt) noexcept override {
      const bool animating = state_.stepDecay(dt, 16.0f);
      if (animating) {
        redraw();
      }
      return animating;
    }

    /// @brief Convenience wrapper that forwards frame delta time to `onTick()`.
    void tick(float dt) noexcept {
      (void)onTick(dt);
    }

    /// @brief Returns the preferred dimensions including toggle body and optional label.
    [[nodiscard]] Point preferredSize() const noexcept override;
    /// @brief Returns pointer cursor when enabled or not-allowed cursor when disabled.
    [[nodiscard]] CursorStyle cursorAt(Point pt) const noexcept override {
      if (!isVisible() || !bounds_.contains(pt)) {
        return CursorStyle::Default;
      }
      return effectiveEnabled() ? CursorStyle::Pointer : CursorStyle::NotAllowed;
    }
    /// @brief Returns true when visible and enabled for keyboard focus.
    [[nodiscard]] bool isFocusable() const noexcept override {
      return isVisible() && effectiveEnabled();
    }
    /// @brief Re-applies system theme colors when the window or parent theme changes.
    void onThemeChanged(const WindowTheme& theme) noexcept override {
      setTheme(theme);
    }
    /// @brief Renders the toggle track/box, animated thumb or checkmark, and label.
    void draw(Canvas& canvas) override;
    /// @brief Handles hover and click toggling mouse events.
    void onEvent(const MouseEvent& event) override;
    /// @brief Handles tap toggling touch events.
    void onEvent(const TouchEvent& event) override;
    /// @brief Handles Space/Enter keyboard toggling when focused.
    void onEvent(const KeyEvent& event) override;

   private:
    void notifyToggleChanged() noexcept;
    [[nodiscard]] bool effectiveEnabled() const noexcept {
      if (!state_.pressable().isEnabled()) {
        return false;
      }
      if (const bool* env_en = Environment::find<env::EnabledKey>(this)) {
        return *env_en;
      }
      return true;
    }
    [[nodiscard]] Font resolvedFont() const noexcept {
      if (font_override_) {
        return *font_override_;
      }
      if (const Font* env_font = Environment::find<env::FontKey>(this); env_font != nullptr && env_font->valid()) {
        return *env_font;
      }
      return Font{13.0f};
    }

    ToggleableState state_{};
    ToggleStyle style_{ToggleStyle::CutoutSwitch};

    std::string_view label_{};
    mutable LazyPtr<Font> font_override_{};
    mutable TextCacheHandle label_cache_{};

    Color on_color_{palette::kAccentPrimary};
    Color off_color_{palette::kTrackInactive};
    Color thumb_color_{palette::kSurfaceBase};  ///< Dark cutout (#161618) for CutoutSwitch
    Color text_color_{palette::kTextPrimary};

    float body_w_{42.0f};
    float body_h_{22.0f};
    float body_radius_{radii::kSmall};
    float thumb_radius_{radii::kMicro};
    float thumb_inset_{5.0f};

    bool has_explicit_theme_{false};
    ChangeCallback on_change_{};
  };

}  // namespace reflet
