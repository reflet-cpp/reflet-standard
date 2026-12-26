#pragma once

/// @file range_slider.h
/// @brief Zero-allocation dual-thumb range slider widget with snapping and minimum gap clamping.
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

  /// @brief Dual-thumb range slider (low..high) with zero runtime allocations.
  /// @ingroup reflet_widgets_inputs
  class RangeSlider final : public Frame {
   public:
    /// @brief Callback invoked when either the low or high thumb value changes.
    using RangeCallback = reflet::Callback<void(float low, float high)>;

    /// @brief Constructs a RangeSlider with default `[0, 1]` range and `[0.25, 0.75]` values.
    RangeSlider() noexcept {
      accessibleRole(AccessibleRole::Slider);
    }
    /// @brief Constructs a RangeSlider with explicit range, initial low/high values, and snap step.
    RangeSlider(float min_limit, float max_limit, float low_val, float high_val, float step = 0.0f) noexcept
        : min_limit_(min_limit), max_limit_(std::max(min_limit + 1e-6f, max_limit)), step_(std::max(0.0f, step)) {
      accessibleRole(AccessibleRole::Slider);
      setValues(low_val, high_val);
    }

    /// @brief Returns the compile-time static memory budget contribution.
    [[nodiscard]] static consteval BudgetContribution memoryContribution() noexcept {
      return StaticText::memoryContribution();
    }

    /// @brief Returns the widget type name for diagnostics.
    REFLET_DEBUG_TYPE_NAME("RangeSlider")

    /// @brief Sets the allowed `[min_limit, max_limit]` range and optional snap step.
    RangeSlider& setRange(float min_limit, float max_limit, float step = 0.0f) noexcept {
      min_limit_ = min_limit;
      max_limit_ = std::max(min_limit + 1e-6f, max_limit);
      step_ = std::max(0.0f, step);
      setValues(low_value_, high_value_);
      return *this;
    }

    /// @brief Sets the minimum required separation between low and high thumbs.
    RangeSlider& setMinGap(float gap) noexcept {
      min_gap_ = std::max(0.0f, gap);
      setValues(low_value_, high_value_);
      return *this;
    }

    /// @brief Sets both low and high thumb values, clamping and snapping to range/gap.
    RangeSlider& setValues(float low, float high) noexcept {
      float l = snapValue(std::clamp(low, min_limit_, max_limit_));
      float h = snapValue(std::clamp(high, min_limit_, max_limit_));
      if (l > h) {
        std::swap(l, h);
      }
      if (h - l < min_gap_) {
        h = std::min(max_limit_, l + min_gap_);
        l = std::max(min_limit_, h - min_gap_);
      }
      if (l != low_value_ || h != high_value_) {
        low_value_ = l;
        high_value_ = h;
        redraw();
      }
      return *this;
    }

    /// @brief Returns the current low thumb value.
    [[nodiscard]] float lowValue() const noexcept {
      return low_value_;
    }
    /// @brief Returns the current high thumb value.
    [[nodiscard]] float highValue() const noexcept {
      return high_value_;
    }
    /// @brief Returns the normalized `[0, 1]` position of the low thumb.
    [[nodiscard]] float lowNormalized() const noexcept {
      return std::clamp((low_value_ - min_limit_) / (max_limit_ - min_limit_), 0.0f, 1.0f);
    }
    /// @brief Returns the normalized `[0, 1]` position of the high thumb.
    [[nodiscard]] float highNormalized() const noexcept {
      return std::clamp((high_value_ - min_limit_) / (max_limit_ - min_limit_), 0.0f, 1.0f);
    }

    /// @brief Sets custom track, active span, and shared thumb colors.
    RangeSlider& setColors(Color track, Color active, Color thumb) noexcept {
      track_color_ = track;
      active_color_ = active;
      low_thumb_color_ = thumb;
      high_thumb_color_ = thumb;
      has_explicit_theme_ = true;
      redraw();
      return *this;
    }

    /// @brief Applies system theme colors to the track, active span, and thumbs.
    RangeSlider& setTheme(const WindowTheme& th) noexcept {
      const bool light = (th.appearance == ThemeAppearance::Light);
      track_color_ = th.text_primary.withAlpha(light ? 0.14f : 0.16f);
      active_color_ = th.accent;
      low_thumb_color_ = th.accent;
      high_thumb_color_ = th.accent;
      has_explicit_theme_ = true;
      redraw();
      return *this;
    }

    /// @brief Sets distinct colors for the low and high thumbs.
    RangeSlider& setThumbColors(Color low_thumb, Color high_thumb) noexcept {
      low_thumb_color_ = low_thumb;
      high_thumb_color_ = high_thumb;
      redraw();
      return *this;
    }

    /// @brief Sets the track height and corner radius in pixels.
    RangeSlider& setTrackGeometry(float height, float radius = radii::kMicro) noexcept {
      track_height_ = std::max(1.0f, height);
      track_radius_ = std::max(0.0f, radius);
      redraw();
      return *this;
    }

    /// @brief Sets the radius of both thumbs in pixels.
    RangeSlider& setThumbRadius(float radius) noexcept {
      thumb_radius_ = std::max(2.0f, radius);
      redraw();
      return *this;
    }

    /// @brief Enables or disables user interaction on the range slider.
    RangeSlider& setEnabled(bool enabled) noexcept {
      if (enabled_ != enabled) {
        enabled_ = enabled;
        if (!enabled_) {
          active_thumb_ = ActiveThumb::None;
          hovered_thumb_ = ActiveThumb::None;
        }
        redraw();
      }
      return *this;
    }
    /// @brief Returns true if the range slider accepts user input.
    [[nodiscard]] bool isEnabled() const noexcept {
      return enabled_;
    }

    /// @brief Registers a callback invoked when the low or high value changes.
    RangeSlider& onChange(RangeCallback cb) noexcept {
      on_change_ = std::move(cb);
      return *this;
    }

    /// @brief Binds a member function pointer as the range change callback.
    template <auto Method, typename T>
    RangeSlider& onChange(T* instance) noexcept {
      return onChange(RangeCallback::bind<Method>(instance));
    }

    /// @brief Returns the default preferred dimensions of the range slider.
    [[nodiscard]] Point preferredSize() const noexcept override {
      return Point(220.0f, 22.0f);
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
    /// @brief Renders the background track, active span, and low/high thumbs.
    void draw(Canvas& canvas) override;
    /// @brief Handles thumb picking, dragging, and hover state mouse events.
    void onEvent(const MouseEvent& event) override;
    /// @brief Handles touch thumb dragging events.
    void onEvent(const TouchEvent& event) override;
    /// @brief Handles arrow key adjustment of the active/low/high thumbs when focused.
    void onEvent(const KeyEvent& event) override;

   private:
    enum class ActiveThumb : uint8_t { None = 0, Low = 1, High = 2 };

    [[nodiscard]] bool effectiveEnabled() const noexcept {
      if (!enabled_) {
        return false;
      }
      if (const bool* env_en = Environment::find<env::EnabledKey>(this)) {
        return *env_en;
      }
      return true;
    }
    [[nodiscard]] float snapValue(float v) const noexcept {
      RangeTrackState helper(min_limit_, max_limit_, v, step_);
      return helper.value();
    }

    [[nodiscard]] ActiveThumb pickThumb(float x_pos) const noexcept;
    void updateActiveFromPosition(float x_pos) noexcept;
    void fireChange() noexcept;

    float min_limit_{0.0f};
    float max_limit_{1.0f};
    float step_{0.0f};
    float min_gap_{0.0f};
    float low_value_{0.25f};
    float high_value_{0.75f};

    Color track_color_{palette::kTrackInactive};
    Color active_color_{palette::kAccentPrimary};
    Color low_thumb_color_{palette::kAccentPrimary};
    Color high_thumb_color_{palette::kAccentPrimary};

    float track_height_{4.0f};
    float track_radius_{radii::kMicro};
    float thumb_radius_{5.0f};

    bool enabled_{true};
    bool has_explicit_theme_{false};
    ActiveThumb active_thumb_{ActiveThumb::None};
    ActiveThumb hovered_thumb_{ActiveThumb::None};
    RangeCallback on_change_{};
  };

}  // namespace reflet
