#include <reflet_kits/standard/containers/splitter.h>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <utility>

namespace reflet {

  namespace {
    constexpr uint64_t kDoubleClickWindowMs = 400;
    constexpr float kDoubleClickDistSq = 36.0f;

    [[nodiscard]] uint64_t steadyNowMs() noexcept {
      const auto now = std::chrono::steady_clock::now().time_since_epoch();
      return static_cast<uint64_t>(std::chrono::duration_cast<std::chrono::milliseconds>(now).count());
    }
  }  // namespace

  Splitter::Splitter() noexcept {
    accessibleRole(AccessibleRole::Container);
    bounds_ = Bounds(0.0f, 0.0f, 400.0f, 300.0f);
  }

  Splitter& Splitter::setOrientation(SplitOrientation orientation) noexcept {
    if (orientation_ != orientation) {
      orientation_ = orientation;
      split_ratio_ = clampRatio(split_ratio_);
      onLayout();
      redraw();
    }
    return *this;
  }

  Splitter& Splitter::setPanes(Frame* first, Frame* second) noexcept {
    if (first_ != nullptr && first_ != first && first_ != second) {
      Frame* old = first_;
      first_ = nullptr;
      Frame::removeChild(old);
    }
    if (second_ != nullptr && second_ != first && second_ != second) {
      Frame* old = second_;
      second_ = nullptr;
      Frame::removeChild(old);
    }

    first_ = first;
    second_ = (second == first) ? nullptr : second;

    if (first_ != nullptr && first_->parent() != this) {
      addChild(first_);
    }
    if (second_ != nullptr && second_->parent() != this) {
      addChild(second_);
    }

    onLayout();
    redraw();
    return *this;
  }

  Frame& Splitter::removeChild(Frame* child) noexcept {
    if (child != nullptr) {
      if (child == first_) {
        first_ = nullptr;
      }
      if (child == second_) {
        second_ = nullptr;
      }
    }
    return Frame::removeChild(child);
  }

  float Splitter::clampRatio(float ratio) const noexcept {
    const float clamped = std::clamp(ratio, 0.0f, 1.0f);
    const float total_span = (orientation_ == SplitOrientation::Horizontal) ? bounds_.width : bounds_.height;
    const float avail = total_span - sash_thickness_;
    if (avail <= 0.0f) {
      return clamped;
    }

    const float min_r = std::clamp(min_first_ / avail, 0.0f, 1.0f);
    const float max_r = std::clamp(1.0f - (min_second_ / avail), 0.0f, 1.0f);
    if (min_r > max_r) {
      const float sum_min = min_first_ + min_second_;
      return (sum_min > 0.0f) ? std::clamp(min_first_ / sum_min, 0.0f, 1.0f) : 0.5f;
    }
    return std::clamp(clamped, min_r, max_r);
  }

  Splitter& Splitter::setSplitRatio(float ratio) noexcept {
    const float clamped = clampRatio(ratio);
    if (split_ratio_ != clamped) {
      split_ratio_ = clamped;
      onLayout();
      redraw();
    }
    return *this;
  }

  Splitter& Splitter::setDefaultRatio(float ratio) noexcept {
    default_ratio_ = std::clamp(ratio, 0.0f, 1.0f);
    return *this;
  }

  Splitter& Splitter::setMinPaneSizes(float first_min, float second_min) noexcept {
    min_first_ = std::max(0.0f, first_min);
    min_second_ = std::max(0.0f, second_min);
    split_ratio_ = clampRatio(split_ratio_);
    onLayout();
    redraw();
    return *this;
  }

  Splitter& Splitter::setSashThickness(float thickness) noexcept {
    sash_thickness_ = std::max(1.0f, thickness);
    split_ratio_ = clampRatio(split_ratio_);
    onLayout();
    redraw();
    return *this;
  }

  Bounds Splitter::sashBounds() const noexcept {
    if (orientation_ == SplitOrientation::Horizontal) {
      const float thick = std::min(sash_thickness_, std::max(0.0f, bounds_.width));
      const float avail = std::max(0.0f, bounds_.width - thick);
      const float first_w = avail * clampRatio(split_ratio_);
      return Bounds(bounds_.x + first_w, bounds_.y, thick, bounds_.height);
    }
    const float thick = std::min(sash_thickness_, std::max(0.0f, bounds_.height));
    const float avail = std::max(0.0f, bounds_.height - thick);
    const float first_h = avail * clampRatio(split_ratio_);
    return Bounds(bounds_.x, bounds_.y + first_h, bounds_.width, thick);
  }

  Bounds Splitter::sashHitBounds() const noexcept {
    const Bounds sb = sashBounds();
    if (orientation_ == SplitOrientation::Horizontal) {
      return sb.expanded(2.0f, 0.0f);
    }
    return sb.expanded(0.0f, 2.0f);
  }

  Splitter& Splitter::resetToDefault() noexcept {
    const float prev = split_ratio_;
    split_ratio_ = clampRatio(default_ratio_);
    onLayout();
    redraw();
    if (split_ratio_ != prev && on_ratio_changed_) {
      on_ratio_changed_(split_ratio_);
    }
    return *this;
  }

  Splitter& Splitter::setOnRatioChanged(RatioChangedCallback cb) noexcept {
    on_ratio_changed_ = std::move(cb);
    return *this;
  }

  Splitter& Splitter::setTheme(const WindowTheme& th) noexcept {
    const bool light = (th.appearance == ThemeAppearance::Light);
    bg_color_ = palette::kTransparent;
    sash_color_ = th.titlebar_border;
    sash_hover_color_ = th.accent.withAlpha(light ? 0.45f : 0.55f);
    sash_drag_color_ = th.accent;
    grip_color_ = th.text_muted;
    redraw();
    return *this;
  }

  void Splitter::onThemeChanged(const WindowTheme& theme) noexcept {
    setTheme(theme);
  }

  void Splitter::onLayout() noexcept {
    split_ratio_ = clampRatio(split_ratio_);
    const Bounds sash = sashBounds();

    if (orientation_ == SplitOrientation::Horizontal) {
      const float first_w = std::max(0.0f, sash.x - bounds_.x);
      const float second_x = sash.right();
      const float second_w = std::max(0.0f, bounds_.right() - second_x);
      if (first_ != nullptr) {
        first_->bounds(bounds_.x, bounds_.y, first_w, bounds_.height);
      }
      if (second_ != nullptr) {
        second_->bounds(second_x, bounds_.y, second_w, bounds_.height);
      }
    } else {
      const float first_h = std::max(0.0f, sash.y - bounds_.y);
      const float second_y = sash.bottom();
      const float second_h = std::max(0.0f, bounds_.bottom() - second_y);
      if (first_ != nullptr) {
        first_->bounds(bounds_.x, bounds_.y, bounds_.width, first_h);
      }
      if (second_ != nullptr) {
        second_->bounds(bounds_.x, second_y, bounds_.width, second_h);
      }
    }
  }

  Frame* Splitter::frameAtPoint(Point pt) noexcept {
    if (!visible_ || !hitTest(pt)) {
      return nullptr;
    }
    if (sashHitBounds().contains(pt)) {
      return this;
    }
    return Frame::frameAtPoint(pt);
  }

  CursorStyle Splitter::cursorAt(Point pt) const noexcept {
    if (!isVisible() || !bounds_.contains(pt)) {
      return CursorStyle::Default;
    }
    if (is_dragging_ || sashHitBounds().contains(pt)) {
      return (orientation_ == SplitOrientation::Horizontal) ? CursorStyle::ResizeH : CursorStyle::ResizeV;
    }
    return Frame::cursorAt(pt);
  }

  void Splitter::updateRatioFromPoint(Point pt, float grab_offset, bool notify) noexcept {
    const float prev = split_ratio_;
    if (orientation_ == SplitOrientation::Horizontal) {
      const float thick = std::min(sash_thickness_, std::max(0.0f, bounds_.width));
      const float avail = bounds_.width - thick;
      if (avail <= 0.0f) {
        return;
      }
      const float sash_left = (pt.x - grab_offset) - thick * 0.5f;
      split_ratio_ = clampRatio((sash_left - bounds_.x) / avail);
    } else {
      const float thick = std::min(sash_thickness_, std::max(0.0f, bounds_.height));
      const float avail = bounds_.height - thick;
      if (avail <= 0.0f) {
        return;
      }
      const float sash_top = (pt.y - grab_offset) - thick * 0.5f;
      split_ratio_ = clampRatio((sash_top - bounds_.y) / avail);
    }

    if (split_ratio_ != prev) {
      onLayout();
      redraw();
      if (notify && on_ratio_changed_) {
        on_ratio_changed_(split_ratio_);
      }
    }
  }

  void Splitter::draw(Canvas& canvas) {
    if (bounds_.width <= 0.0f || bounds_.height <= 0.0f) {
      return;
    }

    if (bg_color_.a() > 0) {
      canvas.noBorder().noShadow().color(bg_color_).rect(bounds_);
    }

    const Bounds sash = sashBounds();
    const Color sash_col = is_dragging_ ? sash_drag_color_ : (is_sash_hovered_ ? sash_hover_color_ : sash_color_);
    canvas.noBorder().noShadow().color(sash_col).rect(sash);

    // Subtle centered grip pill
    if (orientation_ == SplitOrientation::Horizontal && sash.height >= 24.0f) {
      const float grip_w = std::min(2.0f, sash.width);
      const float grip_h = std::min(28.0f, sash.height * 0.35f);
      const Bounds grip(sash.x + (sash.width - grip_w) * 0.5f, sash.y + (sash.height - grip_h) * 0.5f, grip_w, grip_h);
      const Color gcol = (is_dragging_ || is_sash_hovered_) ? palette::kTextBright : grip_color_;
      canvas.color(gcol).roundedRect(grip, grip_w * 0.5f);
    } else if (orientation_ == SplitOrientation::Vertical && sash.width >= 24.0f) {
      const float grip_w = std::min(28.0f, sash.width * 0.35f);
      const float grip_h = std::min(2.0f, sash.height);
      const Bounds grip(sash.x + (sash.width - grip_w) * 0.5f, sash.y + (sash.height - grip_h) * 0.5f, grip_w, grip_h);
      const Color gcol = (is_dragging_ || is_sash_hovered_) ? palette::kTextBright : grip_color_;
      canvas.color(gcol).roundedRect(grip, grip_h * 0.5f);
    }
  }

  void Splitter::onEvent(const MouseEvent& event) {
    if (event.type == MouseEventType::Exit) {
      if (is_sash_hovered_) {
        is_sash_hovered_ = false;
        redraw();
      }
      return;
    }

    if (event.type == MouseEventType::Move) {
      if (is_dragging_) {
        updateRatioFromPoint(event.position, drag_grab_offset_, true);
        event.consumed = true;
        return;
      }
      const bool next_hover = sashHitBounds().contains(event.position);
      if (is_sash_hovered_ != next_hover) {
        is_sash_hovered_ = next_hover;
        redraw();
      }
      return;
    }

    if (event.type == MouseEventType::Down && sashHitBounds().contains(event.position)) {
      const uint64_t now_ms = steadyNowMs();
      const float dx = event.position.x - last_click_pos_.x;
      const float dy = event.position.y - last_click_pos_.y;
      const bool is_double = (last_click_ms_ != 0) && ((now_ms - last_click_ms_) <= kDoubleClickWindowMs) &&
                             ((dx * dx + dy * dy) <= kDoubleClickDistSq);
      last_click_ms_ = now_ms;
      last_click_pos_ = event.position;

      if (is_double) {
        last_click_ms_ = 0;
        is_dragging_ = false;
        resetToDefault();
      } else {
        const Bounds sb = sashBounds();
        if (orientation_ == SplitOrientation::Horizontal) {
          drag_grab_offset_ = event.position.x - (sb.x + sb.width * 0.5f);
        } else {
          drag_grab_offset_ = event.position.y - (sb.y + sb.height * 0.5f);
        }
        is_dragging_ = true;
        redraw();
      }
      event.consumed = true;
      return;
    }

    if (event.type == MouseEventType::Up && is_dragging_) {
      is_dragging_ = false;
      is_sash_hovered_ = sashHitBounds().contains(event.position);
      redraw();
      event.consumed = true;
    }
  }

  void Splitter::onEvent(const TouchEvent& event) {
    if (event.count == 0) {
      return;
    }
    const Point pt = event.primaryPosition();
    if (event.type == TouchEventType::Down && sashHitBounds().contains(pt)) {
      const Bounds sb = sashBounds();
      if (orientation_ == SplitOrientation::Horizontal) {
        drag_grab_offset_ = pt.x - (sb.x + sb.width * 0.5f);
      } else {
        drag_grab_offset_ = pt.y - (sb.y + sb.height * 0.5f);
      }
      is_dragging_ = true;
      event.consumed = true;
      redraw();
    } else if (event.type == TouchEventType::Move && is_dragging_) {
      updateRatioFromPoint(pt, drag_grab_offset_, true);
      event.consumed = true;
    } else if ((event.type == TouchEventType::Up || event.type == TouchEventType::Cancel) && is_dragging_) {
      is_dragging_ = false;
      event.consumed = true;
      redraw();
    }
  }

}  // namespace reflet
