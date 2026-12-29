#include <reflet_tests/internal/test_framework.h>

#include <gtest/gtest.h>

#include <reflet_base/async/virtual_threads.h>
#include <reflet_graphics/canvas/canvas.h>
#include <reflet_graphics/color/theme.h>
#include <reflet_ui/frame/frame.h>
#include <reflet_ui/input/events.h>
#include <reflet_ui/interaction/widget_selection.h>
#include <reflet_kits/standard/controls/selectable_tile.h>

#include <array>
#include <cstddef>

namespace {

  using namespace reflet;

  class SelectionObserverFrame : public Frame {
   public:
    int change_count{0};
    bool last_selected{false};

    void onSelectionChanged(bool selected) noexcept override {
      ++change_count;
      last_selected = selected;
    }
  };

  MouseEvent makeMouse(MouseEventType type, Point pos, int button = 0, int modifiers = 0) noexcept {
    MouseEvent ev{};
    ev.type = type;
    ev.position = pos;
    ev.button = button;
    ev.modifiers = modifiers;
    return ev;
  }

  KeyEvent makeKey(Key key, int modifiers = 0, KeyEventType type = KeyEventType::Down) noexcept {
    KeyEvent ev{};
    ev.type = type;
    ev.key = key;
    ev.modifiers = modifiers;
    return ev;
  }

  TEST(WidgetSelectionTest, FrameSelectionMetadataAndStackBudget) {
    EXPECT_STACK_BUDGET(reflet::Frame, 1536);
    EXPECT_STACK_BUDGET(reflet::SelectableTile, 2048);

    SelectionObserverFrame frame;
    frame.bounds(0.0f, 0.0f, 100.0f, 80.0f);
    EXPECT_FALSE(frame.isSelectable());
    EXPECT_FALSE(frame.isSelected());

    frame.selectable(true);
    EXPECT_TRUE(frame.isSelectable());

    frame.clearDamage();
    frame.setSelected(true);
    EXPECT_TRUE(frame.isSelected());
    EXPECT_EQ(frame.change_count, 1);
    EXPECT_TRUE(frame.last_selected);
    EXPECT_TRUE(frame.hasDamage());

    // Setting the same selection state must be a no-op (no redraw or callback).
    frame.clearDamage();
    frame.setSelected(true);
    EXPECT_EQ(frame.change_count, 1);
    EXPECT_FALSE(frame.hasDamage());

    // Disabling selectable clears existing selection.
    frame.selectable(false);
    EXPECT_FALSE(frame.isSelectable());
    EXPECT_FALSE(frame.isSelected());
    EXPECT_EQ(frame.change_count, 2);
    EXPECT_FALSE(frame.last_selected);
  }

  TEST(WidgetSelectionTest, SingleClickCtrlToggleAndShiftRange) {
    SelectableCanvas canvas;
    canvas.bounds(0.0f, 0.0f, 800.0f, 400.0f);

    std::array<SelectableTile, 5> tiles;
    for (std::size_t i = 0; i < tiles.size(); ++i) {
      tiles[i].bounds(20.0f + static_cast<float>(i) * 120.0f, 20.0f, 100.0f, 100.0f);
      canvas.addChild(&tiles[i]);
    }

    std::size_t callback_count = 0;
    std::size_t callback_selected = 0;
    canvas.onSelectionChanged([&](std::size_t count) noexcept {
      ++callback_count;
      callback_selected = count;
    });

    SCOPED_ZERO_ALLOC_GUARD();

    // Plain click on tile 1 -> selects only tile 1.
    auto down1 = makeMouse(MouseEventType::Down, {190.0f, 70.0f});
    auto up1 = makeMouse(MouseEventType::Up, {190.0f, 70.0f});
    canvas.dispatchMouseEvent(down1);
    canvas.dispatchMouseEvent(up1);
    EXPECT_EQ(canvas.selectedCount(), 1u);
    EXPECT_TRUE(tiles[1].isSelected());
    EXPECT_EQ(callback_selected, 1u);

    // Ctrl+click on tile 3 -> {1, 3}.
    auto down3_ctrl = makeMouse(MouseEventType::Down, {430.0f, 70.0f}, 0, key_mod::kCtrl);
    auto up3_ctrl = makeMouse(MouseEventType::Up, {430.0f, 70.0f}, 0, key_mod::kCtrl);
    canvas.dispatchMouseEvent(down3_ctrl);
    canvas.dispatchMouseEvent(up3_ctrl);
    EXPECT_EQ(canvas.selectedCount(), 2u);
    EXPECT_TRUE(tiles[1].isSelected());
    EXPECT_TRUE(tiles[3].isSelected());

    // Plain click on already-selected tile 1 keeps multi-select on Down, collapses on Up if not dragged.
    auto down_already = makeMouse(MouseEventType::Down, {190.0f, 70.0f});
    canvas.dispatchMouseEvent(down_already);
    EXPECT_EQ(canvas.selectedCount(), 2u);
    auto up_already = makeMouse(MouseEventType::Up, {190.0f, 70.0f});
    canvas.dispatchMouseEvent(up_already);
    EXPECT_EQ(canvas.selectedCount(), 1u);
    EXPECT_TRUE(tiles[1].isSelected());
    EXPECT_FALSE(tiles[3].isSelected());

    // Shift+click on tile 4 -> selects range {1, 2, 3, 4}.
    auto down4_shift = makeMouse(MouseEventType::Down, {550.0f, 70.0f}, 0, key_mod::kShift);
    auto up4_shift = makeMouse(MouseEventType::Up, {550.0f, 70.0f}, 0, key_mod::kShift);
    canvas.dispatchMouseEvent(down4_shift);
    canvas.dispatchMouseEvent(up4_shift);
    EXPECT_EQ(canvas.selectedCount(), 4u);
    EXPECT_FALSE(tiles[0].isSelected());
    EXPECT_TRUE(tiles[1].isSelected());
    EXPECT_TRUE(tiles[2].isSelected());
    EXPECT_TRUE(tiles[3].isSelected());
    EXPECT_TRUE(tiles[4].isSelected());

    // Plain click on already-selected tile 2 followed by drag >= threshold preserves multi-select.
    auto down2 = makeMouse(MouseEventType::Down, {310.0f, 70.0f});
    auto drag2 = makeMouse(MouseEventType::Move, {330.0f, 90.0f});
    auto up2 = makeMouse(MouseEventType::Up, {330.0f, 90.0f});
    canvas.dispatchMouseEvent(down2);
    canvas.dispatchMouseEvent(drag2);
    canvas.dispatchMouseEvent(up2);
    EXPECT_EQ(canvas.selectedCount(), 4u);

    // Ctrl+click toggles tile 2 off -> {1, 3, 4}.
    auto down2_ctrl = makeMouse(MouseEventType::Down, {310.0f, 70.0f}, 0, key_mod::kCtrl);
    auto up2_ctrl = makeMouse(MouseEventType::Up, {310.0f, 70.0f}, 0, key_mod::kCtrl);
    canvas.dispatchMouseEvent(down2_ctrl);
    canvas.dispatchMouseEvent(up2_ctrl);
    EXPECT_EQ(canvas.selectedCount(), 3u);
    EXPECT_FALSE(tiles[2].isSelected());

    // Plain click on empty space clears selection.
    auto down_empty = makeMouse(MouseEventType::Down, {760.0f, 350.0f});
    auto up_empty = makeMouse(MouseEventType::Up, {760.0f, 350.0f});
    canvas.dispatchMouseEvent(down_empty);
    canvas.dispatchMouseEvent(up_empty);
    EXPECT_EQ(canvas.selectedCount(), 0u);
    EXPECT_GT(callback_count, 0u);
  }

  TEST(WidgetSelectionTest, MarqueeDragIntersectionAndContainment) {
    SelectableCanvas canvas;
    canvas.bounds(0.0f, 0.0f, 600.0f, 400.0f);

    std::array<SelectableTile, 4> tiles;
    tiles[0].bounds(40.0f, 40.0f, 100.0f, 100.0f);    // [40..140, 40..140]
    tiles[1].bounds(180.0f, 40.0f, 100.0f, 100.0f);   // [180..280, 40..140]
    tiles[2].bounds(40.0f, 180.0f, 100.0f, 100.0f);   // [40..140, 180..280]
    tiles[3].bounds(180.0f, 180.0f, 100.0f, 100.0f);  // [180..280, 180..280]
    for (auto& tile : tiles) {
      canvas.addChild(&tile);
    }

    SCOPED_ZERO_ALLOC_GUARD();

    // Reverse drag from (290, 150) to (100, 30): touches tile 0 partially and fully contains tile 1.
    canvas.setHitPolicy(SelectionHitPolicy::Intersects);
    auto d1 = makeMouse(MouseEventType::Down, {290.0f, 150.0f});
    canvas.dispatchMouseEvent(d1);
    EXPECT_FALSE(canvas.selector().isMarqueeActive());

    // Tiny move < dragThreshold (4px) must not start marquee yet.
    auto m_small = makeMouse(MouseEventType::Move, {288.0f, 150.0f});
    canvas.dispatchMouseEvent(m_small);
    EXPECT_FALSE(canvas.selector().isMarqueeActive());

    // Full drag >= dragThreshold activates marquee and selects both tile 0 and tile 1.
    auto m1 = makeMouse(MouseEventType::Move, {100.0f, 30.0f});
    canvas.dispatchMouseEvent(m1);
    EXPECT_TRUE(canvas.selector().isMarqueeActive());
    EXPECT_FLOAT_EQ(canvas.selector().marqueeBounds().x, 100.0f);
    EXPECT_FLOAT_EQ(canvas.selector().marqueeBounds().y, 30.0f);
    EXPECT_FLOAT_EQ(canvas.selector().marqueeBounds().width, 190.0f);
    EXPECT_FLOAT_EQ(canvas.selector().marqueeBounds().height, 120.0f);
    EXPECT_EQ(canvas.selectedCount(), 2u);
    EXPECT_TRUE(tiles[0].isSelected());
    EXPECT_TRUE(tiles[1].isSelected());

    auto u1 = makeMouse(MouseEventType::Up, {100.0f, 30.0f});
    canvas.dispatchMouseEvent(u1);
    EXPECT_FALSE(canvas.selector().isMarqueeActive());

    // Contains policy with the exact same drag only selects fully contained tile 1.
    canvas.setHitPolicy(SelectionHitPolicy::Contains);
    auto d2 = makeMouse(MouseEventType::Down, {290.0f, 150.0f});
    auto m2 = makeMouse(MouseEventType::Move, {100.0f, 30.0f});
    auto u2 = makeMouse(MouseEventType::Up, {100.0f, 30.0f});
    canvas.dispatchMouseEvent(d2);
    canvas.dispatchMouseEvent(m2);
    EXPECT_EQ(canvas.selectedCount(), 1u);
    EXPECT_FALSE(tiles[0].isSelected());
    EXPECT_TRUE(tiles[1].isSelected());
    canvas.dispatchMouseEvent(u2);
  }

  TEST(WidgetSelectionTest, MarqueeCtrlXorAndShiftAdditiveDrag) {
    SelectableCanvas canvas;
    canvas.bounds(0.0f, 0.0f, 600.0f, 250.0f);

    std::array<SelectableTile, 4> tiles;
    for (std::size_t i = 0; i < tiles.size(); ++i) {
      tiles[i].bounds(20.0f + static_cast<float>(i) * 120.0f, 40.0f, 100.0f, 100.0f);
      canvas.addChild(&tiles[i]);
    }

    SCOPED_ZERO_ALLOC_GUARD();

    // Start with {0, 1} selected.
    canvas.selector().selectRange(&tiles[0], &tiles[1]);
    EXPECT_EQ(canvas.selectedCount(), 2u);

    // Shift additive marquee across {1, 2} -> {0, 1, 2}.
    auto sd = makeMouse(MouseEventType::Down, {160.0f, 10.0f}, 0, key_mod::kShift);
    auto sm = makeMouse(MouseEventType::Move, {340.0f, 160.0f}, 0, key_mod::kShift);
    auto su = makeMouse(MouseEventType::Up, {340.0f, 160.0f}, 0, key_mod::kShift);
    canvas.dispatchMouseEvent(sd);
    canvas.dispatchMouseEvent(sm);
    canvas.dispatchMouseEvent(su);
    EXPECT_EQ(canvas.selectedCount(), 3u);
    EXPECT_TRUE(tiles[0].isSelected());
    EXPECT_TRUE(tiles[1].isSelected());
    EXPECT_TRUE(tiles[2].isSelected());
    EXPECT_FALSE(tiles[3].isSelected());

    // Ctrl XOR marquee across {1, 2, 3} -> {0, 3}.
    auto cd = makeMouse(MouseEventType::Down, {160.0f, 10.0f}, 0, key_mod::kCtrl);
    auto cm = makeMouse(MouseEventType::Move, {460.0f, 160.0f}, 0, key_mod::kCtrl);
    // Up intentionally omits kCtrl to verify Up preserves Move's XOR result.
    auto cu = makeMouse(MouseEventType::Up, {460.0f, 160.0f}, 0, 0);
    canvas.dispatchMouseEvent(cd);
    canvas.dispatchMouseEvent(cm);
    canvas.dispatchMouseEvent(cu);
    EXPECT_EQ(canvas.selectedCount(), 2u);
    EXPECT_TRUE(tiles[0].isSelected());
    EXPECT_FALSE(tiles[1].isSelected());
    EXPECT_FALSE(tiles[2].isSelected());
    EXPECT_TRUE(tiles[3].isSelected());
  }

  TEST(WidgetSelectionTest, KeyboardCtrlAEscapeCancelRestoreClearAndArrows) {
    SelectableCanvas canvas;
    canvas.bounds(0.0f, 0.0f, 400.0f, 400.0f);

    std::array<SelectableTile, 4> tiles;
    tiles[0].bounds(20.0f, 20.0f, 80.0f, 80.0f);
    tiles[1].bounds(140.0f, 20.0f, 80.0f, 80.0f);
    tiles[2].bounds(20.0f, 140.0f, 80.0f, 80.0f);
    tiles[3].bounds(140.0f, 140.0f, 80.0f, 80.0f);
    for (auto& tile : tiles) {
      canvas.addChild(&tile);
    }

    SCOPED_ZERO_ALLOC_GUARD();

    // Ctrl+A selects all 4.
    auto ctrl_a = makeKey(Key::A, key_mod::kCtrl);
    EXPECT_TRUE(canvas.dispatchKeyEvent(ctrl_a));
    EXPECT_TRUE(ctrl_a.consumed);
    EXPECT_EQ(canvas.selectedCount(), 4u);

    // Escape clears selection when no marquee is active.
    auto esc1 = makeKey(Key::Escape);
    EXPECT_TRUE(canvas.dispatchKeyEvent(esc1));
    EXPECT_EQ(canvas.selectedCount(), 0u);

    // Arrow key navigation + Shift range extension.
    auto right1 = makeKey(Key::Right);
    EXPECT_TRUE(canvas.dispatchKeyEvent(right1));
    EXPECT_EQ(canvas.selectedCount(), 1u);
    EXPECT_TRUE(tiles[0].isSelected());

    auto right2 = makeKey(Key::Right);
    EXPECT_TRUE(canvas.dispatchKeyEvent(right2));
    EXPECT_TRUE(tiles[1].isSelected());

    auto down1 = makeKey(Key::Down);
    EXPECT_TRUE(canvas.dispatchKeyEvent(down1));
    EXPECT_TRUE(tiles[3].isSelected());

    auto left_shift = makeKey(Key::Left, key_mod::kShift);
    EXPECT_TRUE(canvas.dispatchKeyEvent(left_shift));
    EXPECT_EQ(canvas.selectedCount(), 2u);
    EXPECT_TRUE(tiles[2].isSelected());
    EXPECT_TRUE(tiles[3].isSelected());

    // Pre-select {0, 2}; start marquee across {1, 3}, then press Escape -> cancels marquee & restores {0, 2}.
    canvas.selector().selectOnly(&tiles[0]);
    canvas.selector().toggleSelection(&tiles[2]);
    EXPECT_EQ(canvas.selectedCount(), 2u);

    auto md = makeMouse(MouseEventType::Down, {130.0f, 10.0f});
    auto mm = makeMouse(MouseEventType::Move, {230.0f, 230.0f});
    canvas.dispatchMouseEvent(md);
    canvas.dispatchMouseEvent(mm);
    EXPECT_TRUE(canvas.selector().isMarqueeActive());
    EXPECT_TRUE(tiles[1].isSelected());
    EXPECT_TRUE(tiles[3].isSelected());
    EXPECT_FALSE(tiles[0].isSelected());

    auto esc_cancel = makeKey(Key::Escape);
    EXPECT_TRUE(canvas.dispatchKeyEvent(esc_cancel));
    EXPECT_FALSE(canvas.selector().isMarqueeActive());
    EXPECT_EQ(canvas.selectedCount(), 2u);
    EXPECT_TRUE(tiles[0].isSelected());
    EXPECT_FALSE(tiles[1].isSelected());
    EXPECT_TRUE(tiles[2].isSelected());
    EXPECT_FALSE(tiles[3].isSelected());

    // Escape again clears selection.
    auto esc_clear = makeKey(Key::Escape);
    EXPECT_TRUE(canvas.dispatchKeyEvent(esc_clear));
    EXPECT_EQ(canvas.selectedCount(), 0u);
  }

  TEST(WidgetSelectionTest, ParallelMarqueeEvaluationAcrossMoreThan80Tiles) {
    DefaultVirtualScheduler scheduler(2);

    SelectableCanvas canvas;
    canvas.bounds(0.0f, 0.0f, 1200.0f, 900.0f);
    canvas.setScheduler(&scheduler);

    // Organize 88 tiles across 2 child containers (Frame::kMaxChildren == 64 per container).
    Frame group_top;
    group_top.bounds(0.0f, 0.0f, 1200.0f, 440.0f);
    Frame group_bottom;
    group_bottom.bounds(0.0f, 440.0f, 1200.0f, 460.0f);
    canvas.addChildren(group_top, group_bottom);

    constexpr std::size_t kCols = 11;
    constexpr std::size_t kRows = 8;
    constexpr std::size_t kTileCount = kCols * kRows;  // 88 > 80 (>= 64 triggers parallelFor)
    std::array<SelectableTile, kTileCount> tiles;
    for (std::size_t r = 0; r < kRows; ++r) {
      for (std::size_t c = 0; c < kCols; ++c) {
        const std::size_t idx = r * kCols + c;
        tiles[idx].bounds(20.0f + static_cast<float>(c) * 100.0f, 20.0f + static_cast<float>(r) * 100.0f, 80.0f, 80.0f);
        if (r < 4) {
          group_top.addChild(&tiles[idx]);
        } else {
          group_bottom.addChild(&tiles[idx]);
        }
      }
    }

    {
      SCOPED_ZERO_ALLOC_GUARD();

      // Marquee covering columns [1..5] (5 cols) x rows [1..4] (4 rows) = 20 tiles.
      auto d = makeMouse(MouseEventType::Down, {110.0f, 110.0f});
      auto m = makeMouse(MouseEventType::Move, {610.0f, 510.0f});
      auto u = makeMouse(MouseEventType::Up, {610.0f, 510.0f});
      canvas.dispatchMouseEvent(d);
      canvas.dispatchMouseEvent(m);
      canvas.dispatchMouseEvent(u);
      EXPECT_EQ(canvas.selectedCount(), 20u);

      // Ctrl XOR marquee covering columns [3..7] (5 cols) x rows [1..4] (4 rows) = 20 tiles.
      // Overlap is [3..5] x [1..4] = 12 tiles -> toggled off; [1..2] and [6..7] = 16 tiles selected.
      auto cd = makeMouse(MouseEventType::Down, {310.0f, 110.0f}, 0, key_mod::kCtrl);
      auto cm = makeMouse(MouseEventType::Move, {810.0f, 510.0f}, 0, key_mod::kCtrl);
      auto cu = makeMouse(MouseEventType::Up, {810.0f, 510.0f}, 0, key_mod::kCtrl);
      canvas.dispatchMouseEvent(cd);
      canvas.dispatchMouseEvent(cm);
      canvas.dispatchMouseEvent(cu);
      EXPECT_EQ(canvas.selectedCount(), 16u);

      // Ctrl+A selects all 88 tiles.
      auto ctrl_a = makeKey(Key::A, key_mod::kCtrl);
      EXPECT_TRUE(canvas.dispatchKeyEvent(ctrl_a));
      EXPECT_EQ(canvas.selectedCount(), kTileCount);
    }

    scheduler.stop();
  }

  TEST(WidgetSelectionTest, SelectableTileDoubleClickThemeAndDrawZeroAlloc) {
    SelectableTile tile("Terminal", TileIconKind::Terminal, "bash");
    tile.bounds(24.0f, 24.0f, 116.0f, 108.0f);
    EXPECT_TRUE(tile.isSelectable());
    EXPECT_EQ(tile.title(), "Terminal");
    EXPECT_EQ(tile.subtitle(), "bash");

    int activations = 0;
    tile.onActivate([&activations]() noexcept { ++activations; });

    int custom_painters = 0;
    SelectableTile custom_tile("Custom", TileIconKind::Custom);
    custom_tile.bounds(160.0f, 24.0f, 116.0f, 108.0f);
    custom_tile.iconPainter([&custom_painters](Canvas& c, Bounds b) noexcept {
      ++custom_painters;
      c.fillRoundedRect(b, 8.0f, palette::kAccentWarm);
    });
    custom_tile.setSelected(true);

    SelectableCanvas canvas_root;
    canvas_root.bounds(0.0f, 0.0f, 400.0f, 240.0f);
    canvas_root.addChildren(tile, custom_tile);

    // Pre-allocate CanvasStorage before entering zero-alloc scope.
    Canvas draw_canvas;

    SCOPED_ZERO_ALLOC_GUARD();

    // Single click must not activate.
    auto d1 = makeMouse(MouseEventType::Down, {60.0f, 60.0f});
    auto u1 = makeMouse(MouseEventType::Up, {60.0f, 60.0f});
    canvas_root.dispatchMouseEvent(d1);
    canvas_root.dispatchMouseEvent(u1);
    EXPECT_EQ(activations, 0);
    EXPECT_TRUE(tile.isSelected());

    // Second click within double-click window activates!
    auto d2 = makeMouse(MouseEventType::Down, {61.0f, 61.0f});
    auto u2 = makeMouse(MouseEventType::Up, {61.0f, 61.0f});
    canvas_root.dispatchMouseEvent(d2);
    canvas_root.dispatchMouseEvent(u2);
    EXPECT_EQ(activations, 1);

    // Ctrl+double-click must not activate.
    auto cd1 = makeMouse(MouseEventType::Down, {60.0f, 60.0f}, 0, key_mod::kCtrl);
    auto cd2 = makeMouse(MouseEventType::Down, {60.0f, 60.0f}, 0, key_mod::kCtrl);
    tile.onEvent(cd1);
    tile.onEvent(cd2);
    EXPECT_EQ(activations, 1);

    // Theme propagation works with zero allocations.
    const WindowTheme light_theme = WindowTheme::preset(WindowFrameStyle::Auto, ThemeAppearance::Light);
    canvas_root.applyTheme(light_theme);

    // Drawing tiles + active marquee renders SDF instances with zero allocations.
    auto md = makeMouse(MouseEventType::Down, {5.0f, 5.0f});
    auto mm = makeMouse(MouseEventType::Move, {200.0f, 150.0f});
    canvas_root.dispatchMouseEvent(md);
    canvas_root.dispatchMouseEvent(mm);
    canvas_root.drawTree(draw_canvas);
    EXPECT_EQ(custom_painters, 1);
    EXPECT_GT(draw_canvas.instanceCount(), 0u);
    auto mu = makeMouse(MouseEventType::Up, {200.0f, 150.0f});
    canvas_root.dispatchMouseEvent(mu);
  }

  TEST(WidgetSelectionTest, SelectableCanvasRightClickContextMenu) {
    SelectableCanvas canvas;
    canvas.bounds(50.0f, 40.0f, 600.0f, 300.0f);

    std::array<SelectableTile, 3> tiles;
    tiles[0].bounds(70.0f, 60.0f, 90.0f, 90.0f);
    tiles[1].bounds(180.0f, 60.0f, 90.0f, 90.0f);
    tiles[2].bounds(290.0f, 60.0f, 90.0f, 90.0f);
    for (auto& tile : tiles) {
      canvas.addChild(&tile);
    }

    int menu_calls = 0;
    Point last_local_pt{};
    std::size_t last_selected_len = 0;
    Frame* last_first_selected = nullptr;
    canvas.onContextMenuRequest([&](Point local_pt, std::span<Frame* const> selected) noexcept {
      ++menu_calls;
      last_local_pt = local_pt;
      last_selected_len = selected.size();
      last_first_selected = selected.empty() ? nullptr : selected[0];
    });

    SCOPED_ZERO_ALLOC_GUARD();

    // Select tiles 0 and 1 first.
    canvas.selector().selectRange(&tiles[0], &tiles[1]);
    EXPECT_EQ(canvas.selectedCount(), 2u);

    // Right-click on unselected tile 2 -> selects tile 2 ONLY first, then emits context menu.
    auto rclick_unselected = makeMouse(MouseEventType::Down, {320.0f, 100.0f}, 1);
    EXPECT_TRUE(canvas.dispatchMouseEvent(rclick_unselected));
    EXPECT_TRUE(rclick_unselected.consumed);
    EXPECT_EQ(menu_calls, 1);
    EXPECT_FLOAT_EQ(last_local_pt.x, 270.0f);
    EXPECT_FLOAT_EQ(last_local_pt.y, 60.0f);
    EXPECT_EQ(last_selected_len, 1u);
    EXPECT_EQ(last_first_selected, &tiles[2]);
    EXPECT_FALSE(tiles[0].isSelected());
    EXPECT_FALSE(tiles[1].isSelected());
    EXPECT_TRUE(tiles[2].isSelected());
    auto rclick_up = makeMouse(MouseEventType::Up, {320.0f, 100.0f}, 1);
    canvas.dispatchMouseEvent(rclick_up);

    // Select {0, 1}; right-clicking already-selected tile 0 preserves multi-selection.
    canvas.selector().selectRange(&tiles[0], &tiles[1]);
    auto rclick_selected = makeMouse(MouseEventType::Down, {100.0f, 100.0f}, 1);
    EXPECT_TRUE(canvas.dispatchMouseEvent(rclick_selected));
    EXPECT_EQ(menu_calls, 2);
    EXPECT_EQ(last_selected_len, 2u);
    EXPECT_TRUE(tiles[0].isSelected());
    EXPECT_TRUE(tiles[1].isSelected());
    auto rclick_up2 = makeMouse(MouseEventType::Up, {100.0f, 100.0f}, 1);
    canvas.dispatchMouseEvent(rclick_up2);

    // Right-click on empty space keeps current selection {0, 1}.
    auto rclick_empty = makeMouse(MouseEventType::Down, {500.0f, 260.0f}, 1);
    EXPECT_TRUE(canvas.dispatchMouseEvent(rclick_empty));
    EXPECT_EQ(menu_calls, 3);
    EXPECT_EQ(last_selected_len, 2u);
    EXPECT_FLOAT_EQ(last_local_pt.x, 450.0f);
    EXPECT_FLOAT_EQ(last_local_pt.y, 220.0f);
  }

}  // namespace
