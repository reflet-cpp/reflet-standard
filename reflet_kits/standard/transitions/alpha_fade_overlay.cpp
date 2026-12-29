#include <reflet_kits/standard/transitions/alpha_fade_overlay.h>

#include <algorithm>
#include <cmath>

namespace reflet {

  namespace {

    constexpr int kFadeSlices = 12;

    [[nodiscard]] Color withAlphaScale(Color c, float scale) noexcept {
      const float clamped = std::isfinite(scale) ? std::clamp(scale, 0.0f, 1.0f) : 0.0f;
      const auto a = static_cast<uint8_t>(std::lround(static_cast<float>(c.a()) * clamped));
      return Color(c.r(), c.g(), c.b(), a);
    }

  }  // namespace

  void drawAlphaFade(Canvas& canvas,
                     const Bounds& bounds,
                     Color color,
                     const AlphaFadeSpec& spec,
                     float intensity) noexcept {
    if (bounds.width <= 0.0f || bounds.height <= 0.0f || spec.stop_count == 0u || color.a() == 0u) {
      return;
    }
    const float eff_intensity = std::isfinite(intensity) ? std::clamp(intensity, 0.0f, 1.0f) : 0.0f;
    if (eff_intensity <= 1e-4f) {
      return;
    }

    canvas.noBorder().noShadow();

    if (spec.direction == AlphaFadeDirection::Radial) {
      const Color inner = withAlphaScale(color, spec.sampleAlpha(0.0f) * eff_intensity);
      const Color outer = withAlphaScale(color, spec.sampleAlpha(1.0f) * eff_intensity);
      if (inner.a() == 0u && outer.a() == 0u) {
        return;
      }
      Canvas::ScopedClip clip(canvas, bounds);
      const float radius = 0.5f * std::hypot(bounds.width, bounds.height);
      canvas.radialGradient(bounds.center(), radius, inner, outer);
      return;
    }

    // Fast 2-stop linear gradient path using native Canvas gradient rects.
    if (spec.stop_count <= 2u && std::fabs(spec.edge_falloff - 1.0f) < 1e-3f && spec.stops[0].position <= 1e-3f &&
        spec.stops[spec.stop_count - 1u].position >= 0.999f) {
      const Color c0 = withAlphaScale(color, spec.sampleAlpha(0.0f) * eff_intensity);
      const Color c1 = withAlphaScale(color, spec.sampleAlpha(1.0f) * eff_intensity);
      if (c0.a() == 0u && c1.a() == 0u) {
        return;
      }
      if (spec.direction == AlphaFadeDirection::Horizontal) {
        canvas.linearGradientRect(bounds, c0, c1, spec.radii);
      } else {
        canvas.verticalGradientRect(bounds, c0, c1, spec.radii);
      }
      return;
    }

    // Multi-stop / shaped falloff path: pure SDF gradient slices (zero heap, zero blur, zero capture).
    const bool horizontal = (spec.direction == AlphaFadeDirection::Horizontal);
    const float total_len = horizontal ? bounds.width : bounds.height;
    const float step = total_len / static_cast<float>(kFadeSlices);
    for (int i = 0; i < kFadeSlices; ++i) {
      const float t0 = static_cast<float>(i) / static_cast<float>(kFadeSlices);
      const float t1 = static_cast<float>(i + 1) / static_cast<float>(kFadeSlices);
      const Color c0 = withAlphaScale(color, spec.sampleAlpha(t0) * eff_intensity);
      const Color c1 = withAlphaScale(color, spec.sampleAlpha(t1) * eff_intensity);
      if (c0.a() == 0u && c1.a() == 0u) {
        continue;
      }
      const float seg_start = static_cast<float>(i) * step;
      const float seg_len = (i + 1 == kFadeSlices) ? (total_len - seg_start) : step;
      const Bounds slice = horizontal ? Bounds(bounds.x + seg_start, bounds.y, seg_len, bounds.height)
                                      : Bounds(bounds.x, bounds.y + seg_start, bounds.width, seg_len);
      CornerRadii r{0.0f};
      if (i == 0) {
        r.top_left = spec.radii.top_left;
        r.top_right = horizontal ? 0.0f : spec.radii.top_right;
        r.bottom_left = horizontal ? spec.radii.bottom_left : 0.0f;
      }
      if (i + 1 == kFadeSlices) {
        r.bottom_right = spec.radii.bottom_right;
        r.top_right = horizontal ? spec.radii.top_right : r.top_right;
        r.bottom_left = horizontal ? r.bottom_left : spec.radii.bottom_left;
      }
      if (horizontal) {
        canvas.linearGradientRect(slice, c0, c1, r);
      } else {
        canvas.verticalGradientRect(slice, c0, c1, r);
      }
    }
  }

  void AlphaFadeOverlay::draw(Canvas& canvas) {
    drawAlphaFade(canvas, bounds_, color_, spec_, intensity_);
  }

}  // namespace reflet
