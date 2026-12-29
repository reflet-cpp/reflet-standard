#include <reflet_tests/internal/test_framework.h>

#include <gtest/gtest.h>

#include <reflet_graphics/canvas/canvas.h>
#include <reflet_graphics/color/color.h>
#include <reflet_graphics/compositing/surface_filter.h>
#include <reflet_kits/standard/standard_kit.h>
#include <reflet_kits/standard/transitions/alpha_crossfade.h>
#include <reflet_kits/standard/transitions/alpha_fade_overlay.h>
#include <reflet_kits/standard/transitions/animated_opacity.h>
#include <reflet_ui/frame/frame.h>

#include <limits>

using namespace reflet;

namespace {

  constexpr bool nearEq(float a, float b, float eps = 1e-3f) noexcept {
    return (a > b ? a - b : b - a) <= eps;
  }

  // Compile-time checks across all CrossfadeCurve modes (C++20/23/26 constexpr).
  static_assert(evaluateCrossfadeWeights(0.0f, CrossfadeCurve::Linear).outgoing == 1.0f);
  static_assert(evaluateCrossfadeWeights(0.0f, CrossfadeCurve::Linear).incoming == 0.0f);
  static_assert(evaluateCrossfadeWeights(1.0f, CrossfadeCurve::Linear).outgoing == 0.0f);
  static_assert(evaluateCrossfadeWeights(1.0f, CrossfadeCurve::Linear).incoming == 1.0f);
  static_assert(nearEq(evaluateCrossfadeWeights(0.5f, CrossfadeCurve::Smoothstep).incoming, 0.5f));
  static_assert(nearEq(evaluateCrossfadeWeights(0.0f, CrossfadeCurve::EqualPower).outgoing, 1.0f));
  static_assert(nearEq(evaluateCrossfadeWeights(1.0f, CrossfadeCurve::EqualPower).incoming, 1.0f));
  static_assert(nearEq(evaluateCrossfadeWeights(0.5f, CrossfadeCurve::EqualPower).incoming, 0.707f, 0.01f));
  static_assert(evaluateCrossfadeWeights(0.25f, CrossfadeCurve::SequentialFadeOutIn).incoming == 0.0f);
  static_assert(nearEq(evaluateCrossfadeWeights(0.25f, CrossfadeCurve::SequentialFadeOutIn).outgoing, 0.5f));
  static_assert(evaluateCrossfadeWeights(0.75f, CrossfadeCurve::SequentialFadeOutIn).outgoing == 0.0f);
  static_assert(nearEq(evaluateCrossfadeWeights(0.75f, CrossfadeCurve::SequentialFadeOutIn).incoming, 0.5f));
  static_assert(evaluateCrossfadeWeights(std::numeric_limits<float>::quiet_NaN()).outgoing == 1.0f);
  static_assert(evaluateCrossfadeWeights(-5.0f).incoming == 0.0f);
  static_assert(evaluateCrossfadeWeights(5.0f).incoming == 1.0f);

  static_assert(nearEq(AlphaFadeSpec::verticalFade(0.0f, 1.0f).sampleAlpha(0.5f), 0.5f));
  static_assert(nearEq(AlphaFadeSpec::horizontalFade(1.0f, 0.0f).sampleAlpha(0.0f), 1.0f));
  static_assert(nearEq(AlphaFadeSpec::topScrim(0.8f, 0.5f).sampleAlpha(0.75f), 0.0f));
  static_assert(nearEq(AlphaFadeSpec::bottomScrim(0.8f, 0.5f).sampleAlpha(0.25f), 0.0f));
  static_assert(nearEq(AlphaFadeSpec::radialVignette(0.0f, 0.9f).sampleAlpha(1.0f), 0.9f));

  struct DummyContent final : Frame {
    int draws{0};
    void draw(Canvas& canvas) override {
      ++draws;
      canvas.noBorder().noShadow().color(Color(80, 140, 220, 255)).rect(bounds_);
    }
  };

}  // namespace

TEST(AlphaTransitionsTest, CrossfadeWeightsAndStatelessDrawsZeroAlloc) {
  Canvas canvas;
  const Bounds b(0.0f, 0.0f, 120.0f, 60.0f);
  {
    SCOPED_ZERO_ALLOC_GUARD();
    drawAlphaCrossfade(canvas, b, Color(255, 0, 0, 255), Color(0, 0, 255, 255), 0.5f, CornerRadii(8.0f),
                       CrossfadeCurve::Linear);
    drawAlphaTintCrossfade(canvas, b, Color(0, 0, 0, 255), 0.4f, CornerRadii(4.0f));
  }
  EXPECT_FALSE(canvas.hasLiveBackdropCapture());
  EXPECT_GT(canvas.shapeBatcher()->count(), 0u);
}

TEST(AlphaTransitionsTest, RetainedAlphaCrossfadeVisibilityAndTick) {
  DummyContent first;
  DummyContent second;
  kit::StandardKit::AlphaCrossfade xf;
  xf.duration(0.2f).setContent(&first, &second);
  xf.bounds(10.0f, 20.0f, 100.0f, 50.0f);

  EXPECT_FLOAT_EQ(xf.progress(), 0.0f);
  EXPECT_TRUE(first.isVisible());
  EXPECT_FALSE(second.isVisible());
  EXPECT_FALSE(xf.isAnimating());

  xf.showSecond();
  EXPECT_TRUE(xf.isAnimating());
  {
    SCOPED_ZERO_ALLOC_GUARD();
    EXPECT_TRUE(xf.tick(0.1f));
  }
  EXPECT_NEAR(xf.progress(), 0.5f, 1e-3f);
  EXPECT_TRUE(first.isVisible());
  EXPECT_TRUE(second.isVisible());
  EXPECT_NEAR(first.opacity(), 0.5f, 1e-3f);
  EXPECT_NEAR(second.opacity(), 0.5f, 1e-3f);

  EXPECT_FALSE(xf.tick(0.2f));
  EXPECT_FLOAT_EQ(xf.progress(), 1.0f);
  EXPECT_FALSE(first.isVisible());
  EXPECT_TRUE(second.isVisible());

  xf.toggle();
  xf.snap(0.0f);
  EXPECT_FLOAT_EQ(xf.target(), 0.0f);
  EXPECT_TRUE(first.isVisible());
  EXPECT_FALSE(second.isVisible());
}

TEST(AlphaTransitionsTest, AlphaFadeOverlayAndFromBackdropSpatialConversion) {
  BackdropSpatialSpec spatial{};
  spatial.enabled = true;
  spatial.direction = BackdropGradientDirection::Vertical;
  spatial.stop_count = 3u;
  spatial.stops[0] = BackdropGradientStop{0.0f, 0.0f};
  spatial.stops[1] = BackdropGradientStop{0.5f, 12.0f};
  spatial.stops[2] = BackdropGradientStop{1.0f, 24.0f};
  spatial.edge_falloff = 1.5f;
  spatial.corner_radii_px = CornerRadii(6.0f);

  const AlphaFadeSpec converted = AlphaFadeSpec::fromBackdropSpatial(spatial, 0.8f);
  EXPECT_EQ(converted.direction, AlphaFadeDirection::Vertical);
  EXPECT_EQ(converted.stop_count, 3u);
  EXPECT_NEAR(converted.stops[0].alpha, 0.0f, 1e-3f);
  EXPECT_NEAR(converted.stops[1].alpha, 0.4f, 1e-3f);
  EXPECT_NEAR(converted.stops[2].alpha, 0.8f, 1e-3f);
  EXPECT_FLOAT_EQ(converted.edge_falloff, 1.5f);
  EXPECT_FLOAT_EQ(converted.radii.top_left, 6.0f);

  Canvas canvas;
  kit::StandardKit::AlphaFadeOverlay overlay(Color(0, 0, 0, 255), converted);
  overlay.bounds(0.0f, 0.0f, 200.0f, 80.0f);
  {
    SCOPED_ZERO_ALLOC_GUARD();
    overlay.draw(canvas);
    drawAlphaFade(canvas, Bounds(0.0f, 0.0f, 100.0f, 100.0f), Color(10, 20, 30, 255),
                  AlphaFadeSpec::radialVignette(0.0f, 0.7f));
    drawAlphaFade(canvas, Bounds(0.0f, 0.0f, 100.0f, 40.0f), Color(255, 255, 255, 255),
                  AlphaFadeSpec::horizontalFade(0.2f, 0.9f));
  }
  EXPECT_FALSE(canvas.hasLiveBackdropCapture());
  EXPECT_FALSE(overlay.usesBackdrop());
}

TEST(AlphaTransitionsTest, AnimatedOpacitySkipsChildWhenZero) {
  DummyContent child;
  kit::StandardKit::AnimatedOpacity anim(&child, 1.0f);
  anim.duration(0.2f);
  anim.bounds(0.0f, 0.0f, 64.0f, 32.0f);
  EXPECT_TRUE(child.isVisible());
  EXPECT_FLOAT_EQ(child.opacity(), 1.0f);

  anim.targetOpacity(0.0f);
  EXPECT_TRUE(anim.isAnimating());
  {
    SCOPED_ZERO_ALLOC_GUARD();
    EXPECT_TRUE(anim.tick(0.1f));
  }
  EXPECT_NEAR(anim.currentOpacity(), 0.5f, 1e-3f);
  EXPECT_TRUE(child.isVisible());

  EXPECT_FALSE(anim.tick(0.2f));
  EXPECT_FLOAT_EQ(anim.currentOpacity(), 0.0f);
  EXPECT_FALSE(child.isVisible());

  anim.snapOpacity(0.75f);
  EXPECT_FLOAT_EQ(anim.currentOpacity(), 0.75f);
  EXPECT_TRUE(child.isVisible());
}

TEST(AlphaTransitionsTest, FadingEdgeSpecAndScrollResolution) {
  static_assert(FadingEdgeSpec::vertical(24.0f).isActive());
  static_assert(FadingEdgeSpec::horizontal(16.0f).isActive());
  static_assert(FadingEdgeSpec::topOnly(12.0f).top == 12.0f);
  static_assert(FadingEdgeSpec::bottomOnly(12.0f).bottom == 12.0f);
  static_assert(FadingEdgeSpec::leftOnly(12.0f).left == 12.0f);
  static_assert(FadingEdgeSpec::rightOnly(12.0f).right == 12.0f);
  static_assert(FadingEdgeSpec::all(8.0f).isActive());
  static_assert(!FadingEdgeSpec{}.isActive());
  static_assert(!FadingEdgeSpec::vertical(24.0f, 0.0f).isActive());

  constexpr FadingEdgeSpec max_e = FadingEdgeSpec::vertical(32.0f, 1.0f);
  constexpr FadingEdgeSpec at_top = resolveScrollFadingEdges(max_e, 0.0f, 0.0f, 0.0f, 200.0f);
  static_assert(at_top.top == 0.0f);
  static_assert(at_top.bottom == 32.0f);

  constexpr FadingEdgeSpec at_mid = resolveScrollFadingEdges(max_e, 0.0f, 0.0f, 16.0f, 200.0f);
  static_assert(at_mid.top == 16.0f);
  static_assert(at_mid.bottom == 32.0f);

  constexpr FadingEdgeSpec at_bot = resolveScrollFadingEdges(max_e, 0.0f, 0.0f, 190.0f, 200.0f);
  static_assert(at_bot.top == 32.0f);
  static_assert(at_bot.bottom == 10.0f);

  constexpr FadingEdgeSpec non_scroll = resolveScrollFadingEdges(max_e, 0.0f, 0.0f, 0.0f, 0.0f);
  static_assert(non_scroll.top == 0.0f);
  static_assert(non_scroll.bottom == 0.0f);

  // Opposing edge clamping when container is smaller than top + bottom.
  DummyContent content;
  kit::StandardKit::FadingEdge fade(FadingEdgeSpec::vertical(40.0f), &content);
  fade.bounds(0.0f, 0.0f, 100.0f, 40.0f);
  const FadingEdgeSpec clamped = fade.effectiveEdges();
  EXPECT_NEAR(clamped.top, 20.0f, 1e-3f);
  EXPECT_NEAR(clamped.bottom, 20.0f, 1e-3f);

  // ScrollableFrame binding ramps dynamically.
  ScrollableFrame scroller;
  scroller.bounds(0.0f, 0.0f, 100.0f, 100.0f);
  scroller.setScrollableHeight(300.0f);
  scroller.setYPosition(0.0f);
  fade.edges(FadingEdgeSpec::vertical(24.0f)).bindScroll(&scroller);
  fade.bounds(0.0f, 0.0f, 100.0f, 100.0f);
  EXPECT_NEAR(fade.effectiveEdges().top, 0.0f, 1e-3f);
  EXPECT_NEAR(fade.effectiveEdges().bottom, 24.0f, 1e-3f);

  // Without an initialized GPU target pool, FadingEdge must still draw child safely without DstOut erase.
  Canvas canvas;
  {
    SCOPED_ZERO_ALLOC_GUARD();
    fade.drawChildren(canvas);
  }
  EXPECT_FALSE(canvas.hasLiveBackdropCapture());
  EXPECT_FALSE(fade.usesBackdrop());
  EXPECT_GT(content.draws, 0);
}
