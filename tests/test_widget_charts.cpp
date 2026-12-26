#include <reflet_tests/internal/test_framework.h>

#include <gtest/gtest.h>

#include <reflet_graphics/canvas/canvas.h>
#include <reflet_graphics/color/color.h>
#include <reflet_graphics/vector/gradient.h>
#include <reflet_kits/standard/charts/graph_line.h>
#include <reflet_kits/standard/charts/heat_map.h>

using namespace reflet;
using namespace reflet::literals;

TEST(GraphLineTest, TelemetryRingBufferBloomAndAnimatedWaves) {
  DefaultGraphLine graph;
  graph.bounds(0.0f, 0.0f, 300.0f, 100.0f);
  graph.setRange(0.0f, 100.0f);
  EXPECT_EQ(graph.size(), 0u);

  graph.push(10.0f);
  graph.push(50.0f);
  graph.push(90.0f);
  EXPECT_EQ(graph.size(), 3u);
  EXPECT_FLOAT_EQ(graph.at(0), 10.0f);
  EXPECT_FLOAT_EQ(graph.at(1), 50.0f);
  EXPECT_FLOAT_EQ(graph.at(2), 90.0f);

  const float samples[] = {5.0f, 15.0f, 25.0f, 35.0f};
  graph.setPoints(samples, 4);
  EXPECT_EQ(graph.size(), 4u);
  EXPECT_FLOAT_EQ(graph.at(3), 35.0f);

  graph.setColors("#ff0000"_color, Color(255, 0, 0, 50));
  graph.setFilled(true);
  graph.setLineWidth(3.0f);

  // Bloom and animated gradient wave bands
  graph.setBloom(true, 10.0f, 0.7f, "#0a84ff"_color);
  graph.setAnimatedBands(true, "#0a84ff"_color, "#bf5af2"_color, 2.0f, 40.0f, 0.5f, 0.9f);
  graph.tick(0.016f);

  Canvas canvas;
  graph.draw(canvas);
  EXPECT_GT(canvas.instanceCount(), 0u);
}

TEST(HeatMapTest, IntensityGridAndGradientMapping) {
  DefaultHeatMap heat_map;
  heat_map.bounds(0.0f, 0.0f, 200.0f, 200.0f);
  heat_map.setDimensions(8, 8);
  EXPECT_EQ(heat_map.cols(), 8);
  EXPECT_EQ(heat_map.rows(), 8);

  heat_map.set(2, 3, 0.75f);
  EXPECT_FLOAT_EQ(heat_map.at(2, 3), 0.75f);
  EXPECT_FLOAT_EQ(heat_map.at(0, 0), 0.0f);

  heat_map.setGradient(DefaultGradient::magma());
}

TEST(HeatMapTest, CoalescesAdjacentSameColorCellsInRows) {
  DefaultHeatMap heat_map;
  heat_map.bounds(0.0f, 0.0f, 200.0f, 200.0f);
  heat_map.setDimensions(8, 8);

  // All cells share the same intensity -> 1 coalesced rect per row (8 total instead of 64)
  Canvas canvas;
  {
    SCOPED_ZERO_ALLOC_GUARD();
    heat_map.draw(canvas);
  }
  EXPECT_EQ(canvas.instanceCount(), 8u);
}

TEST(GraphLineTest, OnTickDrivesAnimatedBandsViaFrameInterface) {
  DefaultGraphLine graph;
  graph.bounds(0.0f, 0.0f, 300.0f, 100.0f);
  graph.push(0.2f).push(0.8f);

  Frame* as_frame = &graph;
  EXPECT_FALSE(as_frame->onTick(0.016f));

  graph.setAnimatedBands(true, "#0a84ff"_color, "#bf5af2"_color);
  EXPECT_TRUE(as_frame->onTick(0.016f));
}
