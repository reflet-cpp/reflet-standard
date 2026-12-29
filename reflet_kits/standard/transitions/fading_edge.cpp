#include <reflet_kits/standard/transitions/fading_edge.h>

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace reflet {

  namespace {

    [[nodiscard]] float sanitizeNonNeg(float v) noexcept {
      return (std::isfinite(v) && v > 0.0f) ? v : 0.0f;
    }

    void clampOpposingPair(float& a, float& b, float span) noexcept {
      const float avail = sanitizeNonNeg(span);
      const float sum = a + b;
      if (sum > avail && sum > 0.0f) {
        const float scale = avail / sum;
        a *= scale;
        b *= scale;
      }
    }

  }  // namespace

  FadingEdge::FadingEdge(const FadingEdgeSpec& spec, Frame* child) noexcept : spec_(spec) {
    if (child != nullptr) {
      content(child);
    }
  }

  FadingEdge& FadingEdge::content(Frame* child) noexcept {
    if (content_ != nullptr && content_ != child) {
      removeChild(content_);
    }
    content_ = child;
    if (content_ != nullptr) {
      addChild(content_);
      content_->bounds(bounds_);
    }
    redraw();
    return *this;
  }

  FadingEdgeSpec FadingEdge::effectiveEdges() const noexcept {
    FadingEdgeSpec eff{};
    eff.top = sanitizeNonNeg(spec_.top);
    eff.bottom = sanitizeNonNeg(spec_.bottom);
    eff.left = sanitizeNonNeg(spec_.left);
    eff.right = sanitizeNonNeg(spec_.right);
    eff.strength = std::isfinite(spec_.strength) ? std::clamp(spec_.strength, 0.0f, 1.0f) : 0.0f;

    if (bound_scroll_ != nullptr) {
      eff = resolveScrollFadingEdges(eff, bound_scroll_->xPosition(), bound_scroll_->maxScrollX(),
                                     bound_scroll_->yPosition(), bound_scroll_->maxScrollY());
    }

    clampOpposingPair(eff.top, eff.bottom, bounds_.height);
    clampOpposingPair(eff.left, eff.right, bounds_.width);
    return eff;
  }

  void FadingEdge::onLayout() noexcept {
    if (content_ != nullptr) {
      content_->bounds(bounds_);
    }
  }

  void FadingEdge::drawChildren(Canvas& canvas) noexcept {
    const FadingEdgeSpec eff = effectiveEdges();
    if (!eff.isActive() || bounds_.width <= 0.0f || bounds_.height <= 0.0f) {
      Frame::drawChildren(canvas);
      return;
    }

    canvas.saveLayer(bounds_, 1.0f);
    Frame::drawChildren(canvas);

    // Only apply DstOut erase when saveLayer opened an isolated offscreen RT;
    // otherwise drawing DstOut would erase the parent background.
    if (canvas.isTopSaveLayerActive()) {
      const bool prev_crisp = canvas.isCrisp();
      const BlendMode prev_blend = canvas.activeBlendMode();
      const auto erase_a = static_cast<uint8_t>(std::lround(std::clamp(eff.strength, 0.0f, 1.0f) * 255.0f));
      if (erase_a > 0u) {
        const Color erase_full(0, 0, 0, erase_a);
        const Color erase_none(0, 0, 0, 0);
        // crisp(true) prevents a 1px SDF AA feather hairline along the outer edge.
        canvas.noBorder().noShadow().crisp(true).blendMode(BlendMode::DstOut);

        if (eff.top > 0.5f) {
          canvas.verticalGradientRect(Bounds(bounds_.x, bounds_.y, bounds_.width, eff.top), erase_full, erase_none);
        }
        if (eff.bottom > 0.5f) {
          canvas.verticalGradientRect(Bounds(bounds_.x, bounds_.bottom() - eff.bottom, bounds_.width, eff.bottom),
                                      erase_none, erase_full);
        }
        if (eff.left > 0.5f) {
          canvas.linearGradientRect(Bounds(bounds_.x, bounds_.y, eff.left, bounds_.height), erase_full, erase_none);
        }
        if (eff.right > 0.5f) {
          canvas.linearGradientRect(Bounds(bounds_.right() - eff.right, bounds_.y, eff.right, bounds_.height),
                                    erase_none, erase_full);
        }

        canvas.blendMode(prev_blend).crisp(prev_crisp);
      }
    }

    canvas.restore();
  }

}  // namespace reflet
