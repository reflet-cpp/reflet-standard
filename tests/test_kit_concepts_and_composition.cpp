#include "kit_test_common.h"

namespace reflet::test {

  namespace {

    // Generic action bar parameterized purely over a DesignSystemKit concept.
    template <reflet::kit::DesignSystemKit Kit>
    class SwappableActionBar final : public reflet::Frame {
     public:
      using ButtonType = typename reflet::kit::Ui<Kit>::Button;
      using ToggleType = typename reflet::kit::Ui<Kit>::Toggle;

      SwappableActionBar() noexcept {
        bounds(0.0f, 0.0f, 320.0f, 60.0f);

        button_.label("Apply");
        button_.bounds(10.0f, 10.0f, 120.0f, 40.0f);

#if REFLET_HAS_KIT_MATERIAL
        if constexpr (std::same_as<Kit, reflet::kit::MaterialKit> ||
                      std::same_as<Kit, reflet::kit::MaterialExpressiveKit>) {
          button_.variant(reflet::kit::material::MaterialButtonVariant::Tonal);
        } else
#endif
#if REFLET_HAS_KIT_CUPERTINO
            if constexpr (std::same_as<Kit, reflet::kit::CupertinoKit> ||
                          std::same_as<Kit, reflet::kit::CupertinoLiquidGlassKit>) {
          button_.style(reflet::kit::cupertino::CupertinoButtonStyle::Glass);
        } else
#endif
            if constexpr (std::same_as<Kit, reflet::kit::StandardKit>) {
          button_.style(reflet::ButtonStyle::Primary);
        }

        toggle_.label("Sync");
        toggle_.bounds(150.0f, 10.0f, 140.0f, 40.0f);

        addChild(&button_);
        addChild(&toggle_);
      }

      [[nodiscard]] ButtonType& button() noexcept {
        return button_;
      }

      [[nodiscard]] ToggleType& toggle() noexcept {
        return toggle_;
      }

     private:
      ButtonType button_{};
      ToggleType toggle_{};
    };

    // Compile-time KitSet test fixtures.
    struct TestHookTag {};
    struct TestFilterTag {};

    struct DispatchLog {
      std::array<int, 8> order{};
      std::size_t count{0};

      constexpr void push(int id) noexcept {
        if (count < order.size()) {
          order[count++] = id;
        }
      }
    };

    struct HookA {
      static constexpr void onEvent(TestHookTag, DispatchLog& log) noexcept {
        log.push(1);
      }
    };

    struct HookB {
      static constexpr void onEvent(TestHookTag, DispatchLog& log) noexcept {
        log.push(2);
      }
    };

    struct FilterPass {
      static constexpr bool onIntercept(TestFilterTag, DispatchLog& log) noexcept {
        log.push(10);
        return false;
      }
    };

    struct FilterConsume {
      static constexpr bool onIntercept(TestFilterTag, DispatchLog& log) noexcept {
        log.push(20);
        return true;
      }
    };

    struct FilterNever {
      static constexpr bool onIntercept(TestFilterTag, DispatchLog& log) noexcept {
        log.push(30);
        return false;
      }
    };

    // Tiny 1-widget custom kit for FallbackKit composition tests.
    struct MinimalBrandKit {
#if REFLET_HAS_KIT_CUPERTINO
      using Button = reflet::kit::cupertino::CupertinoButton;
#else
      using Button = reflet::Button;
#endif

      [[nodiscard]] static consteval reflet::KitInfo info() noexcept {
        return reflet::KitInfo{
            .name = "reflet.test.minimal_brand",
            .version = {1, 0, 0},
            .domain = "design-system",
        };
      }
    };

    template <reflet::kit::DesignSystemKit Kit>
    void verifySwappableActionBar() {
      SwappableActionBar<Kit> bar;
      int click_count = 0;
      int toggle_count = 0;
      bool last_checked = false;

      bar.button().onClick([&click_count]() { ++click_count; });
      bar.toggle().onChange([&toggle_count, &last_checked](bool checked) {
        ++toggle_count;
        last_checked = checked;
      });

      reflet::Frame* hovered = nullptr;
      reflet::Frame* capture = nullptr;

      // Click button via EventRouter.
      reflet::MouseEvent btn_down = makeMouseEvent(reflet::MouseEventType::Down, {60.0f, 30.0f});
      reflet::MouseEvent btn_up = makeMouseEvent(reflet::MouseEventType::Up, {60.0f, 30.0f});
      EXPECT_TRUE(reflet::EventRouter::dispatchMouse(bar, btn_down, hovered, capture));
      EXPECT_TRUE(reflet::EventRouter::dispatchMouse(bar, btn_up, hovered, capture));
      EXPECT_EQ(click_count, 1);

      // Click toggle on via EventRouter.
      reflet::MouseEvent tog_down = makeMouseEvent(reflet::MouseEventType::Down, {175.0f, 30.0f});
      reflet::MouseEvent tog_up = makeMouseEvent(reflet::MouseEventType::Up, {175.0f, 30.0f});
      EXPECT_TRUE(reflet::EventRouter::dispatchMouse(bar, tog_down, hovered, capture));
      EXPECT_TRUE(reflet::EventRouter::dispatchMouse(bar, tog_up, hovered, capture));
      EXPECT_TRUE(bar.toggle().isChecked());
      EXPECT_EQ(toggle_count, 1);
      EXPECT_TRUE(last_checked);

      // Click toggle off via EventRouter.
      reflet::MouseEvent tog_down2 = makeMouseEvent(reflet::MouseEventType::Down, {175.0f, 30.0f});
      reflet::MouseEvent tog_up2 = makeMouseEvent(reflet::MouseEventType::Up, {175.0f, 30.0f});
      EXPECT_TRUE(reflet::EventRouter::dispatchMouse(bar, tog_down2, hovered, capture));
      EXPECT_TRUE(reflet::EventRouter::dispatchMouse(bar, tog_up2, hovered, capture));
      EXPECT_FALSE(bar.toggle().isChecked());
      EXPECT_EQ(toggle_count, 2);
      EXPECT_FALSE(last_checked);
    }

  }  // namespace

  // ---------------------------------------------------------------------------
  // 1. Kit metadata & C++20 design-system concepts (consolidated 7-kit architecture)
  // ---------------------------------------------------------------------------
  TEST(RefletKitsTest, KitMetadataAndConcepts) {
    static_assert(reflet::RefletKit<reflet::kit::FoundationKit>);
    static_assert(reflet::RefletKit<reflet::kit::InteractionKit>);
    static_assert(reflet::RefletKit<reflet::kit::DiagnosticsKit>);
    static_assert(reflet::RefletKit<reflet::kit::VfxKit>);
    static_assert(reflet::RefletKit<reflet::kit::StandardKit>);
    static_assert(reflet::RefletKit<reflet::kit::ChartsKit>);
#if REFLET_HAS_KIT_MATERIAL
    static_assert(reflet::RefletKit<reflet::kit::MaterialKit>);
    static_assert(reflet::RefletKit<reflet::kit::MaterialExpressiveKit>);
#endif
#if REFLET_HAS_KIT_CUPERTINO
    static_assert(reflet::RefletKit<reflet::kit::CupertinoKit>);
    static_assert(reflet::RefletKit<reflet::kit::CupertinoLiquidGlassKit>);
#endif

    static_assert(reflet::kit::DesignSystemKit<reflet::kit::StandardKit>);
#if REFLET_HAS_KIT_MATERIAL
    static_assert(reflet::kit::DesignSystemKit<reflet::kit::MaterialKit>);
    static_assert(reflet::kit::DesignSystemKit<reflet::kit::MaterialExpressiveKit>);
#endif
#if REFLET_HAS_KIT_CUPERTINO
    static_assert(reflet::kit::DesignSystemKit<reflet::kit::CupertinoKit>);
    static_assert(reflet::kit::DesignSystemKit<reflet::kit::CupertinoLiquidGlassKit>);
#endif

#if REFLET_HAS_KIT_MATERIAL
    static_assert(reflet::kit::HasChipWidget<reflet::kit::MaterialKit>);
    static_assert(reflet::kit::HasChipWidget<reflet::kit::MaterialExpressiveKit>);
#endif
    static_assert(!reflet::kit::HasChipWidget<reflet::kit::StandardKit>);
#if REFLET_HAS_KIT_CUPERTINO
    static_assert(reflet::kit::HasSwitchWidget<reflet::kit::CupertinoKit>);
    static_assert(reflet::kit::HasSwitchWidget<reflet::kit::CupertinoLiquidGlassKit>);
#endif
#if REFLET_HAS_KIT_MATERIAL
    static_assert(reflet::kit::HasSwitchWidget<reflet::kit::MaterialKit>);
    static_assert(reflet::kit::HasSwitchWidget<reflet::kit::MaterialExpressiveKit>);
#endif

#if !defined(REFLET_HAS_WIDGET_SLIDER) || REFLET_HAS_WIDGET_SLIDER
    static_assert(reflet::kit::HasSliderWidget<reflet::kit::StandardKit>);
#endif
#if !defined(REFLET_HAS_WIDGET_CARD) || REFLET_HAS_WIDGET_CARD
    static_assert(reflet::kit::HasCardWidget<reflet::kit::StandardKit>);
#endif
#if !defined(REFLET_HAS_WIDGET_TEXT_EDITOR) || REFLET_HAS_WIDGET_TEXT_EDITOR
    static_assert(reflet::kit::HasTextInputWidget<reflet::kit::StandardKit>);
#endif
#if !defined(REFLET_HAS_WIDGET_PROGRESS_BAR) || REFLET_HAS_WIDGET_PROGRESS_BAR
    static_assert(reflet::kit::HasProgressWidget<reflet::kit::StandardKit>);
#endif
#if !defined(REFLET_HAS_WIDGET_TAB_BAR) || REFLET_HAS_WIDGET_TAB_BAR
    static_assert(reflet::kit::HasTabBarWidget<reflet::kit::StandardKit>);
#endif
#if !defined(REFLET_HAS_WIDGET_DROPDOWN) || REFLET_HAS_WIDGET_DROPDOWN
    static_assert(reflet::kit::HasDropdownWidget<reflet::kit::StandardKit>);
#endif

    constexpr auto foundation_info = reflet::kitInfo<reflet::kit::FoundationKit>();
    constexpr auto interaction_info = reflet::kitInfo<reflet::kit::InteractionKit>();
    constexpr auto diagnostics_info = reflet::kitInfo<reflet::kit::DiagnosticsKit>();
    constexpr auto vfx_info = reflet::kitInfo<reflet::kit::VfxKit>();
    constexpr auto standard_info = reflet::kitInfo<reflet::kit::StandardKit>();
    constexpr auto charts_info = reflet::kitInfo<reflet::kit::ChartsKit>();
#if REFLET_HAS_KIT_MATERIAL
    constexpr auto material_info = reflet::kitInfo<reflet::kit::MaterialKit>();
    constexpr auto material_expr_info = reflet::kitInfo<reflet::kit::MaterialExpressiveKit>();
#endif
#if REFLET_HAS_KIT_CUPERTINO
    constexpr auto cupertino_info = reflet::kitInfo<reflet::kit::CupertinoKit>();
    constexpr auto cupertino_glass_info = reflet::kitInfo<reflet::kit::CupertinoLiquidGlassKit>();
#endif

    static_assert(foundation_info.name == "reflet.kit.foundation");
    static_assert(foundation_info.domain == "foundation");
    static_assert(foundation_info.version == reflet::KitVersion{1, 0, 0});

    static_assert(interaction_info.name == "reflet.kit.interaction");
    static_assert(interaction_info.domain == "interaction");
    static_assert(interaction_info.version == reflet::KitVersion{1, 0, 0});

    static_assert(diagnostics_info.name == "reflet.kit.diagnostics");
    static_assert(diagnostics_info.domain == "diagnostics");
    static_assert(diagnostics_info.version == reflet::KitVersion{1, 0, 0});

    static_assert(vfx_info.name == "reflet.kit.vfx");
    static_assert(vfx_info.domain == "vfx");
    static_assert(vfx_info.version == reflet::KitVersion{1, 0, 0});

    static_assert(standard_info.name == "reflet.kit.standard");
    static_assert(standard_info.domain == "design-system");
    static_assert(standard_info.version == reflet::KitVersion{1, 0, 0});

    static_assert(charts_info.name == "reflet.kit.charts");
    static_assert(charts_info.domain == "charts");
    static_assert(charts_info.version == reflet::KitVersion{1, 0, 0});

#if REFLET_HAS_KIT_MATERIAL
    static_assert(material_info.name == "reflet.kit.material");
    static_assert(material_info.domain == "design-system");
    static_assert(material_info.version == reflet::KitVersion{1, 3, 0});

    static_assert(material_expr_info.name == "reflet.kit.material.expressive");
    static_assert(material_expr_info.domain == "design-system");
    static_assert(material_expr_info.version == reflet::KitVersion{1, 3, 0});
#endif

#if REFLET_HAS_KIT_CUPERTINO
    static_assert(cupertino_info.name == "reflet.kit.cupertino");
    static_assert(cupertino_info.domain == "design-system");
    static_assert(cupertino_info.version == reflet::KitVersion{1, 0, 0});

    static_assert(cupertino_glass_info.name == "reflet.kit.cupertino.liquid_glass");
    static_assert(cupertino_glass_info.domain == "design-system");
    static_assert(cupertino_glass_info.version == reflet::KitVersion{1, 0, 0});
#endif

    EXPECT_EQ(foundation_info.name, "reflet.kit.foundation");
    EXPECT_EQ(interaction_info.name, "reflet.kit.interaction");
    EXPECT_EQ(diagnostics_info.name, "reflet.kit.diagnostics");
    EXPECT_EQ(vfx_info.name, "reflet.kit.vfx");
    EXPECT_EQ(standard_info.name, "reflet.kit.standard");
#if REFLET_HAS_KIT_MATERIAL
    EXPECT_EQ(material_info.name, "reflet.kit.material");
    EXPECT_EQ(material_expr_info.name, "reflet.kit.material.expressive");
#endif
#if REFLET_HAS_KIT_CUPERTINO
    EXPECT_EQ(cupertino_info.name, "reflet.kit.cupertino");
    EXPECT_EQ(cupertino_glass_info.name, "reflet.kit.cupertino.liquid_glass");
#endif
  }

  // ---------------------------------------------------------------------------
  // 2. Swappable design-system kit template via Ui<Kit>
  // ---------------------------------------------------------------------------
  TEST(RefletKitsTest, SwappableDesignSystemKitTemplate) {
    verifySwappableActionBar<reflet::kit::StandardKit>();
#if REFLET_HAS_KIT_MATERIAL
    verifySwappableActionBar<reflet::kit::MaterialKit>();
    verifySwappableActionBar<reflet::kit::MaterialExpressiveKit>();
#endif
#if REFLET_HAS_KIT_CUPERTINO
    verifySwappableActionBar<reflet::kit::CupertinoKit>();
    verifySwappableActionBar<reflet::kit::CupertinoLiquidGlassKit>();
#endif
  }

  // ---------------------------------------------------------------------------
  // 2b. Zero-cost FallbackKit<Primary, Fallback> composition
  // ---------------------------------------------------------------------------
  TEST(RefletKitsTest, FallbackKitComposition) {
    using ComposedKit = reflet::kit::FallbackKit<MinimalBrandKit, reflet::kit::StandardKit>;
    static_assert(reflet::kit::DesignSystemKit<ComposedKit>);
    static_assert(reflet::kitInfo<ComposedKit>().name == "reflet.test.minimal_brand");
#if REFLET_HAS_KIT_CUPERTINO
    static_assert(std::same_as<ComposedKit::Button, reflet::kit::cupertino::CupertinoButton>);
#else
    static_assert(std::same_as<ComposedKit::Button, reflet::Button>);
#endif
    static_assert(std::same_as<ComposedKit::Toggle, reflet::Toggle>);
    static_assert(std::same_as<ComposedKit::Theme, reflet::WindowTheme>);
#if !defined(REFLET_HAS_WIDGET_SLIDER) || REFLET_HAS_WIDGET_SLIDER
    static_assert(reflet::kit::HasSliderWidget<ComposedKit>);
    static_assert(std::same_as<reflet::kit::Ui<ComposedKit>::Slider, reflet::Slider>);
#endif

    verifySwappableActionBar<ComposedKit>();

#if REFLET_HAS_KIT_MATERIAL
    using MaterialComposedKit = reflet::kit::FallbackKit<reflet::kit::MaterialExpressiveKit, reflet::kit::StandardKit>;
    static_assert(reflet::kit::DesignSystemKit<MaterialComposedKit>);
    static_assert(std::same_as<MaterialComposedKit::Button, reflet::kit::material::MaterialButton>);
    static_assert(std::same_as<MaterialComposedKit::Toggle, reflet::kit::material::MaterialChip>);
#if !defined(REFLET_HAS_WIDGET_SLIDER) || REFLET_HAS_WIDGET_SLIDER
    static_assert(reflet::kit::HasSliderWidget<MaterialComposedKit>);
    static_assert(std::same_as<reflet::kit::Ui<MaterialComposedKit>::Slider, reflet::kit::material::MaterialSlider>);
#endif
    verifySwappableActionBar<MaterialComposedKit>();
#endif

#if REFLET_HAS_KIT_CUPERTINO
    using CupertinoComposedKit = reflet::kit::FallbackKit<reflet::kit::CupertinoKit, reflet::kit::StandardKit>;
    static_assert(reflet::kit::DesignSystemKit<CupertinoComposedKit>);
    static_assert(std::same_as<CupertinoComposedKit::Button, reflet::kit::cupertino::CupertinoButton>);
    static_assert(std::same_as<CupertinoComposedKit::Toggle, reflet::kit::cupertino::CupertinoSwitch>);
#if !defined(REFLET_HAS_WIDGET_SLIDER) || REFLET_HAS_WIDGET_SLIDER
    static_assert(reflet::kit::HasSliderWidget<CupertinoComposedKit>);
    static_assert(std::same_as<reflet::kit::Ui<CupertinoComposedKit>::Slider, reflet::kit::cupertino::CupertinoSlider>);
#endif
    verifySwappableActionBar<CupertinoComposedKit>();
#endif
  }

  // ---------------------------------------------------------------------------
  // 3. Compile-time KitSet static hook dispatch & filter short-circuiting
  // ---------------------------------------------------------------------------
  TEST(RefletKitsTest, CompileTimeKitSetHooks) {
    static_assert(reflet::KitSet<EmptyKit>::handlerCount<TestHookTag, DispatchLog&>() == 0u);
    static_assert(reflet::KitSet<EmptyKit>::interceptorCount<TestFilterTag, DispatchLog&>() == 0u);
    static_assert(reflet::KitSet<HookA, EmptyKit, HookB>::handlerCount<TestHookTag, DispatchLog&>() == 2u);
    static_assert(
        reflet::KitSet<FilterPass, FilterConsume, FilterNever>::interceptorCount<TestFilterTag, DispatchLog&>() == 3u);

    DispatchLog empty_log{};
    reflet::KitSet<EmptyKit>::dispatch<TestHookTag>(empty_log);
    EXPECT_EQ(empty_log.count, 0u);
    EXPECT_FALSE((reflet::KitSet<EmptyKit>::dispatchIntercept<TestFilterTag>(empty_log)));
    EXPECT_EQ(empty_log.count, 0u);

    DispatchLog order_log{};
    reflet::KitSet<HookA, EmptyKit, HookB>::dispatch<TestHookTag>(order_log);
    ASSERT_EQ(order_log.count, 2u);
    EXPECT_EQ(order_log.order[0], 1);
    EXPECT_EQ(order_log.order[1], 2);

    DispatchLog filter_log{};
    const bool consumed =
        reflet::KitSet<FilterPass, FilterConsume, FilterNever>::dispatchIntercept<TestFilterTag>(filter_log);
    EXPECT_TRUE(consumed);
    ASSERT_EQ(filter_log.count, 2u);
    EXPECT_EQ(filter_log.order[0], 10);
    EXPECT_EQ(filter_log.order[1], 20);
  }
}  // namespace reflet::test
