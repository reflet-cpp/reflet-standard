#include "kit_test_common.h"

namespace reflet::test {

#if REFLET_HAS_KIT_MATERIAL
  // ---------------------------------------------------------------------------
  // 7. Material (Expressive & Classic) physics & zero-alloc draw
  // ---------------------------------------------------------------------------
  TEST(RefletKitsTest, MaterialMechanicsAndZeroAllocDraw) {
    // Expressive MaterialButton: spring corner-radius morph + ripple progress + click + zero-alloc draw.
    reflet::kit::material::MaterialButton btn("Expressive", reflet::kit::material::MaterialButtonVariant::Filled,
                                              reflet::kit::material::kExpressiveDarkScheme,
                                              reflet::kit::material::MaterialStylePreset::Expressive);
    btn.bounds(0.0f, 0.0f, 140.0f, 40.0f);
    int clicks = 0;
    btn.onClick([&clicks]() { ++clicks; });

    EXPECT_EQ(btn.preset(), reflet::kit::material::MaterialStylePreset::Expressive);
    EXPECT_NEAR(btn.currentCornerRadius(), reflet::kit::material::kClassicButtonRadius, 0.01f);

    btn.onEvent(makeMouseEvent(reflet::MouseEventType::Down, {70.0f, 20.0f}));
    for (int i = 0; i < 4; ++i) {
      btn.onTick(0.016f);
    }
    EXPECT_LT(btn.currentCornerRadius(), 18.0f);
    EXPECT_GT(btn.rippleProgress(), 0.0f);

    btn.onEvent(makeMouseEvent(reflet::MouseEventType::Up, {70.0f, 20.0f}));
    EXPECT_EQ(clicks, 1);

    for (int i = 0; i < 40; ++i) {
      btn.onTick(0.016f);
    }
    EXPECT_NEAR(btn.currentCornerRadius(), reflet::kit::material::kClassicButtonRadius, 1.0f);

    reflet::Canvas canvas;
    reflet::RetainedBatch batch;
    ASSERT_TRUE(batch.initialize(128u, 256u));

    // Pre-warm canvas/font caches before zero-alloc verification.
    ASSERT_TRUE(canvas.beginRetainedCapture(batch));
    btn.draw(canvas);
    ASSERT_TRUE(canvas.endRetainedCapture());

    {
      SCOPED_ZERO_ALLOC_GUARD();
      ASSERT_TRUE(canvas.beginRetainedCapture(batch));
      btn.draw(canvas);
      ASSERT_TRUE(canvas.endRetainedCapture());
    }
    EXPECT_GT(batch.shapeCount(), 0u);

    // Classic MaterialButton: steady pill corner radius + ripple progress + click + zero-alloc draw.
    reflet::kit::material::MaterialButton classic_btn = reflet::kit::material::MaterialButton::classic("Classic");
    classic_btn.bounds(0.0f, 0.0f, 140.0f, 40.0f);
    int classic_clicks = 0;
    classic_btn.onClick([&classic_clicks]() { ++classic_clicks; });

    EXPECT_EQ(classic_btn.preset(), reflet::kit::material::MaterialStylePreset::Classic);
    EXPECT_NEAR(classic_btn.currentCornerRadius(), reflet::kit::material::kClassicButtonRadius, 0.01f);

    classic_btn.onEvent(makeMouseEvent(reflet::MouseEventType::Down, {70.0f, 20.0f}));
    for (int i = 0; i < 4; ++i) {
      classic_btn.onTick(0.016f);
    }
    EXPECT_NEAR(classic_btn.currentCornerRadius(), reflet::kit::material::kClassicButtonRadius, 0.01f);
    EXPECT_GT(classic_btn.rippleProgress(), 0.0f);

    classic_btn.onEvent(makeMouseEvent(reflet::MouseEventType::Up, {70.0f, 20.0f}));
    EXPECT_EQ(classic_clicks, 1);

    ASSERT_TRUE(canvas.beginRetainedCapture(batch));
    classic_btn.draw(canvas);
    ASSERT_TRUE(canvas.endRetainedCapture());

    {
      SCOPED_ZERO_ALLOC_GUARD();
      ASSERT_TRUE(canvas.beginRetainedCapture(batch));
      classic_btn.draw(canvas);
      ASSERT_TRUE(canvas.endRetainedCapture());
    }
    EXPECT_GT(batch.shapeCount(), 0u);

    // MaterialChip: click toggles checked/selected, morphs corner radius 8px <-> pill, zero-alloc draw.
    reflet::kit::material::MaterialChip chip("Filter");
    chip.bounds(0.0f, 0.0f, 100.0f, 32.0f);
    int changes = 0;
    bool last_selected = false;
    chip.onChange([&changes, &last_selected](bool selected) {
      ++changes;
      last_selected = selected;
    });

    EXPECT_FALSE(chip.isChecked());
    EXPECT_FALSE(chip.isSelected());
    EXPECT_NEAR(chip.currentCornerRadius(), reflet::kit::material::kChipUnselectedRadius, 0.01f);

    chip.onEvent(makeMouseEvent(reflet::MouseEventType::Down, {50.0f, 16.0f}));
    chip.onEvent(makeMouseEvent(reflet::MouseEventType::Up, {50.0f, 16.0f}));
    EXPECT_TRUE(chip.isChecked());
    EXPECT_TRUE(chip.isSelected());
    EXPECT_EQ(changes, 1);
    EXPECT_TRUE(last_selected);

    for (int i = 0; i < 40; ++i) {
      chip.onTick(0.016f);
    }
    EXPECT_NEAR(chip.currentCornerRadius(), 16.0f, 1.0f);

    chip.onEvent(makeMouseEvent(reflet::MouseEventType::Down, {50.0f, 16.0f}));
    chip.onEvent(makeMouseEvent(reflet::MouseEventType::Up, {50.0f, 16.0f}));
    EXPECT_FALSE(chip.isChecked());
    EXPECT_EQ(changes, 2);
    EXPECT_FALSE(last_selected);

    for (int i = 0; i < 40; ++i) {
      chip.onTick(0.016f);
    }
    EXPECT_NEAR(chip.currentCornerRadius(), reflet::kit::material::kChipUnselectedRadius, 1.0f);

    ASSERT_TRUE(canvas.beginRetainedCapture(batch));
    chip.draw(canvas);
    ASSERT_TRUE(canvas.endRetainedCapture());

    {
      SCOPED_ZERO_ALLOC_GUARD();
      ASSERT_TRUE(canvas.beginRetainedCapture(batch));
      chip.draw(canvas);
      ASSERT_TRUE(canvas.endRetainedCapture());
    }
    EXPECT_GT(batch.shapeCount(), 0u);
  }
#endif  // REFLET_HAS_KIT_MATERIAL

#if REFLET_HAS_KIT_CUPERTINO
  // ---------------------------------------------------------------------------
  // 8. Cupertino Kit tactile physics & zero-alloc draw
  // ---------------------------------------------------------------------------
  TEST(RefletKitsTest, CupertinoMechanicsAndZeroAllocDraw) {
    // CupertinoButton: scale compression + opacity dim on press, recovery on release, zero-alloc draw.
    reflet::kit::cupertino::CupertinoButton btn("Continue", reflet::kit::cupertino::CupertinoButtonStyle::Glass);
    btn.bounds(0.0f, 0.0f, 140.0f, 44.0f);
    int clicks = 0;
    btn.onClick([&clicks]() { ++clicks; });

    EXPECT_FLOAT_EQ(btn.currentScale(), 1.0f);
    EXPECT_FLOAT_EQ(btn.currentOpacity(), 1.0f);

    btn.onEvent(makeMouseEvent(reflet::MouseEventType::Down, {70.0f, 22.0f}));
    for (int i = 0; i < 5; ++i) {
      btn.onTick(0.016f);
    }
    EXPECT_LT(btn.currentScale(), 0.99f);
    EXPECT_LT(btn.currentOpacity(), 0.95f);

    btn.onEvent(makeMouseEvent(reflet::MouseEventType::Up, {70.0f, 22.0f}));
    EXPECT_EQ(clicks, 1);

    for (int i = 0; i < 40; ++i) {
      btn.onTick(0.016f);
    }
    EXPECT_NEAR(btn.currentScale(), 1.0f, 0.01f);
    EXPECT_NEAR(btn.currentOpacity(), 1.0f, 0.01f);

    reflet::Canvas canvas;
    reflet::RetainedBatch batch;
    ASSERT_TRUE(batch.initialize(128u, 256u));

    // Opaque glass emits vector shapes directly in headless retained-capture mode.
    btn.glassAppearance(reflet::kit::cupertino::GlassAppearance::Opaque);

    // Pre-warm before zero-alloc verification.
    ASSERT_TRUE(canvas.beginRetainedCapture(batch));
    btn.draw(canvas);
    ASSERT_TRUE(canvas.endRetainedCapture());

    {
      SCOPED_ZERO_ALLOC_GUARD();
      ASSERT_TRUE(canvas.beginRetainedCapture(batch));
      btn.draw(canvas);
      ASSERT_TRUE(canvas.endRetainedCapture());
    }
    EXPECT_GT(batch.shapeCount(), 0u);

    // CupertinoSwitch: thumb stretches while pressed, toggles on release, slides 0 -> 1, zero-alloc draw.
    reflet::kit::cupertino::CupertinoSwitch sw(false, "Wi-Fi");
    sw.bounds(0.0f, 0.0f, 140.0f, 31.0f);
    int changes = 0;
    bool last_checked = false;
    sw.onChange([&changes, &last_checked](bool checked) {
      ++changes;
      last_checked = checked;
    });

    EXPECT_FALSE(sw.isChecked());
    EXPECT_FLOAT_EQ(sw.slideProgress(), 0.0f);
    EXPECT_FLOAT_EQ(sw.thumbStretchPx(), 0.0f);

    sw.onEvent(makeMouseEvent(reflet::MouseEventType::Down, {25.0f, 15.0f}));
    for (int i = 0; i < 4; ++i) {
      sw.onTick(0.016f);
    }
    EXPECT_GT(sw.thumbStretchPx(), 0.5f);

    sw.onEvent(makeMouseEvent(reflet::MouseEventType::Up, {25.0f, 15.0f}));
    EXPECT_TRUE(sw.isChecked());
    EXPECT_EQ(changes, 1);
    EXPECT_TRUE(last_checked);

    for (int i = 0; i < 40; ++i) {
      sw.onTick(0.016f);
    }
    EXPECT_GT(sw.slideProgress(), 0.95f);
    EXPECT_LT(sw.thumbStretchPx(), 0.5f);

    ASSERT_TRUE(canvas.beginRetainedCapture(batch));
    sw.draw(canvas);
    ASSERT_TRUE(canvas.endRetainedCapture());

    {
      SCOPED_ZERO_ALLOC_GUARD();
      ASSERT_TRUE(canvas.beginRetainedCapture(batch));
      sw.draw(canvas);
      ASSERT_TRUE(canvas.endRetainedCapture());
    }
    EXPECT_GT(batch.shapeCount(), 0u);
  }
#endif  // REFLET_HAS_KIT_CUPERTINO

#if REFLET_HAS_KIT_MATERIAL && REFLET_HAS_KIT_CUPERTINO
  // ---------------------------------------------------------------------------
  // 9. Kit widget footprint, theme propagation & single-axis fixed sizing
  // ---------------------------------------------------------------------------
  TEST(RefletKitsTest, KitWidgetFootprintThemeAndSizing) {
    static_assert(sizeof(reflet::kit::material::MaterialButton) < 2048,
                  "MaterialButton exceeded 2 KiB footprint guard");
    static_assert(sizeof(reflet::kit::cupertino::CupertinoButton) < 2048,
                  "CupertinoButton exceeded 2 KiB footprint guard");

    reflet::Frame root;
    root.bounds(0.0f, 0.0f, 640.0f, 480.0f);

    reflet::kit::material::MaterialButton mat_expr_btn("Expressive");
    reflet::kit::material::MaterialButton mat_classic_btn = reflet::kit::material::MaterialButton::classic("Classic");
    reflet::kit::material::MaterialChip mat_chip("Filter");
    reflet::kit::cupertino::CupertinoButton cup_classic_btn("Classic",
                                                            reflet::kit::cupertino::CupertinoButtonStyle::Filled);
    reflet::kit::cupertino::CupertinoButton cup_glass_btn("Liquid",
                                                          reflet::kit::cupertino::CupertinoButtonStyle::Glass);
    cup_glass_btn.theme(reflet::kit::cupertino::kLiquidGlassDarkTheme);
    reflet::kit::cupertino::CupertinoSwitch cup_sw(false, "Wi-Fi");
    cup_sw.theme(reflet::kit::cupertino::kLiquidGlassDarkTheme);

    mat_expr_btn.bounds(10.0f, 10.0f, 140.0f, 40.0f);
    mat_classic_btn.bounds(160.0f, 10.0f, 140.0f, 40.0f);
    mat_chip.bounds(10.0f, 60.0f, 100.0f, 32.0f);
    cup_classic_btn.bounds(10.0f, 100.0f, 140.0f, 44.0f);
    cup_glass_btn.bounds(160.0f, 100.0f, 140.0f, 44.0f);
    cup_sw.bounds(10.0f, 160.0f, 140.0f, 31.0f);

    root.addChild(&mat_expr_btn);
    root.addChild(&mat_classic_btn);
    root.addChild(&mat_chip);
    root.addChild(&cup_classic_btn);
    root.addChild(&cup_glass_btn);
    root.addChild(&cup_sw);

    const reflet::WindowTheme light_theme =
        reflet::WindowTheme::preset(reflet::WindowFrameStyle::Auto, reflet::ThemeAppearance::Light);
    const reflet::WindowTheme dark_theme =
        reflet::WindowTheme::preset(reflet::WindowFrameStyle::Auto, reflet::ThemeAppearance::Dark);

    // Verify theme helpers preserve Classic/Expressive and Classic/LiquidGlass families.
    const auto cup_light_classic = reflet::kit::cupertino::themeFromSystemTheme(
        light_theme, reflet::kit::cupertino::CupertinoSurfaceStyle::Classic);
    const auto cup_light_glass = reflet::kit::cupertino::themeFromSystemTheme(
        light_theme, reflet::kit::cupertino::CupertinoSurfaceStyle::LiquidGlass);
    EXPECT_EQ(reflet::kit::cupertino::surfaceStyleForTheme(cup_light_classic),
              reflet::kit::cupertino::CupertinoSurfaceStyle::Classic);
    EXPECT_EQ(reflet::kit::cupertino::surfaceStyleForTheme(cup_light_glass),
              reflet::kit::cupertino::CupertinoSurfaceStyle::LiquidGlass);
    EXPECT_EQ(reflet::kit::cupertino::themeFromSystemTheme(
                  dark_theme, reflet::kit::cupertino::surfaceStyleForTheme(cup_light_glass)),
              reflet::kit::cupertino::kLiquidGlassDarkTheme);
    EXPECT_EQ(reflet::kit::cupertino::themeFromSystemTheme(
                  dark_theme, reflet::kit::cupertino::surfaceStyleForTheme(cup_light_classic)),
              reflet::kit::cupertino::kDarkTheme);

    reflet::WindowTheme no_accent_light = light_theme;
    no_accent_light.accent = reflet::Color(0, 0, 0, 0);
    EXPECT_EQ(reflet::kit::material::schemeFromSystemTheme(no_accent_light,
                                                           reflet::kit::material::MaterialStylePreset::Classic),
              reflet::kit::material::kLightScheme);
    EXPECT_EQ(reflet::kit::material::schemeFromSystemTheme(no_accent_light,
                                                           reflet::kit::material::MaterialStylePreset::Expressive),
              reflet::kit::material::kExpressiveLightScheme);

    // Direct onThemeChanged must update scheme/theme, preserve preset families, and request redraw.
    root.clearDamage();
    mat_expr_btn.onThemeChanged(light_theme);
    mat_classic_btn.onThemeChanged(light_theme);
    mat_chip.onThemeChanged(light_theme);
    cup_classic_btn.onThemeChanged(light_theme);
    cup_glass_btn.onThemeChanged(light_theme);
    cup_sw.onThemeChanged(light_theme);
    EXPECT_EQ(mat_expr_btn.preset(), reflet::kit::material::MaterialStylePreset::Expressive);
    EXPECT_EQ(mat_classic_btn.preset(), reflet::kit::material::MaterialStylePreset::Classic);
    EXPECT_EQ(mat_chip.preset(), reflet::kit::material::MaterialStylePreset::Expressive);
    EXPECT_TRUE(mat_expr_btn.hasDamage());
    EXPECT_TRUE(mat_classic_btn.hasDamage());
    EXPECT_TRUE(mat_chip.hasDamage());
    EXPECT_TRUE(cup_classic_btn.hasDamage());
    EXPECT_TRUE(cup_glass_btn.hasDamage());
    EXPECT_TRUE(cup_sw.hasDamage());

    // Recursive applyTheme propagation must succeed, preserve families, and mark widgets dirty.
    root.clearDamage();
    root.applyTheme(dark_theme);
    EXPECT_EQ(mat_expr_btn.preset(), reflet::kit::material::MaterialStylePreset::Expressive);
    EXPECT_EQ(mat_classic_btn.preset(), reflet::kit::material::MaterialStylePreset::Classic);
    EXPECT_EQ(mat_chip.preset(), reflet::kit::material::MaterialStylePreset::Expressive);
    EXPECT_TRUE(mat_expr_btn.hasDamage());
    EXPECT_TRUE(mat_classic_btn.hasDamage());
    EXPECT_TRUE(mat_chip.hasDamage());
    EXPECT_TRUE(cup_classic_btn.hasDamage());
    EXPECT_TRUE(cup_glass_btn.hasDamage());
    EXPECT_TRUE(cup_sw.hasDamage());

    // Single-axis SizeMode::Fixed in preferredSize() preserves the unconstrained axis.
    auto checkSingleAxisFixed = [](auto& widget) {
      const reflet::Point natural = widget.preferredSize();
      EXPECT_GT(natural.x, 0.0f);
      EXPECT_GT(natural.y, 0.0f);

      widget.fixedWidth(220.0f);
      const reflet::Point fixed_w = widget.preferredSize();
      EXPECT_FLOAT_EQ(fixed_w.x, 220.0f);
      EXPECT_FLOAT_EQ(fixed_w.y, natural.y);

      widget.layoutParams().setWidth(reflet::SizeSpec::wrap());
      widget.fixedHeight(64.0f);
      const reflet::Point fixed_h = widget.preferredSize();
      EXPECT_FLOAT_EQ(fixed_h.x, natural.x);
      EXPECT_FLOAT_EQ(fixed_h.y, 64.0f);
    };

    checkSingleAxisFixed(mat_expr_btn);
    checkSingleAxisFixed(mat_classic_btn);
    checkSingleAxisFixed(mat_chip);
    checkSingleAxisFixed(cup_classic_btn);
    checkSingleAxisFixed(cup_glass_btn);
    checkSingleAxisFixed(cup_sw);
  }
#endif  // REFLET_HAS_KIT_MATERIAL && REFLET_HAS_KIT_CUPERTINO

  // ---------------------------------------------------------------------------
  // 10. Embedded kit shader bytecode lookup
  // ---------------------------------------------------------------------------
  TEST(RefletKitsTest, KitEmbeddedShadersPresent) {
    EXPECT_FALSE(reflet::ShaderCache::embeddedPostQuadVertexShader().empty());

#if REFLET_HAS_KIT_MATERIAL
    EXPECT_TRUE(reflet::kit::material::shaders::fs::ripple.valid());
#endif
#if REFLET_HAS_KIT_CUPERTINO
    EXPECT_TRUE(reflet::kit::cupertino::shaders::fs::glass_pill.valid());
#endif
    EXPECT_TRUE(reflet::kit::vfx::shaders::fs::tone_map.valid());
    EXPECT_TRUE(reflet::kit::vfx::shaders::fs::cas_sharpen.valid());
    EXPECT_TRUE(reflet::kit::vfx::shaders::fs::material_glass.valid());
    EXPECT_TRUE(reflet::kit::vfx::shaders::fs::upsample_tent.valid());
    EXPECT_TRUE(reflet::kit::vfx::shaders::fs::frame_interp.valid());
    EXPECT_TRUE(reflet::kit::interaction::shaders::vs::sdf_cursor.valid());
    EXPECT_TRUE(reflet::kit::interaction::shaders::fs::sdf_cursor.valid());

#if defined(REFLET_ENABLE_DYNAMIC_SHADER_LOOKUP) && REFLET_ENABLE_DYNAMIC_SHADER_LOOKUP
    constexpr std::array<std::string_view, 12> kSuffixes{
        "_glsl430", "_glsl", "_glsl130", "_spv12", "_spv11", "_spv",
        "_essl320", "_essl310", "_essl", "_dx", "_dx10", "_mtl",
    };

    auto hasAnyBackend = [&](auto lookup, std::string_view base) {
      char name_buf[128]{};
      for (std::string_view suffix : kSuffixes) {
        if (base.size() + suffix.size() >= sizeof(name_buf)) {
          return false;
        }
        std::size_t pos = 0;
        for (char ch : base) {
          name_buf[pos++] = ch;
        }
        for (char ch : suffix) {
          name_buf[pos++] = ch;
        }
        name_buf[pos] = '\0';

        const reflet::EmbeddedFile file = lookup(std::string_view(name_buf, pos));
        if (file.data != nullptr && file.size > 0) {
          return true;
        }
      }
      return false;
    };

#if REFLET_HAS_KIT_MATERIAL
    EXPECT_TRUE(hasAnyBackend(reflet::kit::material_shaders::getFileByName, "fs_material_ripple"));
#endif
#if REFLET_HAS_KIT_CUPERTINO
    EXPECT_TRUE(hasAnyBackend(reflet::kit::cupertino_shaders::getFileByName, "fs_cupertino_glass_pill"));
#endif
    EXPECT_TRUE(hasAnyBackend(reflet::kit::vfx_shaders::getFileByName, "fs_tone_map"));
    EXPECT_TRUE(hasAnyBackend(reflet::kit::vfx_shaders::getFileByName, "fs_cas_sharpen"));
    EXPECT_TRUE(hasAnyBackend(reflet::kit::vfx_shaders::getFileByName, "fs_material_glass"));
    EXPECT_TRUE(hasAnyBackend(reflet::kit::vfx_shaders::getFileByName, "fs_upsample_tent"));
    EXPECT_TRUE(hasAnyBackend(reflet::kit::vfx_shaders::getFileByName, "fs_frame_interp"));
    EXPECT_TRUE(hasAnyBackend(reflet::kit::interaction_shaders::getFileByName, "vs_sdf_cursor"));
    EXPECT_TRUE(hasAnyBackend(reflet::kit::interaction_shaders::getFileByName, "fs_sdf_cursor"));
#endif
  }

  TEST(RefletKitsTest, VfxKitBackdropHookRegistrationLifecycle) {
    reflet::kit::vfx::unregisterVfxKit();
    EXPECT_FALSE(reflet::kit::vfx::isVfxKitRegistered());
    EXPECT_FALSE((reflet::events::hasObservers<reflet::events::BackdropFilter>()));

    reflet::kit::vfx::registerVfxKit();
    EXPECT_TRUE(reflet::kit::vfx::isVfxKitRegistered());
    EXPECT_TRUE((reflet::events::hasObservers<reflet::events::BackdropFilter>()));

    reflet::kit::vfx::unregisterVfxKit();
    EXPECT_FALSE(reflet::kit::vfx::isVfxKitRegistered());
    EXPECT_FALSE((reflet::events::hasObservers<reflet::events::BackdropFilter>()));
  }
}  // namespace reflet::test
