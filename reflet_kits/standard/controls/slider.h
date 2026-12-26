#pragma once

/// @file slider.h
/// @brief Zero-allocation interactive slider widget with custom range, step snapping, and thumb styles.
/// @ingroup reflet_widgets_inputs

#include <reflet_base/base/callback.h>
#include <reflet_graphics/color/color.h>
#include <reflet_graphics/color/theme.h>
#include <reflet_kits/foundation/primitives/range_track.h>
#include <reflet_ui/context/environment.h>
#include <reflet_ui/frame/frame.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <utility>

namespace reflet {

  /// @brief Visual style for Slider thumb.
  /// @ingroup reflet_widgets_inputs
  enum class SliderThumbStyle : uint8_t {
    Circle = 0,         ///< Circular thumb knob
    RoundedSquare = 1,  ///< Rounded square thumb knob
    None = 2            ///< Track-only slider without a visible thumb
  };

  /// @brief Fluent, zero-allocation interactive slider component with custom range, step, and styling.
  /// @ingroup reflet_widgets_inputs
  class Slider final : public Frame {
   public:
    /// @brief Callback invoked when the slider value changes via user interaction.
    using ChangeCallback = reflet::Callback<void(float value)>;

    /// @brief Constructs a Slider with default `[0, 1]` range and `0.5` initial value.
    Slider() noexcept {
      accessibleRole(AccessibleRole::Slider);
    }
    /// @brief Constructs a Slider with `[0, 1]` range and specified initial value.
    explicit Slider(float initial_value) noexcept
        : track_(0.0f, 1.0f, initial_value), display_norm_(track_.normalized()) {
      accessibleRole(AccessibleRole::Slider);
    }

    /// @brief Returns the compile-time static memory budget contribution.
    [[nodiscard]] static consteval BudgetContribution memoryContribution() noexcept {
      return StaticText::memoryContribution();
    }

    /// @brief Returns the widget type name for diagnostics.
    REFLET_DEBUG_TYPE_NAME("Slider")

    /// @brief Constructs a Slider with explicit `[min_val, max_val]` range, initial value, and snap step.
    Slider(float min_val, float max_val, float initial_value, float step = 0.0f) noexcept
        : track_(min_val, max_val, initial_value, step), display_norm_(track_.normalized()) {
      accessibleRole(AccessibleRole::Slider);
    }

    /// @brief Sets the slider `[min_val, max_val]` bounds and optional discrete step.
    Slider& range(float min_val, float max_val, float step = 0.0f) noexcept {
      static_cast<void>(track_.setRange(min_val, max_val, step));
      redraw();
      return *this;
    }

    /// @brief Sets the current slider value, clamped and snapped to step.
    Slider& value(float val) noexcept {
      if (track_.setValue(val)) {
        redraw();
      }
      return *this;
    }
    /// @brief Returns the current slider value.
    [[nodiscard]] float value() const noexcept {
      return track_.value();
    }

    /// @brief Sets the slider value from a normalized `[0, 1]` fraction.
    Slider& setNormalizedValue(float norm) noexcept {
      if (track_.setNormalized(norm)) {
        redraw();
      }
      return *this;
    }
    /// @brief Returns the current slider value normalized to `[0, 1]`.
    [[nodiscard]] float normalizedValue() const noexcept {
      return track_.normalized();
    }

    /// @brief Sets custom background track, active fill, and thumb colors.
    Slider& setColors(Color track, Color active, Color thumb) noexcept {
      track_color_ = track;
      active_color_ = active;
      thumb_color_ = thumb;
      has_explicit_theme_ = true;
      redraw();
      return *this;
    }

    /// @brief Applies system theme colors to the slider track, fill, and thumb.
    Slider& setTheme(const WindowTheme& th) noexcept {
      const bool light = (th.appearance == ThemeAppearance::Light);
      track_color_ = th.text_primary.withAlpha(light ? 0.14f : 0.16f);
      active_color_ = th.accent;
      thumb_color_ = Color(255, 255, 255, 255);
      thumb_border_color_ = th.accent;
      thumb_border_width_ = 2.0f;
      has_explicit_theme_ = true;
      redraw();
      return *this;
    }

    /// @brief Sets the thumb border color and stroke width in pixels.
    Slider& setThumbBorder(Color color, float width = 1.5f) noexcept {
      thumb_border_color_ = color;
      thumb_border_width_ = std::max(0.0f, width);
      redraw();
      return *this;
    }

    /// @brief Sets the track height and corner radius in pixels.
    Slider& trackGeometry(float height, float radius = radii::kMicro) noexcept {
      track_height_ = std::max(1.0f, height);
      track_radius_ = std::max(0.0f, radius);
      redraw();
      return *this;
    }

    /// @brief Sets the thumb radius in pixels and visual `SliderThumbStyle`.
    Slider& thumbGeometry(float radius, SliderThumbStyle style = SliderThumbStyle::Circle) noexcept {
      thumb_radius_ = std::max(2.0f, radius);
      thumb_style_ = style;
      redraw();
      return *this;
    }

    /// @brief Configures drop shadow spread and color for the slider thumb.
    Slider& setShadow(float spread, Color color = Color(0, 0, 0, 70)) noexcept {
      shadow_spread_ = std::max(0.0f, spread);
      shadow_color_ = color;
      redraw();
      return *this;
    }

    /// @brief Enables or disables user interaction on the slider.
    Slider& enabled(bool enabled) noexcept {
      if (enabled_ != enabled) {
        enabled_ = enabled;
        if (!enabled_) {
          track_.resetInteraction();
        }
        redraw();
      }
      return *this;
    }
    /// @brief Returns true if the slider accepts user input.
    [[nodiscard]] bool isEnabled() const noexcept {
      return enabled_;
    }

    /// @brief Registers a callback invoked when the slider value changes.
    Slider& onChange(ChangeCallback cb) noexcept {
      on_change_ = std::move(cb);
      return *this;
    }

    /// @brief Binds a member function pointer as the value change callback.
    template <auto Method, typename T>
    Slider& onChange(T* instance) noexcept {
      return onChange(ChangeCallback::bind<Method>(instance));
    }

    /// @brief Returns the default preferred dimensions of the slider.
    [[nodiscard]] Point preferredSize() const noexcept override {
      return Point(180.0f, 22.0f);
    }
    /// @brief Returns horizontal resize cursor when enabled or not-allowed when disabled.
    [[nodiscard]] CursorStyle cursorAt(Point pt) const noexcept override {
      if (!isVisible() || !bounds_.contains(pt)) {
        return CursorStyle::Default;
      }
      return effectiveEnabled() ? CursorStyle::ResizeH : CursorStyle::NotAllowed;
    }
    /// @brief Returns true when visible and enabled for keyboard focus.
    [[nodiscard]] bool isFocusable() const noexcept override {
      return isVisible() && effectiveEnabled();
    }
    /// @brief Advances thumb position and hover radius animations via `tick()`.
    bool onTick(float dt) noexcept override {
      return tick(dt);
    }
    /// @brief Advances thumb animations and returns true while animating.
    bool tick(float dt) noexcept;
    /// @brief Re-applies system theme colors when the window or parent theme changes.
    void onThemeChanged(const WindowTheme& theme) noexcept override {
      setTheme(theme);
    }
    /// @brief Renders the slider track, active fill, and thumb.
    void draw(Canvas& canvas) override;
    /// @brief Handles hover and drag scrubbing mouse events.
    void onEvent(const MouseEvent& event) override;
    /// @brief Handles touch drag scrubbing events.
    void onEvent(const TouchEvent& event) override;
    /// @brief Handles Left/Right/Up/Down/Home/End keyboard value adjustment.
    void onEvent(const KeyEvent& event) override;

   private:
    [[nodiscard]] bool effectiveEnabled() const noexcept {
      if (!enabled_) {
        return false;
      }
      if (const bool* env_en = Environment::find<env::EnabledKey>(this)) {
        return *env_en;
      }
      return true;
    }
    void fireChange() noexcept {
      if (on_change_) {
        on_change_(track_.value());
      }
    }

    RangeTrackState track_{};
    float display_norm_{0.5f};
    float display_radius_offset_{0.0f};
    bool display_animated_{false};

    Color track_color_{palette::kTrackInactive};
    Color active_color_{palette::kAccentPrimary};
    Color thumb_color_{palette::kAccentPrimary};
    Color thumb_border_color_{palette::kTransparent};
    Color shadow_color_{Color(0, 0, 0, 70)};

    float track_height_{4.0f};
    float track_radius_{radii::kMicro};
    float thumb_radius_{5.0f};
    float thumb_border_width_{0.0f};
    float shadow_spread_{0.0f};
    SliderThumbStyle thumb_style_{SliderThumbStyle::Circle};

    bool enabled_{true};
    bool has_explicit_theme_{false};
    ChangeCallback on_change_{};
  };

}  // namespace reflet
