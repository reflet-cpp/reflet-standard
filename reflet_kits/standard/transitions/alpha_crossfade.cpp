#include <reflet_kits/standard/transitions/alpha_crossfade.h>

#include <algorithm>
#include <cmath>

namespace reflet {

  namespace {

    constexpr float kVisibilityEpsilon = 0.001f;

    [[nodiscard]] Color scaleAlpha(Color c, float factor) noexcept {
      const float clamped = std::isfinite(factor) ? std::clamp(factor, 0.0f, 1.0f) : 0.0f;
      const auto a = static_cast<uint8_t>(std::lround(static_cast<float>(c.a()) * clamped));
      return Color(c.r(), c.g(), c.b(), a);
    }

    [[nodiscard]] Color blendColor(Color from, Color to, float t_out, float t_in) noexcept {
      const float denom = t_out + t_in;
      if (denom <= 1e-5f) {
        return Color(0, 0, 0, 0);
      }
      const float w0 = t_out / denom;
      const float w1 = t_in / denom;
      const auto r = static_cast<uint8_t>(std::lround(std::clamp(from.r() * w0 + to.r() * w1, 0.0f, 255.0f)));
      const auto g = static_cast<uint8_t>(std::lround(std::clamp(from.g() * w0 + to.g() * w1, 0.0f, 255.0f)));
      const auto b = static_cast<uint8_t>(std::lround(std::clamp(from.b() * w0 + to.b() * w1, 0.0f, 255.0f)));
      const float eff_a = std::clamp(from.a() * t_out + to.a() * t_in, 0.0f, 255.0f);
      return Color(r, g, b, static_cast<uint8_t>(std::lround(eff_a)));
    }

  }  // namespace

  void drawAlphaCrossfade(Canvas& canvas,
                          const Bounds& bounds,
                          Color from,
                          Color to,
                          float t,
                          CornerRadii radii,
                          CrossfadeCurve curve) noexcept {
    if (bounds.width <= 0.0f || bounds.height <= 0.0f) {
      return;
    }
    const CrossfadeWeights w = evaluateCrossfadeWeights(t, curve);
    const Color mixed = blendColor(from, to, w.outgoing, w.incoming);
    if (mixed.a() == 0u) {
      return;
    }
    canvas.noBorder().noShadow().color(mixed).roundedRect(bounds, radii);
  }

  void drawAlphaTintCrossfade(Canvas& canvas,
                              const Bounds& bounds,
                              Color tint,
                              float alpha,
                              CornerRadii radii) noexcept {
    if (bounds.width <= 0.0f || bounds.height <= 0.0f) {
      return;
    }
    const Color c = scaleAlpha(tint, alpha);
    if (c.a() == 0u) {
      return;
    }
    canvas.noBorder().noShadow().color(c).roundedRect(bounds, radii);
  }

  AlphaCrossfade::AlphaCrossfade(Frame* first, Frame* second) noexcept {
    setContent(first, second);
  }

  AlphaCrossfade& AlphaCrossfade::setContent(Frame* first, Frame* second) noexcept {
    if (first_ != nullptr && first_ != first && first_ != second) {
      removeChild(first_);
    }
    if (second_ != nullptr && second_ != second && second_ != first) {
      removeChild(second_);
    }
    first_ = first;
    second_ = second;
    if (first_ != nullptr) {
      addChild(first_);
      first_->bounds(bounds_);
    }
    if (second_ != nullptr && second_ != first_) {
      addChild(second_);
      second_->bounds(bounds_);
    }
    applyChildWeights();
    redraw();
    return *this;
  }

  AlphaCrossfade& AlphaCrossfade::setTarget(float target) noexcept {
    target_ = std::isfinite(target) ? std::clamp(target, 0.0f, 1.0f) : 0.0f;
    if (duration_sec_ <= 0.0f) {
      progress_ = target_;
    }
    applyChildWeights();
    redraw();
    return *this;
  }

  AlphaCrossfade& AlphaCrossfade::snap(float progress) noexcept {
    const float clamped = std::isfinite(progress) ? std::clamp(progress, 0.0f, 1.0f) : 0.0f;
    progress_ = clamped;
    target_ = clamped;
    applyChildWeights();
    redraw();
    return *this;
  }

  bool AlphaCrossfade::tick(float dt) noexcept {
    if (!isAnimating()) {
      return false;
    }
    if (duration_sec_ <= 0.0f || !std::isfinite(dt) || dt <= 0.0f) {
      if (duration_sec_ <= 0.0f) {
        progress_ = target_;
        applyChildWeights();
        redraw();
      }
      return isAnimating();
    }
    const float step = dt / duration_sec_;
    if (target_ > progress_) {
      progress_ = std::min(target_, progress_ + step);
    } else {
      progress_ = std::max(target_, progress_ - step);
    }
    applyChildWeights();
    redraw();
    return isAnimating();
  }

  void AlphaCrossfade::onLayout() noexcept {
    if (first_ != nullptr) {
      first_->bounds(bounds_);
    }
    if (second_ != nullptr) {
      second_->bounds(bounds_);
    }
  }

  void AlphaCrossfade::applyChildWeights() noexcept {
    const CrossfadeWeights w = evaluateCrossfadeWeights(progress_, curve_);
    if (first_ != nullptr) {
      const bool vis = w.outgoing > kVisibilityEpsilon;
      first_->opacity(vis ? w.outgoing : 0.0f);
      first_->visible(vis);
    }
    if (second_ != nullptr) {
      const bool vis = w.incoming > kVisibilityEpsilon;
      second_->opacity(vis ? w.incoming : 0.0f);
      second_->visible(vis);
    }
  }

  void AlphaCrossfade::draw(Canvas&) {
    applyChildWeights();
  }

}  // namespace reflet
