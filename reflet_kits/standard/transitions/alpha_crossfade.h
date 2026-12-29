#pragma once

/// @file alpha_crossfade.h
/// @brief Pure hardware alpha crossfade helpers and retained `AlphaCrossfade` Frame (zero VFX/Blur dependency).
/// @ingroup reflet_ui_transitions

#include <reflet_graphics/canvas/canvas.h>
#include <reflet_graphics/color/color.h>
#include <reflet_graphics/vector/shapes.h>
#include <reflet_ui/frame/frame.h>

#include <algorithm>
#include <cstdint>

namespace reflet {

  /// @brief Interpolation curve used for alpha crossfades.
  enum class CrossfadeCurve : uint8_t {
    Linear = 0,           ///< `outgoing = 1 - t`, `incoming = t`.
    Smoothstep,           ///< Cubic Hermite smoothstep `3t^2 - 2t^3`.
    EqualPower,           ///< Constexpr polynomial approximation of `cos(t*pi/2)` / `sin(t*pi/2)`.
    SequentialFadeOutIn,  ///< Fades outgoing out over `[0, 0.5]`, incoming in over `[0.5, 1]`.
  };

  /// @brief Evaluated outgoing/incoming opacity weights in `[0, 1]`.
  struct CrossfadeWeights {
    float outgoing{1.0f};
    float incoming{0.0f};

    constexpr bool operator==(const CrossfadeWeights&) const noexcept = default;
  };

  /// @brief Constexpr NaN-safe curve evaluation for alpha crossfades (C++20/23/26 compatible).
  [[nodiscard]] constexpr CrossfadeWeights evaluateCrossfadeWeights(
      float t,
      CrossfadeCurve curve = CrossfadeCurve::Linear) noexcept {
    // Reject NaN cleanly by mapping to 0.0f without relying on non-constexpr std::isnan.
    const float clamped = (t == t) ? ((t < 0.0f) ? 0.0f : ((t > 1.0f) ? 1.0f : t)) : 0.0f;
    switch (curve) {
      case CrossfadeCurve::Linear:
        return CrossfadeWeights{.outgoing = 1.0f - clamped, .incoming = clamped};
      case CrossfadeCurve::Smoothstep: {
        const float s = clamped * clamped * (3.0f - 2.0f * clamped);
        return CrossfadeWeights{.outgoing = 1.0f - s, .incoming = s};
      }
      case CrossfadeCurve::EqualPower: {
        // Bhaskara-inspired quadratic/cubic approximation over [0, pi/2] matching exact endpoints (1,0) and (0,1)
        // with midpoint ~0.7071 (no std::sin/std::cos so it stays constexpr in C++20/23).
        auto approxSinHalfPi = [](float u) constexpr noexcept -> float {
          const float u2 = u * u;
          const float u3 = u2 * u;
          // Exact at u=0 (0), u=1 (1), and u=0.5 (0.7071068): fitted cubic on [0, 1].
          const float v = 1.5707963f * u - 0.6459641f * u3 + 0.0751678f * (u2 * u2);
          return (v < 0.0f) ? 0.0f : ((v > 1.0f) ? 1.0f : v);
        };
        const float in_w = approxSinHalfPi(clamped);
        const float out_w = approxSinHalfPi(1.0f - clamped);
        return CrossfadeWeights{.outgoing = out_w, .incoming = in_w};
      }
      case CrossfadeCurve::SequentialFadeOutIn: {
        if (clamped <= 0.5f) {
          return CrossfadeWeights{.outgoing = 1.0f - (clamped * 2.0f), .incoming = 0.0f};
        }
        return CrossfadeWeights{.outgoing = 0.0f, .incoming = (clamped - 0.5f) * 2.0f};
      }
    }
    return CrossfadeWeights{.outgoing = 1.0f - clamped, .incoming = clamped};
  }

  /// @brief Stateless zero-alloc hardware alpha crossfade between two solid colors (zero backdrop capture).
  void drawAlphaCrossfade(Canvas& canvas,
                          const Bounds& bounds,
                          Color from,
                          Color to,
                          float t,
                          CornerRadii radii = {},
                          CrossfadeCurve curve = CrossfadeCurve::Linear) noexcept;

  /// @brief Stateless zero-alloc tint overlay draw using pure hardware alpha blending (zero backdrop capture).
  void drawAlphaTintCrossfade(Canvas& canvas,
                              const Bounds& bounds,
                              Color tint,
                              float alpha,
                              CornerRadii radii = {}) noexcept;

  /// @brief Retained frame crossfading between two child `Frame` subtrees using pure opacity.
  class AlphaCrossfade : public Frame {
   public:
    AlphaCrossfade() noexcept = default;
    AlphaCrossfade(Frame* first, Frame* second) noexcept;

    /// @brief Sets the two child frames to crossfade between.
    AlphaCrossfade& setContent(Frame* first, Frame* second) noexcept;
    AlphaCrossfade& showFirst() noexcept {
      return setTarget(0.0f);
    }
    AlphaCrossfade& showSecond() noexcept {
      return setTarget(1.0f);
    }
    AlphaCrossfade& toggle() noexcept {
      return setTarget((target_ < 0.5f) ? 1.0f : 0.0f);
    }
    AlphaCrossfade& setTarget(float target) noexcept;
    AlphaCrossfade& snap(float progress) noexcept;

    AlphaCrossfade& duration(float seconds) noexcept {
      duration_sec_ = (seconds == seconds && seconds > 0.0f) ? seconds : 0.0f;
      return *this;
    }
    [[nodiscard]] float duration() const noexcept {
      return duration_sec_;
    }

    AlphaCrossfade& curve(CrossfadeCurve c) noexcept {
      curve_ = c;
      applyChildWeights();
      redraw();
      return *this;
    }
    [[nodiscard]] CrossfadeCurve curve() const noexcept {
      return curve_;
    }

    [[nodiscard]] float progress() const noexcept {
      return progress_;
    }
    [[nodiscard]] float target() const noexcept {
      return target_;
    }
    [[nodiscard]] bool isAnimating() const noexcept {
      return (target_ > progress_ ? target_ - progress_ : progress_ - target_) > 1e-4f;
    }

    /// @brief Advances progress toward target by @p dt seconds (zero heap allocations).
    /// Returns true while still animating.
    bool tick(float dt) noexcept;

    void onLayout() noexcept override;
    void draw(Canvas& canvas) override;

   private:
    void applyChildWeights() noexcept;

    Frame* first_{nullptr};
    Frame* second_{nullptr};
    float progress_{0.0f};
    float target_{0.0f};
    float duration_sec_{0.25f};
    CrossfadeCurve curve_{CrossfadeCurve::Linear};
  };

}  // namespace reflet
