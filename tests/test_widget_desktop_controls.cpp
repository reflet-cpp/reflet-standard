#include <reflet_tests/internal/test_framework.h>

#include <gtest/gtest.h>

#include <reflet_graphics/canvas/canvas.h>
#include <reflet_graphics/color/theme.h>
#include <reflet_kits/standard/containers/splitter.h>
#include <reflet_kits/standard/controls/numeric_input.h>
#include <reflet_kits/standard/controls/progress_bar.h>
#include <reflet_kits/standard/controls/tab_bar.h>
#include <reflet_ui/input/events.h>

#include <cstddef>
#include <string_view>

using namespace reflet;

TEST(TabBarTest, AddRemoveOverflowAndClear) {
  TabBar tabs;
#if REFLET_HAS_DEBUG_METADATA
  EXPECT_EQ(tabs.debugTypeName(), "TabBar");
#else
  EXPECT_TRUE(tabs.debugTypeName().empty());
#endif
  EXPECT_TRUE(tabs.isFocusable());

  for (std::size_t i = 0; i < 20; ++i) {
    tabs.addTab("Tab", (i % 2 == 0), static_cast<uint32_t>(100 + i));
  }
  EXPECT_EQ(tabs.tabCount(), 20u);
  EXPECT_EQ(tabs.activeTab(), 0u);
  EXPECT_EQ(tabs.tabAt(17).id, 117u);
  EXPECT_FALSE(tabs.tabAt(17).closable);

  tabs.setActiveTab(18);
  EXPECT_EQ(tabs.activeTab(), 18u);

  // Removing an earlier inline tab shifts activeTab down and promotes from overflow.
  tabs.removeTab(2);
  EXPECT_EQ(tabs.tabCount(), 19u);
  EXPECT_EQ(tabs.activeTab(), 17u);
  EXPECT_EQ(tabs.tabAt(16).id, 117u);

  // Removing an overflow tab keeps remaining items intact.
  tabs.removeTab(17);
  EXPECT_EQ(tabs.tabCount(), 18u);
  EXPECT_EQ(tabs.activeTab(), 17u);
  EXPECT_EQ(tabs.tabAt(17).id, 119u);

  tabs.clearTabs();
  EXPECT_EQ(tabs.tabCount(), 0u);
  EXPECT_EQ(tabs.activeTab(), 0u);
}

TEST(TabBarTest, SelectionCloseCallbackScrollAndKeyboardNavigation) {
  TabBar tabs;
  tabs.bounds(0.0f, 0.0f, 220.0f, 34.0f);
  tabs.setTabMinWidth(90.0f);
  tabs.addTab("Overview", false, 1);
  tabs.addTab("Details", true, 2);
  tabs.addTab("Disabled", false, 3);
  tabs.addTab("Logs", true, 4);
  tabs.setTabEnabled(2, false);

  std::size_t changed_count = 0;
  std::size_t last_changed = 999;
  tabs.setOnTabChanged([&](std::size_t idx) {
    ++changed_count;
    last_changed = idx;
  });

  std::size_t closed_count = 0;
  std::size_t last_closed = 999;
  tabs.setOnTabClose([&](std::size_t idx) {
    ++closed_count;
    last_closed = idx;
  });

  // Click second tab label area (x ~ 110) -> selects tab 1
  MouseEvent click_tab1{};
  click_tab1.type = MouseEventType::Down;
  click_tab1.position = {115.0f, 17.0f};
  tabs.onEvent(click_tab1);
  EXPECT_TRUE(click_tab1.consumed);
  EXPECT_EQ(tabs.activeTab(), 1u);
  EXPECT_EQ(changed_count, 1u);
  EXPECT_EQ(last_changed, 1u);

  // Click close 'x' on tab 1 (tab 0 width ~ 90, gap 2, tab 1 starts ~ 92, width ~ 90 -> right ~ 182, 'x' near 169)
  MouseEvent click_close{};
  click_close.type = MouseEventType::Down;
  click_close.position = {169.0f, 17.0f};
  tabs.onEvent(click_close);
  EXPECT_TRUE(click_close.consumed);
  EXPECT_EQ(closed_count, 1u);
  EXPECT_EQ(last_closed, 1u);

  // Keyboard navigation skips disabled tab 2 -> jumps from 1 to 3
  tabs.setFocused(true);
  KeyEvent right_key{};
  right_key.type = KeyEventType::Down;
  right_key.key = Key::Right;
  tabs.onEvent(right_key);
  EXPECT_TRUE(right_key.consumed);
  EXPECT_EQ(tabs.activeTab(), 3u);
  EXPECT_EQ(last_changed, 3u);

  // Left skips disabled tab 2 -> back to 1
  KeyEvent left_key{};
  left_key.type = KeyEventType::Down;
  left_key.key = Key::Left;
  tabs.onEvent(left_key);
  EXPECT_TRUE(left_key.consumed);
  EXPECT_EQ(tabs.activeTab(), 1u);

  // Mouse wheel scrolls horizontally when total width > 220
  tabs.setScrollOffset(0.0f);
  MouseEvent wheel{};
  wheel.type = MouseEventType::Wheel;
  wheel.position = {100.0f, 17.0f};
  wheel.wheel_delta = -1.0f;
  tabs.onEvent(wheel);
  EXPECT_TRUE(wheel.consumed);
  EXPECT_GT(tabs.scrollOffset(), 0.0f);

  Canvas canvas;
  {
    SCOPED_ZERO_ALLOC_GUARD();
    tabs.draw(canvas);
  }

  // Unclipped tab bar produces non-zero GPU instances with zero heap allocations
  TabBar unclipped_tabs;
  unclipped_tabs.bounds(0.0f, 0.0f, 360.0f, 34.0f);
  unclipped_tabs.addTab("One").addTab("Two", true);
  Canvas unclipped_canvas;
  {
    SCOPED_ZERO_ALLOC_GUARD();
    unclipped_tabs.draw(unclipped_canvas);
  }
  EXPECT_GT(unclipped_canvas.instanceCount(), 0u);
}

TEST(SplitterTest, HorizontalAndVerticalLayoutClampingAndDrag) {
  Frame left_pane;
  Frame right_pane;
  Splitter splitter;
#if REFLET_HAS_DEBUG_METADATA
  EXPECT_EQ(splitter.debugTypeName(), "Splitter");
#else
  EXPECT_TRUE(splitter.debugTypeName().empty());
#endif

  splitter.setOrientation(SplitOrientation::Horizontal)
      .setSashThickness(10.0f)
      .setMinPaneSizes(50.0f, 50.0f)
      .setDefaultRatio(0.5f)
      .setPanes(&left_pane, &right_pane);
  splitter.bounds(0.0f, 0.0f, 210.0f, 100.0f);  // avail = 200

  EXPECT_EQ(splitter.firstPane(), &left_pane);
  EXPECT_EQ(splitter.secondPane(), &right_pane);
  EXPECT_FLOAT_EQ(left_pane.width(), 100.0f);
  EXPECT_FLOAT_EQ(right_pane.x(), 110.0f);
  EXPECT_FLOAT_EQ(right_pane.width(), 100.0f);
  EXPECT_EQ(splitter.sashBounds(), Bounds(100.0f, 0.0f, 10.0f, 100.0f));
  EXPECT_EQ(splitter.cursorAt({105.0f, 50.0f}), CursorStyle::ResizeH);

  // Min clamping: 50 / 200 = 0.25 .. 0.75
  splitter.setSplitRatio(0.05f);
  EXPECT_NEAR(splitter.splitRatio(), 0.25f, 0.001f);
  EXPECT_NEAR(left_pane.width(), 50.0f, 0.05f);

  splitter.setSplitRatio(0.95f);
  EXPECT_NEAR(splitter.splitRatio(), 0.75f, 0.001f);
  EXPECT_NEAR(right_pane.width(), 50.0f, 0.05f);

  // Drag sash from center (x = 155) to x = 85 -> ratio = (85 - 5) / 200 = 0.4
  float reported_ratio = -1.0f;
  std::size_t change_calls = 0;
  splitter.setOnRatioChanged([&](float r) {
    reported_ratio = r;
    ++change_calls;
  });

  splitter.onEvent(MouseEvent{MouseEventType::Down, {155.0f, 50.0f}});
  splitter.onEvent(MouseEvent{MouseEventType::Move, {85.0f, 50.0f}});
  splitter.onEvent(MouseEvent{MouseEventType::Up, {85.0f, 50.0f}});

  EXPECT_EQ(change_calls, 1u);
  EXPECT_NEAR(splitter.splitRatio(), 0.4f, 0.001f);
  EXPECT_NEAR(reported_ratio, 0.4f, 0.001f);
  EXPECT_NEAR(left_pane.width(), 80.0f, 0.1f);
  EXPECT_NEAR(right_pane.width(), 120.0f, 0.1f);

  // Reset to default
  splitter.resetToDefault();
  EXPECT_NEAR(splitter.splitRatio(), 0.5f, 0.001f);

  // Switch to Vertical
  splitter.setOrientation(SplitOrientation::Vertical);
  splitter.bounds(0.0f, 0.0f, 100.0f, 210.0f);  // avail = 200
  EXPECT_FLOAT_EQ(left_pane.height(), 100.0f);
  EXPECT_FLOAT_EQ(right_pane.y(), 110.0f);
  EXPECT_FLOAT_EQ(right_pane.height(), 100.0f);
  EXPECT_EQ(splitter.cursorAt({50.0f, 105.0f}), CursorStyle::ResizeV);

  Canvas canvas;
  {
    SCOPED_ZERO_ALLOC_GUARD();
    splitter.draw(canvas);
  }
  EXPECT_GT(canvas.instanceCount(), 0u);
}

TEST(NumericInputTest, ClampingButtonsScrubDragInlineTypingAndZeroAllocDraw) {
  NumericInput num;
#if REFLET_HAS_DEBUG_METADATA
  EXPECT_EQ(num.debugTypeName(), "NumericInput");
#else
  EXPECT_TRUE(num.debugTypeName().empty());
#endif
  num.bounds(0.0f, 0.0f, 160.0f, 30.0f);
  num.setRange(-50.0, 100.0)
      .setStep(5.0)
      .setDragSensitivity(0.5)
      .setPrecision(1)
      .setPrefix("$")
      .setSuffix("px")
      .setValue(200.0);

  EXPECT_DOUBLE_EQ(num.value(), 100.0);
  num.setValue(-200.0);
  EXPECT_DOUBLE_EQ(num.value(), -50.0);
  num.setValue(10.0);

  double last_val = 0.0;
  std::size_t cb_count = 0;
  num.setOnValueChanged([&](double v) {
    last_val = v;
    ++cb_count;
  });

  // Click '+' button
  const Bounds plus_b = num.plusButtonBounds();
  const Point plus_pt = plus_b.center();
  num.onEvent(MouseEvent{MouseEventType::Down, plus_pt});
  num.onEvent(MouseEvent{MouseEventType::Up, plus_pt});
  EXPECT_DOUBLE_EQ(num.value(), 15.0);
  EXPECT_DOUBLE_EQ(last_val, 15.0);
  EXPECT_EQ(cb_count, 1u);

  // Click '-' button
  const Point minus_pt = num.minusButtonBounds().center();
  num.onEvent(MouseEvent{MouseEventType::Down, minus_pt});
  num.onEvent(MouseEvent{MouseEventType::Up, minus_pt});
  EXPECT_DOUBLE_EQ(num.value(), 10.0);
  EXPECT_EQ(cb_count, 2u);

  // Horizontal scrub drag (+40px * 0.5 = +20.0 -> 30.0) without entering edit mode
  const Point center_pt = num.centerBounds().center();
  num.onEvent(MouseEvent{MouseEventType::Down, center_pt});
  num.onEvent(MouseEvent{MouseEventType::Move, {center_pt.x + 40.0f, center_pt.y}});
  num.onEvent(MouseEvent{MouseEventType::Up, {center_pt.x + 40.0f, center_pt.y}});
  EXPECT_FALSE(num.isEditing());
  EXPECT_DOUBLE_EQ(num.value(), 30.0);

  // Single click without drag enters edit mode
  num.onEvent(MouseEvent{MouseEventType::Down, center_pt});
  num.onEvent(MouseEvent{MouseEventType::Up, center_pt});
  EXPECT_TRUE(num.isEditing());

  // Type "42.5" and Enter -> commits 42.5
  auto sendText = [&](char ch) {
    KeyEvent ev{};
    ev.type = KeyEventType::TextInput;
    ev.unicode_char = ch;
    num.onEvent(ev);
  };
  sendText('4');
  sendText('2');
  sendText('.');
  sendText('5');
  EXPECT_EQ(num.editText(), "42.5");

  KeyEvent enter{};
  enter.type = KeyEventType::Down;
  enter.key = Key::Enter;
  num.onEvent(enter);
  EXPECT_FALSE(num.isEditing());
  EXPECT_DOUBLE_EQ(num.value(), 42.5);

  // Re-enter edit mode, type "99", then Escape -> cancels back to 42.5
  num.onEvent(MouseEvent{MouseEventType::Down, center_pt});
  num.onEvent(MouseEvent{MouseEventType::Up, center_pt});
  EXPECT_TRUE(num.isEditing());
  sendText('9');
  sendText('9');
  KeyEvent esc{};
  esc.type = KeyEventType::Down;
  esc.key = Key::Escape;
  num.onEvent(esc);
  EXPECT_FALSE(num.isEditing());
  EXPECT_DOUBLE_EQ(num.value(), 42.5);

  // Up/Down arrow keys step value
  KeyEvent up_key{};
  up_key.type = KeyEventType::Down;
  up_key.key = Key::Up;
  num.onEvent(up_key);
  EXPECT_DOUBLE_EQ(num.value(), 47.5);

  Canvas canvas;
  {
    SCOPED_ZERO_ALLOC_GUARD();
    num.draw(canvas);
  }
  EXPECT_GT(canvas.instanceCount(), 0u);
}

TEST(ProgressBarTest, ClampingSegmentedContinuousIndeterminateAndZeroAllocDraw) {
  ProgressBar pb;
#if REFLET_HAS_DEBUG_METADATA
  EXPECT_EQ(pb.debugTypeName(), "ProgressBar");
#else
  EXPECT_TRUE(pb.debugTypeName().empty());
#endif
  pb.bounds(0.0f, 0.0f, 220.0f, 28.0f);

  pb.setValue(-0.5f);
  EXPECT_FLOAT_EQ(pb.value(), 0.0f);
  pb.setValue(1.8f);
  EXPECT_FLOAT_EQ(pb.value(), 1.0f);
  pb.setValue(0.65f);
  EXPECT_FLOAT_EQ(pb.value(), 0.65f);

  pb.setShowPercentage(true).setLabel("Downloading");

  Canvas continuous_canvas;
  {
    SCOPED_ZERO_ALLOC_GUARD();
    pb.draw(continuous_canvas);
  }
  EXPECT_GT(continuous_canvas.instanceCount(), 0u);

  // Segmented bar
  pb.setSegmentCount(5);
  EXPECT_EQ(pb.segmentCount(), 5u);
  Canvas segmented_canvas;
  {
    SCOPED_ZERO_ALLOC_GUARD();
    pb.draw(segmented_canvas);
  }
  EXPECT_GE(segmented_canvas.instanceCount(), 5u);

  // Indeterminate mode + tick(dt) in both continuous and segmented modes
  pb.setSegmentCount(0);
  pb.setIndeterminate(true);
  EXPECT_TRUE(pb.isIndeterminate());
  const float p0 = pb.indeterminatePhase();
  EXPECT_TRUE(pb.tick(0.25f));
  const float p1 = pb.indeterminatePhase();
  EXPECT_GT(p1, p0);

  Canvas indet_continuous_canvas;
  {
    SCOPED_ZERO_ALLOC_GUARD();
    pb.draw(indet_continuous_canvas);
  }
  EXPECT_GT(indet_continuous_canvas.instanceCount(), 0u);

  pb.setSegmentCount(5);
  Canvas indet_segmented_canvas;
  {
    SCOPED_ZERO_ALLOC_GUARD();
    pb.draw(indet_segmented_canvas);
  }
  EXPECT_GT(indet_segmented_canvas.instanceCount(), 0u);
}
