#pragma once

/// @file color_picker.h
/// @brief Interactive HSV/alpha color picker widget with inline and animated popup modes.
/// @ingroup reflet_widgets_inputs

#include <reflet_base/base/callback.h>
#include <reflet_base/memory/lazy_slot.h>
#include <reflet_graphics/color/color.h>
#include <reflet_graphics/typography/font/font.h>
#include <reflet_graphics/vector/gradient.h>
#include <reflet_kits/foundation/text/text_editor.h>
#include <reflet_kits/standard/controls/dropdown.h>
#include <reflet_ui/frame/frame.h>
#include <reflet_ui/input/events.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <optional>
#include <string_view>
#include <utility>

namespace reflet {

  /// @brief Zero-allocation interactive Color Picker widget.
  /// @ingroup reflet_widgets_inputs
  /// Supports both expanded inline mode (2D SV pad + Rainbow Hue + Alpha checkerboard + Hex
  /// TextEditor + presets) and animated popup mode.
  class ColorPicker final : public Frame {
   public:
    /// @brief Callback invoked whenever the selected RGBA color changes.
    using ColorChangeCallback = reflet::Callback<void(Color color)>;

    /// @brief Constructs a ColorPicker initialized with default red color and internal controls.
    ColorPicker() noexcept;

    /// @brief Returns the compile-time static memory budget contribution.
    [[nodiscard]] static consteval BudgetContribution memoryContribution() noexcept {
      return TextEditor::memoryContribution() + Dropdown::memoryContribution() + Dropdown::memoryContribution();
    }

    /// @brief Returns the widget type name for diagnostics.
    REFLET_DEBUG_TYPE_NAME("ColorPicker")

    /// @brief Advances popup open/close and child animations.
    bool onTick(float dt) noexcept override;
    /// @brief Convenience wrapper that forwards frame delta time to `onTick()`.
    bool tick(float dt) noexcept {
      return onTick(dt);
    }
    /// @brief Lays out the SV pad, hue/alpha sliders, presets, and child input controls.
    void onLayout() noexcept override;
    /// @brief Re-applies system theme colors when the window or parent theme changes.
    void onThemeChanged(const WindowTheme& theme) noexcept override {
      setTheme(theme);
    }
    /// @brief Renders the inline picker panel or the popup trigger header.
    void draw(Canvas& canvas) override;
    /// @brief Renders the floating popup panel when `isPopupVisible()` is true.
    void drawPopup(Canvas& canvas) noexcept;

    /// @brief Routes mouse events to child controls and picker drag zones.
    bool dispatchMouseEvent(MouseEvent& event) noexcept override;
    /// @brief Handles SV pad, hue bar, alpha bar, and preset swatch mouse interaction.
    void onEvent(const MouseEvent& event) override;
    /// @brief Handles touch drag and tap selection on picker zones and trigger header.
    void onEvent(const TouchEvent& event) override;
    /// @brief Handles keyboard shortcuts (e.g. Escape to close popup).
    void onEvent(const KeyEvent& event) override;

    /// @brief Returns true if `pt` hits the picker trigger/panel or active popup.
    [[nodiscard]] bool hitTest(Point pt) const noexcept override;
    /// @brief Returns the child Frame or self hit at `pt`.
    [[nodiscard]] Frame* frameAtPoint(Point pt) noexcept override;
    /// @brief Returns crosshair/pointer/text cursor appropriate for the hovered zone.
    [[nodiscard]] CursorStyle cursorAt(Point pt) const noexcept override;
    /// @brief Returns true if touch events at `pt` should be consumed by the picker.
    [[nodiscard]] bool consumesTouchAt(Point pt) const noexcept override;
    /// @brief Returns the preferred dimensions for the inline color picker or collapsed header.
    [[nodiscard]] Point preferredSize() const noexcept override {
      return Point(220.0f, 220.0f);
    }
    /// @brief Returns true when visible for keyboard focus.
    [[nodiscard]] bool isFocusable() const noexcept override {
      return isVisible();
    }

    /// @brief Sets the selected RGBA color and updates HSV sliders and hex editor.
    ColorPicker& setColor(Color color) noexcept;
    /// @brief Returns the currently selected RGBA color.
    [[nodiscard]] Color color() const noexcept {
      return current_color_;
    }

    /// @brief Sets the HSV hue in `[0, 360]`.
    ColorPicker& setHue(float hue) noexcept;
    /// @brief Returns the current hue in `[0, 360]`.
    [[nodiscard]] float hue() const noexcept {
      return hue_;
    }

    /// @brief Sets the HSV saturation in `[0, 1]`.
    ColorPicker& setSaturation(float sat) noexcept;
    /// @brief Returns the current saturation in `[0, 1]`.
    [[nodiscard]] float saturation() const noexcept {
      return saturation_;
    }

    /// @brief Sets the HSV value/brightness in `[0, 1]`.
    ColorPicker& setValue(float val) noexcept;
    /// @brief Returns the current value/brightness in `[0, 1]`.
    [[nodiscard]] float value() const noexcept {
      return value_;
    }

    /// @brief Sets the alpha opacity in `[0, 1]`.
    ColorPicker& setAlpha(float alpha) noexcept;
    /// @brief Returns the current alpha opacity in `[0, 1]`.
    [[nodiscard]] float alpha() const noexcept {
      return alpha_;
    }

    /// @brief Shows or hides the alpha opacity bar and numeric alpha readout.
    ColorPicker& setAlphaEnabled(bool enabled) noexcept {
      alpha_enabled_ = enabled;
      panel_layout_dirty_ = true;
      updateFormattedCaches();
      syncHexEditorText();
      onLayout();
      redraw();
      return *this;
    }

    /// @brief Shows or hides the footer containing hex input, format selector, and presets.
    ColorPicker& setFooterVisible(bool visible) noexcept {
      footer_visible_ = visible;
      panel_layout_dirty_ = true;
      hex_editor_.visible(!popup_mode_ && footer_visible_);
      onLayout();
      redraw();
      return *this;
    }

    /// @brief Switches between inline expanded display and trigger-button popup mode.
    ColorPicker& setPopupMode(bool popup) noexcept {
      popup_mode_ = popup;
      panel_layout_dirty_ = true;
      if (popup_mode_) {
        removeChildren(&hex_editor_, &mode_dropdown_, &format_dropdown_);
      } else {
        is_open_ = false;
        popup_anim_ = 0.0f;
        removeChildren(&hex_editor_, &mode_dropdown_, &format_dropdown_);
        addChildren(&hex_editor_, &mode_dropdown_, &format_dropdown_);
      }
      hex_editor_.visible(footer_visible_ && (!popup_mode_ || is_open_));
      onLayout();
      redraw();
      return *this;
    }
    /// @brief Returns true if the picker is configured in trigger-button popup mode.
    [[nodiscard]] bool isPopupMode() const noexcept {
      return popup_mode_;
    }

    /// @brief Sets the popup panel dimensions in pixels (clamped to minimums).
    ColorPicker& setPopupSize(float width, float height) noexcept {
      popup_width_ = std::max(210.0f, width);
      popup_height_ = std::max(240.0f, height);
      panel_layout_dirty_ = true;
      onLayout();
      return *this;
    }

    /// @brief Sets the font used across labels, hex input, and dropdowns.
    ColorPicker& setFont(const Font& font) noexcept {
      if (font_override_) {
        *font_override_ = font;
      } else {
        static_cast<void>(font_override_.ensure(font));
      }
      hex_editor_.setFont(font);
      mode_dropdown_.font(font);
      format_dropdown_.font(font);
      redraw();
      return *this;
    }

    /// @brief Fluent alias for `setFont()`.
    ColorPicker& font(const Font& f) noexcept {
      return setFont(f);
    }

    /// @brief Sets the font from an optional pointer (clears custom font if null).
    ColorPicker& setFont(Font* font) noexcept {
      if (font) {
        return setFont(*font);
      }
      font_override_.destroy();
      redraw();
      return *this;
    }

    /// @brief Registers a callback invoked whenever the selected color changes.
    ColorPicker& setCallback(ColorChangeCallback cb) noexcept {
      callback_ = std::move(cb);
      return *this;
    }

    /// @brief Applies system theme colors to the picker surface and child controls.
    ColorPicker& setTheme(const WindowTheme& th) noexcept {
      const bool light = (th.appearance == ThemeAppearance::Light);
      constexpr Color kWhite(255, 255, 255, 255);
      surface_bg_color_ = (light ? kWhite : th.window_bg.interpolateWith(th.text_primary, 0.05f)).withAlpha(1.0f);
      panel_bg_color_ =
          (light ? th.window_bg.interpolateWith(kWhite, 0.65f) : th.window_bg.interpolateWith(th.text_primary, 0.08f))
              .withAlpha(1.0f);
      hover_bg_color_ = (light ? th.window_bg.interpolateWith(th.text_primary, 0.09f)
                               : th.window_bg.interpolateWith(th.text_primary, 0.14f))
                            .withAlpha(1.0f);
      pill_bg_color_ = (light ? th.window_bg.interpolateWith(th.text_primary, 0.06f)
                              : th.window_bg.interpolateWith(th.text_primary, 0.10f))
                           .withAlpha(1.0f);
      border_color_ = th.text_primary.withAlpha(light ? 0.12f : 0.10f);
      text_color_ = th.text_primary;
      muted_text_color_ = th.text_muted;
      accent_color_ = th.accent;
      checker_dark_ = light ? Color(210, 214, 222, 255) : Color(28, 30, 36, 255);
      checker_light_ = light ? Color(242, 244, 248, 255) : Color(50, 54, 64, 255);
      hex_editor_.setTheme(th);
      mode_dropdown_.setTheme(th);
      format_dropdown_.setTheme(th);
      redraw();
      return *this;
    }

    /// @brief Opens the popup picker panel when in popup mode.
    ColorPicker& open() noexcept;
    /// @brief Closes the popup picker panel.
    ColorPicker& close() noexcept;
    /// @brief Toggles the popup picker panel open or closed.
    ColorPicker& togglePopup() noexcept;
    /// @brief Returns true if the popup picker panel is logically open.
    [[nodiscard]] bool isOpen() const noexcept {
      return is_open_;
    }
    /// @brief Returns true while the popup is open or finishing its close animation.
    [[nodiscard]] bool isPopupVisible() const noexcept {
      return popup_mode_ && (is_open_ || popup_anim_ > 0.01f);
    }
    /// @brief Returns true while the user is actively dragging the SV, hue, or alpha slider.
    [[nodiscard]] bool isDragging() const noexcept {
      return dragging_sv_ || dragging_hue_ || dragging_alpha_;
    }

   private:
    struct PanelLayout {
      Bounds sv_rect{};
      Bounds hue_rect{};
      Bounds alpha_rect{};
      Bounds swatch_rect{};
      Bounds hex_tag_rect{};
      Bounds hex_rect{};
      Bounds alpha_tag_rect{};
      Bounds mode_pill_rect{};
      float preset_y{0.0f};
      float preset_tile_w{22.0f};
      float preset_tile_h{22.0f};
      float preset_start_x{0.0f};
      float preset_step_x{28.0f};
      float preset_step_y{29.0f};
    };

    [[nodiscard]] Bounds popupBounds() const noexcept;
    [[nodiscard]] PanelLayout computeLayout(const Bounds& area, bool with_footer) const noexcept;
    [[nodiscard]] const PanelLayout& getLayout(const Bounds& area, bool with_footer) const noexcept;
    [[nodiscard]] static std::optional<std::size_t> hitTestPresetSwatch(const PanelLayout& l,
                                                                        Point pt,
                                                                        std::size_t count) noexcept;
    void updateFromPanelPoint(Point pt, const Bounds& area, bool with_footer, bool sync_hex = true) noexcept;
    void beginDragAt(Point pt, const Bounds& area, bool with_footer) noexcept;
    void drawPickerBody(Canvas& canvas, const Bounds& area, bool with_footer, float alpha_scale) const noexcept;
    void drawTriggerHeader(Canvas& canvas) const noexcept;
    void updateCurrentColor(bool sync_hex = true) noexcept;
    void updateFormattedCaches() noexcept;
    void syncHexEditorText() noexcept;
    void recordRecentColor(Color c) noexcept;
    void onHexTextChanged(std::string_view text);
    void onModeDropdownChanged(std::size_t index, std::string_view label);
    void onFormatDropdownChanged(std::size_t index, std::string_view label);

    enum class ColorFormat : uint8_t { Hex = 0, Rgb, Hsl, Hsv };

    static Color hsvToRgb(float h, float s, float v, float a = 1.0f) noexcept;
    static void rgbToHsv(Color c, float& h, float& s, float& v) noexcept;

    Color current_color_{255, 0, 0, 255};
    Color pure_hue_{255, 0, 0, 255};
    Color opaque_rgb_{255, 0, 0, 255};
    float hue_{0.0f};         // [0, 1]
    float saturation_{1.0f};  // [0, 1]
    float value_{1.0f};       // [0, 1]
    float alpha_{1.0f};       // [0, 1]

    std::array<char, 12> cached_alpha_pct_{};
    std::size_t cached_alpha_pct_len_{0};
    std::array<char, 32> cached_header_label_{};
    std::size_t cached_header_label_len_{0};

    mutable PanelLayout cached_layout_{};
    mutable Bounds cached_layout_area_{};
    mutable bool cached_layout_footer_{false};
    mutable bool cached_layout_alpha_{false};
    mutable bool panel_layout_dirty_{true};

    bool alpha_enabled_{false};
    bool footer_visible_{false};
    bool popup_mode_{false};
    bool is_open_{false};
    bool is_hovered_{false};
    bool syncing_hex_{false};
    bool show_recents_{false};
    std::array<Color, 16> recent_colors_{};
    std::size_t recent_count_{0};
    float popup_anim_{0.0f};
    float popup_width_{276.0f};
    float popup_height_{356.0f};

    bool dragging_sv_{false};
    bool dragging_hue_{false};
    bool dragging_alpha_{false};

    mutable LazyPtr<Font> font_override_{};
    TextEditor hex_editor_{};
    Color surface_bg_color_{palette::kSurfaceDeep};
    Color panel_bg_color_{palette::kSurfacePanel};
    Color hover_bg_color_{palette::kSurfaceHover};
    Color pill_bg_color_{Color(20, 22, 28, 255)};
    Color border_color_{palette::kBorderSubtle};
    Color text_color_{palette::kTextPrimary};
    Color muted_text_color_{palette::kTextMuted};
    Color accent_color_{palette::kAccentPrimary};
    Color checker_dark_{Color(26, 28, 34, 255)};
    Color checker_light_{Color(48, 52, 62, 255)};
    Dropdown mode_dropdown_{};
    Dropdown format_dropdown_{};
    ColorFormat color_format_{ColorFormat::Hex};
    ColorChangeCallback callback_{};
  };

}  // namespace reflet
