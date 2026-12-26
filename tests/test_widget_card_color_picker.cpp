#include <reflet_tests/internal/test_framework.h>

#include <gtest/gtest.h>

#include <reflet_graphics/canvas/canvas.h>
#include <reflet_graphics/color/color.h>
#include <reflet_kits/standard/containers/card.h>
#include <reflet_kits/standard/controls/color_picker.h>
#include <reflet_ui/input/events.h>

using namespace reflet;
using namespace reflet::literals;

TEST(CardTest, GlassmorphicSurfaceAndAnimatedEdgeStripe) {
  Card card;
  card.bounds(10.0f, 10.0f, 320.0f, 180.0f);
  card.setCornerRadius(16.0f);
  card.setSurfaceColor(Color(25, 25, 30, 200), Color(255, 255, 255, 30), 1.0f);
  card.setShadow(14.0f, Color(0, 0, 0, 100));
  card.setAnimatedEdgeStripe(EdgeStripeSide::Left, 4.0f, "#0a84ff"_color, "#bf5af2"_color, 1.5f, 50.0f, 8.0f);

  const Bounds content = card.contentBounds();
  EXPECT_FLOAT_EQ(content.x, 14.0f);
  EXPECT_FLOAT_EQ(content.width, 320.0f - 4.0f);

  card.tick(0.016f);

  Canvas canvas;
  card.draw(canvas);
  EXPECT_GT(canvas.instanceCount(), 0u);
}

TEST(ColorPickerTest, HsvRgbMappingMouseDragAndTouch) {
  ColorPicker picker;
  picker.bounds(0.0f, 0.0f, 200.0f, 200.0f);
  picker.setHue(0.0f);
  picker.setSaturation(1.0f);
  picker.setValue(1.0f);
  EXPECT_EQ(picker.color().r(), 255);
  EXPECT_EQ(picker.color().g(), 0);
  EXPECT_EQ(picker.color().b(), 0);

  Color notified{};
  picker.setCallback([&notified](Color c) { notified = c; });

  picker.setColor(Color(0, 255, 0, 255));
  EXPECT_EQ(notified.g(), 255);
  EXPECT_GT(picker.hue(), 0.3f);
  EXPECT_LT(picker.hue(), 0.4f);

  // Mouse drag on SV field
  MouseEvent sv_down{};
  sv_down.type = MouseEventType::Down;
  sv_down.position = {100.0f, 80.0f};
  picker.onEvent(sv_down);
  EXPECT_FLOAT_EQ(picker.saturation(), 0.5f);

  // Touch event on Hue track
  TouchEvent hue_touch{};
  hue_touch.type = TouchEventType::Down;
  hue_touch.count = 1;
  hue_touch.points[0].position = {50.0f, 185.0f};  // In hue bar track
  picker.onEvent(hue_touch);
  EXPECT_FLOAT_EQ(picker.hue(), 0.25f);
}
