#include <reflet_tests/internal/test_font_fixture.h>
#include <reflet_tests/internal/test_framework.h>

#include <gtest/gtest.h>

#include <reflet_graphics/canvas/canvas.h>
#include <reflet_graphics/color/theme.h>
#include <reflet_graphics/typography/font/font.h>
#include <reflet_kits/standard/views/table.h>
#include <reflet_kits/standard/views/tree_view.h>
#include <reflet_kits/standard/views/virtual_list_view.h>
#include <reflet_resources.h>
#include <reflet_ui/frame/overlay_layer.h>
#include <reflet_ui/input/event_router.h>
#include <reflet_ui/input/events.h>
#include <reflet_ui/input/focus_manager.h>

#include <array>
#include <cstddef>
#include <string>
#include <string_view>
#include <vector>

using namespace reflet;

TEST(VirtualListViewTest, VirtualizedRangeScrollAndZeroAllocDraw) {
  VirtualListView list;
  list.bounds(0.0f, 0.0f, 320.0f, 300.0f);
  list.setRowHeight(30.0f);
  list.setItemCount(100000);

  EXPECT_TRUE(list.isFocusable());
#if REFLET_HAS_DEBUG_METADATA
  EXPECT_EQ(list.debugTypeName(), "VirtualListView");
#else
  EXPECT_TRUE(list.debugTypeName().empty());
#endif
  EXPECT_EQ(list.itemCount(), 100000u);
  EXPECT_TRUE(list.verticalScrollBar().isActive());

  // At scroll_y = 0, view_h = 300, row_h = 30 -> [0, 10)
  auto [first0, last0] = list.visibleRange();
  EXPECT_EQ(first0, 0u);
  EXPECT_EQ(last0, 10u);

  // Scroll to row 50,000 -> must bring row 50,000 into visibleRange()
  list.scrollToIndex(50000);
  auto [first_mid, last_mid] = list.visibleRange();
  EXPECT_LE(first_mid, 50000u);
  EXPECT_GT(last_mid, 50000u);
  EXPECT_LE(last_mid - first_mid, 12u);

  // Draw 100,000-item list in O(visible) with zero heap allocations
  std::size_t drawn_rows = 0;
  list.setRowDrawCallback(
      [&](Canvas& canvas, std::size_t /*index*/, const Bounds& row_bounds, bool /*selected*/, bool /*hovered*/) {
        ++drawn_rows;
        canvas.color(palette::kSurfaceChip).rect(row_bounds);
      });

  Canvas canvas;
  {
    SCOPED_ZERO_ALLOC_GUARD();
    list.draw(canvas);
  }
  EXPECT_EQ(drawn_rows, last_mid - first_mid);
  EXPECT_GT(canvas.instanceCount(), 0u);
  EXPECT_LT(canvas.instanceCount(), 32u);
}

TEST(VirtualListViewTest, SelectionClickWheelAndKeyboardNavigation) {
  VirtualListView list;
  list.bounds(10.0f, 20.0f, 300.0f, 150.0f);  // 5 rows visible at height 30
  list.setRowHeight(30.0f);
  list.setItemCount(200);

  std::size_t last_selected = 9999u;
  std::size_t select_calls = 0;
  std::size_t dbl_selected = 9999u;
  list.setOnSelect([&](std::size_t idx) {
    last_selected = idx;
    ++select_calls;
  });
  list.setOnDoubleClick([&](std::size_t idx) { dbl_selected = idx; });

  // Hover row 1 (y = 20 + 30 + 10 = 60)
  MouseEvent move{};
  move.type = MouseEventType::Move;
  move.position = {100.0f, 60.0f};
  list.onEvent(move);
  EXPECT_EQ(list.hoveredIndex(), std::optional<std::size_t>{1u});

  // Click row 2 (y = 20 + 60 + 10 = 90)
  MouseEvent down{};
  down.type = MouseEventType::Down;
  down.button = 0;
  down.position = {100.0f, 90.0f};
  list.onEvent(down);
  EXPECT_EQ(list.selectedIndex(), std::optional<std::size_t>{2u});
  EXPECT_EQ(last_selected, 2u);
  EXPECT_EQ(select_calls, 1u);

  // Quick second click on row 2 -> double click
  list.onEvent(down);
  EXPECT_EQ(dbl_selected, 2u);

  // Keyboard Down -> row 3
  list.onEvent(KeyEvent{KeyEventType::Down, 0, 0, 0, Key::Down});
  EXPECT_EQ(list.selectedIndex(), std::optional<std::size_t>{3u});

  // Keyboard Up -> row 2
  list.onEvent(KeyEvent{KeyEventType::Down, 0, 0, 0, Key::Up});
  EXPECT_EQ(list.selectedIndex(), std::optional<std::size_t>{2u});

  // Keyboard PageDown -> +5 rows -> row 7, scrolled into view
  list.onEvent(KeyEvent{KeyEventType::Down, 0, 0, 0, Key::PageDown});
  EXPECT_EQ(list.selectedIndex(), std::optional<std::size_t>{7u});
  EXPECT_GT(list.scrollY(), 0.0f);

  // Keyboard End -> row 199
  list.onEvent(KeyEvent{KeyEventType::Down, 0, 0, 0, Key::End});
  EXPECT_EQ(list.selectedIndex(), std::optional<std::size_t>{199u});
  auto [f_end, l_end] = list.visibleRange();
  EXPECT_LE(f_end, 199u);
  EXPECT_GT(l_end, 199u);

  // Keyboard Home -> row 0
  list.onEvent(KeyEvent{KeyEventType::Down, 0, 0, 0, Key::Home});
  EXPECT_EQ(list.selectedIndex(), std::optional<std::size_t>{0u});
  EXPECT_FLOAT_EQ(list.scrollY(), 0.0f);

  // Wheel scroll down
  MouseEvent wheel{};
  wheel.type = MouseEventType::Wheel;
  wheel.position = {100.0f, 90.0f};
  wheel.wheel_delta = 1.0f;
  list.onEvent(wheel);
  EXPECT_GT(list.scrollY(), 0.0f);

  // Theme update & scrollbar drag
  list.setScrollY(0.0f);
  const Bounds sb = list.verticalScrollBar().bounds();
  list.onEvent(MouseEvent{MouseEventType::Down, {sb.x + 4.0f, sb.y + 4.0f}, 0, 0});
  list.onEvent(MouseEvent{MouseEventType::Move, {sb.x + 4.0f, sb.y + 40.0f}, 0, 0});
  list.onEvent(MouseEvent{MouseEventType::Up, {sb.x + 4.0f, sb.y + 40.0f}, 0, 0});
  EXPECT_GT(list.scrollY(), 0.0f);
  list.onThemeChanged(WindowTheme::preset(WindowFrameStyle::Auto, ThemeAppearance::Light));
}

TEST(TableTest, ColumnOverflowHeaderSortAndSeparatorResize) {
  Table table;
#if REFLET_HAS_DEBUG_METADATA
  EXPECT_EQ(table.debugTypeName(), "Table");
#else
  EXPECT_TRUE(table.debugTypeName().empty());
#endif
  table.bounds(0.0f, 0.0f, 600.0f, 300.0f);
  table.setHeaderHeight(34.0f);
  table.setRowHeight(28.0f);
  table.setRowCount(10000);

  // Add 20 columns (> kInlineColumns = 16)
  for (int i = 0; i < 20; ++i) {
    table.addColumn(TableColumn{
        .title = (i == 19) ? "Col19" : "Col",
        .width = 100.0f,
        .min_width = 45.0f,
        .align = Alignment::Left,
        .sortable = true,
        .resizable = true,
    });
  }
  EXPECT_EQ(table.columnCount(), 20u);
  EXPECT_EQ(table.column(19).title, "Col19");
  EXPECT_FLOAT_EQ(table.column(19).width, 100.0f);
  EXPECT_TRUE(table.horizontalScrollBar().isActive());
  EXPECT_TRUE(table.verticalScrollBar().isActive());

  // Sort toggling on column 1 (x in [100, 200), y = 15)
  std::size_t sorted_col = 999u;
  TableSortDirection sorted_dir = TableSortDirection::None;
  table.setSortCallback([&](std::size_t c, TableSortDirection d) {
    sorted_col = c;
    sorted_dir = d;
  });

  MouseEvent click_col1{};
  click_col1.type = MouseEventType::Down;
  click_col1.button = 0;
  click_col1.position = {150.0f, 15.0f};

  table.onEvent(click_col1);
  EXPECT_EQ(table.sortColumn(), std::optional<std::size_t>{1u});
  EXPECT_EQ(table.sortDirection(), TableSortDirection::Ascending);
  EXPECT_EQ(sorted_col, 1u);
  EXPECT_EQ(sorted_dir, TableSortDirection::Ascending);

  table.onEvent(click_col1);
  EXPECT_EQ(table.sortColumn(), std::optional<std::size_t>{1u});
  EXPECT_EQ(table.sortDirection(), TableSortDirection::Descending);
  EXPECT_EQ(sorted_dir, TableSortDirection::Descending);

  table.onEvent(click_col1);
  EXPECT_EQ(table.sortColumn(), std::nullopt);
  EXPECT_EQ(table.sortDirection(), TableSortDirection::None);
  EXPECT_EQ(sorted_dir, TableSortDirection::None);

  // Separator cursor & drag resize on column 0 right edge (x = 100, y = 15)
  EXPECT_EQ(table.cursorAt(Point(100.0f, 15.0f)), CursorStyle::ResizeH);

  MouseEvent drag_start{MouseEventType::Down, {100.0f, 15.0f}, 0, 0};
  table.onEvent(drag_start);

  MouseEvent drag_wider{MouseEventType::Move, {160.0f, 15.0f}, 0, 0};
  table.onEvent(drag_wider);
  EXPECT_FLOAT_EQ(table.column(0).width, 160.0f);

  // Attempt to drag smaller than min_width (45.0f) -> clamped
  MouseEvent drag_narrow{MouseEventType::Move, {10.0f, 15.0f}, 0, 0};
  table.onEvent(drag_narrow);
  EXPECT_FLOAT_EQ(table.column(0).width, 45.0f);

  MouseEvent drag_end{MouseEventType::Up, {10.0f, 15.0f}, 0, 0};
  table.onEvent(drag_end);

  // Row click selection in body (y = 34 + 28 + 10 = 72 -> row 1)
  MouseEvent click_row1{MouseEventType::Down, {80.0f, 72.0f}, 0, 0};
  table.onEvent(click_row1);
  EXPECT_EQ(table.selectedRow(), std::optional<std::size_t>{1u});

  // Keyboard navigation & theme update
  table.onEvent(KeyEvent{KeyEventType::Down, 0, 0, 0, Key::Down});
  EXPECT_EQ(table.selectedRow(), std::optional<std::size_t>{2u});
  table.onEvent(KeyEvent{KeyEventType::Down, 0, 0, 0, Key::Home});
  EXPECT_EQ(table.selectedRow(), std::optional<std::size_t>{0u});
  table.onThemeChanged(WindowTheme::preset(WindowFrameStyle::Auto, ThemeAppearance::Dark));

  // Zero-alloc virtualized draw
  std::size_t cells_drawn = 0;
  table.setCellDrawCallback([&](Canvas& canvas, std::size_t /*row*/, std::size_t /*col*/, const Bounds& cell_bounds,
                                bool /*selected*/, bool /*hovered*/) {
    ++cells_drawn;
    canvas.color(palette::kSurfaceChip).rect(cell_bounds);
  });

  Canvas canvas;
  {
    SCOPED_ZERO_ALLOC_GUARD();
    table.draw(canvas);
  }
  EXPECT_GT(cells_drawn, 0u);
  EXPECT_LT(cells_drawn, 150u);  // Only visible rows x visible columns drawn out of 10,000 x 20
  EXPECT_GT(canvas.instanceCount(), 0u);
}

TEST(TreeViewTest, HierarchyExpandCollapseNavigationAndZeroAllocDraw) {
  TreeView tree;
#if REFLET_HAS_DEBUG_METADATA
  EXPECT_EQ(tree.debugTypeName(), "TreeView");
#else
  EXPECT_TRUE(tree.debugTypeName().empty());
#endif
  tree.bounds(0.0f, 0.0f, 320.0f, 240.0f);
  tree.setRowHeight(28.0f);
  tree.setIndentWidth(18.0f);

  const TreeNodeId root_a = tree.addNode(kInvalidNode, "src");
  const TreeNodeId child_a1 = tree.addNode(root_a, "canvas.cpp");
  const TreeNodeId child_a2 = tree.addNode(root_a, "frame");
  const TreeNodeId grand_a2_1 = tree.addNode(child_a2, "frame.h");
  const TreeNodeId root_b = tree.addNode(kInvalidNode, "tests");

  EXPECT_EQ(tree.nodeCount(), 5u);
  // Initially roots are collapsed -> only 2 visible rows ("src", "tests")
  EXPECT_EQ(tree.visibleRowCount(), 2u);
  EXPECT_EQ(tree.visibleRowAt(0).id, root_a);
  EXPECT_EQ(tree.visibleRowAt(0).depth, 0u);
  EXPECT_EQ(tree.visibleRowAt(1).id, root_b);

  // Click chevron of root_a (x = 8 + 8 = 16, y = 14) -> expands root_a
  bool last_toggle_expanded = false;
  tree.setOnToggle([&](TreeNodeId /*id*/, bool expanded) { last_toggle_expanded = expanded; });
  tree.onEvent(MouseEvent{MouseEventType::Down, {16.0f, 14.0f}, 0, 0});
  EXPECT_TRUE(tree.isExpanded(root_a));
  EXPECT_TRUE(last_toggle_expanded);
  EXPECT_EQ(tree.visibleRowCount(), 4u);  // src, canvas.cpp, frame, tests
  EXPECT_EQ(tree.visibleRowAt(1).id, child_a1);
  EXPECT_EQ(tree.visibleRowAt(1).depth, 1u);
  EXPECT_EQ(tree.visibleRowAt(2).id, child_a2);
  EXPECT_EQ(tree.visibleRowAt(2).depth, 1u);

  // Click on row label of child_a2 (row index 2 -> y = 2*28 + 14 = 70, x = 80) -> selects child_a2
  TreeNodeId last_selected = kInvalidNode;
  tree.setOnSelect([&](TreeNodeId id) { last_selected = id; });
  tree.onEvent(MouseEvent{MouseEventType::Down, {80.0f, 70.0f}, 0, 0});
  EXPECT_EQ(tree.selectedNode(), child_a2);
  EXPECT_EQ(last_selected, child_a2);

  // Keyboard Right expands child_a2 -> 5 visible rows
  tree.onEvent(KeyEvent{KeyEventType::Down, 0, 0, 0, Key::Right});
  EXPECT_TRUE(tree.isExpanded(child_a2));
  EXPECT_EQ(tree.visibleRowCount(), 5u);
  EXPECT_EQ(tree.visibleRowAt(3).id, grand_a2_1);
  EXPECT_EQ(tree.visibleRowAt(3).depth, 2u);

  // Keyboard Right again moves selection into first child (grand_a2_1)
  tree.onEvent(KeyEvent{KeyEventType::Down, 0, 0, 0, Key::Right});
  EXPECT_EQ(tree.selectedNode(), grand_a2_1);

  // Keyboard Left on leaf moves selection to parent (child_a2)
  tree.onEvent(KeyEvent{KeyEventType::Down, 0, 0, 0, Key::Left});
  EXPECT_EQ(tree.selectedNode(), child_a2);

  // Keyboard Left on expanded parent collapses it
  tree.onEvent(KeyEvent{KeyEventType::Down, 0, 0, 0, Key::Left});
  EXPECT_FALSE(tree.isExpanded(child_a2));
  EXPECT_EQ(tree.visibleRowCount(), 4u);

  // Keyboard Down -> moves from child_a2 (vis 2) to root_b (vis 3)
  tree.onEvent(KeyEvent{KeyEventType::Down, 0, 0, 0, Key::Down});
  EXPECT_EQ(tree.selectedNode(), root_b);

  // Zero-alloc draw
  Canvas canvas;
  {
    SCOPED_ZERO_ALLOC_GUARD();
    tree.draw(canvas);
  }
  EXPECT_GT(canvas.instanceCount(), 0u);

  tree.clear();
  EXPECT_EQ(tree.nodeCount(), 0u);
  EXPECT_EQ(tree.visibleRowCount(), 0u);
}

TEST(TreeViewTest, OverflowMoreThan128NodesAndVisibleRows) {
  TreeView tree;
  tree.bounds(0.0f, 0.0f, 300.0f, 280.0f);
  tree.setRowHeight(28.0f);

  const TreeNodeId root = tree.addNode(kInvalidNode, "Root");
  for (int i = 0; i < 140; ++i) {
    tree.addNode(root, "Child");
  }
  EXPECT_EQ(tree.nodeCount(), 141u);
  EXPECT_EQ(tree.visibleRowCount(), 1u);

  tree.setExpanded(root, true);
  EXPECT_EQ(tree.visibleRowCount(), 141u);
  EXPECT_EQ(tree.visibleRowAt(140).depth, 1u);

  Canvas canvas;
  {
    SCOPED_ZERO_ALLOC_GUARD();
    tree.draw(canvas);
  }
  EXPECT_GT(canvas.instanceCount(), 0u);

  tree.clear();
  EXPECT_EQ(tree.nodeCount(), 0u);
  EXPECT_EQ(tree.visibleRowCount(), 0u);
}

TEST(DataViewsTextAtlasTest, DrawLabelsWithCpuFontAtlasZeroAlloc) {
#if !(defined(REFLET_HAS_FREETYPE) && REFLET_HAS_FREETYPE) && \
    !(defined(REFLET_HAS_MSDF_RUNTIME_GEN) && REFLET_HAS_MSDF_RUNTIME_GEN)
  GTEST_SKIP() << "Requires FreeType or runtime MSDF generation";
#else
  FontAtlas atlas;
  ASSERT_TRUE(reflet::test::initTestFont(atlas, false, 512));
  Font font(&atlas, 13.0f);

  VirtualListView list;
  list.bounds(0.0f, 0.0f, 260.0f, 120.0f);
  list.setRowHeight(30.0f);
  list.setFont(font);
  list.setItemCount(50);
  list.setLabelProvider([](std::size_t idx) -> std::string_view {
    static constexpr std::array<std::string_view, 3> kLabels = {"Alpha", "Beta", "Gamma"};
    return kLabels[idx % kLabels.size()];
  });

  Table table;
  table.bounds(0.0f, 0.0f, 300.0f, 140.0f);
  table.setFont(font);
  table.addColumn(TableColumn{.title = "Name", .width = 140.0f});
  table.addColumn(TableColumn{.title = "Value", .width = 140.0f});
  table.setRowCount(20);
  table.setCellTextCallback(
      [](std::size_t /*row*/, std::size_t col) -> std::string_view { return (col == 0) ? "Item" : "42"; });

  TreeView tree;
  tree.bounds(0.0f, 0.0f, 260.0f, 140.0f);
  tree.setFont(font);
  const TreeNodeId r = tree.addNode(kInvalidNode, "Root");
  tree.addNode(r, "Child");
  tree.setExpanded(r, true);

  Canvas canvas;
  // Warm glyph rasterization once into FontAtlas before verifying steady-state zero-alloc draw.
  list.draw(canvas);
  table.draw(canvas);
  tree.draw(canvas);

  {
    SCOPED_ZERO_ALLOC_GUARD();
    list.draw(canvas);
    table.draw(canvas);
    tree.draw(canvas);
  }

  EXPECT_GT(canvas.glyphCount(), 0u);
  atlas.shutdown();
#endif
}

TEST(VirtualListViewTest, VariableRowHeightsFenwickScrollAndVisibleRange) {
  VirtualListView list;
  list.bounds(0.0f, 0.0f, 240.0f, 100.0f);
  list.setRowHeight(20.0f);
  list.setItemCount(6);
  EXPECT_FALSE(list.hasVariableRowHeights());

  // Make row 1 taller (60px) and row 3 taller (40px):
  // cumulative offsets: [0..20), [20..80), [80..100), [100..140), [140..160), [160..180)
  list.setRowHeightAt(1, 60.0f);
  list.setRowHeightAt(3, 40.0f);
  EXPECT_TRUE(list.hasVariableRowHeights());
  EXPECT_FLOAT_EQ(list.rowHeightAt(0), 20.0f);
  EXPECT_FLOAT_EQ(list.rowHeightAt(1), 60.0f);
  EXPECT_FLOAT_EQ(list.rowHeightAt(3), 40.0f);
  EXPECT_FLOAT_EQ(list.maxScrollY(), 80.0f);

  auto [f0, l0] = list.visibleRange();
  EXPECT_EQ(f0, 0u);
  EXPECT_EQ(l0, 3u);

  list.scrollToIndex(4);
  EXPECT_FLOAT_EQ(list.scrollY(), 60.0f);
  auto [f1, l1] = list.visibleRange();
  EXPECT_LE(f1, 4u);
  EXPECT_GT(l1, 4u);

  // Resizing keeps prefix heights intact.
  list.setItemCount(8);
  EXPECT_FLOAT_EQ(list.rowHeightAt(1), 60.0f);
  EXPECT_FLOAT_EQ(list.rowHeightAt(7), 20.0f);

  // Variable-height draw stays allocation-free.
  list.setRowDrawCallback([](Canvas& canvas, std::size_t /*index*/, const Bounds& rb, bool /*sel*/, bool /*hov*/) {
    canvas.color(palette::kSurfaceChip).rect(rb);
  });
  Canvas canvas;
  {
    SCOPED_ZERO_ALLOC_GUARD();
    list.draw(canvas);
  }
  EXPECT_GT(canvas.instanceCount(), 0u);
}

TEST(VirtualListViewTest, StableKeySelectionAndAnchorPreservationUI33UI34UI35) {
  std::vector<uint64_t> ids = {101u, 102u, 103u, 104u, 105u, 106u};
  VirtualListView list;
  list.bounds(0.0f, 0.0f, 240.0f, 96.0f);
  list.setRowHeight(32.0f);
  list.setKeyProvider([&ids](std::size_t idx) -> uint64_t { return idx < ids.size() ? ids[idx] : 0u; });
  list.setItemCount(ids.size());

  list.setSelectedIndex(2u);
  EXPECT_EQ(list.selectedKey(), 103u);

  // Insert two items above the selected row and reconcile by stable key.
  ids.insert(ids.begin(), {99u, 100u});
  list.setItemCount(ids.size());
  EXPECT_TRUE(list.reconcileSelectionByKey());
  EXPECT_EQ(list.selectedIndex(), 4u);
  EXPECT_EQ(list.selectedKey(), 103u);

  // Capture top-visible anchor, grow height of an earlier row above viewport, and restore anchor.
  list.setVariableRowHeights(true);
  list.setScrollY(128.0f);  // top row = index 4 (id 103), offset 0
  const auto anchor = list.captureScrollAnchor();
  EXPECT_TRUE(anchor.valid);
  EXPECT_EQ(anchor.key, 103u);
  list.setRowHeightAt(0u, 80.0f);
  list.restoreScrollAnchor(anchor);
  EXPECT_FLOAT_EQ(list.scrollY(), 176.0f);  // shifted exactly by +48px

  // Delete selected item and verify key reconciliation clears stale selection cleanly.
  ids.erase(ids.begin() + 4);
  list.setItemCount(ids.size());
  EXPECT_FALSE(list.selectedIndex().has_value());
  EXPECT_FALSE(list.selectedKey().has_value());
}

TEST(Todo3AcceptanceTest, EndToEndModalInsertDeleteFocusAnchorAndSemantics) {
  struct RowItem {
    uint64_t key{0u};
    float height{28.0f};
    std::string label{};
  };
  std::vector<RowItem> rows = {
      {10u, 28.0f, "Alpha"}, {20u, 40.0f, "Beta"},    {30u, 32.0f, "Gamma — Selected"},
      {40u, 52.0f, "Delta"}, {50u, 28.0f, "Epsilon"}, {60u, 36.0f, "Zeta"},
  };

  Frame root;
  root.bounds(0.0f, 0.0f, 320.0f, 120.0f);

  VirtualListView list;
  list.bounds(0.0f, 0.0f, 320.0f, 120.0f);
  list.setRowHeight(28.0f);
  list.setVariableRowHeights(true);
  list.setKeyProvider([&rows](std::size_t idx) -> uint64_t { return idx < rows.size() ? rows[idx].key : 0u; });
  list.setLabelProvider([&rows](std::size_t idx) -> std::string_view {
    return idx < rows.size() ? std::string_view(rows[idx].label) : std::string_view{};
  });
  list.setItemCount(rows.size());
  for (std::size_t i = 0u; i < rows.size(); ++i) {
    list.setRowHeightAt(i, rows[i].height);
  }
  root.addChild(&list);

  // Focus list and select key=30 ("Gamma — Selected"), then scroll so it sits anchored.
  FocusManager focus;
  focus.setRoot(&root);
  focus.setFocus(&list);
  ASSERT_EQ(focus.focusedFrame(), &list);
  list.setSelectedIndex(2u);
  list.scrollToIndex(2u);
  const auto saved_anchor = list.captureScrollAnchor();
  ASSERT_TRUE(saved_anchor.valid);
  ASSERT_TRUE(list.selectedKey().has_value());
  EXPECT_EQ(*list.selectedKey(), 30u);

  // Set semantic label matching selected item.
  list.accessibleLabel(rows[*list.selectedIndex()].label);
  EXPECT_EQ(list.accessibleLabel(), "Gamma — Selected");

  // Open modal dialog over list with trap_focus enabled.
  OverlayLayer overlays;
  overlays.setViewportBounds(root.bounds());
  overlays.setFocusManager(&focus);

  Frame dialog;
  dialog.bounds(40.0f, 16.0f, 240.0f, 88.0f);
  dialog.accessibleRole(AccessibleRole::Container).accessibleLabel("Edit Item Dialog");
  Frame dialog_btn;
  dialog_btn.bounds(60.0f, 40.0f, 80.0f, 32.0f);
  dialog_btn.accessibleRole(AccessibleRole::Button).accessibleLabel("OK");
  dialog.addChild(&dialog_btn);

  ASSERT_TRUE(overlays.push(&dialog, OverlayOptions{
                                         .modal = true,
                                         .dismiss_on_outside_click = true,
                                         .dismiss_on_escape = true,
                                         .trap_focus = true,
                                     }));
  EXPECT_TRUE(overlays.hasModal());

  // Scenario A: insert two rows above viewport while modal is open.
  rows.insert(rows.begin(), {
                                {1u, 30.0f, "Inserted Top A"},
                                {2u, 42.0f, "Inserted Top B"},
                            });
  list.setItemCount(rows.size());
  for (std::size_t i = 0u; i < rows.size(); ++i) {
    list.setRowHeightAt(i, rows[i].height);
  }
  EXPECT_TRUE(list.reconcileSelectionByKey());
  list.restoreScrollAnchor(saved_anchor);
  ASSERT_TRUE(list.selectedIndex().has_value());
  EXPECT_EQ(*list.selectedIndex(), 4u);
  ASSERT_TRUE(list.selectedKey().has_value());
  EXPECT_EQ(*list.selectedKey(), 30u);
  EXPECT_EQ(rows[*list.selectedIndex()].label, "Gamma — Selected");

  // Close modal via pop: focus restores cleanly to live list, zero lingering captures.
  ASSERT_EQ(overlays.pop(), &dialog);
  EXPECT_FALSE(overlays.hasModal());
  EXPECT_EQ(focus.focusedFrame(), &list);
  EventRouter::cancelCaptures(root);
  EXPECT_EQ(root.mouseCapture(), nullptr);
  EXPECT_EQ(root.touchCapture(), nullptr);

  // Scenario B: open modal again, delete the selected row (key=30), and close modal.
  ASSERT_TRUE(overlays.push(&dialog, OverlayOptions{.modal = true, .trap_focus = true}));
  rows.erase(rows.begin() + 4);
  list.setItemCount(rows.size());
  for (std::size_t i = 0u; i < rows.size(); ++i) {
    list.setRowHeightAt(i, rows[i].height);
  }
  EXPECT_FALSE(list.reconcileSelectionByKey());
  EXPECT_FALSE(list.selectedIndex().has_value());
  EXPECT_FALSE(list.selectedKey().has_value());
  ASSERT_EQ(overlays.pop(), &dialog);
  EXPECT_EQ(focus.focusedFrame(), &list);
  EventRouter::cancelCaptures(root);
  EXPECT_EQ(root.mouseCapture(), nullptr);
  EXPECT_EQ(root.touchCapture(), nullptr);
}
