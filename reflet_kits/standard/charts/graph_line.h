#pragma once

/// @file graph_line.h
/// @brief Real-time circular-buffer line graph widget with area fill, bloom glow, and animated wave bands.
/// @ingroup reflet_widgets_charts

#include <reflet_graphics/canvas/canvas.h>
#include <reflet_graphics/color/color.h>
#include <reflet_graphics/vector/gradient.h>
#include <reflet_ui/frame/frame.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <span>

namespace reflet {

  /// @brief High-performance real-time oscilloscope / telemetry graph widget.
  /// @ingroup reflet_widgets_charts
  /// Zero runtime heap allocations, O(1) circular ring buffer, cached projected points,
  /// and GPU-instanced line rendering.
  template <std::size_t MaxPoints = 256>
  class GraphLine final : public Frame {
   public:
    /// @brief Maximum number of sample points stored in the fixed ring buffer.
    static constexpr std::size_t kMaxCapacity = MaxPoints;
    /// @brief Minimum vertical span enforced between `min_val` and `max_val`.
    static constexpr float kMinRange = 1e-4f;
    /// @brief Alpha multiplier applied to bloom halo intensity.
    static constexpr float kBloomAlphaScale = 0.35f;
    /// @brief Opacity of the underlying segment drawn during the bloom pass.
    static constexpr float kBloomCoreAlpha = 0.15f;
    /// @brief Blend factor toward white for the luminous core pass when bloom is enabled.
    static constexpr float kBloomWhiteMix = 0.38f;

    /// @brief Constructs an empty GraphLine with default bounds and zeroed ring buffer.
    GraphLine() noexcept {
      bounds_ = {0.0f, 0.0f, 300.0f, 100.0f};
      data_.fill(0.0f);
    }

    /// @brief Returns the compile-time static memory budget contribution.
    [[nodiscard]] static consteval BudgetContribution memoryContribution() noexcept {
      return BudgetContribution{.max_shapes = (MaxPoints > 1) ? ((MaxPoints - 1) * 3) : 0};
    }

    /// @brief Returns the widget type name for diagnostics.
    REFLET_DEBUG_TYPE_NAME("GraphLine")

    /// @brief Renders the area fill, optional bloom halo, and core line segments.
    void draw(Canvas& canvas) override;

    /// @brief Sets the vertical Y-axis value range `[min_val, max_val]`.
    GraphLine& setRange(float min_val, float max_val) noexcept {
      min_val_ = min_val;
      max_val_ = std::max(max_val, min_val + kMinRange);
      points_dirty_ = true;
      redraw();
      return *this;
    }

    /// @brief Sets the stroke color and optional area-under-curve fill color.
    GraphLine& setColors(Color line_color, Color fill_color = Color(0, 0, 0, 0)) noexcept {
      line_color_ = line_color;
      fill_color_ = fill_color;
      colors_dirty_ = true;
      redraw();
      return *this;
    }

    /// @brief Sets the stroke thickness in pixels.
    GraphLine& setLineWidth(float width) noexcept {
      line_width_ = width;
      redraw();
      return *this;
    }

    /// @brief Enables or disables gradient fill beneath the waveform curve.
    GraphLine& setFilled(bool filled) noexcept {
      filled_ = filled;
      redraw();
      return *this;
    }

    /// @brief Enables or disables additive bloom glow around the waveform line.
    GraphLine& setBloom(bool enabled,
                        float glow_radius = 12.0f,
                        float glow_alpha = 0.6f,
                        Color glow_color = Color(0, 0, 0, 0)) noexcept {
      bloom_ = enabled;
      glow_radius_ = glow_radius;
      glow_alpha_ = glow_alpha;
      glow_color_ = glow_color;
      redraw();
      return *this;
    }

    /// @brief Enables or disables animated dual-color wave bands along the curve.
    GraphLine& setAnimatedBands(bool enabled,
                                Color color1,
                                Color color2,
                                float speed = 1.0f,
                                float spacing = 40.0f,
                                float smoothness = 0.5f,
                                float strength = 0.8f) noexcept {
      animated_bands_ = enabled;
      band_color1_ = color1;
      band_color2_ = color2;
      band_speed_ = speed;
      band_spacing_ = spacing;
      band_smoothness_ = smoothness;
      band_strength_ = strength;
      colors_dirty_ = true;
      redraw();
      return *this;
    }

    /// @brief Advances animated wave band phase by `dt` seconds.
    bool onTick(float dt) noexcept override {
      if (animated_bands_) {
        time_ += dt * band_speed_;
        colors_dirty_ = true;
        redraw();
        return true;
      }
      return false;
    }

    /// @brief Convenience wrapper that forwards frame delta time to `onTick()`.
    void tick(float dt) noexcept {
      (void)onTick(dt);
    }

    /// @brief Appends a sample to the ring buffer, overwriting the oldest when full.
    GraphLine& push(float value) noexcept {
      if (count_ < MaxPoints) {
        data_[(head_ + count_) % MaxPoints] = value;
        ++count_;
      } else {
        data_[head_] = value;
        head_ = (head_ + 1) % MaxPoints;
      }
      points_dirty_ = true;
      redraw();
      return *this;
    }

    /// @brief Sets the sample value at logical `index`, expanding count if needed.
    GraphLine& set(std::size_t index, float value) noexcept {
      if (index < MaxPoints) {
        data_[(head_ + index) % MaxPoints] = value;
        count_ = std::max(count_, index + 1);
        points_dirty_ = true;
        redraw();
      }
      return *this;
    }

    /// @brief Replaces all samples from a span (clamped to `MaxPoints`).
    GraphLine& setPoints(std::span<const float> values) noexcept {
      head_ = 0;
      const std::size_t n = std::min(values.size(), MaxPoints);
      for (std::size_t i = 0; i < n; ++i) {
        data_[i] = values[i];
      }
      count_ = n;
      points_dirty_ = true;
      redraw();
      return *this;
    }

    /// @brief Replaces all samples from a raw pointer and element count.
    GraphLine& setPoints(const float* values, std::size_t count) noexcept {
      return setPoints(values ? std::span<const float>(values, count) : std::span<const float>{});
    }

    /// @brief Clears all samples and resets the ring buffer.
    GraphLine& clear() noexcept {
      head_ = 0;
      count_ = 0;
      data_.fill(0.0f);
      points_dirty_ = true;
      redraw();
      return *this;
    }

    /// @brief Returns the number of stored samples.
    [[nodiscard]] std::size_t size() const noexcept {
      return count_;
    }
    /// @brief Returns the sample at logical index `i` (0 if out of range).
    [[nodiscard]] float at(std::size_t i) const noexcept {
      return (i < count_) ? data_[(head_ + i) % MaxPoints] : 0.0f;
    }

   private:
    void rebuildPointCache() const noexcept {
      const float x = bounds_.x;
      const float y = bounds_.y;
      const float w = bounds_.width;
      const float h = bounds_.height;
      const float dx = (count_ > 1) ? (w / static_cast<float>(count_ - 1)) : 0.0f;
      const float range = max_val_ - min_val_;

      for (std::size_t i = 0; i < count_; ++i) {
        const float px = x + static_cast<float>(i) * dx;
        const float val = data_[(head_ + i) % MaxPoints];
        const float norm_y = std::clamp((val - min_val_) / range, 0.0f, 1.0f);
        const float py = y + h - (norm_y * h);
        cached_points_[i] = Point(px, py);
      }
      cached_bounds_ = bounds_;
      points_dirty_ = false;
      colors_dirty_ = true;
      fill_rects_dirty_ = true;
    }

    void rebuildFillRectCache() const noexcept {
      const float bottom_y = bounds_.y + bounds_.height;
      Point prev_pt = cached_points_[0];
      for (std::size_t i = 1; i < count_; ++i) {
        const Point cur_pt = cached_points_[i];
        const float rx0 = std::floor(prev_pt.x);
        const float rx1 = (i + 1 == count_) ? std::ceil(cur_pt.x) : std::floor(cur_pt.x);
        if (rx1 > rx0) {
          const float top_y = 0.5f * (prev_pt.y + cur_pt.y);
          cached_fill_rects_[i] = Bounds(rx0, top_y, rx1 - rx0, bottom_y - top_y);
        } else {
          cached_fill_rects_[i] = Bounds(0.0f, 0.0f, 0.0f, 0.0f);
        }
        prev_pt = cur_pt;
      }
      fill_rects_dirty_ = false;
    }

    std::array<float, MaxPoints> data_{};
    mutable std::array<Point, MaxPoints> cached_points_{};
    mutable std::array<Color, MaxPoints> cached_colors_{};
    mutable std::array<Bounds, MaxPoints> cached_fill_rects_{};
    mutable Bounds cached_bounds_{};
    std::size_t head_{0};
    std::size_t count_{0};
    mutable bool points_dirty_{true};
    mutable bool colors_dirty_{true};
    mutable bool fill_rects_dirty_{true};

    float min_val_{0.0f};
    float max_val_{1.0f};
    float line_width_{2.0f};
    bool filled_{false};

    Color line_color_{"#0a84ff"_color};
    Color fill_color_{10, 132, 255, 40};

    bool bloom_{false};
    float glow_radius_{12.0f};
    float glow_alpha_{0.6f};
    Color glow_color_{0, 0, 0, 0};

    bool animated_bands_{false};
    Color band_color1_{"#0a84ff"_color};
    Color band_color2_{"#bf5af2"_color};
    float band_speed_{1.0f};
    float band_spacing_{40.0f};
    float band_smoothness_{0.5f};
    float band_strength_{0.8f};
    float time_{0.0f};
  };

  template <std::size_t MaxPoints>
  void GraphLine<MaxPoints>::draw(Canvas& canvas) {
    if (count_ < 2) {
      return;
    }

    if (points_dirty_ || cached_bounds_.x != bounds_.x || cached_bounds_.y != bounds_.y ||
        cached_bounds_.width != bounds_.width || cached_bounds_.height != bounds_.height) {
      rebuildPointCache();
    }

    if (animated_bands_ && colors_dirty_) {
      for (std::size_t i = 1; i < count_; ++i) {
        cached_colors_[i] = DefaultGradient::sampleAnimatedWave(cached_points_[i].x, band_color1_, band_color2_, time_,
                                                                band_spacing_, band_smoothness_, band_strength_);
      }
      colors_dirty_ = false;
    }

    const bool has_clip = canvas.isInitialized();
    if (has_clip) {
      canvas.pushClip(bounds_);
    }

    // Pass 1: Area fill snapped to integer pixel X boundaries to avoid AA seam stripes
    if (filled_ && fill_color_.a() > 0) {
      if (fill_rects_dirty_) {
        rebuildFillRectCache();
      }
      canvas.noShadow().noBorder();
      for (std::size_t i = 1; i < count_; ++i) {
        const Bounds& r = cached_fill_rects_[i];
        if (r.width > 0.0f) {
          const Color seg_color = animated_bands_ ? cached_colors_[i] : line_color_;
          const Color fill_col = animated_bands_ ? seg_color.withAlpha(fill_color_.a()) : fill_color_;
          canvas.color(fill_col).rect(r);
        }
      }
    }

    // Pass 2: Soft GPU SDF bloom halo underneath the entire curve
    if (bloom_ && glow_radius_ > 0.0f && glow_alpha_ > 0.0f) {
      Point prev_pt = cached_points_[0];
      for (std::size_t i = 1; i < count_; ++i) {
        const Point cur_pt = cached_points_[i];
        const Color seg_color = animated_bands_ ? cached_colors_[i] : line_color_;
        const Color g_col = (glow_color_.a() > 0) ? glow_color_ : seg_color;
        const Color eff_glow = g_col.withAlpha(g_col.aFloat() * glow_alpha_ * kBloomAlphaScale);
        canvas.shadow(glow_radius_, eff_glow)
            .color(seg_color.withAlpha(kBloomCoreAlpha))
            .segment(prev_pt, cur_pt, line_width_, true);
        prev_pt = cur_pt;
      }
    }

    // Pass 3: Crisp luminous core line on top so neighbor halos never muddy the curve
    canvas.noShadow();
    constexpr Color kWhite(255, 255, 255, 255);
    Point prev_pt = cached_points_[0];
    for (std::size_t i = 1; i < count_; ++i) {
      const Point cur_pt = cached_points_[i];
      const Color seg_color = animated_bands_ ? cached_colors_[i] : line_color_;
      const Color core_color = bloom_ ? seg_color.interpolate(kWhite, kBloomWhiteMix) : seg_color;
      canvas.color(core_color).segment(prev_pt, cur_pt, line_width_, true);
      prev_pt = cur_pt;
    }

    if (has_clip) {
      canvas.popClip();
    }
  }

  /// @brief Default 256-point specialization of GraphLine.
  /// @ingroup reflet_widgets_charts
  using DefaultGraphLine = GraphLine<256>;

}  // namespace reflet
