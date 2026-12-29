#include <reflet_kits/standard/transitions/animated_opacity.h>

#include <algorithm>
#include <cmath>

namespace reflet {

  namespace {
    constexpr float kVisibilityEpsilon = 0.001f;
  }

  AnimatedOpacity::AnimatedOpacity(Frame* child, float initial_opacity) noexcept {
    const float clamped = std::isfinite(initial_opacity) ? std::clamp(initial_opacity, 0.0f, 1.0f) : 1.0f;
    current_ = clamped;
    target_ = clamped;
    content(child);
  }

  AnimatedOpacity& AnimatedOpacity::content(Frame* child) noexcept {
    if (child_ != nullptr && child_ != child) {
      removeChild(child_);
    }
    child_ = child;
    if (child_ != nullptr) {
      addChild(child_);
      child_->bounds(bounds_);
      applyChildOpacity();
    }
    redraw();
    return *this;
  }

  AnimatedOpacity& AnimatedOpacity::targetOpacity(float target) noexcept {
    target_ = std::isfinite(target) ? std::clamp(target, 0.0f, 1.0f) : 0.0f;
    if (duration_sec_ <= 0.0f) {
      current_ = target_;
    }
    applyChildOpacity();
    redraw();
    return *this;
  }

  AnimatedOpacity& AnimatedOpacity::snapOpacity(float value) noexcept {
    const float clamped = std::isfinite(value) ? std::clamp(value, 0.0f, 1.0f) : 0.0f;
    current_ = clamped;
    target_ = clamped;
    applyChildOpacity();
    redraw();
    return *this;
  }

  bool AnimatedOpacity::tick(float dt) noexcept {
    if (!isAnimating()) {
      return false;
    }
    if (duration_sec_ <= 0.0f || !std::isfinite(dt) || dt <= 0.0f) {
      if (duration_sec_ <= 0.0f) {
        current_ = target_;
        applyChildOpacity();
        redraw();
      }
      return isAnimating();
    }
    const float step = dt / duration_sec_;
    if (target_ > current_) {
      current_ = std::min(target_, current_ + step);
    } else {
      current_ = std::max(target_, current_ - step);
    }
    applyChildOpacity();
    redraw();
    return isAnimating();
  }

  void AnimatedOpacity::onLayout() noexcept {
    if (child_ != nullptr) {
      child_->bounds(bounds_);
    }
  }

  void AnimatedOpacity::applyChildOpacity() noexcept {
    if (child_ == nullptr) {
      return;
    }
    const bool vis = current_ > kVisibilityEpsilon;
    child_->opacity(vis ? current_ : 0.0f);
    child_->visible(vis);
  }

  void AnimatedOpacity::draw(Canvas&) {
    applyChildOpacity();
  }

}  // namespace reflet
