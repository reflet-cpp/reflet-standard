#pragma once

/// @file numeric_input.h
/// @brief Numeric input field supporting horizontal scrub-dragging, stepper buttons, and inline editing.
/// @ingroup reflet_widgets_inputs

#include <reflet_base/base/callback.h>
#include <reflet_base/memory/lazy_slot.h>
#include <reflet_graphics/color/color.h>
#include <reflet_graphics/color/theme.h>
#include <reflet_graphics/typography/font/font.h>
#include <reflet_graphics/typography/text.h>
#include <reflet_ui/frame/frame.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <string_view>

namespace reflet {

  /// @brief Numeric value input supporting horizontal scrub-dragging, stepper buttons, and inline keyboard entry.
  /// @ingroup reflet_widgets_inputs
  class NumericInput final : public Frame {
   public:
    /// @brief Callback invoked whenever the committed numeric value changes.
    using ValueChangedCallback = reflet::Callback<void(double value)>;

    /// @brief Constructs a NumericInput with default range, step, and precision.
    NumericInput() noexcept;

    /// @brief Returns the compile-time static memory budget contribution.
    [[nodiscard]] static consteval BudgetContribution memoryContribution() noexcept {
      return StaticText::memoryContribution();
    }

    /// @brief Returns the widget type name for diagnostics.
    REFLET_DEBUG_TYPE_NAME("NumericInput")

    /// @brief Sets the current numeric value, clamped to `[minValue(), maxValue()]`.
    NumericInput& setValue(double val) noexcept;
    /// @brief Returns the current numeric value.
    [[nodiscard]] double value() const noexcept {
      return value_;
    }

    /// @brief Sets the allowed `[min_val, max_val]` numeric range.
    NumericInput& setRange(double min_val, double max_val) noexcept;
    /// @brief Returns the minimum allowed value.
    [[nodiscard]] double minValue() const noexcept {
      return min_val_;
    }
    /// @brief Returns the maximum allowed value.
    [[nodiscard]] double maxValue() const noexcept {
      return max_val_;
    }

    /// @brief Sets the increment/decrement step used by stepper buttons and arrow keys.
    NumericInput& setStep(double step) noexcept;
    /// @brief Sets the value change per pixel during horizontal scrub-dragging.
    NumericInput& setDragSensitivity(double units_per_px) noexcept;
    /// @brief Sets the number of decimal places displayed when not in integer mode.
    NumericInput& setPrecision(uint8_t decimals) noexcept;
    /// @brief Enables or disables integer-only rounding and display.
    NumericInput& setIntegerMode(bool integer_mode) noexcept;
    /// @brief Sets an optional display prefix (e.g. "$").
    NumericInput& setPrefix(std::string_view prefix) noexcept;
    /// @brief Sets an optional display suffix (e.g. "px", "%").
    NumericInput& setSuffix(std::string_view suffix) noexcept;
    /// @brief Shows or hides the `-` / `+` stepper buttons.
    NumericInput& setShowStepButtons(bool show) noexcept;
    /// @brief Sets the input box corner radius in pixels.
    NumericInput& setCornerRadius(float radius) noexcept;
    /// @brief Enables or disables user interaction.
    NumericInput& setEnabled(bool enabled) noexcept;
    /// @brief Returns true if user interaction is enabled.
    [[nodiscard]] bool isEnabled() const noexcept {
      return enabled_;
    }

    /// @brief Registers a callback invoked when the numeric value changes.
    NumericInput& setOnValueChanged(ValueChangedCallback cb) noexcept;
    /// @brief Sets the font used for formatted value and edit buffer rendering.
    NumericInput& setFont(const Font& font) noexcept;
    /// @brief Applies system theme colors to the input field and stepper buttons.
    NumericInput& setTheme(const WindowTheme& th) noexcept;
    /// @brief Updates input colors when the host theme changes.
    void onThemeChanged(const WindowTheme& theme) noexcept override;

    /// @brief Returns true while inline text editing is active.
    [[nodiscard]] bool isEditing() const noexcept {
      return is_editing_;
    }
    /// @brief Returns a view of the current inline edit buffer text.
    [[nodiscard]] std::string_view editText() const noexcept {
      return std::string_view(edit_buf_.data(), edit_len_);
    }

    /// @brief Returns the hit bounds of the decrement (`-`) stepper button.
    [[nodiscard]] Bounds minusButtonBounds() const noexcept;
    /// @brief Returns the hit bounds of the increment (`+`) stepper button.
    [[nodiscard]] Bounds plusButtonBounds() const noexcept;
    /// @brief Returns the hit bounds of the central scrub/edit value area.
    [[nodiscard]] Bounds centerBounds() const noexcept;

    /// @brief Returns the preferred dimensions of the numeric input control.
    [[nodiscard]] Point preferredSize() const noexcept override;
    /// @brief Returns horizontal resize, text, pointer, or not-allowed cursor by zone.
    [[nodiscard]] CursorStyle cursorAt(Point pt) const noexcept override;
    /// @brief Returns true when visible and enabled for keyboard focus.
    [[nodiscard]] bool isFocusable() const noexcept override {
      return isVisible() && enabled_;
    }

    /// @brief Renders the input frame, stepper buttons, and formatted value or edit buffer.
    void draw(Canvas& canvas) override;
    /// @brief Handles stepper clicks, horizontal scrub dragging, and double-click editing.
    void onEvent(const MouseEvent& event) override;
    /// @brief Handles touch stepper taps and horizontal scrub dragging.
    void onEvent(const TouchEvent& event) override;
    /// @brief Handles numeric entry, Enter/Escape commit/cancel, and arrow stepping.
    void onEvent(const KeyEvent& event) override;
    /// @brief Commits any active inline edit when focus is lost.
    void onFocusChanged(bool focused) noexcept override;

   private:
    enum class Zone : uint8_t { None = 0, Minus, Center, Plus };

    [[nodiscard]] double clampAndNormalize(double val) const noexcept;
    [[nodiscard]] std::size_t formatNumber(double val, char* out, std::size_t cap) const noexcept;
    [[nodiscard]] std::size_t formatDisplay(char* out, std::size_t cap) const noexcept;
    [[nodiscard]] Zone hitZone(Point pt) const noexcept;
    void setValueAndNotify(double val) noexcept;
    void beginEdit() noexcept;
    void commitEdit() noexcept;
    void cancelEdit() noexcept;
    void appendEditChar(char ch) noexcept;

    double min_val_{-1000000.0};
    double max_val_{1000000.0};
    double value_{0.0};
    double step_{1.0};
    double drag_sensitivity_{0.25};
    uint8_t precision_{2};
    bool integer_mode_{false};
    bool show_step_buttons_{true};
    bool enabled_{true};

    std::string_view prefix_{};
    std::string_view suffix_{};
    float corner_radius_{radii::kControl};
    mutable LazyPtr<Font> font_override_{};
    mutable TextCacheHandle text_cache_{};

    Zone hovered_zone_{Zone::None};
    Zone pressed_zone_{Zone::None};
    bool did_drag_{false};
    bool is_scrubbing_{false};
    float drag_start_x_{0.0f};
    double drag_start_value_{0.0};

    bool is_editing_{false};
    bool edit_replace_all_{false};
    std::array<char, 32> edit_buf_{};
    std::size_t edit_len_{0};
    std::array<char, 64> display_buf_{};
    std::size_t display_len_{0};
    bool display_dirty_{true};

    Color bg_color_{palette::kSurfaceDeep};
    Color hover_color_{palette::kSurfaceHover};
    Color button_bg_color_{palette::kSurfaceChip};
    Color button_hover_color_{palette::kSurfaceHover};
    Color button_pressed_color_{palette::kSurfaceActive};
    Color border_color_{palette::kBorderSubtle};
    Color focused_border_color_{palette::kAccentPrimary};
    Color text_color_{palette::kTextPrimary};
    Color muted_text_color_{palette::kTextSecondary};
    Color edit_selection_color_{palette::kAccentPrimary.withAlpha(0.24f)};

    ValueChangedCallback on_value_changed_{};
  };

}  // namespace reflet
