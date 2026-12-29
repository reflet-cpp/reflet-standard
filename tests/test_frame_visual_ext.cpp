#include <reflet_graphics/canvas/canvas.h>
#include <reflet_graphics/rendering/batching/retained_batch.h>
#include <reflet_kits/foundation/layout/layout.h>
#include <reflet_kits/standard/controls/button.h>
#include <reflet_kits/standard/controls/tab_bar.h>
#include <reflet_kits/standard/controls/toggle.h>
#include <reflet_kits/standard/controls/numeric_input.h>
#include <reflet_kits/standard/controls/range_slider.h>
#include <reflet_kits/standard/controls/slider.h>
#include <reflet_kits/foundation/text/selectable_text.h>
#include <reflet_kits/foundation/text/text_editor.h>
#include <reflet_ui/frame/frame.h>
#include <reflet_ui/frame/spatial_grid.h>

#include <gtest/gtest.h>

#include <array>
#include <cmath>
#include <numbers>

namespace reflet::test {

  static_assert(sizeof(Region) <= 256, "Region size must remain compact (intrusive links + 8 dirty rects)");
  static_assert(sizeof(Frame) <= 192, "Frame size must remain lean (<= 192 bytes) with lazy child/capture/region");
  static_assert(sizeof(Canvas) <= 512, "Canvas size must remain <= 512 bytes");
  static_assert(sizeof(AnchorLayout) <= 2048, "AnchorLayout size must remain <= 2048 bytes");

  namespace {
    struct DerivedTestFrame : public Frame {
      int draw_calls{0};
      void draw(Canvas& canvas) override {
        ++draw_calls;
        canvas.color(Color(255, 0, 0, 255)).rect(bounds_);
      }
    };
  }  // namespace

  TEST(FrameVisualExtTest, LazyAllocationAndFluentChaining) {
    DerivedTestFrame f;
    EXPECT_FALSE(f.hasVisualExt());
    EXPECT_EQ(f.renderMode(), FrameRenderMode::Immediate);
    EXPECT_FLOAT_EQ(f.opacity(), 1.0f);

    f.bounds(100.0f, 100.0f, 200.0f, 100.0f)
        .perspective(600.0f)
        .rotateY(0.3f)
        .opacity(0.75f)
        .cornerClip(12.0f)
        .colorGrading(1.2f, 1.1f, 0.2f, 0.3f)
        .retained(true);

    EXPECT_TRUE(f.hasVisualExt());
    EXPECT_FLOAT_EQ(f.opacity(), 0.75f);
    EXPECT_EQ(f.renderMode(), FrameRenderMode::RetainedVector);
    EXPECT_FLOAT_EQ(f.visualExt()->transform.perspective, 600.0f);
    EXPECT_FLOAT_EQ(f.visualExt()->transform.ry, 0.3f);
    EXPECT_FLOAT_EQ(f.visualExt()->corner_radii.top_left, 12.0f);
    EXPECT_FLOAT_EQ(f.visualExt()->saturation, 1.2f);
  }

  TEST(FrameVisualExtTest, TransformAwareHitTestAndScreenToLocal) {
    Frame f;
    f.bounds(100.0f, 100.0f, 200.0f, 100.0f).translate(50.0f, 25.0f, 0.0f);

    // Center shifted from (200, 150) to (250, 175).
    EXPECT_TRUE(f.hitTest(Point(250.0f, 175.0f)));
    EXPECT_TRUE(f.consumesTouchAt(Point(250.0f, 175.0f)));
    EXPECT_FALSE(f.hitTest(Point(110.0f, 110.0f)));

    const Point local = f.screenToLocal(Point(250.0f, 175.0f));
    EXPECT_NEAR(local.x, 200.0f, 1e-3f);
    EXPECT_NEAR(local.y, 150.0f, 1e-3f);
  }

  TEST(FrameVisualExtTest, PerspectiveHitTestMatchesProjectedBounds) {
    Frame f;
    f.bounds(100.0f, 100.0f, 200.0f, 100.0f).perspective(500.0f).rotateY(0.45f).rotateX(-0.2f);

    Point projected_center{};
    ASSERT_TRUE(projectPoint(f.bounds(), f.visualExt()->transform, Point(200.0f, 150.0f), projected_center));
    EXPECT_TRUE(f.hitTest(projected_center));

    const Bounds vb = f.visualBounds();
    EXPECT_GT(vb.width, 0.0f);
    EXPECT_GT(vb.height, 0.0f);
  }

  TEST(FrameVisualExtTest, OverflowChildDamagePropagatesToParent) {
    Frame parent;
    parent.bounds(0.0f, 0.0f, 400.0f, 400.0f);
    std::array<Frame, 68> children{};
    for (auto& c : children) {
      c.bounds(0.0f, 0.0f, 10.0f, 10.0f);
      parent.addChild(&c);
    }
    parent.clearDamage();
    EXPECT_FALSE(parent.hasDamage());

    children[66].redraw();
    EXPECT_TRUE(parent.hasDamage());
  }

  TEST(FrameVisualExtTest, RetainedCaptureSuppressesLiveFlushOnClips) {
    Canvas canvas;
    RetainedBatch batch;
    ASSERT_TRUE(batch.initialize(64u, 64u, nullptr));

    ASSERT_TRUE(canvas.beginRetainedCapture(batch));
    EXPECT_TRUE(canvas.isCapturingRetained());

    canvas.pushClip(Bounds(0.0f, 0.0f, 200.0f, 200.0f));
    canvas.color(Color(10, 132, 255, 255)).rect(Bounds(10.0f, 10.0f, 50.0f, 30.0f));
    canvas.popClip();

    ASSERT_TRUE(canvas.endRetainedCapture());
    EXPECT_FALSE(canvas.isCapturingRetained());
    EXPECT_EQ(batch.shapeCount(), 1u);
  }

  TEST(FrameVisualExtTest, PureTranslationPreservesRetainedBatchWithoutRedraw) {
    Canvas canvas;
    DerivedTestFrame f;
    f.bounds(10.0f, 10.0f, 100.0f, 100.0f).retained(true);

    f.renderNode(canvas);
    EXPECT_EQ(f.draw_calls, 1);

    // Pure (x, y) translation with unchanged (width, height) must not redraw.
    f.bounds(50.0f, 80.0f, 100.0f, 100.0f);
    f.renderNode(canvas);
    EXPECT_EQ(f.draw_calls, 1);

    // Explicit redraw() must force re-capture.
    f.redraw();
    f.renderNode(canvas);
    EXPECT_EQ(f.draw_calls, 2);
  }

  TEST(FrameVisualExtTest, AutoRenderModePromotesStaticSubtreeToRetained) {
    Canvas canvas;
    DerivedTestFrame f;
    f.bounds(10.0f, 10.0f, 100.0f, 100.0f).autoRenderMode(true);
    EXPECT_EQ(f.renderMode(), FrameRenderMode::Auto);

    // Initial frames draw in Immediate mode until clean_frames >= 3.
    f.renderNode(canvas);
    EXPECT_EQ(f.draw_calls, 1);
    f.renderNode(canvas);
    EXPECT_EQ(f.draw_calls, 2);
    f.renderNode(canvas);
    EXPECT_EQ(f.draw_calls, 3);

    // On the 4th clean frame, Auto promotes to RetainedVector and captures once.
    f.renderNode(canvas);
    EXPECT_EQ(f.draw_calls, 4);

    // Subsequent clean frames and pure translations reuse the retained batch without redrawing.
    f.renderNode(canvas);
    EXPECT_EQ(f.draw_calls, 4);

    f.bounds(60.0f, 90.0f, 100.0f, 100.0f);
    f.renderNode(canvas);
    EXPECT_EQ(f.draw_calls, 4);
  }

  TEST(FrameVisualExtTest, AutoModeIsolatesAnimatingChildFromStaticSiblings) {
    Canvas canvas;
    DerivedTestFrame panel;
    DerivedTestFrame btn_hover;
    DerivedTestFrame btn_static;

    panel.bounds(0.0f, 0.0f, 300.0f, 200.0f).autoRenderMode(true);
    btn_hover.bounds(10.0f, 10.0f, 100.0f, 40.0f);
    btn_static.bounds(10.0f, 60.0f, 100.0f, 40.0f);
    panel.addChildren(btn_hover, btn_static);

    // Purely static panel settles into RetainedVector without allocating ext on children.
    for (int i = 0; i < 4; ++i) {
      panel.renderNode(canvas);
    }
    EXPECT_FALSE(btn_hover.hasVisualExt());
    EXPECT_FALSE(btn_static.hasVisualExt());

    // Hover animation starts on btn_hover: panel isolates children into Auto mode.
    btn_hover.redraw();
    ASSERT_FALSE(panel.visualExt()->content_dirty);
    ASSERT_TRUE(panel.visualExt()->child_dirty);
    panel.renderNode(canvas);
    EXPECT_TRUE(btn_hover.hasVisualExt());
    EXPECT_TRUE(btn_static.hasVisualExt());

    // Continue animating btn_hover for 4 more frames: btn_static settles into RetainedVector
    // and stops redrawing, while btn_hover continues redrawing each frame.
    for (int i = 0; i < 3; ++i) {
      btn_hover.redraw();
      panel.renderNode(canvas);
    }
    const int static_calls_after_settle = btn_static.draw_calls;
    const int hover_calls_before = btn_hover.draw_calls;

    btn_hover.redraw();
    panel.renderNode(canvas);
    btn_hover.redraw();
    panel.renderNode(canvas);

    EXPECT_EQ(btn_static.draw_calls, static_calls_after_settle);
    EXPECT_EQ(btn_hover.draw_calls, hover_calls_before + 2);
  }

  TEST(FrameVisualExtTest, AccessibleRoleAndLazyLabelMetadata) {
    static_assert(accessibleRoleName(AccessibleRole::None) == "None");
    static_assert(accessibleRoleName(AccessibleRole::Button) == "Button");
    static_assert(accessibleRoleName(AccessibleRole::Toggle) == "Toggle");
    static_assert(accessibleRoleName(AccessibleRole::Slider) == "Slider");
    static_assert(accessibleRoleName(AccessibleRole::TextInput) == "TextInput");
    static_assert(accessibleRoleName(AccessibleRole::Container) == "Container");
    static_assert(accessibleRoleName(AccessibleRole::Label) == "Label");
    static_assert(accessibleRoleName(AccessibleRole::Tab) == "Tab");
    static_assert(accessibleRoleName(AccessibleRole::ListItem) == "ListItem");

    DerivedTestFrame f;
    EXPECT_EQ(f.accessibleRole(), AccessibleRole::None);
    EXPECT_TRUE(f.accessibleLabel().empty());
    EXPECT_FALSE(f.hasVisualExt());

    // Setting role and empty label must not allocate FrameVisualExt.
    f.accessibleRole(AccessibleRole::Container).accessibleLabel("");
    EXPECT_EQ(f.accessibleRole(), AccessibleRole::Container);
    EXPECT_TRUE(f.accessibleLabel().empty());
    EXPECT_FALSE(f.hasVisualExt());

    // Setting a non-empty label lazily allocates FrameVisualExt and preserves fluent chaining.
    f.bounds(10.0f, 20.0f, 120.0f, 40.0f).accessibleRole(AccessibleRole::ListItem).accessibleLabel("Inbox Item");
    EXPECT_TRUE(f.hasVisualExt());
    EXPECT_EQ(f.accessibleRole(), AccessibleRole::ListItem);
    EXPECT_EQ(f.accessibleLabel(), "Inbox Item");

    f.accessibleLabel("Archive Item");
    EXPECT_EQ(f.accessibleLabel(), "Archive Item");

    f.accessibleLabel("");
    EXPECT_TRUE(f.accessibleLabel().empty());
  }

  TEST(FrameVisualExtTest, KeyWidgetsExposeDefaultAccessibleRolesWithoutVisualExt) {
    Button btn("Apply");
    Toggle tgl(true);
    Slider sld(0.25f);
    TextEditor edt;
    SelectableText lbl("Status");
    TabBar tabs;
    RangeSlider r_sld;
    NumericInput num;

    EXPECT_EQ(btn.accessibleRole(), AccessibleRole::Button);
    EXPECT_EQ(tgl.accessibleRole(), AccessibleRole::Toggle);
    EXPECT_EQ(sld.accessibleRole(), AccessibleRole::Slider);
    EXPECT_EQ(edt.accessibleRole(), AccessibleRole::TextInput);
    EXPECT_EQ(lbl.accessibleRole(), AccessibleRole::Label);
    EXPECT_EQ(tabs.accessibleRole(), AccessibleRole::Tab);
    EXPECT_EQ(r_sld.accessibleRole(), AccessibleRole::Slider);
    EXPECT_EQ(num.accessibleRole(), AccessibleRole::TextInput);

    EXPECT_FALSE(btn.hasVisualExt());
    EXPECT_FALSE(tgl.hasVisualExt());
    EXPECT_FALSE(sld.hasVisualExt());
    EXPECT_FALSE(edt.hasVisualExt());

    btn.accessibleRole(AccessibleRole::Tab).accessibleLabel("Details");
    EXPECT_EQ(btn.accessibleRole(), AccessibleRole::Tab);
    EXPECT_EQ(btn.accessibleLabel(), "Details");
  }

  TEST(FrameVisualExtTest, RegionCoalescesMultiRectDamageWithoutFullScreenBlowup) {
    Region region;
    region.setBounds(0, 0, 1920, 1080);
    region.clearDamage();
    EXPECT_FALSE(region.hasDamage());
    EXPECT_EQ(region.dirtyRectCount(), 0u);

    // Opposite-corner damage stays disjoint instead of inflating to 100% screen area.
    region.invalidateRect(IBounds(10, 10, 40, 20));
    region.invalidateRect(IBounds(1850, 1040, 50, 30));
    EXPECT_EQ(region.dirtyRectCount(), 2u);
    EXPECT_EQ(region.dirtyRect().x, 10);
    EXPECT_EQ(region.dirtyRect().y, 10);
    EXPECT_EQ(region.dirtyRect().width, 1890);
    EXPECT_EQ(region.dirtyRect().height, 1060);

    // Contained and zero-waste edge-adjacent rects merge cleanly without consuming extra slots.
    region.invalidateRect(IBounds(15, 12, 10, 8));
    region.invalidateRect(IBounds(50, 10, 20, 20));
    EXPECT_EQ(region.dirtyRectCount(), 2u);

    // Empty/degenerate rects are ignored.
    region.invalidateRect(IBounds(100, 100, 0, 20));
    region.invalidateRect(IBounds(100, 100, 20, 0));
    EXPECT_EQ(region.dirtyRectCount(), 2u);

    // Pushing > kMaxDirtyRects disjoint rects coalesces via least-enlargement without overflowing.
    for (int i = 0; i < 10; ++i) {
      region.invalidateRect(IBounds(200 + i * 80, 300 + (i % 2) * 100, 16, 16));
    }
    EXPECT_LE(region.dirtyRectCount(), Region::kMaxDirtyRects);
    EXPECT_EQ(region.dirtyRects().size(), region.dirtyRectCount());
  }

  TEST(FrameVisualExtTest, RegionSupportsMoreThan64ChildrenIntrusively) {
    Region parent;
    parent.setBounds(0, 0, 1000, 1000);
    std::array<Region, 80> children{};
    for (std::size_t i = 0; i < children.size(); ++i) {
      children[i].setBounds(static_cast<int>(i * 10), 20, 8, 8);
      parent.addRegion(&children[i]);
    }
    parent.clearDamage();
    ASSERT_FALSE(parent.hasDamage());

    children[79].invalidateRect(IBounds(1, 2, 4, 4));
    EXPECT_TRUE(parent.hasDamage());
    ASSERT_EQ(parent.dirtyRectCount(), 1u);
    EXPECT_EQ(parent.dirtyRect().x, 791);
    EXPECT_EQ(parent.dirtyRect().y, 22);
    EXPECT_EQ(parent.dirtyRect().width, 4);
    EXPECT_EQ(parent.dirtyRect().height, 4);

    // Removing the last-added child (head of intrusive list) and middle child stays sound.
    parent.removeRegion(&children[79]);
    parent.removeRegion(&children[40]);
    EXPECT_EQ(children[79].parent(), nullptr);
    EXPECT_EQ(children[40].parent(), nullptr);
    parent.clearDamage();
    children[79].invalidate();
    EXPECT_FALSE(parent.hasDamage());
  }

  TEST(FrameVisualExtTest, OptionalRefHelpersAndVisualBleedExpansion) {
    Frame parent;
    Frame child;
    parent.bounds(0.0f, 0.0f, 400.0f, 300.0f);
    child.bounds(50.0f, 60.0f, 100.0f, 40.0f).visualBleed(12.0f);
    parent.addChild(&child);

    ASSERT_TRUE(child.parentOpt().has_value());
    EXPECT_EQ(&(*child.parentOpt()), &parent);
    ASSERT_TRUE(parent.childAtOpt(0).has_value());
    EXPECT_EQ(&(*parent.childAtOpt(0)), &child);
    EXPECT_FALSE(parent.childAtOpt(1).has_value());
    EXPECT_FALSE(parent.mouseCaptureOpt().has_value());
    EXPECT_FALSE(parent.hoveredChildOpt().has_value());

    const Bounds vb = child.visualBounds();
    EXPECT_FLOAT_EQ(vb.x, 38.0f);
    EXPECT_FLOAT_EQ(vb.y, 48.0f);
    EXPECT_FLOAT_EQ(vb.width, 124.0f);
    EXPECT_FLOAT_EQ(vb.height, 64.0f);
  }

  TEST(FrameVisualExtTest, MortonSpatialGridEncodeDecodeHitTestAndQuery) {
    constexpr uint32_t c = mortonEncode2D(5u, 11u);
    static_assert(c == (spreadBits16(5u) | (spreadBits16(11u) << 1u)));
    uint16_t dx = 0u;
    uint16_t dy = 0u;
    mortonDecode2D(c, dx, dy);
    EXPECT_EQ(dx, 5u);
    EXPECT_EQ(dy, 11u);

    MortonSpatialGrid<16, 128, 512> grid;
    grid.reset(Bounds(0.0f, 0.0f, 1600.0f, 1600.0f));
    int tag_low = 1;
    int tag_high = 2;
    int tag_far = 3;
    int tag_huge = 4;

    EXPECT_TRUE(grid.insert(Bounds(100.0f, 100.0f, 120.0f, 80.0f), &tag_low, 1));
    EXPECT_TRUE(grid.insert(Bounds(140.0f, 120.0f, 100.0f, 100.0f), &tag_high, 5));
    EXPECT_TRUE(grid.insert(Bounds(1200.0f, 1100.0f, 64.0f, 64.0f), &tag_far, 0));
    EXPECT_TRUE(grid.insert(Bounds(0.0f, 0.0f, 1500.0f, 1500.0f), &tag_huge, -10));

    EXPECT_EQ(grid.hitTest(Point(150.0f, 130.0f)), &tag_high);
    EXPECT_EQ(grid.hitTest(Point(110.0f, 110.0f)), &tag_low);
    EXPECT_EQ(grid.hitTest(Point(1210.0f, 1110.0f)), &tag_far);
    EXPECT_EQ(grid.hitTest(Point(900.0f, 900.0f)), &tag_huge);
    EXPECT_EQ(grid.hitTest(Point(1550.0f, 1550.0f)), nullptr);
    EXPECT_EQ(grid.overflowCount(), 1u);

    std::size_t hits = 0u;
    grid.queryRect(Bounds(90.0f, 90.0f, 160.0f, 140.0f), [&hits](void* /*data*/, const Bounds& /*b*/) { ++hits; });
    EXPECT_EQ(hits, 3u);
  }

  TEST(FrameVisualExtTest, AutoModeRedrawDoesNotSnapBackToStaleRetainedBatch) {
    struct MutableRectFrame final : public Frame {
      Color fill{255, 0, 0, 255};
      int draw_calls{0};
      void draw(Canvas& canvas) override {
        ++draw_calls;
        canvas.color(fill).rect(bounds_);
      }
    };

    Canvas canvas;
    MutableRectFrame f;
    f.bounds(10.0f, 10.0f, 100.0f, 40.0f).autoRenderMode(true);

    // Promote to RetainedVector with initial red color.
    for (int i = 0; i < 4; ++i) {
      f.renderNode(canvas);
    }
    ASSERT_TRUE(f.visualExt()->retained_batch.isUploaded());
    ASSERT_EQ(f.visualExt()->retained_batch.shapeCount(), 1u);
    EXPECT_EQ(f.visualExt()->retained_batch.cpuShapes()[0].fill_color, Color(255, 0, 0, 255).value);

    // Mutate state and redraw, then settle past 3 clean frames so Auto re-promotes.
    f.fill = Color(0, 255, 0, 255);
    f.redraw();
    for (int i = 0; i < 6; ++i) {
      f.renderNode(canvas);
    }
    ASSERT_TRUE(f.visualExt()->retained_batch.isUploaded());
    ASSERT_EQ(f.visualExt()->retained_batch.shapeCount(), 1u);
    EXPECT_EQ(f.visualExt()->retained_batch.cpuShapes()[0].fill_color, Color(0, 255, 0, 255).value);
  }

  TEST(FrameVisualExtTest, HidingChildMarksParentDirtyAndNestedRetainedDoesNotCorruptCapture) {
    struct RectFrame final : public Frame {
      Color fill{10, 132, 255, 255};
      void draw(Canvas& canvas) override {
        canvas.color(fill).rect(bounds_);
      }
    };

    Canvas canvas;
    Frame parent;
    RectFrame child_a;
    RectFrame child_b;
    parent.bounds(0.0f, 0.0f, 200.0f, 200.0f).autoRenderMode(true);
    child_a.bounds(10.0f, 10.0f, 60.0f, 30.0f).retained(true);
    child_b.bounds(10.0f, 60.0f, 60.0f, 30.0f);
    parent.addChildren(child_a, child_b);

    // Render until child_a has an uploaded RetainedBatch and parent captures cleanly.
    for (int i = 0; i < 5; ++i) {
      parent.renderNode(canvas);
    }
    EXPECT_TRUE(child_a.visualExt()->retained_batch.isUploaded());
    EXPECT_TRUE(parent.visualExt()->retained_batch.isUploaded());
    EXPECT_EQ(parent.visualExt()->retained_batch.shapeCount(), 2u);

    // Hiding child_b must mark parent dirty so the cached batch drops child_b cleanly.
    child_b.visible(false);
    EXPECT_TRUE(parent.visualExt()->child_dirty);
    for (int i = 0; i < 5; ++i) {
      parent.renderNode(canvas);
    }
    EXPECT_EQ(parent.visualExt()->retained_batch.shapeCount(), 1u);
  }

  TEST(FrameVisualExtTest, TextFmtDynamicContentDoesNotFreezeInAutoMode) {
    struct DynamicFmtFrame final : public Frame {
      int fps{60};
      int draws{0};
      Font font{};
      void draw(Canvas& canvas) override {
        ++draws;
        canvas.textFmt<"FPS: {}">(font, bounds_, fps);
      }
    };

    Canvas canvas;
    DynamicFmtFrame f;
    f.bounds(0.0f, 0.0f, 180.0f, 32.0f).autoRenderMode(true);

    // Render past Auto's 3-frame promotion AND 8-frame CachedSurface thresholds.
    for (int i = 0; i < 12; ++i) {
      f.renderNode(canvas);
    }
    EXPECT_TRUE(f.visualExt()->retained_vector_unsupported);
    EXPECT_TRUE(f.visualExt()->dynamic_content);
    EXPECT_EQ(f.draws, 13);  // 3 Immediate + 1 Auto capture attempt (detects dynamic textFmt) + 9 Immediate fallback.
  }

}  // namespace reflet::test
