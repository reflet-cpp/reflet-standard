#include <reflet_tests/internal/test_framework.h>

#include <gtest/gtest.h>

#include <reflet_graphics/canvas/canvas.h>
#include <reflet_graphics/color/color.h>
#include <reflet_graphics/color/theme.h>
#include <reflet_kits/foundation/layout/layout.h>
#include <reflet_kits/foundation/overlay/anchored_popover.h>
#include <reflet_kits/standard/containers/card.h>
#include <reflet_kits/standard/containers/context_menu.h>
#include <reflet_kits/standard/containers/toast_notification.h>
#include <reflet_kits/standard/containers/tooltip.h>
#include <reflet_kits/standard/containers/tray_menu.h>
#include <reflet_kits/standard/controls/button.h>
#include <reflet_platform/services/system_tray.h>
#include <reflet_platform/services/tray_model.h>
#include <reflet_ui/frame/frame.h>
#include <reflet_ui/frame/popup_surface.h>
#include <reflet_ui/input/events.h>

#include <array>
#include <cstddef>
#include <cstdint>

using namespace reflet;

namespace {

  class MockPopupSurfaceBridge final : public PopupSurfaceBridge {
   public:
    static constexpr std::size_t kMaxPopups = 16;

    struct Slot {
      bool active{false};
      Frame* content{nullptr};
      PopupSurfaceDesc desc{};
    };

    bool supports_multiwindow{true};
    Bounds parent_screen_bounds{100.0f, 100.0f, 800.0f, 600.0f};
    Bounds work_area{0.0f, 0.0f, 1920.0f, 1080.0f};
    std::array<Slot, kMaxPopups> slots{};
    std::size_t open_calls{0};
    std::size_t update_calls{0};
    std::size_t close_calls{0};

    [[nodiscard]] bool supportsMultiWindowPopups() const noexcept override {
      return supports_multiwindow;
    }

    [[nodiscard]] PopupHandle openPopup(Frame* content_root, const PopupSurfaceDesc& desc) noexcept override {
      ++open_calls;
      for (std::size_t i = 0; i < kMaxPopups; ++i) {
        if (!slots[i].active) {
          slots[i].active = true;
          slots[i].content = content_root;
          slots[i].desc = desc;
          return static_cast<PopupHandle>(i);
        }
      }
      return kInvalidPopupHandle;
    }

    void updatePopupBounds(PopupHandle handle, const Bounds& screen_bounds) noexcept override {
      ++update_calls;
      if (handle < kMaxPopups && slots[handle].active) {
        slots[handle].desc.screen_bounds = screen_bounds;
      }
    }

    void closePopup(PopupHandle handle) noexcept override {
      ++close_calls;
      if (handle < kMaxPopups && slots[handle].active) {
        slots[handle].active = false;
        slots[handle].content = nullptr;
      }
    }

    [[nodiscard]] bool isPopupOpen(PopupHandle handle) const noexcept override {
      return handle < kMaxPopups && slots[handle].active;
    }

    [[nodiscard]] Point parentClientToScreen(Point client_pt) const noexcept override {
      return Point(parent_screen_bounds.x + client_pt.x, parent_screen_bounds.y + client_pt.y);
    }

    [[nodiscard]] Bounds parentScreenBounds() const noexcept override {
      return parent_screen_bounds;
    }

    [[nodiscard]] Bounds monitorWorkArea(Point /*screen_hint*/) const noexcept override {
      return work_area;
    }

    [[nodiscard]] std::size_t activePopupCount() const noexcept {
      std::size_t count = 0;
      for (const Slot& s : slots) {
        if (s.active) {
          ++count;
        }
      }
      return count;
    }
  };

  // Compile-time verification of constexpr solvePopoverPlacement across placements and flips.
  constexpr Bounds kCtWorkArea{0.0f, 0.0f, 1920.0f, 1080.0f};
  constexpr SolvedPlacement kCtBottomStart = solvePopoverPlacement(Bounds(200.0f, 200.0f, 100.0f, 32.0f),
                                                                   Point(180.0f, 120.0f),
                                                                   kCtWorkArea,
                                                                   PopoverPlacement::BottomStart,
                                                                   6.0f);
  static_assert(kCtBottomStart.resolved_placement == PopoverPlacement::BottomStart);
  static_assert(!kCtBottomStart.flipped);
  static_assert(kCtBottomStart.bounds.x == 200.0f);
  static_assert(kCtBottomStart.bounds.y == 238.0f);

  constexpr SolvedPlacement kCtBottomFlip = solvePopoverPlacement(Bounds(200.0f, 1020.0f, 100.0f, 32.0f),
                                                                  Point(180.0f, 120.0f),
                                                                  kCtWorkArea,
                                                                  PopoverPlacement::BottomStart,
                                                                  6.0f);
  static_assert(kCtBottomFlip.flipped);
  static_assert(kCtBottomFlip.resolved_placement == PopoverPlacement::TopStart);
  static_assert(kCtBottomFlip.bounds.y == 894.0f);

  constexpr SolvedPlacement kCtOuterDockFlip = solvePopoverPlacement(Bounds(1600.0f, 100.0f, 300.0f, 500.0f),
                                                                     Point(260.0f, 400.0f),
                                                                     kCtWorkArea,
                                                                     PopoverPlacement::OuterRightDock,
                                                                     8.0f);
  static_assert(kCtOuterDockFlip.flipped);
  static_assert(kCtOuterDockFlip.resolved_placement == PopoverPlacement::OuterLeftDock);
  static_assert(kCtOuterDockFlip.bounds.x == 1332.0f);

}  // namespace

TEST(ContextMenuTest, ComposableHeaderPillSubmenuCascadeAndKeyboardNav) {
  MockPopupSurfaceBridge bridge;
  bridge.parent_screen_bounds = Bounds(100.0f, 100.0f, 800.0f, 600.0f);

  Frame host;
  host.bounds(0.0f, 0.0f, 800.0f, 600.0f);

  // Floating Telegram-like reaction/quick-action pill bar.
  RowLayout reaction_pill(4.0f);
  Button react_like("👍");
  Button react_fire("🔥");
  react_like.fixedSize(42.0f, 30.0f);
  react_fire.fixedSize(42.0f, 30.0f);
  reaction_pill.setPadding(Edges::all(4.0f));
  reaction_pill.addChildren(react_like, react_fire);

  bool sub_action_fired = false;
  ContextMenu submenu;
  submenu.addAction("Pin to Top", [&]() { sub_action_fired = true; });
  submenu.addAction("Archive", []() {});

  bool copy_fired = false;
  bool mute_state = false;
  ContextMenu menu;
  menu.bridge(&bridge)
      .overflowMode(PopupOverflowMode::MultiWindowAuto)
      .headerFrame(&reaction_pill, 8.0f)
      .addAction("Copy Link", "Ctrl+C", [&]() { copy_fired = true; })
      .addToggle("Mute Alerts", false, [&](bool checked) { mute_state = checked; })
      .addSeparator()
      .addSubmenu("More Options", &submenu)
      .addAction("Delete", "Del", []() {}, true);

  Canvas canvas;

  {
    SCOPED_ZERO_ALLOC_GUARD();

    // Open near right edge of parent window so it spills into an out-of-window popup.
    EXPECT_TRUE(menu.openAt(Point(740.0f, 220.0f), &host));
    EXPECT_TRUE(menu.isOpen());
    EXPECT_TRUE(menu.popover().isUsingMultiWindowPopup());
    // Header frame automatically switches container to chromeless with transparent gap.
    EXPECT_TRUE(menu.popover().isChromeless());
    EXPECT_GE(menu.menuCardBounds().y, reaction_pill.bounds().bottom() + 7.5f);

    // Navigate with Down -> item 0 ("Copy Link"), Down -> item 1 ("Mute Alerts"),
    // Down -> skips Separator -> item 3 ("More Options" submenu), Right -> opens submenu!
    menu.onEvent(KeyEvent{KeyEventType::Down, 0, 0, 0, Key::Down});
    EXPECT_EQ(menu.hoveredIndex(), 0u);

    menu.onEvent(KeyEvent{KeyEventType::Down, 0, 0, 0, Key::Down});
    EXPECT_EQ(menu.hoveredIndex(), 1u);
    menu.onEvent(KeyEvent{KeyEventType::Down, 0, 0, 0, Key::Enter});
    EXPECT_TRUE(mute_state);
    EXPECT_TRUE(menu.isItemChecked(1u));

    menu.onEvent(KeyEvent{KeyEventType::Down, 0, 0, 0, Key::Down});
    EXPECT_EQ(menu.hoveredIndex(), 3u);
    menu.onEvent(KeyEvent{KeyEventType::Down, 0, 0, 0, Key::Right});
    EXPECT_TRUE(submenu.isOpen());
    EXPECT_TRUE(submenu.popover().isUsingMultiWindowPopup());
    EXPECT_EQ(submenu.hoveredIndex(), 0u);

    // Draw & tick both menus under zero-alloc guard.
    menu.tick(0.016f);
    menu.draw(canvas);
    submenu.draw(canvas);

    // Left closes submenu without closing parent menu.
    menu.onEvent(KeyEvent{KeyEventType::Down, 0, 0, 0, Key::Left});
    EXPECT_FALSE(submenu.isOpen());
    EXPECT_EQ(menu.activeSubmenu(), nullptr);
    EXPECT_TRUE(menu.isOpen());

    // Re-open submenu via Right and activate submenu action -> closes entire cascade.
    menu.onEvent(KeyEvent{KeyEventType::Down, 0, 0, 0, Key::Right});
    EXPECT_TRUE(submenu.isOpen());
    menu.onEvent(KeyEvent{KeyEventType::Down, 0, 0, 0, Key::Enter});
    EXPECT_TRUE(sub_action_fired);
    EXPECT_FALSE(submenu.isOpen());
    EXPECT_FALSE(menu.isOpen());

    // Re-open and test direct action trigger via Up/Down + Enter.
    EXPECT_TRUE(menu.openAt(Point(100.0f, 100.0f), &host));
    menu.onEvent(KeyEvent{KeyEventType::Down, 0, 0, 0, Key::Down});
    menu.onEvent(KeyEvent{KeyEventType::Down, 0, 0, 0, Key::Enter});
    EXPECT_TRUE(copy_fired);
    EXPECT_FALSE(menu.isOpen());
  }
}

TEST(SystemTooltipTest, HoverDelayEdgeSpillAndCustomContentFrame) {
  MockPopupSurfaceBridge bridge;
  Frame host;
  host.bounds(0.0f, 0.0f, 800.0f, 600.0f);

  Button target("Edge Button");
  target.bounds(730.0f, 12.0f, 64.0f, 28.0f);

  RowLayout custom_preview(6.0f);
  Button badge("PRO");
  badge.fixedSize(46.0f, 22.0f);
  custom_preview.setPadding(Edges::all(6.0f));
  custom_preview.addChild(&badge);

  SystemTooltip tooltip;
  tooltip.bridge(&bridge)
      .hoverDelay(0.30f)
      .placement(PopoverPlacement::RightStart)
      .setTitle("Inspector")
      .setText("Detailed preview outside edge")
      .attachTarget(&target, &host);

  Canvas canvas;

  {
    SCOPED_ZERO_ALLOC_GUARD();

    // Hover before delay expires -> stays hidden.
    tooltip.tick(0.15f, Point(750.0f, 24.0f), true);
    EXPECT_FALSE(tooltip.isOpen());

    // Hover past delay -> opens as non-focusable out-of-window popup near edge.
    tooltip.tick(0.20f, Point(750.0f, 24.0f), true);
    EXPECT_TRUE(tooltip.isOpen());
    EXPECT_TRUE(tooltip.popover().isUsingMultiWindowPopup());
    const PopupHandle h = tooltip.popover().activePopupHandle();
    EXPECT_FALSE(bridge.slots[h].desc.focusable);
    EXPECT_FALSE(bridge.slots[h].desc.auto_dismiss_outside);

    tooltip.draw(canvas);

    // Moving cursor away hides immediately.
    tooltip.tick(0.016f, Point(100.0f, 100.0f), false);
    EXPECT_FALSE(tooltip.isOpen());

    // Swap in a composable custom Frame slot.
    tooltip.contentFrame(&custom_preview);
    EXPECT_TRUE(tooltip.showFor(target.bounds(), &host));
    EXPECT_TRUE(tooltip.isOpen());
    EXPECT_GT(badge.width(), 0.0f);
    tooltip.draw(canvas);
    tooltip.hide();
    EXPECT_FALSE(tooltip.isOpen());
  }
}

TEST(ToastNotificationCenterTest, PushExpireCustomFrameAndScreenOverlay) {
  MockPopupSurfaceBridge bridge;
  Frame host;
  host.bounds(0.0f, 0.0f, 800.0f, 600.0f);

  RowLayout custom_row(4.0f);
  Button custom_btn("Retry");
  custom_btn.fixedSize(72.0f, 24.0f);
  custom_row.addChild(&custom_btn);

  bool action_clicked = false;
  ToastNotificationCenter center;
  center.bridge(&bridge).anchorCorner(PopoverPlacement::BottomEnd).useScreenOverlay(true);

  Canvas canvas;

  {
    SCOPED_ZERO_ALLOC_GUARD();

    center.push(
        "Build Complete", "All targets compiled.", ToastSeverity::Success, 1.5f, [&]() { action_clicked = true; },
        "Open");
    center.pushCustom(&custom_row, 280.0f, 60.0f, ToastSeverity::Warning, 3.0f);
    EXPECT_EQ(center.activeCount(), 2u);
    EXPECT_TRUE(center.isUsingScreenOverlayPopup());

    center.draw(canvas);

    // Click the action button on toast 0.
    const Bounds action_b = center.actionBounds(0u);
    MouseEvent click_action{MouseEventType::Down, action_b.center()};
    center.onEvent(click_action);
    EXPECT_TRUE(click_action.consumed);
    EXPECT_TRUE(action_clicked);
    EXPECT_EQ(center.activeCount(), 1u);

    // Tick remaining custom toast until expiration.
    center.tick(1.5f);
    EXPECT_EQ(center.activeCount(), 1u);
    center.tick(1.6f);
    EXPECT_EQ(center.activeCount(), 0u);
    EXPECT_FALSE(center.isUsingScreenOverlayPopup());

    // Test kMaxToasts eviction + clear in in-window mode.
    center.useScreenOverlay(false).attachHost(&host);
    for (std::size_t i = 0; i < ToastNotificationCenter::kMaxToasts + 2u; ++i) {
      center.push("Notice", "Zero-alloc item", ToastSeverity::Info, 4.0f);
    }
    EXPECT_EQ(center.activeCount(), ToastNotificationCenter::kMaxToasts);
    center.clear();
    EXPECT_EQ(center.activeCount(), 0u);
  }
}

TEST(SystemTrayIntegrationTest, TrayModelIconTrayMenuWidgetAndCustomRefletPopupClick) {
  MockPopupSurfaceBridge bridge;
  std::array<uint8_t, 32 * 32 * 4> rgba{};
  std::array<uint8_t, 32 * 32 * 4> argb_be{};
  std::array<uint8_t, 32 * 32 * 4> bgra{};

  bool action_triggered = false;
  bool toggle_triggered = false;
  TrayMenuModel model;
  model.addHeader("Reflet Suite")
      .addAction(
          101u, "Show Window", [&]() { action_triggered = true; }, "Ctrl+W")
      .addToggle(102u, "Auto-Hide", true, [&]() { toggle_triggered = true; })
      .addBadgedAction(103u, "Status", palette::kStatusOnline)
      .addSeparator()
      .addAction(104u, "Quit", {}, "Ctrl+Q", true);

  RowLayout header_slot(4.0f);
  Button quick_btn("Quick");
  quick_btn.fixedSize(80.0f, 26.0f);
  header_slot.addChild(&quick_btn);

  TrayMenuWidget tray_menu("Reflet Tray", TrayStatus::Active);
  uint32_t last_triggered_id = 0;
  tray_menu.setMenuWidth(260.0f)
      .setEdgeStripe(EdgeStripeSide::Left, 3.0f, palette::kAccentPrimary)
      .headerFrame(&header_slot)
      .onItemTriggered([&](uint32_t id) { last_triggered_id = id; });

  SystemTray tray;
  tray.appId("reflet.test.tray")
      .title("Reflet Tray")
      .tooltip("Reflet Desktop")
      .status(TrayStatus::Active)
      .design(TrayMenuDesign::CustomReflet)
      .popupBridge(&bridge);

  tray_menu.bindToTray(tray, &model);

  bool context_notified = false;
  tray.onContextMenu([&](Point) { context_notified = true; });

  Canvas canvas;

  {
    SCOPED_ZERO_ALLOC_GUARD();

    TrayIconBitmap::generateDefaultIcon(rgba);
    TrayIconBitmap::convertRgbaToArgbBigEndian(rgba.data(), argb_be.data(), 32u * 32u);
    TrayIconBitmap::convertRgbaToBgra(rgba.data(), bgra.data(), 32u * 32u);
    EXPECT_EQ(argb_be[0], rgba[3]);
    EXPECT_EQ(bgra[0], rgba[2]);

    tray.simulateContextMenu(Point(1850.0f, 1040.0f));
    EXPECT_TRUE(context_notified);
    EXPECT_TRUE(tray.isCustomPopupOpen());
    EXPECT_NE(tray.activePopupHandle(), kInvalidPopupHandle);
    EXPECT_EQ(bridge.slots[tray.activePopupHandle()].content, &tray_menu);
    EXPECT_LE(bridge.slots[tray.activePopupHandle()].desc.screen_bounds.right(), 1920.0f);
    EXPECT_LE(bridge.slots[tray.activePopupHandle()].desc.screen_bounds.bottom(), 1080.0f);

    tray_menu.onTick(0.016f);
    tray_menu.draw(canvas);

    // Navigate with Down -> skips Header -> item 1 (id 101u "Show Window"), Down -> item 2 (102u Toggle).
    tray_menu.onEvent(KeyEvent{KeyEventType::Down, 0, 0, 0, Key::Down});
    EXPECT_EQ(tray_menu.hoveredIndex(), 1u);
    tray_menu.onEvent(KeyEvent{KeyEventType::Down, 0, 0, 0, Key::Down});
    EXPECT_EQ(tray_menu.hoveredIndex(), 2u);
    tray_menu.onEvent(KeyEvent{KeyEventType::Down, 0, 0, 0, Key::Enter});
    EXPECT_TRUE(toggle_triggered);
    EXPECT_EQ(last_triggered_id, 102u);
    EXPECT_FALSE(tray_menu.menuModel().findById(102u)->checked);
    EXPECT_TRUE(tray.isCustomPopupOpen());

    // Move Up to "Show Window" (101u) and press Enter -> fires action AND auto-closes popup.
    tray_menu.onEvent(KeyEvent{KeyEventType::Down, 0, 0, 0, Key::Up});
    EXPECT_EQ(tray_menu.hoveredIndex(), 1u);
    tray_menu.onEvent(KeyEvent{KeyEventType::Down, 0, 0, 0, Key::Enter});
    EXPECT_TRUE(action_triggered);
    EXPECT_EQ(last_triggered_id, 101u);
    EXPECT_FALSE(tray.isCustomPopupOpen());

    // Second context-menu open + close toggle check.
    tray.simulateContextMenu(Point(1850.0f, 1040.0f));
    EXPECT_TRUE(tray.isCustomPopupOpen());
    tray.simulateContextMenu(Point(1850.0f, 1040.0f));
    EXPECT_FALSE(tray.isCustomPopupOpen());
  }
}

