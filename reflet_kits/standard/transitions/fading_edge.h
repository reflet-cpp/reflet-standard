#pragma once

/// @file fading_edge.h
/// @brief True gradient alpha-mask edge fade over arbitrary backgrounds (zero VFX/Blur dependency).
/// @ingroup reflet_ui_transitions

#include <reflet_graphics/canvas/canvas.h>
#include <reflet_kits/foundation/scrolling/scrollable_frame.h>
#include <reflet_ui/frame/frame.h>

#include <algorithm>
#include <cmath>

namespace reflet {

  /// @brief Per-side fade strip lengths (in logical pixels) and overall strength for `FadingEdge`.
  struct FadingEdgeSpec {
    float top{0.0f};
    float bottom{0.0f};
    float left{0.0f};
    float right{0.0f};
    float strength{1.0f};

    constexpr bool operator==(const FadingEdgeSpec&) const noexcept = default;

    /// @brief Returns true when strength and at least one edge strip exceed the activation threshold.
    [[nodiscard]] constexpr bool isActive() const noexcept {
      const float s = (strength == strength && strength > 0.0f) ? strength : 0.0f;
      if (s <= 0.001f) {
        return false;
      }
      auto pos = [](float v) constexpr noexcept -> bool { return (v == v) && (v > 0.5f); };
      return pos(top) || pos(bottom) || pos(left) || pos(right);
    }

    [[nodiscard]] static constexpr FadingEdgeSpec vertical(float size, float strength = 1.0f) noexcept {
      return FadingEdgeSpec{.top = size, .bottom = size, .left = 0.0f, .right = 0.0f, .strength = strength};
    }

    [[nodiscard]] static constexpr FadingEdgeSpec horizontal(float size, float strength = 1.0f) noexcept {
      return FadingEdgeSpec{.top = 0.0f, .bottom = 0.0f, .left = size, .right = size, .strength = strength};
    }

    [[nodiscard]] static constexpr FadingEdgeSpec topOnly(float size, float strength = 1.0f) noexcept {
      return FadingEdgeSpec{.top = size, .bottom = 0.0f, .left = 0.0f, .right = 0.0f, .strength = strength};
    }

    [[nodiscard]] static constexpr FadingEdgeSpec bottomOnly(float size, float strength = 1.0f) noexcept {
      return FadingEdgeSpec{.top = 0.0f, .bottom = size, .left = 0.0f, .right = 0.0f, .strength = strength};
    }

    [[nodiscard]] static constexpr FadingEdgeSpec leftOnly(float size, float strength = 1.0f) noexcept {
      return FadingEdgeSpec{.top = 0.0f, .bottom = 0.0f, .left = size, .right = 0.0f, .strength = strength};
    }

    [[nodiscard]] static constexpr FadingEdgeSpec rightOnly(float size, float strength = 1.0f) noexcept {
      return FadingEdgeSpec{.top = 0.0f, .bottom = 0.0f, .left = 0.0f, .right = size, .strength = strength};
    }

    [[nodiscard]] static constexpr FadingEdgeSpec all(float size, float strength = 1.0f) noexcept {
      return FadingEdgeSpec{.top = size, .bottom = size, .left = size, .right = size, .strength = strength};
    }
  };

  /// @brief Scales each edge length smoothly from `0` at a scroll boundary to `max_edges.<side>` once remaining scroll
  /// reaches it.
  [[nodiscard]] constexpr FadingEdgeSpec resolveScrollFadingEdges(const FadingEdgeSpec& max_edges,
                                                                  float scroll_x,
                                                                  float max_scroll_x,
                                                                  float scroll_y,
                                                                  float max_scroll_y) noexcept {
    auto ramp = [](float max_len, float remaining) constexpr noexcept -> float {
      if (!(max_len == max_len) || max_len <= 0.0f || !(remaining == remaining) || remaining <= 0.0f) {
        return 0.0f;
      }
      return (remaining >= max_len) ? max_len : remaining;
    };
    const float sx = (scroll_x == scroll_x) ? ((scroll_x > 0.0f) ? scroll_x : 0.0f) : 0.0f;
    const float msx = (max_scroll_x == max_scroll_x) ? ((max_scroll_x > 0.0f) ? max_scroll_x : 0.0f) : 0.0f;
    const float sy = (scroll_y == scroll_y) ? ((scroll_y > 0.0f) ? scroll_y : 0.0f) : 0.0f;
    const float msy = (max_scroll_y == max_scroll_y) ? ((max_scroll_y > 0.0f) ? max_scroll_y : 0.0f) : 0.0f;
    const float rem_x = (msx > sx) ? (msx - sx) : 0.0f;
    const float rem_y = (msy > sy) ? (msy - sy) : 0.0f;
    const float s =
        (max_edges.strength == max_edges.strength)
            ? ((max_edges.strength < 0.0f) ? 0.0f : ((max_edges.strength > 1.0f) ? 1.0f : max_edges.strength))
            : 0.0f;
    return FadingEdgeSpec{
        .top = ramp(max_edges.top, sy),
        .bottom = ramp(max_edges.bottom, rem_y),
        .left = ramp(max_edges.left, sx),
        .right = ramp(max_edges.right, rem_x),
        .strength = s,
    };
  }

  /// @brief Renders children into a pooled offscreen layer and erases edge strips via `BlendMode::DstOut`.
  ///
  /// Works over any background (photos, gradients, glass) without solid scrims or VFX/Blur shaders.
  /// If `Canvas::saveLayer()` cannot acquire an isolated offscreen render target, the erase pass is
  /// skipped safely so the parent background is never erased.
  class FadingEdge : public Frame {
   public:
    FadingEdge() noexcept = default;
    explicit FadingEdge(const FadingEdgeSpec& spec, Frame* child = nullptr) noexcept;

    FadingEdge& edges(const FadingEdgeSpec& spec) noexcept {
      spec_ = spec;
      redraw();
      return *this;
    }
    [[nodiscard]] const FadingEdgeSpec& edges() const noexcept {
      return spec_;
    }

    FadingEdge& top(float size) noexcept {
      spec_.top = size;
      redraw();
      return *this;
    }
    FadingEdge& bottom(float size) noexcept {
      spec_.bottom = size;
      redraw();
      return *this;
    }
    FadingEdge& left(float size) noexcept {
      spec_.left = size;
      redraw();
      return *this;
    }
    FadingEdge& right(float size) noexcept {
      spec_.right = size;
      redraw();
      return *this;
    }
    FadingEdge& strength(float value) noexcept {
      spec_.strength = value;
      redraw();
      return *this;
    }

    /// @brief Dynamically ramps edge lengths from the given `ScrollableFrame`'s scroll position (non-owning).
    FadingEdge& bindScroll(const ScrollableFrame* scroll) noexcept {
      bound_scroll_ = scroll;
      redraw();
      return *this;
    }
    [[nodiscard]] const ScrollableFrame* boundScroll() const noexcept {
      return bound_scroll_;
    }

    /// @brief Sets the single primary child frame kept sized to this container's bounds.
    FadingEdge& content(Frame* child) noexcept;
    [[nodiscard]] Frame* content() const noexcept {
      return content_;
    }

    /// @brief Returns sanitized, scroll-resolved, and opposing-edge-clamped fade lengths for current bounds.
    [[nodiscard]] FadingEdgeSpec effectiveEdges() const noexcept;

    void onLayout() noexcept override;
    void drawChildren(Canvas& canvas) noexcept override;

   private:
    FadingEdgeSpec spec_{};
    const ScrollableFrame* bound_scroll_{nullptr};
    Frame* content_{nullptr};
  };

}  // namespace reflet
