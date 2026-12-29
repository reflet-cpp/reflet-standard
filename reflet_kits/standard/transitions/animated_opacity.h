#pragma once

/// @file animated_opacity.h
/// @brief Retained frame animating a child's opacity smoothly with zero VFX/Blur dependency.
/// @ingroup reflet_ui_transitions

#include <reflet_graphics/canvas/canvas.h>
#include <reflet_ui/frame/frame.h>

namespace reflet {

  /// @brief Smoothly animates opacity for a single retained content `Frame`.
  class AnimatedOpacity : public Frame {
   public:
    AnimatedOpacity() noexcept = default;
    explicit AnimatedOpacity(Frame* child, float initial_opacity = 1.0f) noexcept;

    AnimatedOpacity& content(Frame* child) noexcept;
    [[nodiscard]] Frame* content() const noexcept {
      return child_;
    }

    AnimatedOpacity& targetOpacity(float target) noexcept;
    AnimatedOpacity& snapOpacity(float value) noexcept;
    [[nodiscard]] float targetOpacity() const noexcept {
      return target_;
    }
    [[nodiscard]] float currentOpacity() const noexcept {
      return current_;
    }

    AnimatedOpacity& duration(float seconds) noexcept {
      duration_sec_ = (seconds == seconds && seconds > 0.0f) ? seconds : 0.0f;
      return *this;
    }
    [[nodiscard]] float duration() const noexcept {
      return duration_sec_;
    }

    [[nodiscard]] bool isAnimating() const noexcept {
      return (target_ > current_ ? target_ - current_ : current_ - target_) > 1e-4f;
    }

    /// @brief Advances opacity toward target by @p dt seconds (zero heap allocations).
    bool tick(float dt) noexcept;

    void onLayout() noexcept override;
    void draw(Canvas& canvas) override;

   private:
    void applyChildOpacity() noexcept;

    Frame* child_{nullptr};
    float current_{1.0f};
    float target_{1.0f};
    float duration_sec_{0.2f};
  };

}  // namespace reflet
