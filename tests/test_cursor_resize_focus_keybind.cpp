#include <reflet_kits/foundation/frames/resizable_frame.h>
#include <reflet_kits/interaction/cursor/cursor.h>
#include <reflet_kits/standard/controls/button.h>
#include <reflet_kits/standard/controls/dropdown.h>
#include <reflet_kits/standard/controls/toggle.h>
#include <reflet_kits/standard/controls/range_slider.h>
#include <reflet_kits/standard/controls/slider.h>
#include <reflet_kits/foundation/text/text_editor.h>
#include <reflet_ui/frame/overlay_layer.h>
#include <reflet_ui/input/focus_manager.h>
#include <reflet_ui/input/internal/directional_nav.h>
#include <reflet_ui/input/keybind.h>
#include <reflet_ui/interaction/cursor_style.h>

#include <gtest/gtest.h>

#include <memory>
#include <vector>

namespace {

  using namespace reflet;

  TEST(CursorAndWidgetsTests, WidgetCursorStylesAndZOrder) {
    Frame root;
    root.bounds(0.0f, 0.0f, 400.0f, 300.0f);

    Button btn("OK");
    btn.bounds(10.0f, 10.0f, 80.0f, 30.0f);

    Slider slider(0.0f, 100.0f, 50.0f);
    slider.bounds(10.0f, 50.0f, 160.0f, 22.0f);

    RangeSlider range(0.0f, 100.0f, 20.0f, 80.0f);
    range.bounds(10.0f, 80.0f, 160.0f, 22.0f);

    TextEditor editor;
    editor.bounds(10.0f, 110.0f, 160.0f, 28.0f);

    Dropdown dd;
    dd.addItems("A", "B");
    dd.bounds(10.0f, 150.0f, 140.0f, 30.0f);

    root.addChild(&btn);
    root.addChild(&slider);
    root.addChild(&range);
    root.addChild(&editor);
    root.addChild(&dd);

    EXPECT_EQ(root.cursorAt(Point(300.0f, 250.0f)), CursorStyle::Default);
    EXPECT_EQ(root.cursorAt(Point(30.0f, 25.0f)), CursorStyle::Pointer);
    EXPECT_EQ(root.cursorAt(Point(50.0f, 60.0f)), CursorStyle::ResizeH);
    EXPECT_EQ(root.cursorAt(Point(50.0f, 90.0f)), CursorStyle::ResizeH);
    EXPECT_EQ(root.cursorAt(Point(50.0f, 124.0f)), CursorStyle::Text);
    EXPECT_EQ(root.cursorAt(Point(50.0f, 165.0f)), CursorStyle::Pointer);

    btn.enabled(false);
    EXPECT_EQ(root.cursorAt(Point(30.0f, 25.0f)), CursorStyle::NotAllowed);
  }

  TEST(ResizableFrameTests, EdgeAndCornerResizeWithClamping) {
    ResizableFrame frame;
    frame.bounds(100.0f, 100.0f, 300.0f, 200.0f);
    frame.setResizeEdges(ResizeEdge::All).setEdgeThickness(10.0f).setMinSize(150.0f, 120.0f).setMaxSize(500.0f, 400.0f);

    int resize_count = 0;
    Bounds last_bounds{};
    frame.setOnResize([&](const Bounds& b) {
      ++resize_count;
      last_bounds = b;
    });

    // Cursor reporting for edges and corners
    EXPECT_EQ(frame.cursorAt(Point(400.0f, 200.0f)), CursorStyle::ResizeH);
    EXPECT_EQ(frame.cursorAt(Point(250.0f, 300.0f)), CursorStyle::ResizeV);
    EXPECT_EQ(frame.cursorAt(Point(400.0f, 300.0f)), CursorStyle::ResizeNWSE);
    EXPECT_EQ(frame.cursorAt(Point(100.0f, 300.0f)), CursorStyle::ResizeNESW);
    EXPECT_EQ(frame.cursorAt(Point(250.0f, 200.0f)), CursorStyle::Default);

    // Interior click should not hit ResizableFrame when it has no children
    EXPECT_FALSE(frame.hitTest(Point(250.0f, 200.0f)));
    EXPECT_TRUE(frame.hitTest(Point(400.0f, 300.0f)));

    // Drag BottomRight corner +80x, +50y
    MouseEvent down{};
    down.type = MouseEventType::Down;
    down.button = 0;
    down.position = Point(400.0f, 300.0f);
    frame.onEvent(down);
    EXPECT_TRUE(frame.isResizing());

    MouseEvent move{};
    move.type = MouseEventType::Move;
    move.position = Point(480.0f, 350.0f);
    frame.onEvent(move);
    EXPECT_FLOAT_EQ(frame.bounds().width, 380.0f);
    EXPECT_FLOAT_EQ(frame.bounds().height, 250.0f);
    EXPECT_GT(resize_count, 0);

    // Clamp to max size
    move.position = Point(900.0f, 900.0f);
    frame.onEvent(move);
    EXPECT_FLOAT_EQ(frame.bounds().width, 500.0f);
    EXPECT_FLOAT_EQ(frame.bounds().height, 400.0f);

    MouseEvent up{};
    up.type = MouseEventType::Up;
    up.button = 0;
    frame.onEvent(up);
    EXPECT_FALSE(frame.isResizing());
  }

  TEST(KeyBindManagerTests, RegisterTriggerAndInteractiveCapture) {
    KeyBindManager mgr;
    int count = 0;

    const std::size_t slot =
        mgr.registerBind("toggle_ui", KeyBind(Key::Insert, key_mod::kCtrl), [&count]() { ++count; });
    ASSERT_LT(slot, KeyBindManager::kMaxBinds);

    // Wrong modifiers should not trigger
    KeyEvent wrong{};
    wrong.type = KeyEventType::Down;
    wrong.key = Key::Insert;
    wrong.modifiers = key_mod::kNone;
    EXPECT_FALSE(mgr.handleKeyEvent(wrong));
    EXPECT_EQ(count, 0);

    // Exact match triggers
    KeyEvent match{};
    match.type = KeyEventType::Down;
    match.key = Key::Insert;
    match.modifiers = key_mod::kCtrl;
    EXPECT_TRUE(mgr.handleKeyEvent(match));
    EXPECT_EQ(count, 1);

    // Interactive capture rebinds slot to F4
    mgr.beginCapture(slot);
    EXPECT_TRUE(mgr.isCapturing());

    KeyEvent capture_ev{};
    capture_ev.type = KeyEventType::Down;
    capture_ev.key = Key::F4;
    capture_ev.modifiers = key_mod::kShift;
    EXPECT_TRUE(mgr.handleKeyEvent(capture_ev));
    EXPECT_FALSE(mgr.isCapturing());
    EXPECT_EQ(mgr.bind(slot).key, Key::F4);
    EXPECT_EQ(mgr.bind(slot).modifiers, key_mod::kShift);
    EXPECT_EQ(count, 1);  // Capture does not fire action

    EXPECT_TRUE(mgr.handleKeyEvent(capture_ev));
    EXPECT_EQ(count, 2);
  }

  TEST(KeyBindManagerTests, ConstevalShortcutDslAndButtonStateMachine) {
    using namespace reflet::literals;

    constexpr KeyBind kPalette = "Ctrl+Shift+P"_keybind;
    static_assert(kPalette.key == Key::P);
    static_assert(kPalette.modifiers == (key_mod::kCtrl | key_mod::kShift));
    static_assert(parseKeyBind<"Alt+F4">() == KeyBind{Key::F4, key_mod::kAlt});
    static_assert(parseKeyBind<" ctrl + k ">() == KeyBind{Key::K, key_mod::kCtrl});
    static_assert(parseKeyBind<"Super+Enter">() == KeyBind{Key::Enter, key_mod::kSuper});

    KeyBindManager mgr;
    int fired = 0;
    ASSERT_LT(mgr.registerBind("palette", kPalette, [&fired]() { ++fired; }), KeyBindManager::kMaxBinds);

    KeyEvent ev{};
    ev.type = KeyEventType::Down;
    ev.key = Key::P;
    ev.modifiers = key_mod::kCtrl | key_mod::kShift;
    EXPECT_TRUE(mgr.handleKeyEvent(ev));
    EXPECT_EQ(fired, 1);

    // Verify Button Boost.SML-style state transitions (Idle/Hovered/Pressed/Disabled)
    Button btn("Go");
    btn.bounds(0.0f, 0.0f, 100.0f, 32.0f);
    int clicks = 0;
    btn.onClick([&clicks]() { ++clicks; });

    MouseEvent enter{};
    enter.type = MouseEventType::Enter;
    enter.position = {10.0f, 10.0f};
    btn.onEvent(enter);

    MouseEvent down{};
    down.type = MouseEventType::Down;
    down.position = {10.0f, 10.0f};
    btn.onEvent(down);

    MouseEvent up{};
    up.type = MouseEventType::Up;
    up.position = {10.0f, 10.0f};
    btn.onEvent(up);
    EXPECT_EQ(clicks, 1);

    // Disabling mid-press clears pressed state and suppresses release click.
    btn.onEvent(down);
    btn.enabled(false);
    btn.onEvent(up);
    EXPECT_EQ(clicks, 1);
    EXPECT_FALSE(btn.isEnabled());
    EXPECT_FALSE(btn.isFocusable());

    btn.enabled(true);
    btn.onEvent(up);
    EXPECT_EQ(clicks, 1);
    btn.onEvent(down);
    btn.onEvent(up);
    EXPECT_EQ(clicks, 2);
  }

  TEST(FocusManagerTests, TabXYFocusAndWidgetKeyboardControl) {
    Frame root;
    root.bounds(0.0f, 0.0f, 400.0f, 300.0f);

    int clicks = 0;
    Button b1("First");
    b1.bounds(20.0f, 20.0f, 100.0f, 30.0f);
    b1.onClick([&clicks]() { ++clicks; });

    Toggle t1(false);
    t1.bounds(160.0f, 20.0f, 60.0f, 22.0f);

    Slider s1(0.0f, 100.0f, 50.0f, 10.0f);
    s1.bounds(20.0f, 80.0f, 180.0f, 22.0f);

    Dropdown dd;
    dd.addItems("One", "Two", "Three");
    dd.bounds(20.0f, 130.0f, 140.0f, 32.0f);

    root.addChild(&b1);
    root.addChild(&t1);
    root.addChild(&s1);
    root.addChild(&dd);

    FocusManager fm;
    fm.setRoot(&root);

    // Tab moves to b1, Space activates it
    KeyEvent tab{};
    tab.type = KeyEventType::Down;
    tab.key = Key::Tab;
    EXPECT_TRUE(fm.handleKeyEvent(tab));
    EXPECT_EQ(fm.focusedFrame(), &b1);

    KeyEvent space{};
    space.type = KeyEventType::Down;
    space.key = Key::Space;
    EXPECT_TRUE(fm.handleKeyEvent(space));
    EXPECT_EQ(clicks, 1);

    // Right moves spatially from b1 -> t1, Space toggles t1
    KeyEvent right{};
    right.type = KeyEventType::Down;
    right.key = Key::Right;
    EXPECT_TRUE(fm.handleKeyEvent(right));
    EXPECT_EQ(fm.focusedFrame(), &t1);

    space.consumed = false;
    EXPECT_TRUE(fm.handleKeyEvent(space));
    EXPECT_TRUE(t1.isChecked());

    // Down moves to s1; Right adjusts slider instead of moving focus
    KeyEvent down{};
    down.type = KeyEventType::Down;
    down.key = Key::Down;
    EXPECT_TRUE(fm.handleKeyEvent(down));
    EXPECT_EQ(fm.focusedFrame(), &s1);

    right.consumed = false;
    EXPECT_TRUE(fm.handleKeyEvent(right));
    EXPECT_EQ(fm.focusedFrame(), &s1);
    EXPECT_FLOAT_EQ(s1.value(), 60.0f);

    // Held-key repeat via FocusManager::tick(dt) (7 frames * 0.05s > 0.32s initial delay)
    bool repeated = false;
    for (int i = 0; i < 7; ++i) {
      repeated = repeated || fm.tick(0.05f);
    }
    EXPECT_TRUE(repeated);
    EXPECT_FLOAT_EQ(s1.value(), 70.0f);
    EXPECT_TRUE(fm.tick(0.05f));
    EXPECT_FLOAT_EQ(s1.value(), 80.0f);

    KeyEvent right_up{};
    right_up.type = KeyEventType::Up;
    right_up.key = Key::Right;
    fm.handleKeyEvent(right_up);
    EXPECT_FALSE(fm.tick(0.20f));
    EXPECT_FLOAT_EQ(s1.value(), 80.0f);

    // RefletCursor GPU SDF morphing state check
    RefletCursor cursor;
    EXPECT_EQ(cursor.targetStyle(), CursorStyle::Default);
    EXPECT_FLOAT_EQ(cursor.morphProgress(), 1.0f);
    cursor.setTarget(CursorStyle::ResizeH, true);
    EXPECT_EQ(cursor.fromStyle(), CursorStyle::Default);
    EXPECT_EQ(cursor.targetStyle(), CursorStyle::ResizeH);
    EXPECT_FLOAT_EQ(cursor.morphProgress(), 0.0f);
    cursor.tick(0.016f, 18.0f);
    EXPECT_GT(cursor.morphProgress(), 0.0f);
    EXPECT_LT(cursor.morphProgress(), 1.0f);
    for (int i = 0; i < 20; ++i) {
      cursor.tick(0.016f, 18.0f);
    }
    EXPECT_FLOAT_EQ(cursor.morphProgress(), 1.0f);
    EXPECT_EQ(cursor.fromStyle(), CursorStyle::ResizeH);

    // Down moves to Dropdown; Enter opens, Down selects next, Enter commits
    down.consumed = false;
    EXPECT_TRUE(fm.handleKeyEvent(down));
    EXPECT_EQ(fm.focusedFrame(), &dd);

    KeyEvent enter{};
    enter.type = KeyEventType::Down;
    enter.key = Key::Enter;
    EXPECT_TRUE(fm.handleKeyEvent(enter));
    EXPECT_TRUE(dd.isOpen());

    down.consumed = false;
    EXPECT_TRUE(fm.handleKeyEvent(down));
    enter.consumed = false;
    EXPECT_TRUE(fm.handleKeyEvent(enter));
    EXPECT_FALSE(dd.isOpen());
    EXPECT_EQ(dd.selectedIndex(), 1u);
  }

  TEST(FocusManagerTests, ExclusiveFocusAndClickOutsideBlur) {
    Frame root;
    root.bounds(0.0f, 0.0f, 400.0f, 300.0f);

    TextEditor ed1;
    ed1.bounds(20.0f, 20.0f, 160.0f, 32.0f);

    TextEditor ed2;
    ed2.bounds(20.0f, 80.0f, 160.0f, 32.0f);

    root.addChild(&ed1);
    root.addChild(&ed2);

    FocusManager fm;
    fm.setRoot(&root);

    // Focus editor 1, then editor 2 -> editor 1 blurs and FocusManager tracks editor 2.
    ed1.setFocused(true);
    EXPECT_TRUE(ed1.isFocused());
    EXPECT_FALSE(ed2.isFocused());
    EXPECT_EQ(FocusManager::focusedFrameForRoot(&root), &ed1);

    ed2.setFocused(true);
    EXPECT_FALSE(ed1.isFocused());
    EXPECT_TRUE(ed2.isFocused());
    EXPECT_EQ(FocusManager::focusedFrameForRoot(&root), &ed2);

    // Clicking editor 1 again blurs editor 2 and routes text input to editor 1 only.
    MouseEvent down_ed1{};
    down_ed1.type = MouseEventType::Down;
    down_ed1.button = 0;
    down_ed1.position = Point(40.0f, 36.0f);
    root.dispatchMouseEvent(down_ed1);

    MouseEvent up_ed1{};
    up_ed1.type = MouseEventType::Up;
    up_ed1.button = 0;
    up_ed1.position = Point(40.0f, 36.0f);
    root.dispatchMouseEvent(up_ed1);

    EXPECT_TRUE(ed1.isFocused());
    EXPECT_FALSE(ed2.isFocused());
    EXPECT_EQ(FocusManager::focusedFrameForRoot(&root), &ed1);

    KeyEvent type_a{};
    type_a.type = KeyEventType::TextInput;
    type_a.unicode_char = 'a';
    root.dispatchKeyEvent(type_a);
    EXPECT_EQ(ed1.text(), "a");
    EXPECT_TRUE(ed2.text().empty());

    // Clicking empty space blurs editor 1 and clears FocusManager.
    MouseEvent down_empty{};
    down_empty.type = MouseEventType::Down;
    down_empty.button = 0;
    down_empty.position = Point(320.0f, 220.0f);
    root.dispatchMouseEvent(down_empty);

    EXPECT_FALSE(ed1.isFocused());
    EXPECT_FALSE(ed2.isFocused());
    EXPECT_EQ(FocusManager::focusedFrameForRoot(&root), nullptr);
  }

  // -------------------------------------------------------------------------
  // Wave 1 Tests: UI25-UI28
  // -------------------------------------------------------------------------

  TEST(FocusManagerTests, TabAndArrowOrderAt63_64_65_200TargetsUI25) {
    constexpr std::size_t kCounts[] = {63u, 64u, 65u, 200u};
    for (std::size_t n : kCounts) {
      Frame root;
      root.bounds(0.0f, 0.0f, 1000.0f, 4000.0f);
      std::vector<std::unique_ptr<Button>> btns;
      btns.reserve(n + 2u);
      for (std::size_t i = 0u; i < n; ++i) {
        auto b = std::make_unique<Button>("B");
        b->bounds(static_cast<float>((i % 10u) * 90u), static_cast<float>((i / 10u) * 40u), 80.0f, 32.0f);
        root.addChild(b.get());
        btns.push_back(std::move(b));
      }
      // Hidden and disabled nodes must be skipped cleanly.
      auto hidden = std::make_unique<Button>("Hidden");
      hidden->bounds(0.0f, 0.0f, 80.0f, 32.0f);
      hidden->visible(false);
      root.addChild(hidden.get());
      auto disabled = std::make_unique<Button>("Disabled");
      disabled->bounds(0.0f, 0.0f, 80.0f, 32.0f);
      disabled->enabled(false);
      root.addChild(disabled.get());

      FocusManager fm;
      fm.setRoot(&root);
      for (std::size_t i = 0u; i < n; ++i) {
        ASSERT_TRUE(fm.moveFocusTab(false)) << "n=" << n << " i=" << i;
        EXPECT_EQ(fm.focusedFrame(), btns[i].get());
      }
      // Wrap-around forward.
      ASSERT_TRUE(fm.moveFocusTab(false));
      EXPECT_EQ(fm.focusedFrame(), btns[0].get());
      // Reverse wrap-around.
      ASSERT_TRUE(fm.moveFocusTab(true));
      EXPECT_EQ(fm.focusedFrame(), btns[n - 1u].get());
      // Directional Right moves to neighbor (when not last in row).
      fm.setFocus(btns[0].get());
      ASSERT_TRUE(fm.moveFocusDirection(Key::Right));
      EXPECT_EQ(fm.focusedFrame(), btns[1].get());
    }
  }

  TEST(OverlayLayerTests, NestedTrapFocusModalDeleteSourceAndCallbackCloseUI26) {
    Frame root;
    root.bounds(0.0f, 0.0f, 600.0f, 400.0f);

    auto source_btn = std::make_unique<Button>("Launch");
    source_btn->bounds(20.0f, 20.0f, 100.0f, 32.0f);
    Button* source_raw = source_btn.get();
    root.addChild(source_raw);

    Frame modal_a;
    modal_a.bounds(50.0f, 50.0f, 400.0f, 300.0f);
    auto a_btn = std::make_unique<Button>("InsideA");
    a_btn->bounds(20.0f, 20.0f, 100.0f, 32.0f);
    Button* a_btn_raw = a_btn.get();
    modal_a.addChild(a_btn_raw);

    Frame modal_b;
    modal_b.bounds(100.0f, 100.0f, 260.0f, 180.0f);
    Button b_close("CloseB");
    b_close.bounds(20.0f, 20.0f, 100.0f, 32.0f);
    modal_b.addChild(&b_close);

    FocusManager fm;
    fm.setRoot(&root);
    fm.setFocus(source_raw);

    OverlayLayer overlays;
    overlays.setFocusManager(&fm);

    OverlayOptions opts_a{};
    opts_a.modal = true;
    opts_a.trap_focus = true;
    ASSERT_TRUE(overlays.push(&modal_a, std::move(opts_a)));
    EXPECT_EQ(overlays.topModal(), &modal_a);
    EXPECT_FALSE(overlays.isFocusAllowed(source_raw));
    EXPECT_TRUE(overlays.isFocusAllowed(a_btn_raw));
    fm.setFocus(a_btn_raw);
    EXPECT_EQ(fm.focusedFrame(), a_btn_raw);

    // Push nested modal_b; closing modal_b via its own key handler must not UAF Entry*.
    OverlayOptions opts_b{};
    opts_b.modal = true;
    opts_b.trap_focus = true;
    opts_b.dismiss_on_escape = false;
    bool self_close_fired = false;
    struct SelfCloseModal : public Frame {
      OverlayLayer* layer{nullptr};
      bool* fired{nullptr};
      void onEvent(const KeyEvent& ev) override {
        if (ev.type == KeyEventType::Down && ev.key == Key::Enter) {
          if (fired != nullptr) {
            *fired = true;
          }
          ev.consumed = true;
          if (layer != nullptr) {
            (void)layer->pop();
          }
        }
      }
    } self_modal;
    self_modal.layer = &overlays;
    self_modal.fired = &self_close_fired;
    self_modal.bounds(100.0f, 100.0f, 260.0f, 180.0f);
    ASSERT_TRUE(overlays.push(&self_modal, std::move(opts_b)));
    EXPECT_EQ(overlays.topModal(), &self_modal);

    // Delete modal_a's button while modal_b is on top; closing modal_b must clear focus cleanly.
    modal_a.removeChild(a_btn_raw);
    a_btn.reset();

    KeyEvent enter{};
    enter.type = KeyEventType::Down;
    enter.key = Key::Enter;
    EXPECT_TRUE(overlays.dispatchKeyEvent(enter));
    EXPECT_TRUE(self_close_fired);
    EXPECT_EQ(overlays.topModal(), &modal_a);
    EXPECT_EQ(fm.focusedFrame(), nullptr);

    // Disable source_btn before popping modal_a; restoreFocusFrom must NOT focus a disabled button.
    source_raw->enabled(false);
    EXPECT_EQ(overlays.pop(), &modal_a);
    EXPECT_EQ(overlays.topModal(), nullptr);
    EXPECT_EQ(fm.focusedFrame(), nullptr);
  }

  TEST(FocusManagerTests, NestedScrollersFocusBoundsAndModalityUI27) {
    struct OffsetContainer : public Frame {
      Point offset{};
      [[nodiscard]] Point childDrawOffset() const noexcept override {
        return offset;
      }
    };

    Frame root;
    root.bounds(0.0f, 0.0f, 800.0f, 600.0f);
    OffsetContainer outer;
    outer.bounds(0.0f, 0.0f, 400.0f, 300.0f);
    outer.offset = {-50.0f, -20.0f};
    OffsetContainer inner;
    inner.bounds(10.0f, 10.0f, 300.0f, 200.0f);
    inner.offset = {-15.0f, -30.0f};
    Button btn("Nested");
    btn.bounds(100.0f, 120.0f, 80.0f, 32.0f);

    inner.addChild(&btn);
    outer.addChild(&inner);
    root.addChild(&outer);

    const Bounds screen_b = detail::screenSpaceFocusBounds(&btn);
    EXPECT_FLOAT_EQ(screen_b.x, 35.0f);
    EXPECT_FLOAT_EQ(screen_b.y, 70.0f);

    FocusManager fm;
    fm.setRoot(&root);
    Bounds scrolled_rect{};
    Frame* scrolled_target = nullptr;
    auto cb = [&](Frame* f, const Bounds& b) noexcept {
      scrolled_target = f;
      scrolled_rect = b;
    };
    fm.setScrollIntoViewCallback(FocusManager::ScrollIntoViewCallback(cb));
    fm.setFocus(&btn, /*show_highlight=*/true);
    EXPECT_TRUE(fm.isHighlightVisible());
    EXPECT_EQ(scrolled_target, &btn);
    EXPECT_FLOAT_EQ(scrolled_rect.x, 35.0f);
    EXPECT_FLOAT_EQ(scrolled_rect.y, 70.0f);

    // Mouse hover over root does NOT clear keyboard focus highlight.
    MouseEvent hover{};
    hover.type = MouseEventType::Move;
    hover.position = {300.0f, 300.0f};
    (void)root.dispatchMouseEvent(hover);
    EXPECT_TRUE(fm.isHighlightVisible());
  }

  TEST(FocusManagerTests, CompositeFocusGroupAndModalShortcutPriorityUI28) {
    struct CompositeGroup : public Frame {
      int selected{0};
      int escaped{0};
      [[nodiscard]] bool isFocusable() const noexcept override {
        return true;
      }
      void onEvent(const KeyEvent& ev) override {
        if (ev.type != KeyEventType::Down) {
          return;
        }
        if (ev.key == Key::Right) {
          selected = (selected + 1) % 3;
          ev.consumed = true;
        } else if (ev.key == Key::Left) {
          selected = (selected + 2) % 3;
          ev.consumed = true;
        } else if (ev.key == Key::Home) {
          selected = 0;
          ev.consumed = true;
        } else if (ev.key == Key::End) {
          selected = 2;
          ev.consumed = true;
        } else if (ev.key == Key::Escape) {
          ++escaped;
          ev.consumed = true;
        }
      }
    };

    Frame root;
    root.bounds(0.0f, 0.0f, 400.0f, 300.0f);
    CompositeGroup group;
    group.bounds(10.0f, 10.0f, 200.0f, 36.0f);
    Button after("After");
    after.bounds(10.0f, 60.0f, 100.0f, 32.0f);
    root.addChildren(group, after);

    FocusManager fm;
    fm.setRoot(&root);

    // Single Tab enters group; arrows/Home/End/Escape stay inside group.
    KeyEvent tab{};
    tab.type = KeyEventType::Down;
    tab.key = Key::Tab;
    EXPECT_TRUE(fm.handleKeyEvent(tab));
    EXPECT_EQ(fm.focusedFrame(), &group);

    KeyEvent right{};
    right.type = KeyEventType::Down;
    right.key = Key::Right;
    EXPECT_TRUE(fm.handleKeyEvent(right));
    EXPECT_EQ(fm.focusedFrame(), &group);
    EXPECT_EQ(group.selected, 1);

    KeyEvent end{};
    end.type = KeyEventType::Down;
    end.key = Key::End;
    EXPECT_TRUE(fm.handleKeyEvent(end));
    EXPECT_EQ(group.selected, 2);

    KeyEvent home{};
    home.type = KeyEventType::Down;
    home.key = Key::Home;
    EXPECT_TRUE(fm.handleKeyEvent(home));
    EXPECT_EQ(group.selected, 0);

    KeyEvent esc{};
    esc.type = KeyEventType::Down;
    esc.key = Key::Escape;
    EXPECT_TRUE(fm.handleKeyEvent(esc));
    EXPECT_EQ(group.escaped, 1);

    // Next Tab moves directly to `after`.
    tab.consumed = false;
    EXPECT_TRUE(fm.handleKeyEvent(tab));
    EXPECT_EQ(fm.focusedFrame(), &after);

    // Disabled FocusManager ignores all input.
    fm.setEnabled(false);
    KeyEvent tab2{};
    tab2.type = KeyEventType::Down;
    tab2.key = Key::Tab;
    EXPECT_FALSE(fm.handleKeyEvent(tab2));
    EXPECT_EQ(fm.focusedFrame(), nullptr);
  }

}  // namespace
