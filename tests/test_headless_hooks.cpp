#include <reflet_tests/internal/test_framework.h>

#include <gtest/gtest.h>

#include <reflet_graphics/rendering/resources/render_target.h>
#include <reflet_integration/attaching/host_overlay.h>
#include <reflet_platform/app/application.h>
#include <reflet_platform/window/window_manager.h>
#include <reflet_kits/foundation/layout/layout.h>
#include <reflet_kits/foundation/text/text_editor.h>
#include <reflet_kits/interaction/gestures/gesture_recognizer.h>
#include <reflet_kits/standard/containers/card.h>
#include <reflet_kits/standard/controls/button.h>
#include <reflet_kits/standard/controls/slider.h>
#include <reflet_ui/frame/frame.h>
#include <reflet_ui/input/events.h>

#include <cstdint>
#include <utility>

using namespace reflet;

TEST(HeadlessHooksTest, AllPlatformSwapDescriptors) {
  int dummy_display = 1;
  int dummy_context = 2;
  int dummy_surface = 3;
  int dummy_window = 4;

  const SwapTarget descriptors[10] = {
    host::Offscreen{.size = {1920, 1080}, .dpi = 1.5f, .shader_tier = ShaderTier::Standard},
    host::Dx12{.queue = &dummy_context, .swapchain = &dummy_surface, .hwnd = &dummy_window, .size = {3840, 2160}, .dpi = 2.0f, .noop = true},
    host::Dx11{.device = &dummy_context, .swapchain = &dummy_surface, .hwnd = &dummy_window, .size = {1920, 1080}, .dpi = 1.5f, .noop = true},
    host::Vulkan{.queue = &dummy_context, .surface = &dummy_surface, .window = &dummy_window, .display = &dummy_display, .size = {1920, 1080}, .dpi = 1.0f, .noop = true},
    host::Metal{.device = &dummy_context, .layer = &dummy_surface, .window = &dummy_window, .size = {2880, 1800}, .dpi = 2.0f, .noop = true},
    host::Glx{.display = &dummy_display, .context = &dummy_context, .drawable = &dummy_surface, .window = &dummy_window, .size = {1600, 900}, .dpi = 1.25f, .noop = true},
    host::Egl{.display = &dummy_display, .context = &dummy_context, .surface = &dummy_surface, .window = &dummy_window, .wayland = false, .size = {1280, 720}, .dpi = 1.0f, .noop = true},
    host::Egl{.display = &dummy_display, .context = &dummy_context, .surface = &dummy_surface, .window = &dummy_window, .wayland = true, .size = {2560, 1440}, .dpi = 2.0f, .noop = true},
    host::Wgl{.context = &dummy_context, .hdc = &dummy_surface, .hwnd = &dummy_window, .size = {1280, 720}, .dpi = 1.0f, .noop = true},
    host::WebGl{.context = &dummy_context, .surface = &dummy_surface, .size = {1280, 720}, .dpi = 1.0f, .noop = true},
  };

  const HostBackend expected_backends[10] = {
    HostBackend::Offscreen,
    HostBackend::Dx12,
    HostBackend::Dx11,
    HostBackend::Vulkan,
    HostBackend::Metal,
    HostBackend::Glx,
    HostBackend::Egl,
    HostBackend::WaylandEgl,
    HostBackend::Wgl,
    HostBackend::WebGl,
  };

  HostOverlay overlay;
  EXPECT_FALSE(overlay.isAttached());

  for (std::size_t i = 0; i < 10; ++i) {
    const SwapTarget& desc = descriptors[i];
    ASSERT_TRUE(overlay.attach(desc)) << "Failed attaching backend index " << i;
    EXPECT_TRUE(overlay.isAttached());
    EXPECT_EQ(overlay.backend(), expected_backends[i]);
    EXPECT_EQ(overlay.width(), desc.size.width);
    EXPECT_EQ(overlay.height(), desc.size.height);
    EXPECT_FLOAT_EQ(overlay.dpiScale(), desc.dpi);
    EXPECT_EQ(overlay.logicalWidth(), static_cast<int>(static_cast<float>(desc.size.width) / desc.dpi));
    EXPECT_EQ(overlay.logicalHeight(), static_cast<int>(static_cast<float>(desc.size.height) / desc.dpi));
    EXPECT_EQ(overlay.rebindCount(), static_cast<uint32_t>(i + 1));

    overlay.detach();
    EXPECT_FALSE(overlay.isAttached());
  }

  // Test designated-initializer EGL descriptor
  SwapTarget egl_target = host::Egl{
      .display = &dummy_display,
      .context = &dummy_context,
      .surface = &dummy_surface,
      .size = {1920, 1080},
      .dpi = 1.25f,
      .view = 200,
      .noop = true,
  };
  EXPECT_EQ(egl_target.backend, HostBackend::Egl);
  EXPECT_EQ(egl_target.size.width, 1920);
  EXPECT_EQ(egl_target.size.height, 1080);
  EXPECT_FLOAT_EQ(egl_target.dpi, 1.25f);
  EXPECT_EQ(egl_target.view, 200);
  EXPECT_TRUE(egl_target.noop);
}

TEST(HeadlessHooksTest, SwapHookRenderingAndStateBackup) {
  HostOverlay headless;

  struct HostGpuStateLog {
    int save_calls { 0 };
    int restore_calls { 0 };
    int active_depth { 0 };
    bool order_valid { true };
  } state_log;

  headless.onHostState(
      [&state_log]() noexcept {
        if (state_log.active_depth != 0) {
          state_log.order_valid = false;
        }
        ++state_log.active_depth;
        ++state_log.save_calls;
      },
      [&state_log]() noexcept {
        if (state_log.active_depth != 1) {
          state_log.order_valid = false;
        }
        --state_log.active_depth;
        ++state_log.restore_calls;
      });

  // Build a real retained UI hierarchy for the in-game overlay
  ColumnLayout root_frame(8.0f);
  root_frame.setPadding(16.0f);

  Card card;
  card.fixedSize(320.0f, 180.0f);

  Button button("Injected Overlay Action");
  button.fixedSize(180.0f, 36.0f);

  Slider slider(0.45f);
  slider.fixedSize(220.0f, 24.0f);

  TextEditor editor;
  editor.fixedSize(240.0f, 32.0f);
  editor.setText("Swap Hook Ready");

  root_frame.addChild(&card);
  root_frame.addChild(&button);
  root_frame.addChild(&slider);
  root_frame.addChild(&editor);

  int fake_d3d11_device = 100;
  int fake_swapchain_1 = 200;
  int fake_swapchain_2 = 201;
  int fake_hwnd = 300;

  SwapTarget desc = host::Dx11{
      .device = &fake_d3d11_device,
      .swapchain = &fake_swapchain_1,
      .hwnd = &fake_hwnd,
      .size = {1280, 720},
      .dpi = 1.0f,
      .noop = true,
  };

  // Frame 1: Lazy attachment inside Present / eglSwapBuffers hook
  EXPECT_FALSE(headless.isAttached());
  ASSERT_TRUE(headless.present(desc, root_frame));
  EXPECT_TRUE(headless.isAttached());
  EXPECT_EQ(headless.rebindCount(), 1u);
  EXPECT_EQ(headless.frameCount(), 1u);
  EXPECT_EQ(state_log.save_calls, 1);
  EXPECT_EQ(state_log.restore_calls, 1);
  EXPECT_EQ(state_log.active_depth, 0);
  EXPECT_TRUE(state_log.order_valid);
  EXPECT_FLOAT_EQ(root_frame.width(), 1280.0f);
  EXPECT_FLOAT_EQ(root_frame.height(), 720.0f);

  // Pre-warm glyph rasterization for steady-state zero-alloc verification
  ASSERT_TRUE(headless.present(desc, root_frame));
  EXPECT_EQ(headless.rebindCount(), 1u);
  EXPECT_EQ(headless.frameCount(), 2u);

  // Steady-state swap-hook frames must perform ZERO heap allocations
  {
    SCOPED_ZERO_ALLOC_GUARD();
    for (int f = 0; f < 5; ++f) {
      ASSERT_TRUE(headless.present(desc, root_frame));
    }
  }
  EXPECT_EQ(headless.rebindCount(), 1u);
  EXPECT_EQ(headless.frameCount(), 7u);
  EXPECT_EQ(state_log.save_calls, 7);
  EXPECT_EQ(state_log.restore_calls, 7);
  EXPECT_TRUE(state_log.order_valid);

  // Dynamic viewport resize & HiDPI change mid-stream:
  // 1280x720 @ 1.0x -> 2560x1440 @ 2.0x -> logical 1280x720 (no re-attachment)
  desc.size = {2560, 1440};
  desc.dpi = 2.0f;
  ASSERT_TRUE(headless.present(desc, root_frame));
  EXPECT_EQ(headless.rebindCount(), 1u);
  EXPECT_EQ(headless.width(), 2560);
  EXPECT_EQ(headless.height(), 1440);
  EXPECT_FLOAT_EQ(headless.dpiScale(), 2.0f);
  EXPECT_EQ(headless.logicalWidth(), 1280);
  EXPECT_EQ(headless.logicalHeight(), 720);
  EXPECT_FLOAT_EQ(root_frame.width(), 1280.0f);
  EXPECT_FLOAT_EQ(root_frame.height(), 720.0f);

  // Resize changing logical dimensions (3840x2160 @ 2.0x -> logical 1920x1080)
  desc.size = {3840, 2160};
  desc.dpi = 2.0f;
  ASSERT_TRUE(headless.present(desc, root_frame));
  EXPECT_EQ(headless.rebindCount(), 1u);
  EXPECT_EQ(headless.logicalWidth(), 1920);
  EXPECT_EQ(headless.logicalHeight(), 1080);
  EXPECT_FLOAT_EQ(root_frame.width(), 1920.0f);
  EXPECT_FLOAT_EQ(root_frame.height(), 1080.0f);

  // Swapchain / surface recreation in the hook (e.g. game toggles fullscreen):
  // surface pointer changes -> automatic rebind (rebindCount() == 2)
  desc.surface = &fake_swapchain_2;
  {
    auto scope = headless.frame(desc);
    ASSERT_TRUE(scope);
    root_frame.drawTree(*scope);
  }
  EXPECT_EQ(headless.rebindCount(), 2u);
  EXPECT_EQ(headless.frameCount(), 10u);
  EXPECT_EQ(state_log.save_calls, 10);
  EXPECT_EQ(state_log.restore_calls, 10);
  EXPECT_TRUE(state_log.order_valid);

  headless.detach();
  EXPECT_FALSE(headless.isAttached());
}

TEST(HeadlessHooksTest, BorrowedHostColorIsScopedToOneSubmission) {
  class Probe final : public Frame {
   public:
    void draw(Canvas& canvas) override {
      ++draws;
      backdrop = canvas.backdropTexture();
      destination = canvas.targetFramebuffer();
      view = canvas.uiViewId();
    }

    uint32_t draws{0};
    bgfx::TextureHandle backdrop = BGFX_INVALID_HANDLE;
    bgfx::FrameBufferHandle destination = BGFX_INVALID_HANDLE;
    bgfx::ViewId view{0};
  } root;
  root.usesBackdrop(true);

  HostOverlay overlay;
  SwapTarget target = host::Offscreen{.size = {320, 180}, .dpi = 2.0f, .view = 16};
  ASSERT_TRUE(overlay.attach(target));
  RenderTarget source;
  RenderTarget output;
  ASSERT_TRUE(source.ensureValid(320, 180));
  ASSERT_TRUE(output.ensureValid(320, 180));
  target.host_color = source.texture();
  target.target_fb = output.handle();
  ASSERT_TRUE(overlay.present(target, root));
  EXPECT_EQ(root.draws, 1u);
  EXPECT_EQ(root.view, target.view);
  EXPECT_EQ(root.backdrop.idx, source.texture().idx);
  EXPECT_EQ(root.destination.idx, output.handle().idx);
  EXPECT_FLOAT_EQ(root.width(), 160.0f);
  EXPECT_FLOAT_EQ(root.height(), 90.0f);
  EXPECT_FALSE(bgfx::isValid(overlay.target().host_color));
  EXPECT_FALSE(bgfx::isValid(overlay.target().target_fb));
  EXPECT_FALSE(bgfx::isValid(overlay.canvas().backdropTexture()));

  // Noop cannot snapshot the active attachment. It must never be exposed to a sampler.
  target.host_color = output.texture();
  target.sampleable_target = true;
  auto frame = overlay.frame(target);
  ASSERT_TRUE(frame);
  EXPECT_GT(frame->remainingViewIds(), 0u);
  EXPECT_FALSE(bgfx::isValid(frame->backdropTexture()));
  auto owner = std::move(frame);
  EXPECT_FALSE(frame.renderOverlay(root));
  ASSERT_TRUE(owner.renderOverlay(root));
  EXPECT_EQ(root.draws, 2u);
  EXPECT_FALSE(bgfx::isValid(root.backdrop));
  EXPECT_EQ(root.destination.idx, output.handle().idx);
  owner.finish();
  EXPECT_FALSE(owner.renderOverlay(root));
  EXPECT_FALSE(overlay.target().sampleable_target);

  target.target_fb = BGFX_INVALID_HANDLE;
  EXPECT_FALSE(overlay.present(target, root));
  EXPECT_EQ(overlay.frameCount(), 2u);
  target.host_color = BGFX_INVALID_HANDLE;
  target.sampleable_target = false;
  ASSERT_TRUE(overlay.present(target, root));
  EXPECT_EQ(root.draws, 3u);
  EXPECT_FALSE(bgfx::isValid(root.backdrop));
  EXPECT_FALSE(bgfx::isValid(root.destination));
  EXPECT_EQ(overlay.rebindCount(), 1u);

  int stage = 0;
  overlay.onHostState([&stage]() noexcept { stage = 1; }, [&stage]() noexcept { stage = 3; })
      .onHostCapture([&]() noexcept {
        EXPECT_EQ(stage, 1);
        stage = 2;
        return source.texture();
      });
  auto captured = overlay.frame(target);
  ASSERT_TRUE(captured);
  EXPECT_EQ(stage, 2);
  EXPECT_EQ(captured->backdropTexture().idx, source.texture().idx);
  ASSERT_TRUE(captured.renderOverlay(root));
  EXPECT_FALSE(captured.renderOverlay(root));
  EXPECT_EQ(root.backdrop.idx, source.texture().idx);
  captured.finish();
  EXPECT_EQ(stage, 3);
  EXPECT_FALSE(bgfx::isValid(overlay.target().host_color));
  target.host_color = output.texture();
  auto explicit_color = overlay.frame(target);
  ASSERT_TRUE(explicit_color);
  EXPECT_EQ(stage, 1);
  EXPECT_EQ(explicit_color->backdropTexture().idx, output.texture().idx);
  explicit_color.finish();
}

TEST(HeadlessHooksTest, LastViewDoesNotWrapIntoHostViews) {
  HostOverlay overlay;
  SwapTarget target = host::Offscreen{};
  ASSERT_TRUE(overlay.attach(target));
  const auto max_views = bgfx::getCaps()->limits.maxViews;
  ASSERT_GT(max_views, 0u);
  ASSERT_LE(max_views, UINT16_MAX);
  target.view = static_cast<bgfx::ViewId>(max_views - 1u);
  auto frame = overlay.frame(target);
  ASSERT_TRUE(frame);
  EXPECT_EQ(frame->remainingViewIds(), 0u);
  struct Panel final : Frame {
    void draw(Canvas& c) override {
      ++draws;
      EXPECT_FALSE(bgfx::isValid(c.targetFramebuffer()));
    }
    uint32_t draws{0};
  } panel;
  panel.opacity(0.5f).renderMode(FrameRenderMode::CachedSurface);
  ASSERT_TRUE(frame.renderOverlay(panel));
  EXPECT_EQ(panel.draws, 1u);
  EXPECT_FALSE(frame->hasViewIdOverflowed());
  EXPECT_EQ(frame->allocateViewId(), target.view);
  EXPECT_TRUE(frame->hasViewIdOverflowed());
  frame.finish();
  target.view = static_cast<bgfx::ViewId>(max_views);
  EXPECT_FALSE(overlay.frame(target));
  EXPECT_EQ(overlay.frameCount(), 1u);
}

TEST(HeadlessHooksTest, DeveloperInputHookForwarding) {
  HostOverlay headless;
  // Simulate 2560x1440 physical display at 2.0x HiDPI -> 1280x720 logical UI coordinate space
  headless.resize(2560, 1440, 2.0f);
  EXPECT_EQ(headless.logicalWidth(), 1280);
  EXPECT_EQ(headless.logicalHeight(), 720);

  class GestureCaptureOverlay : public Frame {
  public:
    int tap_count { 0 };
    int pan_count { 0 };
    int pinch_count { 0 };
    int multi_touch_count { 0 };
    float last_pinch_scale { 1.0f };
    Point last_pan_delta {};

    void onEvent(const TouchEvent& ev) override {
      ev.consumed = true;
      if (ev.count >= 2) {
        ++multi_touch_count;
      }
    }

    void onEvent(const GestureEvent& ev) override {
      if (ev.type == GestureType::Tap) {
        ++tap_count;
      }
      else if (ev.type == GestureType::Pan) {
        ++pan_count;
        last_pan_delta = ev.delta;
      }
      else if (ev.type == GestureType::Pinch) {
        ++pinch_count;
        last_pinch_scale = ev.scale;
      }
    }

    void warmTouchCaptures() noexcept {
      static_cast<void>(ensureTouchCaptures());
    }
  };

  // Root overlay panel covering logical (0, 0, 600, 500) so (700, 600) is open game world
  GestureCaptureOverlay overlay_panel;
  overlay_panel.bounds(0.0f, 0.0f, 600.0f, 500.0f);

  Button btn("Deploy");
  btn.bounds(40.0f, 40.0f, 120.0f, 40.0f);
  int button_clicks = 0;
  btn.onClick([&button_clicks]() { ++button_clicks; });

  Slider slider(0.0f);
  slider.bounds(40.0f, 100.0f, 200.0f, 24.0f);

  TextEditor editor;
  editor.bounds(40.0f, 150.0f, 240.0f, 32.0f);
  editor.setFocused(true);

  overlay_panel.addChild(&btn);
  overlay_panel.addChild(&slider);
  overlay_panel.addChild(&editor);
  // Pre-warm lazy touch capture table outside the steady-state zero-alloc guard.
  overlay_panel.warmTouchCaptures();

  GestureRecognizer gesture_recognizer;

  {
    SCOPED_ZERO_ALLOC_GUARD();

    // 1. Physical coordinate conversion (2.0x HiDPI) & touch-blocking inspection
    // Physical (160, 120) -> Logical (80, 60), which hits `btn` inside `overlay_panel`
    const Point ui_pt = headless.toLogicalPoint(160.0f, 120.0f);
    EXPECT_FLOAT_EQ(ui_pt.x, 80.0f);
    EXPECT_FLOAT_EQ(ui_pt.y, 60.0f);
    EXPECT_TRUE(headless.consumesTouchAt(overlay_panel, ui_pt.x, ui_pt.y));

    // Physical (1800, 1200) -> Logical (900, 600), outside overlay -> passes through to game camera
    const Point game_pt = headless.toLogicalPoint(1800.0f, 1200.0f);
    EXPECT_FLOAT_EQ(game_pt.x, 900.0f);
    EXPECT_FLOAT_EQ(game_pt.y, 600.0f);
    EXPECT_FALSE(headless.consumesTouchAt(overlay_panel, game_pt.x, game_pt.y));

    // 2. Single-touch & Multi-touch + GestureRecognizer (Tap, Pan, Pinch) forwarding
    GestureEvent gesture {};

    // Tap at logical (300, 300)
    TouchEvent t_down {};
    t_down.type = TouchEventType::Down;
    t_down.count = 1;
    t_down.points[0].id = 0;
    t_down.points[0].position = headless.toLogicalPoint(600.0f, 600.0f);
    EXPECT_TRUE(headless.dispatchTouchEvent(overlay_panel, t_down));
    EXPECT_TRUE(t_down.consumed);
    EXPECT_FALSE(gesture_recognizer.processTouch(t_down, gesture));

    TouchEvent t_up = t_down;
    t_up.type = TouchEventType::Up;
    EXPECT_TRUE(headless.dispatchTouchEvent(overlay_panel, t_up));
    if (gesture_recognizer.processTouch(t_up, gesture)) {
      EXPECT_TRUE(headless.dispatchGestureEvent(overlay_panel, gesture));
    }
    EXPECT_EQ(overlay_panel.tap_count, 1);

    // Pan gesture at logical (300, 300) -> (340, 350)
    gesture_recognizer.reset();
    gesture_recognizer.processTouch(t_down, gesture);
    TouchEvent t_move = t_down;
    t_move.type = TouchEventType::Move;
    t_move.points[0].position = headless.toLogicalPoint(680.0f, 700.0f);
    EXPECT_TRUE(headless.dispatchTouchEvent(overlay_panel, t_move));
    if (gesture_recognizer.processTouch(t_move, gesture)) {
      EXPECT_TRUE(headless.dispatchGestureEvent(overlay_panel, gesture));
    }
    EXPECT_EQ(overlay_panel.pan_count, 1);
    EXPECT_FLOAT_EQ(overlay_panel.last_pan_delta.x, 40.0f);
    EXPECT_FLOAT_EQ(overlay_panel.last_pan_delta.y, 50.0f);

    // 2-finger Pinch zoom gesture
    gesture_recognizer.reset();
    TouchEvent pinch_down {};
    pinch_down.type = TouchEventType::Down;
    pinch_down.count = 2;
    pinch_down.points[0].id = 0;
    pinch_down.points[0].position = { 250.0f, 300.0f };
    pinch_down.points[1].id = 1;
    pinch_down.points[1].position = { 350.0f, 300.0f }; // dist = 100
    EXPECT_TRUE(headless.dispatchTouchEvent(overlay_panel, pinch_down));
    EXPECT_FALSE(gesture_recognizer.processTouch(pinch_down, gesture));

    TouchEvent pinch_move = pinch_down;
    pinch_move.type = TouchEventType::Move;
    pinch_move.points[0].position = { 200.0f, 300.0f };
    pinch_move.points[1].position = { 400.0f, 300.0f }; // dist = 200 -> 2.0x scale
    EXPECT_TRUE(headless.dispatchTouchEvent(overlay_panel, pinch_move));
    if (gesture_recognizer.processTouch(pinch_move, gesture)) {
      EXPECT_TRUE(headless.dispatchGestureEvent(overlay_panel, gesture));
    }
    EXPECT_GE(overlay_panel.multi_touch_count, 2);
    EXPECT_EQ(overlay_panel.pinch_count, 1);
    EXPECT_NEAR(overlay_panel.last_pinch_scale, 2.0f, 0.001f);

    // 3. Mouse clicks, drags, and wheel forwarded via dispatchMouseEvent
    MouseEvent m_down {};
    m_down.type = MouseEventType::Down;
    m_down.position = ui_pt; // (80, 60) inside Button
    EXPECT_TRUE(headless.dispatchMouseEvent(overlay_panel, m_down));

    MouseEvent m_up {};
    m_up.type = MouseEventType::Up;
    m_up.position = ui_pt;
    EXPECT_TRUE(headless.dispatchMouseEvent(overlay_panel, m_up));
    EXPECT_EQ(button_clicks, 1);

    // Mouse drag on Slider at logical (40..240, 100..124)
    MouseEvent s_down {};
    s_down.type = MouseEventType::Down;
    s_down.position = headless.toLogicalPoint(280.0f, 220.0f); // logical (140, 110) -> 50%
    EXPECT_TRUE(headless.dispatchMouseEvent(overlay_panel, s_down));
    EXPECT_NEAR(slider.value(), 0.5f, 0.01f);

    MouseEvent s_drag {};
    s_drag.type = MouseEventType::Move;
    s_drag.position = headless.toLogicalPoint(440.0f, 220.0f); // logical (220, 110) -> 90%
    EXPECT_TRUE(headless.dispatchMouseEvent(overlay_panel, s_drag));
    EXPECT_NEAR(slider.value(), 0.9f, 0.01f);

    MouseEvent s_up {};
    s_up.type = MouseEventType::Up;
    s_up.position = s_drag.position;
    EXPECT_TRUE(headless.dispatchMouseEvent(overlay_panel, s_up));

    MouseEvent wheel {};
    wheel.type = MouseEventType::Wheel;
    wheel.position = { 100.0f, 100.0f };
    wheel.wheel_delta = 3.0f;
    EXPECT_TRUE(headless.dispatchMouseEvent(overlay_panel, wheel));

    // 4. Keyboard input forwarded via dispatchKeyEvent typing into TextEditor
    const char* typed = "GG";
    for (int i = 0; typed[i] != '\0'; ++i) {
      KeyEvent key {};
      key.type = KeyEventType::TextInput;
      key.unicode_char = static_cast<uint32_t>(typed[i]);
      headless.dispatchKeyEvent(overlay_panel, key);
    }
    EXPECT_EQ(editor.text(), "GG");
  }
}

TEST(HeadlessHooksTest, SwapHookDraggableLiquidGlassAnywhereInWindow) {
    class LiquidGlassHookOverlay final : public Frame {
    public:
      LiquidGlassHookOverlay() noexcept {
        glass_bounds_ = Bounds(40.0f, 40.0f, 220.0f, 150.0f);
      }

      [[nodiscard]] bool consumesTouchAt(Point pt) const noexcept override {
        return glass_bounds_.contains(pt);
      }

      void onEvent(const MouseEvent& ev) override {
        if (ev.type == MouseEventType::Down && ev.button == 0 &&
            glass_bounds_.contains(ev.position)) {
          dragging_ = true;
          grab_ = Point(ev.position.x - glass_bounds_.x, ev.position.y - glass_bounds_.y);
        }
        else if (ev.type == MouseEventType::Move && dragging_) {
          const float max_x = std::max(0.0f, bounds_.width - glass_bounds_.width);
          const float max_y = std::max(0.0f, bounds_.height - glass_bounds_.height);
          glass_bounds_.x = std::clamp(ev.position.x - grab_.x, 0.0f, max_x);
          glass_bounds_.y = std::clamp(ev.position.y - grab_.y, 0.0f, max_y);
        }
        else if (ev.type == MouseEventType::Up && ev.button == 0) {
          dragging_ = false;
        }
      }

      void draw(Canvas& canvas) override {
        canvas.noShadow()
            .borderColor(Color(255, 255, 255, 56), 1.2f)
            .color(Color(255, 255, 255, 22))
            .roundedRect(glass_bounds_, 18.0f)
            .noBorder();
      }

      [[nodiscard]] Bounds glassBounds() const noexcept { return glass_bounds_; }

    private:
      Bounds glass_bounds_ {};
      Point grab_ {};
      bool dragging_ { false };
    };

    HostOverlay headless;
    LiquidGlassHookOverlay overlay;
    ASSERT_TRUE(headless.present(host::Offscreen{.size = {1280, 720}, .dpi = 1.0f}, overlay));
    EXPECT_EQ(headless.frameCount(), 1u);

    // Background passes through to host app; Liquid Glass consumes input.
    EXPECT_FALSE(headless.consumesTouchAt(overlay, 10.0f, 10.0f));
    EXPECT_TRUE(headless.consumesTouchAt(overlay, 100.0f, 100.0f));

    // Drag Liquid Glass to bottom-right of 1280x720 window
    MouseEvent down {};
    down.type = MouseEventType::Down;
    down.button = 0;
    down.position = Point(100.0f, 100.0f); // grab offset (60, 60)
    EXPECT_TRUE(headless.dispatchMouseEvent(overlay, down));

    MouseEvent move {};
    move.type = MouseEventType::Move;
    move.position = Point(1100.0f, 600.0f);
    EXPECT_TRUE(headless.dispatchMouseEvent(overlay, move));

    MouseEvent up {};
    up.type = MouseEventType::Up;
    up.button = 0;
    up.position = move.position;
    EXPECT_TRUE(headless.dispatchMouseEvent(overlay, up));

    EXPECT_FLOAT_EQ(overlay.glassBounds().x, 1040.0f);
    EXPECT_FLOAT_EQ(overlay.glassBounds().y, 540.0f);

    // Resize swapchain to 1920x1080 and drag into newly expanded window area
    const SwapTarget resized = host::Offscreen{.size = {1920, 1080}, .dpi = 1.0f};
    ASSERT_TRUE(headless.present(resized, overlay));
    EXPECT_EQ(headless.frameCount(), 2u);

    down.position = Point(1100.0f, 600.0f);
    EXPECT_TRUE(headless.dispatchMouseEvent(overlay, down));
    move.position = Point(1760.0f, 940.0f);
    EXPECT_TRUE(headless.dispatchMouseEvent(overlay, move));
    up.position = move.position;
    EXPECT_TRUE(headless.dispatchMouseEvent(overlay, up));

    EXPECT_FLOAT_EQ(overlay.glassBounds().x, 1700.0f);
    EXPECT_FLOAT_EQ(overlay.glassBounds().y, 880.0f);

    ASSERT_TRUE(headless.present(resized, overlay));
    EXPECT_EQ(headless.frameCount(), 3u);
    headless.detach();
  }

TEST(HeadlessHooksTest, ApplicationOnDemandWakeHooksH06) {
  class TestApp final : public Application {
   public:
    AppConfig configure() const override {
      AppConfig cfg{};
      cfg.frame_mode = FrameMode::OnDemand;
      cfg.clear_background = true;
      cfg.clear_color = Color(0, 0, 0, 0);
      cfg.default_font = false;
      return cfg;
    }
    void onDrawBackground(Canvas&) override {
      ++bg_calls;
    }
    int bg_calls{0};
  };

  HeadlessWindow win;
  ASSERT_TRUE(win.open("H06", 128, 128, GpuBackend::Noop));
  TestApp app;
  app.attachWindow(&win);
  ASSERT_TRUE(app.initializeGraphics(app.configure(), 128, 128));
  Frame root;
  root.bounds(0.0f, 0.0f, 128.0f, 128.0f);
  app.setRootFrame(&root);

  // Consume initial redraw frames until idle.
  for (int i = 0; i < 4; ++i) {
    static_cast<void>(app.stepFrame(1.0f / 60.0f));
  }
  EXPECT_FALSE(app.needsRedraw());
  EXPECT_GT(app.bg_calls, 0);

  const int calls_before = app.bg_calls;
  app.notifyFontAtlasLoaded();
  EXPECT_TRUE(app.needsRedraw());
  EXPECT_TRUE(app.stepFrame(1.0f / 60.0f));
  EXPECT_EQ(app.bg_calls, calls_before + 1);

  EXPECT_FALSE(app.needsRedraw());
  app.notifySurfaceRecreated();
  EXPECT_TRUE(app.needsRedraw());
  EXPECT_TRUE(app.stepFrame(1.0f / 60.0f));
  EXPECT_TRUE(app.stepFrame(1.0f / 60.0f));
  EXPECT_FALSE(app.needsRedraw());

  app.notifyHostFrameReady();
  EXPECT_TRUE(app.needsRedraw());
  EXPECT_TRUE(app.stepFrame(1.0f / 60.0f));
  EXPECT_FALSE(app.needsRedraw());

  app.shutdownGraphics();
  win.close();
}
