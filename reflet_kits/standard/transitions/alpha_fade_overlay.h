#pragma once

/// @file alpha_fade_overlay.h
/// @brief Pure SDF gradient fade scrims & overlays (zero blur, zero backdrop capture).
/// @ingroup reflet_ui_transitions

#include <reflet_graphics/canvas/canvas.h>
#include <reflet_graphics/color/color.h>
#include <reflet_graphics/compositing/surface_filter.h>
#include <reflet_graphics/vector/shapes.h>
#include <reflet_ui/frame/frame.h>

#include <array>
#include <cstddef>
#include <cstdint>

namespace reflet {

  /// @brief Gradient axis for an `AlphaFadeOverlay` scrim.
  enum class AlphaFadeDirection : uint8_t {
    Vertical = 0,
    Horizontal,
    Radial,
  };

  /// @brief Normalized stop defining alpha opacity at position `t` in `[0, 1]`.
  struct AlphaFadeStop {
    float position{0.0f};
    float alpha{0.0f};

    constexpr bool operator==(const AlphaFadeStop&) const noexcept = default;
  };

  /// @brief Zero-allocation alpha fade specification with constexpr presets.
  struct AlphaFadeSpec {
    static constexpr std::size_t kMaxStops = 4u;

    AlphaFadeDirection direction{AlphaFadeDirection::Vertical};
    std::array<AlphaFadeStop, kMaxStops> stops{};
    std::size_t stop_count{0u};
    float edge_falloff{1.0f};
    CornerRadii radii{0.0f};

    [[nodiscard]] constexpr bool operator==(const AlphaFadeSpec& o) const noexcept {
      return direction == o.direction && stops == o.stops && stop_count == o.stop_count &&
             edge_falloff == o.edge_falloff && radii.top_left == o.radii.top_left &&
             radii.top_right == o.radii.top_right && radii.bottom_right == o.radii.bottom_right &&
             radii.bottom_left == o.radii.bottom_left;
    }

    /// @brief Samples interpolated alpha in `[0, 1]` at normalized position @p t.
    [[nodiscard]] constexpr float sampleAlpha(float t) const noexcept {
      if (stop_count == 0u) {
        return 0.0f;
      }
      const float clamped_t = (t == t) ? ((t < 0.0f) ? 0.0f : ((t > 1.0f) ? 1.0f : t)) : 0.0f;
      const std::size_t n = (stop_count < kMaxStops) ? stop_count : kMaxStops;
      auto clamp01 = [](float v) constexpr noexcept -> float {
        return (v == v) ? ((v < 0.0f) ? 0.0f : ((v > 1.0f) ? 1.0f : v)) : 0.0f;
      };
      if (n == 1u || clamped_t <= stops[0].position) {
        return clamp01(stops[0].alpha);
      }
      if (clamped_t >= stops[n - 1u].position) {
        return clamp01(stops[n - 1u].alpha);
      }
      for (std::size_t i = 0u; i + 1u < n; ++i) {
        const AlphaFadeStop& a = stops[i];
        const AlphaFadeStop& b = stops[i + 1u];
        if (clamped_t <= b.position) {
          const float span = b.position - a.position;
          const float raw = (span > 1e-6f) ? ((clamped_t - a.position) / span) : 0.0f;
          const float sm = raw * raw * (3.0f - 2.0f * raw);
          const float k = (edge_falloff == edge_falloff && edge_falloff > 0.0f) ? edge_falloff : 0.0f;
          const float k_hi = (k - 1.0f > 1.0f) ? 1.0f : (k - 1.0f);
          const float k_lo = (k < 1.0f) ? k : 1.0f;
          const float w = (k > 1.0f) ? (sm + (sm * sm - sm) * k_hi) : (raw + (sm - raw) * k_lo);
          return clamp01(a.alpha + (b.alpha - a.alpha) * w);
        }
      }
      return clamp01(stops[n - 1u].alpha);
    }

    [[nodiscard]] static constexpr AlphaFadeSpec verticalFade(float start_a, float end_a) noexcept {
      return AlphaFadeSpec{
          .direction = AlphaFadeDirection::Vertical,
          .stops = {AlphaFadeStop{0.0f, start_a}, AlphaFadeStop{1.0f, end_a}, {}, {}},
          .stop_count = 2u,
      };
    }

    [[nodiscard]] static constexpr AlphaFadeSpec horizontalFade(float start_a, float end_a) noexcept {
      return AlphaFadeSpec{
          .direction = AlphaFadeDirection::Horizontal,
          .stops = {AlphaFadeStop{0.0f, start_a}, AlphaFadeStop{1.0f, end_a}, {}, {}},
          .stop_count = 2u,
      };
    }

    [[nodiscard]] static constexpr AlphaFadeSpec topScrim(float max_a, float clear_stop = 1.0f) noexcept {
      const float cs =
          (clear_stop == clear_stop) ? ((clear_stop < 0.0f) ? 0.0f : ((clear_stop > 1.0f) ? 1.0f : clear_stop)) : 1.0f;
      return AlphaFadeSpec{
          .direction = AlphaFadeDirection::Vertical,
          .stops = {AlphaFadeStop{0.0f, max_a}, AlphaFadeStop{cs, 0.0f}, {}, {}},
          .stop_count = 2u,
      };
    }

    [[nodiscard]] static constexpr AlphaFadeSpec bottomScrim(float max_a, float clear_stop = 0.0f) noexcept {
      const float cs =
          (clear_stop == clear_stop) ? ((clear_stop < 0.0f) ? 0.0f : ((clear_stop > 1.0f) ? 1.0f : clear_stop)) : 0.0f;
      return AlphaFadeSpec{
          .direction = AlphaFadeDirection::Vertical,
          .stops = {AlphaFadeStop{cs, 0.0f}, AlphaFadeStop{1.0f, max_a}, {}, {}},
          .stop_count = 2u,
      };
    }

    [[nodiscard]] static constexpr AlphaFadeSpec radialVignette(float center_a, float edge_a) noexcept {
      return AlphaFadeSpec{
          .direction = AlphaFadeDirection::Radial,
          .stops = {AlphaFadeStop{0.0f, center_a}, AlphaFadeStop{1.0f, edge_a}, {}, {}},
          .stop_count = 2u,
      };
    }

    /// @brief Converts a `BackdropSpatialSpec` into a blur-free alpha fade scrim matching its stops.
    [[nodiscard]] static constexpr AlphaFadeSpec fromBackdropSpatial(const BackdropSpatialSpec& spatial,
                                                                     float max_alpha = 1.0f) noexcept {
      AlphaFadeSpec out{};
      out.direction = (spatial.direction == BackdropGradientDirection::Horizontal)
                          ? AlphaFadeDirection::Horizontal
                          : ((spatial.direction == BackdropGradientDirection::Radial) ? AlphaFadeDirection::Radial
                                                                                      : AlphaFadeDirection::Vertical);
      out.edge_falloff = spatial.edge_falloff;
      out.radii = spatial.corner_radii_px;
      const std::size_t n = (spatial.stop_count < kMaxStops) ? spatial.stop_count : kMaxStops;
      float max_i = 0.0f;
      for (std::size_t i = 0u; i < n; ++i) {
        if (spatial.stops[i].intensity > max_i) {
          max_i = spatial.stops[i].intensity;
        }
      }
      out.stop_count = n;
      for (std::size_t i = 0u; i < n; ++i) {
        const float norm = (max_i > 1e-6f) ? (spatial.stops[i].intensity / max_i) : 0.0f;
        const float a = norm * max_alpha;
        out.stops[i] = AlphaFadeStop{spatial.stops[i].position, (a < 0.0f) ? 0.0f : ((a > 1.0f) ? 1.0f : a)};
      }
      return out;
    }
  };

  /// @brief Draws a blur-free gradient fade overlay using pure SDF primitives (zero backdrop capture).
  void drawAlphaFade(Canvas& canvas,
                     const Bounds& bounds,
                     Color color,
                     const AlphaFadeSpec& spec,
                     float intensity = 1.0f) noexcept;

  /// @brief Retained frame painting an alpha fade scrim with zero VFX/Blur dependency.
  class AlphaFadeOverlay : public Frame {
   public:
    AlphaFadeOverlay() noexcept = default;
    AlphaFadeOverlay(Color color, const AlphaFadeSpec& spec) noexcept : color_(color), spec_(spec) {
    }

    AlphaFadeOverlay& color(Color c) noexcept {
      color_ = c;
      redraw();
      return *this;
    }
    [[nodiscard]] Color color() const noexcept {
      return color_;
    }

    AlphaFadeOverlay& spec(const AlphaFadeSpec& s) noexcept {
      spec_ = s;
      redraw();
      return *this;
    }
    [[nodiscard]] const AlphaFadeSpec& spec() const noexcept {
      return spec_;
    }

    AlphaFadeOverlay& intensity(float v) noexcept {
      intensity_ = v;
      redraw();
      return *this;
    }
    [[nodiscard]] float intensity() const noexcept {
      return intensity_;
    }

    AlphaFadeOverlay& radii(const CornerRadii& r) noexcept {
      spec_.radii = r;
      redraw();
      return *this;
    }
    [[nodiscard]] const CornerRadii& radii() const noexcept {
      return spec_.radii;
    }

    void draw(Canvas& canvas) override;

   private:
    Color color_{0, 0, 0, 255};
    AlphaFadeSpec spec_{AlphaFadeSpec::bottomScrim(0.6f)};
    float intensity_{1.0f};
  };

}  // namespace reflet
