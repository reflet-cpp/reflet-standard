#pragma once

/// @file button.h
/// @brief Zero-allocation push button widget with preset styles, custom borders, and WrapContent sizing.
/// @ingroup reflet_widgets_controls

#include <reflet_base/base/callback.h>
#include <reflet_base/memory/lazy_slot.h>
#include <reflet_base/base/compiler_features.h>
#if defined(__has_include) && __has_include(<reflet_base/base/state_machine.h>)
#include <reflet_base/base/state_machine.h>
#define REFLET_BUTTON_HAS_STATE_MACHINE 1
#else
#define REFLET_BUTTON_HAS_STATE_MACHINE 0
#endif
#include <reflet_graphics/color/color.h>
#include <reflet_graphics/color/theme.h>
#include <reflet_graphics/typography/font/font.h>
#include <reflet_graphics/typography/text.h>
#include <reflet_graphics/vector/shapes.h>
#include <reflet_kits/foundation/primitives/pressable.h>
#include <reflet_ui/context/environment.h>
#include <reflet_ui/frame/frame.h>
#include <reflet_ui/layout/layout_types.h>

#include <string_view>
#include <utility>

namespace reflet {

  /// @brief Visual preset styles for Button.
  /// @ingroup reflet_widgets_controls
  enum class ButtonStyle : uint8_t {
    Primary = 0,    ///< Accent fill (#0286ff), bright text, flat
    Flat = 1,       ///< Dark surface fill (#111111), no border (default flat style)
    Secondary = 2,  ///< Chip surface fill (#1c1c1f), subtle hover
    Outline = 3,    ///< Transparent/dark fill with 1px subtle border
    Ghost = 4,      ///< Transparent fill, hover tint only
    Danger = 5      ///< Destructive red accent
  };

  /// @brief Fluent, zero-allocation push button with full visual customization and WrapContent sizing.
  /// @ingroup reflet_widgets_controls
  class Button final : public Frame {
   public:
    /// @brief Callback invoked when the button is clicked or activated via keyboard/touch.
    using ClickCallback = reflet::Callback<void()>;

    /// @brief Constructs a Button with the given label and visual style.
    explicit Button(std::string_view label = "Button", ButtonStyle style = ButtonStyle::Primary) noexcept
        : label_(label), style_(style) {
      accessibleRole(AccessibleRole::Button);
      this->style(style);
    }

    /// @brief Returns the compile-time static memory budget contribution.
    [[nodiscard]] static consteval BudgetContribution memoryContribution() noexcept {
      return StaticText::memoryContribution();
    }

    /// @brief Returns the widget type name for diagnostics.
    REFLET_DEBUG_TYPE_NAME("Button")

    /// @brief Applies a preset ButtonStyle (Primary, Flat, Secondary, Outline, Ghost, Danger).
    Button& style(ButtonStyle style) noexcept;

    /// @brief Sets the button display label (non-owning view).
    Button& label(std::string_view label) noexcept {
      if (label_ != label) {
        label_ = label;
        redraw();
      }
      return *this;
    }
    /// @brief Returns the current button label.
    [[nodiscard]] std::string_view label() const noexcept {
      return label_;
    }

    /// @brief Sets custom background, hover, and text colors.
    Button& setColors(Color bg, Color hover, Color text) noexcept {
      bg_color_ = bg;
      hover_color_ = hover;
      pressed_color_ = bg.interpolateWith(palette::kSurfaceDeep, 0.25f);
      text_color_ = text;
      has_explicit_theme_ = true;
      redraw();
      return *this;
    }

    /// @brief Sets custom background, hover, pressed, and text colors.
    Button& setColors(Color bg, Color hover, Color pressed, Color text) noexcept {
      bg_color_ = bg;
      hover_color_ = hover;
      pressed_color_ = pressed;
      text_color_ = text;
      has_explicit_theme_ = true;
      redraw();
      return *this;
    }

    /// @brief Applies system theme colors using the button's configured `ButtonStyle`.
    Button& setTheme(const WindowTheme& th) noexcept {
      return setTheme(th, style_);
    }

    /// @brief Applies system theme colors according to the specified `ButtonStyle`.
    Button& setTheme(const WindowTheme& th, ButtonStyle style) noexcept {
      style_ = style;
      const bool light = (th.appearance == ThemeAppearance::Light);
      constexpr Color kWhite(255, 255, 255, 255);
      if (style == ButtonStyle::Primary) {
        bg_color_ = th.accent;
        hover_color_ = th.accent.interpolateWith(kWhite, 0.14f);
        pressed_color_ = th.accent.interpolateWith(Color(0, 0, 0, 255), 0.16f);
        text_color_ = kWhite;
        border_width_ = 0.0f;
      } else if (style == ButtonStyle::Outline) {
        bg_color_ = Color(0, 0, 0, 0);
        hover_color_ = th.text_primary.withAlpha(light ? 0.06f : 0.08f);
        pressed_color_ = th.text_primary.withAlpha(light ? 0.11f : 0.14f);
        text_color_ = th.text_primary;
        border_color_ = th.text_primary.withAlpha(light ? 0.16f : 0.14f);
        border_width_ = 1.0f;
      } else if (style == ButtonStyle::Ghost) {
        bg_color_ = Color(0, 0, 0, 0);
        hover_color_ = th.text_primary.withAlpha(light ? 0.07f : 0.09f);
        pressed_color_ = th.text_primary.withAlpha(light ? 0.12f : 0.15f);
        text_color_ = th.text_primary.interpolateWith(th.text_muted, 0.35f);
        border_width_ = 0.0f;
      } else {
        bg_color_ = light ? th.window_bg.interpolateWith(th.text_primary, 0.06f)
                          : th.window_bg.interpolateWith(th.text_primary, 0.08f);
        hover_color_ = light ? th.window_bg.interpolateWith(th.text_primary, 0.11f)
                             : th.window_bg.interpolateWith(th.text_primary, 0.14f);
        pressed_color_ = light ? th.window_bg.interpolateWith(th.text_primary, 0.16f)
                               : th.window_bg.interpolateWith(th.text_primary, 0.20f);
        text_color_ = th.text_primary;
        border_color_ = th.text_primary.withAlpha(light ? 0.10f : 0.08f);
        border_width_ = 1.0f;
      }
      active_bg_color_ = th.accent.withAlpha(light ? 0.15f : 0.22f);
      active_text_color_ = th.accent;
      has_active_colors_ = true;
      has_explicit_theme_ = true;
      redraw();
      return *this;
    }

    /// @brief Applies annotated Theme colors to the button's standard color fields.
    Button& setTheme(const Theme& theme) noexcept {
      if (applyThemeToAnnotatedFields(*this, theme) > 0u) {
        has_explicit_theme_ = true;
        redraw();
      }
      return *this;
    }

    /// @brief Sets the background and text colors used when the button is active.
    Button& setActiveColors(Color active_bg, Color active_text) noexcept {
      active_bg_color_ = active_bg;
      active_text_color_ = active_text;
      has_active_colors_ = true;
      redraw();
      return *this;
    }

    /// @brief Sets the button border color and stroke width in pixels.
    Button& setBorder(Color color, float width = 1.0f) noexcept {
      border_color_ = color;
      border_width_ = std::max(0.0f, width);
      redraw();
      return *this;
    }

    /// @brief Sets a uniform corner radius for all four corners.
    Button& radius(float r) noexcept {
      radii_ = CornerRadii(r);
      redraw();
      return *this;
    }

    /// @brief Sets individual top-left, top-right, bottom-right, and bottom-left corner radii.
    Button& setCornerRadii(float tl, float tr, float br, float bl) noexcept {
      radii_ = CornerRadii(tl, tr, br, bl);
      redraw();
      return *this;
    }

    /// @brief Sets per-corner radii from a `CornerRadii` value.
    Button& setCornerRadii(const CornerRadii& r) noexcept {
      radii_ = r;
      redraw();
      return *this;
    }

    /// @brief Configures the drop shadow spread and color.
    Button& setShadow(float spread, Color color = Color(0, 0, 0, 70)) noexcept {
      shadow_spread_ = std::max(0.0f, spread);
      shadow_color_ = color;
      redraw();
      return *this;
    }

    /// @brief Sets the internal content padding edges.
    Button& setPadding(Edges p) noexcept {
      padding_ = p;
      redraw();
      return *this;
    }
    /// @brief Sets symmetric horizontal and vertical content padding.
    Button& setPadding(float horizontal, float vertical) noexcept {
      return setPadding(Edges::symmetric(horizontal, vertical));
    }

    /// @brief Sets the horizontal and vertical alignment of the button label.
    Button& setAlignment(Alignment align, VerticalAlignment valign = VerticalAlignment::Center) noexcept {
      if (align_ != align || valign_ != valign) {
        align_ = align;
        valign_ = valign;
        redraw();
      }
      return *this;
    }

    /// @brief Assigns the atlas-backed font used to render the label.
    Button& font(const Font& font) noexcept {
      if (font_override_) {
        *font_override_ = font;
      } else {
        static_cast<void>(font_override_.ensure(font));
      }
      redraw();
      return *this;
    }

    /// @brief Sets whether the button is in its active/selected visual state.
    Button& active(bool active) noexcept {
      if (is_active_ != active) {
        is_active_ = active;
        redraw();
      }
      return *this;
    }
    /// @brief Returns true if the button is in the active visual state.
    [[nodiscard]] bool isActive() const noexcept {
      return is_active_;
    }

    /// @brief Enables or disables user interaction on the button.
    Button& enabled(bool enabled) noexcept {
      if (isStateEnabled() != enabled) {
        applyStateEvent(enabled ? ButtonEvent::Enable : ButtonEvent::Disable);
        redraw();
      }
      return *this;
    }
    /// @brief Returns true if the button accepts user input.
    [[nodiscard]] bool isEnabled() const noexcept {
      return isStateEnabled();
    }

    /// @brief Registers a callback invoked when the button is clicked.
    Button& onClick(ClickCallback cb) noexcept {
      on_click_ = std::move(cb);
      return *this;
    }

    /// @brief Binds a member function pointer as the click callback.
    template <auto Method, typename T>
    Button& onClick(T* instance) noexcept {
      return onClick(ClickCallback::bind<Method>(instance));
    }

    /// @brief Returns the preferred size computed from label metrics and padding.
    [[nodiscard]] Point preferredSize() const noexcept override;
    /// @brief Returns pointer cursor when enabled or not-allowed cursor when disabled.
    [[nodiscard]] CursorStyle cursorAt(Point pt) const noexcept override {
      if (!isVisible() || !bounds_.contains(pt)) {
        return CursorStyle::Default;
      }
      return effectiveEnabled() ? CursorStyle::Pointer : CursorStyle::NotAllowed;
    }
    /// @brief Returns true when visible and enabled for keyboard focus.
    [[nodiscard]] bool isFocusable() const noexcept override {
      return isVisible() && effectiveEnabled();
    }
    /// @brief Advances smooth hover and press decay progress for material/effect rendering.
    bool onTick(float dt) noexcept override;
    /// @brief Re-applies system theme colors when the window or parent theme changes.
    void onThemeChanged(const WindowTheme& theme) noexcept override {
      setTheme(theme);
    }
    /// @brief Renders the button background, border, shadow, and label.
    void draw(Canvas& canvas) override;
    /// @brief Handles hover, press, and click release mouse events.
    void onEvent(const MouseEvent& event) override;
    /// @brief Handles tap and touch press/release events.
    void onEvent(const TouchEvent& event) override;
    /// @brief Handles Enter/Space keyboard activation when focused.
    void onEvent(const KeyEvent& event) override;

    enum class ButtonState : uint8_t { Idle = 0, Hovered, Pressed, Disabled };
    enum class ButtonEvent : uint8_t { PointerEnter = 0, PointerExit, PressDown, ReleaseUp, Cancel, Enable, Disable };

   private:
    void fireClick() noexcept;
    [[nodiscard]] bool effectiveEnabled() const noexcept {
      if (!pressable_.isEnabled()) {
        return false;
      }
      if (const bool* env_en = Environment::find<env::EnabledKey>(this)) {
        return *env_en;
      }
      return true;
    }
    [[nodiscard]] Font resolvedFont() const noexcept {
      if (font_override_) {
        return *font_override_;
      }
      if (const Font* env_font = Environment::find<env::FontKey>(this); env_font != nullptr && env_font->valid()) {
        return *env_font;
      }
      return Font{13.0f};
    }
    void syncStateFromPressable() noexcept;
    [[nodiscard]] bool isStateEnabled() const noexcept {
      return pressable_.isEnabled();
    }
    [[nodiscard]] bool isStateHovered() const noexcept {
      return pressable_.isHovered();
    }
    [[nodiscard]] bool isStatePressed() const noexcept {
      return pressable_.isPressed();
    }
    void applyStateEvent(ButtonEvent ev) noexcept;

    std::string_view label_;
    ButtonStyle style_{ButtonStyle::Primary};
    mutable LazyPtr<Font> font_override_{};
    mutable TextCacheHandle label_cache_{};
    REFLET_ANNOTATE(ThemeBinding{"accent"}) Color bg_color_ { palette::kAccentPrimary };
    REFLET_ANNOTATE(ThemeBinding{"accent_hover"}) Color hover_color_ { palette::kAccentPrimaryHover };
    REFLET_ANNOTATE(ThemeBinding{"accent_pressed"}) Color pressed_color_ { palette::kAccentPrimaryPressed };
    Color text_color_{palette::kTextBright};
    Color active_bg_color_{palette::kSurfaceSelected};
    Color active_text_color_{palette::kTextBright};
    Color border_color_{palette::kTransparent};
    Color shadow_color_{Color(0, 0, 0, 70)};
    float border_width_{0.0f};
    float shadow_spread_{0.0f};
    CornerRadii radii_{radii::kControl};
    Edges padding_{Edges::symmetric(spacing::kMdLg, spacing::kSm)};
    Alignment align_{Alignment::Center};
    VerticalAlignment valign_{VerticalAlignment::Center};
    bool has_active_colors_{false};
    bool has_explicit_theme_{false};
    bool is_active_{false};
    ButtonState state_{ButtonState::Idle};
    PressableState pressable_{};
    ClickCallback on_click_{};
  };

}  // namespace reflet
