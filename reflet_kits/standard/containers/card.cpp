#include <reflet_kits/standard/containers/card.h>

#include <reflet_graphics/canvas/canvas.h>

namespace reflet {

  Card::Card() noexcept {
    accessibleRole(AccessibleRole::Container);
    bounds_ = {0.0f, 0.0f, 320.0f, 200.0f};
  }

  Bounds Card::contentBounds() const noexcept {
    const SurfaceGeometry geom = SurfaceLayout::compute(bounds_, stripe_side_, stripe_width_, corner_radius_);
    return geom.card_bounds;
  }

  void Card::draw(Canvas& canvas) {
    const SurfaceGeometry geom = SurfaceLayout::compute(bounds_, stripe_side_, stripe_width_, corner_radius_);

    const bool drew_material =
        drawSurfaceMaterial(canvas, geom.card_bounds, geom.card_radii, surface_color_, 0.0f, 0.0f, 0.0f);
    if (!drew_material) {
      if (backdrop_effect_enabled_) {
        canvas.applyBackdropEffect(bounds_, backdrop_effect_params_);
      }

      // Card background with border and shadow
      canvas.color(surface_color_)
          .borderColor(border_color_, border_width_)
          .shadow(shadow_spread_, shadow_color_)
          .roundedRect(geom.card_bounds, geom.card_radii)
          .noBorder()
          .noShadow();
    }

    // Accent edge stripe with glow
    if (geom.has_stripe) {
      if (stripe_animated_) {
        canvas.animatedEdgeStripe(bounds_, stripe_side_, stripe_width_, stripe_color_, stripe_color2_, time_,
                                  stripe_glow_radius_, corner_radius_, stripe_speed_, stripe_spacing_,
                                  stripe_smoothness_, stripe_strength_, stripe_glow_alpha_);
      } else {
        canvas.edgeStripe(bounds_, stripe_side_, stripe_width_, stripe_color_, stripe_glow_radius_, corner_radius_);
      }
    }

    Frame::draw(canvas);
  }

}  // namespace reflet
