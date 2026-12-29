#include "kit_test_common.h"

namespace reflet::test {

  namespace {

    // Private tags and fixtures for intrusive ScopedObserver unit tests.
    struct PriorityTestTag : reflet::EventTag<void(int*)> {};
    struct SelfDetachTestTag : reflet::EventTag<void()> {};
    struct NextDetachTestTag : reflet::EventTag<void()> {};
    struct ScopeTestTag : reflet::EventTag<void()> {};
    struct KitBridgeEventTag : reflet::EventTag<void(int*)> {};
    struct KitBridgeFilterTag : reflet::FilterTag<bool(int*)> {};

#if REFLET_HAS_ENGINE_EVENTS
    struct TestBridgeKit {
      static inline int call_count{0};
      static inline int last_value{0};

      static void onEvent(KitBridgeEventTag, int* value) noexcept {
        ++call_count;
        if (value != nullptr) {
          last_value = *value;
        }
      }
    };

    struct TestBridgeFilterKit {
      static inline int call_count{0};
      static inline bool should_consume{false};

      static bool onIntercept(KitBridgeFilterTag, int* value) noexcept {
        ++call_count;
        if (value != nullptr) {
          *value += 1;
        }
        return should_consume;
      }
    };

    class RecordingFrame final : public reflet::Frame {
     public:
      [[nodiscard]] bool isFocusable() const noexcept override {
        return true;
      }

      void onEvent(const reflet::MouseEvent& event) override {
        if (event.type == reflet::MouseEventType::Down) {
          ++mouse_down_count;
        }
      }

      void onEvent(const reflet::KeyEvent& event) override {
        if (event.type == reflet::KeyEventType::Down) {
          ++key_down_count;
          event.consumed = true;
        }
      }

      void onEvent(const reflet::TouchEvent& event) override {
        if (event.type == reflet::TouchEventType::Down) {
          ++touch_down_count;
        }
      }

      void onEvent(const reflet::GestureEvent& event) override {
        if (event.type == reflet::GestureType::Tap) {
          ++gesture_tap_count;
        }
      }

      void onEvent(const reflet::ImeEvent& event) override {
        if (event.type == reflet::ImeEventType::Commit) {
          ++ime_commit_count;
          event.consumed = true;
        }
      }

      int mouse_down_count{0};
      int key_down_count{0};
      int touch_down_count{0};
      int gesture_tap_count{0};
      int ime_commit_count{0};
    };

    class BgfxNoopGuard {
     public:
      BgfxNoopGuard() noexcept {
        bgfx::Init init;
        init.type = bgfx::RendererType::Noop;
        init.resolution.width = 128;
        init.resolution.height = 128;
        init.resolution.reset = BGFX_RESET_NONE;
        owns_init_ = bgfx::init(init);
      }

      ~BgfxNoopGuard() noexcept {
        if (owns_init_) {
          bgfx::shutdown();
        }
      }

      BgfxNoopGuard(const BgfxNoopGuard&) = delete;
      BgfxNoopGuard& operator=(const BgfxNoopGuard&) = delete;

      [[nodiscard]] bool ready() const noexcept {
        return owns_init_;
      }

     private:
      bool owns_init_{false};
    };
#endif  // REFLET_HAS_ENGINE_EVENTS

  }  // namespace

  // ---------------------------------------------------------------------------
  // 4. Intrusive ScopedObserver priority ordering, FIFO ties, self/next detach, ScopedKitObserver & RAII
  // ---------------------------------------------------------------------------
  TEST(RefletKitsTest, IntrusiveEngineHooksPriorityAndSelfDetach) {
#if REFLET_HAS_ENGINE_EVENTS
    struct PriorityState {
      std::array<int, 8> order{};
      std::size_t count{0};
    };

    {
      PriorityState state{};
      auto high_cb = [&state](int* id) noexcept { state.order[state.count++] = *id + 100; };
      auto mid_first_cb = [&state](int* id) noexcept { state.order[state.count++] = *id + 1; };
      auto low_cb = [&state](int* id) noexcept { state.order[state.count++] = *id - 10; };
      auto mid_second_cb = [&state](int* id) noexcept { state.order[state.count++] = *id + 2; };

      reflet::ScopedObserver<PriorityTestTag> high(high_cb, 10);
      reflet::ScopedObserver<PriorityTestTag> mid_first(mid_first_cb, 0);
      reflet::ScopedObserver<PriorityTestTag> low(low_cb, -10);
      reflet::ScopedObserver<PriorityTestTag> mid_second(mid_second_cb, 0);

      int base_id = 0;
      reflet::events::emit<PriorityTestTag>(&base_id);

      ASSERT_EQ(state.count, 4u);
      EXPECT_EQ(state.order[0], -10);
      EXPECT_EQ(state.order[1], 1);
      EXPECT_EQ(state.order[2], 2);
      EXPECT_EQ(state.order[3], 100);
    }
    EXPECT_FALSE((reflet::events::hasObservers<PriorityTestTag>()));

    // Self-detach inside running callback must leave traversal intact.
    struct SelfDetachState {
      reflet::ScopedObserver<SelfDetachTestTag> self_obs{};
      int self_calls{0};
      int next_calls{0};

      void onSelf() noexcept {
        ++self_calls;
        self_obs.detach();
      }
      void onFollower() noexcept {
        ++next_calls;
      }
    };
    {
      SelfDetachState state{};
      state.self_obs.bind<&SelfDetachState::onSelf>(&state, -5);
      reflet::ScopedObserver<SelfDetachTestTag> follower{};
      follower.bind<&SelfDetachState::onFollower>(&state, 5);

      reflet::events::emit<SelfDetachTestTag>();
      EXPECT_EQ(state.self_calls, 1);
      EXPECT_EQ(state.next_calls, 1);
      EXPECT_FALSE(state.self_obs.isAttached());

      reflet::events::emit<SelfDetachTestTag>();
      EXPECT_EQ(state.self_calls, 1);
      EXPECT_EQ(state.next_calls, 2);
    }
    EXPECT_FALSE(reflet::events::hasObservers<SelfDetachTestTag>());

    // Arbitrary next-node detach: observer A detaches observer B (cur->next); observer C must still run.
    struct NextDetachState {
      reflet::ScopedObserver<NextDetachTestTag> obs_b{};
      std::array<int, 8> order{};
      std::size_t count{0};

      void onA() noexcept {
        order[count++] = 1;
        obs_b.detach();
      }
      void onB() noexcept {
        order[count++] = 2;
      }
      void onC() noexcept {
        order[count++] = 3;
      }
    };
    {
      NextDetachState state{};
      reflet::ScopedObserver<NextDetachTestTag> obs_a{};
      obs_a.bind<&NextDetachState::onA>(&state, -10);
      state.obs_b.bind<&NextDetachState::onB>(&state, 0);
      reflet::ScopedObserver<NextDetachTestTag> obs_c{};
      obs_c.bind<&NextDetachState::onC>(&state, 10);

      reflet::events::emit<NextDetachTestTag>();
      ASSERT_EQ(state.count, 2u);
      EXPECT_EQ(state.order[0], 1);
      EXPECT_EQ(state.order[1], 3);
      EXPECT_FALSE(state.obs_b.isAttached());

      reflet::events::emit<NextDetachTestTag>();
      ASSERT_EQ(state.count, 4u);
      EXPECT_EQ(state.order[2], 1);
      EXPECT_EQ(state.order[3], 3);
    }
    EXPECT_FALSE(reflet::events::hasObservers<NextDetachTestTag>());

    // Tier 1 -> Tier 2 bridge: ScopedKitObserver.
    TestBridgeKit::call_count = 0;
    TestBridgeKit::last_value = 0;
    TestBridgeFilterKit::call_count = 0;
    TestBridgeFilterKit::should_consume = false;
    {
      reflet::ScopedKitObserver<EmptyKit, KitBridgeEventTag> empty_bridge;
      EXPECT_FALSE(empty_bridge.isAttached());

      reflet::ScopedKitObserver<TestBridgeKit, KitBridgeEventTag> kit_obs;
      EXPECT_TRUE(kit_obs.isAttached());
      EXPECT_TRUE((reflet::events::hasObservers<KitBridgeEventTag>()));

      int payload = 42;
      reflet::events::emit<KitBridgeEventTag>(&payload);
      EXPECT_EQ(TestBridgeKit::call_count, 1);
      EXPECT_EQ(TestBridgeKit::last_value, 42);

      reflet::ScopedKitObserver<EmptyKit, KitBridgeFilterTag> empty_filter;
      EXPECT_FALSE(empty_filter.isAttached());

      reflet::ScopedKitObserver<TestBridgeFilterKit, KitBridgeFilterTag> kit_filter;
      EXPECT_TRUE(kit_filter.isAttached());
      EXPECT_TRUE((reflet::events::hasObservers<KitBridgeFilterTag>()));

      int filter_count = 0;
      EXPECT_FALSE((reflet::events::intercept<KitBridgeFilterTag>(&filter_count)));
      EXPECT_EQ(TestBridgeFilterKit::call_count, 1);
      EXPECT_EQ(filter_count, 1);

      TestBridgeFilterKit::should_consume = true;
      EXPECT_TRUE((reflet::events::intercept<KitBridgeFilterTag>(&filter_count)));
      EXPECT_EQ(TestBridgeFilterKit::call_count, 2);
      EXPECT_EQ(filter_count, 2);
    }
    EXPECT_FALSE((reflet::events::hasObservers<KitBridgeEventTag>()));
    EXPECT_FALSE((reflet::events::hasObservers<KitBridgeFilterTag>()));

    // RAII auto-detach on scope exit.
    EXPECT_FALSE(reflet::events::hasObservers<ScopeTestTag>());
    {
      reflet::ScopedObserver<ScopeTestTag> scoped([]() noexcept {});
      EXPECT_TRUE(scoped.isAttached());
      EXPECT_TRUE(reflet::events::hasObservers<ScopeTestTag>());
    }
    EXPECT_FALSE(reflet::events::hasObservers<ScopeTestTag>());
#else
    EXPECT_FALSE((reflet::events::hasObservers<PriorityTestTag>()));
    EXPECT_FALSE(reflet::events::hasObservers<SelfDetachTestTag>());
    EXPECT_FALSE(reflet::events::hasObservers<NextDetachTestTag>());
    EXPECT_FALSE((reflet::events::hasObservers<KitBridgeEventTag>()));
    EXPECT_FALSE((reflet::events::hasObservers<KitBridgeFilterTag>()));
    EXPECT_FALSE(reflet::events::hasObservers<ScopeTestTag>());
#endif
  }

  // ---------------------------------------------------------------------------
  // 5. Core engine event points, UiInspector safety & DragDropManager decoupling
  // ---------------------------------------------------------------------------
  TEST(RefletKitsTest, CoreEngineHookPointsAndDragDropDecoupling) {
#if REFLET_HAS_ENGINE_EVENTS
    struct LifecycleEntry {
      int kind{0};  // 1 = detach, 2 = destroy
      reflet::Frame* frame{nullptr};
    };

    struct HookCounts {
      int attach{0};
      int detach{0};
      int destroy{0};
      int before_draw{0};
      int after_draw{0};
      int begin_frame{0};
      int end_frame{0};
      int submit_batches{0};
      int tick{0};
      int layout{0};
      int mouse_filter{0};
      int key_filter{0};
      int touch_filter{0};
      int gesture_filter{0};
      int ime_filter{0};
      bool consume_mouse{true};
      bool consume_key{true};
      bool consume_touch{true};
      bool consume_gesture{true};
      bool consume_ime{true};
      int draw_seq{0};
      int before_seq{-1};
      int after_seq{-1};
      reflet::Frame* last_attached_parent{nullptr};
      reflet::Frame* last_attached_child{nullptr};
      reflet::Frame* last_detached_child{nullptr};
      reflet::Frame* last_destroyed{nullptr};
      std::array<LifecycleEntry, 16> lifecycle{};
      std::size_t lifecycle_count{0};

      void recordLifecycle(int kind, reflet::Frame* frame) noexcept {
        if (lifecycle_count < lifecycle.size()) {
          lifecycle[lifecycle_count++] = LifecycleEntry{kind, frame};
        }
      }

      [[nodiscard]] int findLifecycle(int kind, reflet::Frame* frame) const noexcept {
        for (std::size_t i = 0; i < lifecycle_count; ++i) {
          if (lifecycle[i].kind == kind && lifecycle[i].frame == frame) {
            return static_cast<int>(i);
          }
        }
        return -1;
      }
    };

    BgfxNoopGuard bgfx_guard;
    ASSERT_TRUE(bgfx_guard.ready());

    HookCounts counts{};
    auto attach_cb = [&counts](reflet::Frame* parent, reflet::Frame* child) noexcept {
      ++counts.attach;
      counts.last_attached_parent = parent;
      counts.last_attached_child = child;
    };
    auto detach_cb = [&counts](reflet::Frame*, reflet::Frame* child) noexcept {
      ++counts.detach;
      counts.last_detached_child = child;
      counts.recordLifecycle(1, child);
    };
    auto destroy_cb = [&counts](reflet::Frame* frame) noexcept {
      ++counts.destroy;
      counts.last_destroyed = frame;
      counts.recordLifecycle(2, frame);
    };
    auto before_draw_cb = [&counts](reflet::Frame*, reflet::Canvas&) noexcept {
      ++counts.before_draw;
      counts.before_seq = counts.draw_seq++;
    };
    auto after_draw_cb = [&counts](reflet::Frame*, reflet::Canvas&) noexcept {
      ++counts.after_draw;
      counts.after_seq = counts.draw_seq++;
    };
    auto begin_frame_cb = [&counts](reflet::Canvas&) noexcept { ++counts.begin_frame; };
    auto end_frame_cb = [&counts](reflet::Canvas&) noexcept { ++counts.end_frame; };
    auto submit_batches_cb = [&counts](reflet::Canvas&) noexcept { ++counts.submit_batches; };
    auto tick_cb = [&counts](reflet::Frame*, float) noexcept { ++counts.tick; };
    auto layout_cb = [&counts](reflet::Frame*) noexcept { ++counts.layout; };
    auto mouse_filter_cb = [&counts](reflet::Frame*, const reflet::MouseEvent&) noexcept {
      ++counts.mouse_filter;
      return counts.consume_mouse;
    };
    auto key_filter_cb = [&counts](reflet::Frame*, const reflet::KeyEvent&) noexcept {
      ++counts.key_filter;
      return counts.consume_key;
    };
    auto touch_filter_cb = [&counts](reflet::Frame*, const reflet::TouchEvent&) noexcept {
      ++counts.touch_filter;
      return counts.consume_touch;
    };
    auto gesture_filter_cb = [&counts](reflet::Frame*, const reflet::GestureEvent&) noexcept {
      ++counts.gesture_filter;
      return counts.consume_gesture;
    };
    auto ime_filter_cb = [&counts](reflet::Frame*, const reflet::ImeEvent&) noexcept {
      ++counts.ime_filter;
      return counts.consume_ime;
    };

    reflet::ScopedObserver<reflet::events::FrameAttached> attach_obs(attach_cb);
    reflet::ScopedObserver<reflet::events::FrameDetached> detach_obs(detach_cb);
    reflet::ScopedObserver<reflet::events::FrameDestroyed> destroy_obs(destroy_cb);
    reflet::ScopedObserver<reflet::events::BeforeFrameDraw> before_draw_obs(before_draw_cb);
    reflet::ScopedObserver<reflet::events::AfterFrameDraw> after_draw_obs(after_draw_cb);
    reflet::ScopedObserver<reflet::events::CanvasBeginFrame> begin_frame_obs(begin_frame_cb);
    reflet::ScopedObserver<reflet::events::CanvasEndFrame> end_frame_obs(end_frame_cb);
    reflet::ScopedObserver<reflet::events::CanvasSubmitBatches> submit_batches_obs(submit_batches_cb);
    reflet::ScopedObserver<reflet::events::FrameTick> tick_obs(tick_cb);
    reflet::ScopedObserver<reflet::events::FrameLayout> layout_obs(layout_cb);
    reflet::ScopedObserver<reflet::events::MouseInputFilter> mouse_filter_obs(mouse_filter_cb);
    reflet::ScopedObserver<reflet::events::KeyInputFilter> key_filter_obs(key_filter_cb);
    reflet::ScopedObserver<reflet::events::TouchInputFilter> touch_filter_obs(touch_filter_cb);
    reflet::ScopedObserver<reflet::events::GestureInputFilter> gesture_filter_obs(gesture_filter_cb);
    reflet::ScopedObserver<reflet::events::ImeInputFilter> ime_filter_obs(ime_filter_cb);

    reflet::ShaderCache shaders;
    ASSERT_TRUE(shaders.initialize());
    reflet::Canvas canvas;
    ASSERT_TRUE(canvas.initialize(128, 128, &shaders));
    struct CanvasCleanup {
      reflet::Canvas& c;
      reflet::ShaderCache& s;
      ~CanvasCleanup() noexcept {
        c.shutdown();
        s.shutdown();
      }
    } canvas_cleanup{canvas, shaders};
    reflet::Frame root;
    root.bounds(0.0f, 0.0f, 800.0f, 600.0f);

    auto child = std::make_unique<RecordingFrame>();
    child->bounds(10.0f, 10.0f, 80.0f, 40.0f);
    RecordingFrame* child_ptr = child.get();

    root.addChild(child_ptr);
    EXPECT_EQ(counts.attach, 1);
    EXPECT_EQ(counts.last_attached_parent, &root);
    EXPECT_EQ(counts.last_attached_child, child_ptr);

    (void)root.tick(0.016f);
    EXPECT_EQ(counts.tick, 2);

    root.invalidateLayout();
    child_ptr->invalidateLayout();
    root.performLayout();
    EXPECT_EQ(counts.layout, 2);

    canvas.beginFrame(0, 128, 128);
    EXPECT_EQ(counts.begin_frame, 1);

    root.renderNode(canvas);
    EXPECT_EQ(counts.before_draw, 2);
    EXPECT_EQ(counts.after_draw, 2);
    EXPECT_LT(counts.before_seq, counts.after_seq);

    canvas.color(reflet::Color(255, 255, 255, 255)).rect(reflet::Bounds(0.0f, 0.0f, 16.0f, 16.0f));
    canvas.endFrame();
    EXPECT_EQ(counts.end_frame, 1);
    EXPECT_GE(counts.submit_batches, 1);

    // Filter hooks short-circuit delivery and mark event.consumed = true when returning true.
    reflet::Frame* hovered = nullptr;
    reflet::Frame* capture = nullptr;
    reflet::MouseEvent mouse_down = makeMouseEvent(reflet::MouseEventType::Down, {20.0f, 20.0f});
    EXPECT_TRUE(reflet::EventRouter::dispatchMouse(root, mouse_down, hovered, capture));
    EXPECT_TRUE(mouse_down.consumed);
    EXPECT_EQ(counts.mouse_filter, 1);
    EXPECT_EQ(child_ptr->mouse_down_count, 0);

    counts.consume_mouse = false;
    mouse_down.consumed = false;
    EXPECT_TRUE(reflet::EventRouter::dispatchMouse(root, mouse_down, hovered, capture));
    EXPECT_EQ(counts.mouse_filter, 2);
    EXPECT_EQ(child_ptr->mouse_down_count, 1);

    reflet::KeyEvent key_down{};
    key_down.type = reflet::KeyEventType::Down;
    key_down.key = reflet::Key::Enter;
    EXPECT_TRUE(reflet::EventRouter::dispatchKey(root, key_down, nullptr));
    EXPECT_TRUE(key_down.consumed);
    EXPECT_EQ(counts.key_filter, 1);
    EXPECT_EQ(child_ptr->key_down_count, 0);

    counts.consume_key = false;
    key_down.consumed = false;
    EXPECT_TRUE(reflet::EventRouter::dispatchKey(root, key_down, nullptr));
    EXPECT_EQ(counts.key_filter, 2);
    EXPECT_EQ(child_ptr->key_down_count, 1);

    reflet::TouchEvent touch_down{};
    touch_down.type = reflet::TouchEventType::Down;
    touch_down.primary_id = 0;
    touch_down.count = 1;
    touch_down.points[0].id = 0;
    touch_down.points[0].position = {20.0f, 20.0f};
    touch_down.points[0].phase = reflet::TouchPhase::Began;
    EXPECT_TRUE(reflet::EventRouter::dispatchTouch(root, touch_down));
    EXPECT_TRUE(touch_down.consumed);
    EXPECT_EQ(counts.touch_filter, 1);
    EXPECT_EQ(child_ptr->touch_down_count, 0);

    counts.consume_touch = false;
    touch_down.consumed = false;
    EXPECT_TRUE(reflet::EventRouter::dispatchTouch(root, touch_down));
    EXPECT_EQ(counts.touch_filter, 2);
    EXPECT_EQ(child_ptr->touch_down_count, 1);

    reflet::GestureEvent gesture_ev{};
    gesture_ev.type = reflet::GestureType::Tap;
    gesture_ev.position = {20.0f, 20.0f};
    EXPECT_TRUE(root.dispatchGestureEvent(gesture_ev));
    EXPECT_TRUE(gesture_ev.consumed);
    EXPECT_EQ(counts.gesture_filter, 1);
    EXPECT_EQ(child_ptr->gesture_tap_count, 0);

    counts.consume_gesture = false;
    gesture_ev.consumed = false;
    EXPECT_TRUE(root.dispatchGestureEvent(gesture_ev));
    EXPECT_EQ(counts.gesture_filter, 2);
    EXPECT_EQ(child_ptr->gesture_tap_count, 1);

    reflet::ImeEvent ime_ev{};
    ime_ev.type = reflet::ImeEventType::Commit;
    ASSERT_TRUE(ime_ev.setText("a"));
    EXPECT_TRUE(reflet::EventRouter::dispatchIme(root, ime_ev, nullptr));
    EXPECT_TRUE(ime_ev.consumed);
    EXPECT_EQ(counts.ime_filter, 1);
    EXPECT_EQ(child_ptr->ime_commit_count, 0);

    counts.consume_ime = false;
    ime_ev.consumed = false;
    child_ptr->setFocused(true);
    EXPECT_TRUE(reflet::EventRouter::dispatchIme(root, ime_ev, nullptr));
    EXPECT_EQ(counts.ime_filter, 2);
    EXPECT_EQ(child_ptr->ime_commit_count, 1);

    // Frame::~Frame() must fire OnFrameDetach before OnFrameDestroy for both self and attached children.
    counts.lifecycle_count = 0;
    auto container = std::make_unique<reflet::Frame>();
    auto grand_a = std::make_unique<reflet::Frame>();
    auto grand_b = std::make_unique<reflet::Frame>();
    reflet::Frame* container_ptr = container.get();
    reflet::Frame* grand_a_ptr = grand_a.get();
    reflet::Frame* grand_b_ptr = grand_b.get();
    container->addChild(grand_a_ptr);
    container->addChild(grand_b_ptr);
    root.addChild(container_ptr);

    container.reset();
    const int detach_container = counts.findLifecycle(1, container_ptr);
    const int detach_a = counts.findLifecycle(1, grand_a_ptr);
    const int detach_b = counts.findLifecycle(1, grand_b_ptr);
    const int destroy_container = counts.findLifecycle(2, container_ptr);
    ASSERT_GE(detach_container, 0);
    ASSERT_GE(detach_a, 0);
    ASSERT_GE(detach_b, 0);
    ASSERT_GE(destroy_container, 0);
    EXPECT_LT(detach_container, destroy_container);
    EXPECT_LT(detach_a, destroy_container);
    EXPECT_LT(detach_b, destroy_container);
    EXPECT_EQ(grand_a->parent(), nullptr);
    EXPECT_EQ(grand_b->parent(), nullptr);
    grand_a.reset();
    grand_b.reset();

    counts.detach = 0;
    counts.destroy = 0;
    counts.lifecycle_count = 0;
    child.reset();
    EXPECT_EQ(counts.detach, 1);
    EXPECT_EQ(counts.last_detached_child, child_ptr);
    EXPECT_EQ(counts.destroy, 1);
    EXPECT_EQ(counts.last_destroyed, child_ptr);
    ASSERT_GE(counts.findLifecycle(1, child_ptr), 0);
    ASSERT_GE(counts.findLifecycle(2, child_ptr), 0);
    EXPECT_LT(counts.findLifecycle(1, child_ptr), counts.findLifecycle(2, child_ptr));

#if REFLET_HAS_UI_INSPECTOR
    {
      reflet::UiInspector inspector;
      inspector.attach(&root, &canvas).setEnabled(true).setPickerActive(true);

      auto inspected_child = std::make_unique<reflet::Frame>();
      // Placed outside default inspector panel bounds {16, 16, 340, 440}.
      inspected_child->bounds(500.0f, 100.0f, 120.0f, 80.0f);
      reflet::Frame* inspected_ptr = inspected_child.get();
      root.addChild(inspected_ptr);

      reflet::MouseEvent pick_ev = makeMouseEvent(reflet::MouseEventType::Down, {540.0f, 140.0f});
      pick_ev.button = 0;
      inspector.onEvent(pick_ev);
      EXPECT_EQ(inspector.selectedFrame(), inspected_ptr);
      EXPECT_EQ(inspector.hoveredFrame(), inspected_ptr);

      inspected_child.reset();
      EXPECT_EQ(inspector.selectedFrame(), nullptr);
      EXPECT_EQ(inspector.hoveredFrame(), nullptr);

      canvas.beginFrame(0, 800, 600);
      inspector.draw(canvas);
      canvas.endFrame();
    }
#endif

#if REFLET_HAS_DRAG_DROP
    reflet::DragDropManager manager;
    manager.setRootFrame(&root);

    auto drag_source = std::make_unique<reflet::DraggableFrame>();
    drag_source->bounds(0.0f, 0.0f, 50.0f, 50.0f);
    reflet::Frame* drag_source_ptr = drag_source.get();

    reflet::DragData payload{};
    const int value = 42;
    ASSERT_TRUE(payload.set(value, 7u));
    ASSERT_TRUE(manager.startDrag(drag_source_ptr, payload, {10.0f, 10.0f}));
    EXPECT_TRUE(manager.isDragging());
    EXPECT_EQ(manager.dragSource(), drag_source_ptr);

    // Destroying the source frame must automatically clear the active drag session via OnFrameDestroy.
    drag_source.reset();
    EXPECT_FALSE(manager.isDragging());
    EXPECT_EQ(manager.dragSource(), nullptr);
#endif
#else
    EXPECT_FALSE((reflet::events::hasObservers<reflet::events::FrameAttached>()));
    EXPECT_FALSE((reflet::events::hasObservers<reflet::events::FrameDetached>()));
    EXPECT_FALSE((reflet::events::hasObservers<reflet::events::FrameDestroyed>()));
    EXPECT_FALSE((reflet::events::hasObservers<reflet::events::BeforeFrameDraw>()));
    EXPECT_FALSE((reflet::events::hasObservers<reflet::events::AfterFrameDraw>()));
    EXPECT_FALSE((reflet::events::hasObservers<reflet::events::CanvasBeginFrame>()));
    EXPECT_FALSE((reflet::events::hasObservers<reflet::events::CanvasEndFrame>()));
    EXPECT_FALSE((reflet::events::hasObservers<reflet::events::CanvasSubmitBatches>()));
    EXPECT_FALSE((reflet::events::hasObservers<reflet::events::FrameTick>()));
    EXPECT_FALSE((reflet::events::hasObservers<reflet::events::FrameLayout>()));
    EXPECT_FALSE((reflet::events::hasObservers<reflet::events::MouseInputFilter>()));
    EXPECT_FALSE((reflet::events::hasObservers<reflet::events::KeyInputFilter>()));
    EXPECT_FALSE((reflet::events::hasObservers<reflet::events::TouchInputFilter>()));
    EXPECT_FALSE((reflet::events::hasObservers<reflet::events::GestureInputFilter>()));
    EXPECT_FALSE((reflet::events::hasObservers<reflet::events::ImeInputFilter>()));
#endif
  }

  // ---------------------------------------------------------------------------
  // 6. C++26 Reflection auto debugTypeName()
  // ---------------------------------------------------------------------------
  TEST(RefletKitsTest, AutoDebugTypeNameReflection) {
#if REFLET_HAS_DEBUG_METADATA
    reflet::Button standard_button("Standard");
#if REFLET_HAS_REFLECTION
    EXPECT_EQ(standard_button.debugTypeName(), "Button");
#else
    EXPECT_FALSE(standard_button.debugTypeName().empty());
#endif
#if REFLET_HAS_KIT_MATERIAL
    reflet::kit::material::MaterialButton material_button("Material");
    reflet::kit::material::MaterialChip material_chip("Chip");
#if REFLET_HAS_REFLECTION
    EXPECT_EQ(material_button.debugTypeName(), "MaterialButton");
    EXPECT_EQ(material_chip.debugTypeName(), "MaterialChip");
#else
    EXPECT_FALSE(material_button.debugTypeName().empty());
    EXPECT_FALSE(material_chip.debugTypeName().empty());
#endif
#endif
#if REFLET_HAS_KIT_CUPERTINO
    reflet::kit::cupertino::CupertinoButton cupertino_button("Cupertino");
    reflet::kit::cupertino::CupertinoSwitch cupertino_switch(false, "Switch");
#if REFLET_HAS_REFLECTION
    EXPECT_EQ(cupertino_button.debugTypeName(), "CupertinoButton");
    EXPECT_EQ(cupertino_switch.debugTypeName(), "CupertinoSwitch");
#else
    EXPECT_FALSE(cupertino_button.debugTypeName().empty());
    EXPECT_FALSE(cupertino_switch.debugTypeName().empty());
#endif
#endif
#else
    GTEST_SKIP() << "REFLET_HAS_DEBUG_METADATA disabled";
#endif
  }
}  // namespace reflet::test
