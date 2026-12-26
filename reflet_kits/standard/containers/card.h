#pragma once

/// @file card.h
/// @brief Fluent glassmorphic card container with drop shadow and optional animated edge accent stripe.
/// @ingroup reflet_widgets_containers

#include <reflet_graphics/color/color.h>
#include <reflet_graphics/compositing/surface.h>
#include <reflet_graphics/compositing/surface_filter.h>
#include <reflet_ui/frame/frame.h>

namespace reflet {

  /// @brief Fluent glassmorphic card / panel container widget with surface, drop shadow,
  /// and glowing accent edge stripe.
  /// @ingroup reflet_widgets_containers
  /// Zero runtime allocations, lightweight retained UI component.
  class Card final : public Frame {
   public:
    /// @brief Constructs a Card with default rounded surface and shadow styling.
    Card() noexcept;

    /// @brief Returns the compile-time static memory budget contribution.
    [[nodiscard]] static consteval BudgetContribution memoryContribution() noexcept {
      return StaticText::memoryContribution();
    }

    /// @brief Returns the widget type name for diagnostics.
    REFLET_DEBUG_TYPE_NAME("Card")

    /// @brief Returns the preferred card dimensions.
    [[nodiscard]] Point preferredSize() const noexcept override {
      return Point(320.0f, 200.0f);
    }
    /// @brief Cards are non-focusable visual containers.
    [[nodiscard]] bool isFocusable() const noexcept override {
      return false;
    }

    /// @brief Renders the card backdrop, surface, border, and optional edge stripe.
    void draw(Canvas& canvas) override;

    /// @brief Sets the card corner radius in pixels.
    Card& setCornerRadius(float radius) noexcept {
      corner_radius_ = radius;
      redraw();
      return *this;
    }

    /// @brief Sets the card fill color, border color, and border width.
    Card& setSurfaceColor(Color bg_color,
                          Color border_color = Color(255, 255, 255, 30),
                          float border_width = 1.0f) noexcept {
      surface_color_ = bg_color;
      border_color_ = border_color;
      border_width_ = border_width;
      redraw();
      return *this;
    }

    /// @brief Configures the drop shadow spread and color.
    Card& setShadow(float spread, Color color = Color(0, 0, 0, 90)) noexcept {
      shadow_spread_ = spread;
      shadow_color_ = color;
      redraw();
      return *this;
    }

    /// @brief Enables or disables the backdrop post-effect.
    Card& setBackdropEffect(bool enabled, const PostEffectParams& params = PostEffectParams{8.0f}) noexcept {
      backdrop_effect_enabled_ = enabled;
      backdrop_effect_params_ = params;
      usesBackdrop(enabled);
      redraw();
      return *this;
    }

    /// @brief Configures a static glowing accent stripe along one card edge.
    Card& setEdgeStripe(EdgeStripeSide side, float width, Color color, float glow_radius = 8.0f) noexcept {
      stripe_side_ = side;
      stripe_width_ = width;
      stripe_color_ = color;
      stripe_glow_radius_ = glow_radius;
      stripe_animated_ = false;
      redraw();
      return *this;
    }

    /// @brief Configures an animated dual-color wave edge stripe along one card edge.
    Card& setAnimatedEdgeStripe(EdgeStripeSide side,
                                float width,
                                Color c1,
                                Color c2,
                                float speed = 1.0f,
                                float spacing = 60.0f,
                                float glow_radius = 8.0f,
                                float smoothness = 0.72f,
                                float strength = 1.0f,
                                float glow_alpha = 0.55f) noexcept {
      stripe_side_ = side;
      stripe_width_ = width;
      stripe_color_ = c1;
      stripe_color2_ = c2;
      stripe_animated_ = true;
      stripe_speed_ = speed;
      stripe_spacing_ = spacing;
      stripe_glow_radius_ = glow_radius;
      stripe_smoothness_ = smoothness;
      stripe_strength_ = strength;
      stripe_glow_alpha_ = glow_alpha;
      redraw();
      return *this;
    }

    /// @brief Advances animated edge stripe phase by `dt` seconds.
    bool onTick(float dt) noexcept override {
      if (stripe_animated_) {
        time_ += dt * stripe_speed_;
        redraw();
        return true;
      }
      return false;
    }

    /// @brief Convenience wrapper that forwards frame delta time to `onTick()`.
    void tick(float dt) noexcept {
      (void)onTick(dt);
    }

    /// @brief Returns the inner content bounds inset from the active edge stripe.
    [[nodiscard]] Bounds contentBounds() const noexcept;

   private:
    float corner_radius_{12.0f};
    Color surface_color_{20, 22, 28, 220};
    Color border_color_{255, 255, 255, 30};
    float border_width_{1.0f};
    float shadow_spread_{12.0f};
    Color shadow_color_{0, 0, 0, 90};

    bool backdrop_effect_enabled_{false};
    PostEffectParams backdrop_effect_params_{8.0f};

    EdgeStripeSide stripe_side_{EdgeStripeSide::None};
    float stripe_width_{4.0f};
    Color stripe_color_{"#0a84ff"_color};
    Color stripe_color2_{"#bf5af2"_color};
    float stripe_glow_radius_{8.0f};
    bool stripe_animated_{false};
    float stripe_speed_{1.0f};
    float stripe_spacing_{60.0f};
    float stripe_smoothness_{0.72f};
    float stripe_strength_{1.0f};
    float stripe_glow_alpha_{0.55f};
    float time_{0.0f};
  };

}  // namespace reflet
