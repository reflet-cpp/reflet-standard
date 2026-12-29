#include <reflet_tests/internal/test_framework.h>

#include <gtest/gtest.h>

#include <reflet_graphics/color/theme.h>
#include <reflet_kits/foundation/layout/layout.h>
#include <reflet_kits/standard/controls/button.h>
#include <reflet_kits/standard/controls/divider.h>
#include <reflet_kits/standard/controls/dropdown.h>
#include <reflet_kits/standard/controls/range_slider.h>
#include <reflet_kits/standard/controls/slider.h>
#include <reflet_kits/standard/controls/toggle.h>
#include <reflet_ui/input/events.h>

using namespace reflet;

TEST(ButtonTest, PlainAndContextUserDataCallbacks) {
  Button btn("Click Me");
  btn.bounds(50.0f, 50.0f, 120.0f, 40.0f);

  // 1. Plain click callback
  static bool s_btn_plain_clicked = false;
  s_btn_plain_clicked = false;
  btn.onClick([]() { s_btn_plain_clicked = true; });

  MouseEvent down{};
  down.type = MouseEventType::Down;
  down.position = {70.0f, 70.0f};
  btn.onEvent(down);
  EXPECT_FALSE(s_btn_plain_clicked);

  MouseEvent up{};
  up.type = MouseEventType::Up;
  up.position = {70.0f, 70.0f};
  btn.onEvent(up);
  EXPECT_TRUE(s_btn_plain_clicked);

  // 2. Capturing click callback
  int user_counter = 0;
  btn.onClick([&user_counter]() { user_counter += 10; });

  btn.onEvent(down);
  btn.onEvent(up);
  EXPECT_EQ(user_counter, 10);

  // 3. Mouse up outside button does not fire click callback
  btn.onEvent(down);
  MouseEvent up_outside{};
  up_outside.type = MouseEventType::Up;
  up_outside.position = {400.0f, 400.0f};
  btn.onEvent(up_outside);
  EXPECT_EQ(user_counter, 10);
}

TEST(SliderTest, MouseDownDragValueClampingAndCallback) {
  Slider slider(0.0f);
  slider.bounds(100.0f, 50.0f, 200.0f, 20.0f);
  EXPECT_FLOAT_EQ(slider.value(), 0.0f);

  static float s_reported_val = -1.0f;
  s_reported_val = -1.0f;
  slider.onChange([](float v) { s_reported_val = v; });

  // MouseDown at center of track (x = 200, relative x = 100 / 200 = 0.5)
  MouseEvent down{};
  down.type = MouseEventType::Down;
  down.position = {200.0f, 60.0f};
  slider.onEvent(down);
  EXPECT_NEAR(slider.value(), 0.5f, 0.001f);
  EXPECT_NEAR(s_reported_val, 0.5f, 0.001f);

  // MouseMove dragging to 75% (x = 250, relative x = 150 / 200 = 0.75)
  MouseEvent move{};
  move.type = MouseEventType::Move;
  move.position = {250.0f, 60.0f};
  slider.onEvent(move);
  EXPECT_NEAR(slider.value(), 0.75f, 0.001f);
  EXPECT_NEAR(s_reported_val, 0.75f, 0.001f);

  // MouseMove beyond right bounds (x = 350 > right edge 300) -> clamped to 1.0f
  move.position = {350.0f, 60.0f};
  slider.onEvent(move);
  EXPECT_FLOAT_EQ(slider.value(), 1.0f);
  EXPECT_FLOAT_EQ(s_reported_val, 1.0f);

  // MouseMove beyond left bounds (x = 50 < left edge 100) -> clamped to 0.0f
  move.position = {50.0f, 60.0f};
  slider.onEvent(move);
  EXPECT_FLOAT_EQ(slider.value(), 0.0f);
  EXPECT_FLOAT_EQ(s_reported_val, 0.0f);

  // MouseUp ends dragging
  MouseEvent up{};
  up.type = MouseEventType::Up;
  slider.onEvent(up);

  // setValue clamps bounds
  slider.value(-2.0f);
  EXPECT_FLOAT_EQ(slider.value(), 0.0f);
  slider.value(5.0f);
  EXPECT_FLOAT_EQ(slider.value(), 1.0f);
}

TEST(SliderTest, CustomRangeAndStepSnapping) {
  Slider slider(0.0f, 10.0f, 2.0f, 0.5f);
  slider.bounds(0.0f, 0.0f, 200.0f, 20.0f);
  EXPECT_FLOAT_EQ(slider.value(), 2.0f);
  EXPECT_NEAR(slider.normalizedValue(), 0.2f, 0.001f);

  float last_ctx_val = -1.0f;
  slider.onChange([&last_ctx_val](float v) { last_ctx_val = v; });

  MouseEvent down{MouseEventType::Down, {104.0f, 10.0f}};  // ~5.2 -> snaps to 5.0
  slider.onEvent(down);
  EXPECT_FLOAT_EQ(slider.value(), 5.0f);
  EXPECT_FLOAT_EQ(last_ctx_val, 5.0f);
}

TEST(RangeSliderTest, DualThumbClampingAndDragging) {
  RangeSlider rs(1.0f, 8.0f, 3.0f, 6.0f, 0.5f);
  rs.setMinGap(1.0f);
  rs.bounds(0.0f, 0.0f, 700.0f, 20.0f);  // 100 px per unit

  EXPECT_FLOAT_EQ(rs.lowValue(), 3.0f);
  EXPECT_FLOAT_EQ(rs.highValue(), 6.0f);

  float got_low = 0.0f, got_high = 0.0f;
  rs.onChange([&got_low, &got_high](float l, float h) {
    got_low = l;
    got_high = h;
  });

  // Drag low thumb (at x = 200) toward 4.0 (x = 300)
  rs.onEvent(MouseEvent{MouseEventType::Down, {210.0f, 10.0f}});
  rs.onEvent(MouseEvent{MouseEventType::Move, {300.0f, 10.0f}});
  EXPECT_FLOAT_EQ(rs.lowValue(), 4.0f);
  EXPECT_FLOAT_EQ(got_low, 4.0f);
  EXPECT_FLOAT_EQ(got_high, 6.0f);

  // Attempt to drag low thumb past high - min_gap (6.0 - 1.0 = 5.0)
  rs.onEvent(MouseEvent{MouseEventType::Move, {650.0f, 10.0f}});
  EXPECT_FLOAT_EQ(rs.lowValue(), 5.0f);
  rs.onEvent(MouseEvent{MouseEventType::Up, {650.0f, 10.0f}});
}

TEST(ToggleTest, CutoutSwitchAndCheckboxInteraction) {
  Toggle t(false, ToggleStyle::CutoutSwitch);
  t.bounds(10.0f, 10.0f, 42.0f, 22.0f);
  EXPECT_FALSE(t.isChecked());

  bool cb_state = false;
  t.onChange([&cb_state](bool checked) { cb_state = checked; });

  t.onEvent(MouseEvent{MouseEventType::Down, {20.0f, 20.0f}});
  EXPECT_FALSE(t.isChecked());
  t.onEvent(MouseEvent{MouseEventType::Up, {20.0f, 20.0f}});
  EXPECT_TRUE(t.isChecked());
  EXPECT_TRUE(cb_state);

  t.tick(0.5f);
  t.onEvent(MouseEvent{MouseEventType::Down, {20.0f, 20.0f}});
  t.onEvent(MouseEvent{MouseEventType::Up, {20.0f, 20.0f}});
  EXPECT_FALSE(t.isChecked());
  EXPECT_FALSE(cb_state);
}

TEST(DropdownTest, OpenSelectAndHitTestPopup) {
  Dropdown dd;
  dd.addItems("Distance", "Health", "FOV");
  dd.bounds(10.0f, 10.0f, 140.0f, 34.0f);
  EXPECT_EQ(dd.selectedIndex(), 0u);
  EXPECT_EQ(dd.selectedLabel(), "Distance");

  std::size_t selected = 0;
  dd.onChange([&selected](std::size_t idx, std::string_view) { selected = idx; });

  // Click header to open
  dd.onEvent(MouseEvent{MouseEventType::Down, {40.0f, 25.0f}});
  EXPECT_TRUE(dd.isOpen());
  EXPECT_TRUE(dd.hitTest({40.0f, 85.0f}));  // Inside popup

  // Click second item ("Health" at y ~ 48 + 30 + 10)
  dd.onEvent(MouseEvent{MouseEventType::Down, {40.0f, 85.0f}});
  EXPECT_FALSE(dd.isOpen());
  EXPECT_EQ(dd.selectedIndex(), 1u);
  EXPECT_EQ(dd.selectedLabel(), "Health");
  EXPECT_EQ(selected, 1u);
}

TEST(DropdownTest, AddItemsVariadicAndSpan) {
  Dropdown dd;
  dd.addItems("Alpha", "Beta");
  const std::array<std::string_view, 2> extra = {"Gamma", "Delta"};
  dd.addItems(std::span<const std::string_view>(extra));

  dd.selected(0);
  EXPECT_EQ(dd.selectedLabel(), "Alpha");
  dd.selected(2);
  EXPECT_EQ(dd.selectedLabel(), "Gamma");
  dd.selected(3);
  EXPECT_EQ(dd.selectedLabel(), "Delta");
}

TEST(ThemeAndLayoutTokensTest, PaletteAndPaddingPresets) {
  EXPECT_EQ(palette::kAccentPrimary, "#0286ff"_color);
  EXPECT_EQ(palette::kSurfaceBase, "#161618"_color);
  EXPECT_FLOAT_EQ(Edges::md().left, spacing::kMd);
  EXPECT_FLOAT_EQ(Edges::lg().horizontal(), spacing::kLg * 2.0f);

  RowLayout row(spacing::kSm);
  row.setPadding(Edges::md());
  Spacer sp;
  EXPECT_FALSE(sp.hitTest({0.0f, 0.0f}));
  Divider div("Cooldown Settings");
  EXPECT_FLOAT_EQ(div.preferredSize().y, 20.0f);
}

TEST(DropdownOverflowTest, SupportsMoreThan16Options) {
  Dropdown dd;
  for (int i = 0; i < 24; ++i) {
    dd.addOption("Item");
  }
  dd.addOption("LastItem");
  EXPECT_EQ(dd.optionCount(), 25u);
  dd.selected(24);
  EXPECT_EQ(dd.selectedLabel(), "LastItem");
}

TEST(ButtonTest, HoverLeaveReturnReleaseAndDisableUI50) {
  Button btn("Confirm");
  btn.bounds(20.0f, 20.0f, 120.0f, 40.0f);
  int clicks = 0;
  btn.onClick([&clicks]() { ++clicks; });

  btn.onEvent(MouseEvent{MouseEventType::Down, {40.0f, 40.0f}});
  btn.onEvent(MouseEvent{MouseEventType::Move, {260.0f, 40.0f}});
  btn.onEvent(MouseEvent{MouseEventType::Move, {45.0f, 40.0f}});
  btn.onEvent(MouseEvent{MouseEventType::Up, {45.0f, 40.0f}});
  EXPECT_EQ(clicks, 1);

  btn.onEvent(MouseEvent{MouseEventType::Down, {45.0f, 40.0f}});
  btn.enabled(false);
  btn.onEvent(MouseEvent{MouseEventType::Up, {45.0f, 40.0f}});
  EXPECT_EQ(clicks, 1);
}

TEST(StandardWidgetStackBudget, CoreControlFootprints) {
  EXPECT_STACK_BUDGET(reflet::Button, 2048);
  EXPECT_STACK_BUDGET(reflet::Toggle, 2048);
  EXPECT_STACK_BUDGET(reflet::Slider, 2048);
}
