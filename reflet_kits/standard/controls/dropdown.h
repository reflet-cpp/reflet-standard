#pragma once

/// @file dropdown.h
/// @brief Dropdown / ComboBox widget with inline 16-option fast path, animated popup, and dynamic overflow.
/// @ingroup reflet_widgets_controls

#include <reflet_base/base/callback.h>
#include <reflet_base/memory/lazy_slot.h>
#include <reflet_graphics/color/color.h>
#include <reflet_graphics/color/theme.h>
#include <reflet_graphics/typography/font/font.h>
#include <reflet_graphics/typography/text.h>
#include <reflet_kits/foundation/primitives/selection_list.h>
#include <reflet_ui/context/environment.h>
#include <reflet_ui/frame/frame.h>

#include <array>
#include <concepts>
#include <cstddef>
#include <span>
#include <string_view>
#include <utility>
#include <vector>

namespace reflet {

  /// @brief Dropdown / ComboBox widget with inline 16-option fast path and dynamic overflow.
  /// @ingroup reflet_widgets_controls
  class Dropdown final : public Frame {
   public:
    /// @brief Number of options stored inline before overflowing to heap storage.
    static constexpr std::size_t kInlineOptions = 16;
    /// @brief Legacy alias for `kInlineOptions`.
    static constexpr std::size_t kMaxOptions = kInlineOptions;
    /// @brief Sentinel index indicating no popup option is currently hovered.
    static constexpr std::size_t kNoHover = SelectionListState::kNoIndex;
    /// @brief Callback invoked when the selected option changes.
    using ChangeCallback = reflet::Callback<void(std::size_t index, std::string_view label)>;

    /// @brief Constructs an empty Dropdown widget.
    Dropdown() noexcept {
      accessibleRole(AccessibleRole::Button);
    }

    /// @brief Returns the compile-time static memory budget contribution.
    [[nodiscard]] static consteval BudgetContribution memoryContribution() noexcept {
      return StaticText::memoryContribution();
    }

    /// @brief Returns the widget type name for diagnostics.
    REFLET_DEBUG_TYPE_NAME("Dropdown")

    /// @brief Appends a single option label to the dropdown list.
    Dropdown& addOption(std::string_view label) noexcept {
      pushOption(label);
      redraw();
      return *this;
    }

    /// @brief Appends a span of option labels to the dropdown list.
    Dropdown& addItems(std::span<const std::string_view> items) noexcept {
      if (!items.empty()) {
        for (std::string_view item : items) {
          pushOption(item);
        }
        redraw();
      }
      return *this;
    }

    /// @brief Appends one or more convertible option labels to the dropdown list.
    template <std::convertible_to<std::string_view>... Items>
      requires(sizeof...(Items) > 0)
    Dropdown& addItems(Items&&... items) noexcept {
      (pushOption(std::string_view(std::forward<Items>(items))), ...);
      redraw();
      return *this;
    }

    /// @brief Removes all options and resets the selection state.
    Dropdown& clearOptions() noexcept {
      option_count_ = 0;
      overflow_options_.clear();
      overflow_caches_.clear();
      selection_.clear();
      redraw();
      return *this;
    }

    /// @brief Selects the option at `idx` without firing the change callback.
    Dropdown& selected(std::size_t idx) noexcept {
      if (selection_.setSelected(idx)) {
        redraw();
      }
      return *this;
    }

    /// @brief Returns the number of options in the dropdown.
    [[nodiscard]] std::size_t optionCount() const noexcept {
      return option_count_;
    }
    /// @brief Returns the currently selected option index.
    [[nodiscard]] std::size_t selectedIndex() const noexcept {
      return selection_.selectedIndex();
    }
    /// @brief Returns the label of the currently selected option, or empty if none.
    [[nodiscard]] std::string_view selectedLabel() const noexcept {
      const std::size_t idx = selection_.selectedIndex();
      return (idx < option_count_) ? optionAt(idx) : std::string_view{};
    }
    /// @brief Returns true if the dropdown option popup is currently open.
    [[nodiscard]] bool isOpen() const noexcept {
      return selection_.isOpen();
    }
    /// @brief Closes the dropdown popup list if open.
    Dropdown& close() noexcept {
      if (selection_.setOpen(false)) {
        redraw();
      }
      return *this;
    }

    /// @brief Sets the font used for the selected value and popup option labels.
    Dropdown& font(const Font& font) noexcept {
      if (font_override_) {
        *font_override_ = font;
      } else {
        static_cast<void>(font_override_.ensure(font));
      }
      redraw();
      return *this;
    }

    /// @brief Sets custom button, hover, popup surface, text, and accent colors.
    Dropdown& setColors(Color bg,
                        Color hover,
                        Color popup_bg,
                        Color text,
                        Color accent = palette::kAccentPrimary) noexcept {
      bg_color_ = bg;
      hover_color_ = hover;
      popup_bg_color_ = popup_bg;
      text_color_ = text;
      accent_color_ = accent;
      has_explicit_theme_ = true;
      redraw();
      return *this;
    }

    /// @brief Applies system theme colors to the dropdown button and popup list.
    Dropdown& setTheme(const WindowTheme& th) noexcept {
      const bool light = (th.appearance == ThemeAppearance::Light);
      constexpr Color kWhite(255, 255, 255, 255);
      bg_color_ = light ? th.window_bg.interpolate(kWhite, 0.72f) : th.window_bg.interpolate(th.text_primary, 0.07f);
      hover_color_ =
          light ? th.window_bg.interpolate(th.text_primary, 0.08f) : th.window_bg.interpolate(th.text_primary, 0.13f);
      popup_bg_color_ = light ? kWhite : th.window_bg.interpolate(th.text_primary, 0.05f);
      text_color_ = th.text_primary;
      accent_color_ = th.accent;
      border_color_ = th.text_primary.withAlpha(light ? 0.12f : 0.10f);
      border_width_ = 1.0f;
      has_explicit_theme_ = true;
      redraw();
      return *this;
    }

    /// @brief Sets the corner radius of the trigger button and popup panel.
    Dropdown& setRadius(float r) noexcept {
      radius_ = std::max(0.0f, r);
      redraw();
      return *this;
    }

    /// @brief Sets the border color and stroke width in pixels.
    Dropdown& setBorder(Color color, float width = 1.0f) noexcept {
      border_color_ = color;
      border_width_ = std::max(0.0f, width);
      redraw();
      return *this;
    }

    /// @brief Enables or disables dual up/down chevron indicator rendering.
    Dropdown& dualChevrons(bool enabled) noexcept {
      dual_chevrons_ = enabled;
      redraw();
      return *this;
    }

    /// @brief Registers a callback invoked when the user selects an option.
    Dropdown& onChange(ChangeCallback cb) noexcept {
      on_change_ = std::move(cb);
      return *this;
    }

    /// @brief Shorthand alias for `addOption()`.
    Dropdown& add(std::string_view opt) noexcept {
      return addOption(opt);
    }

    /// @brief Binds a member function pointer as the selection change callback.
    template <auto Method, typename T>
    Dropdown& onChange(T* instance) noexcept {
      return onChange(ChangeCallback::bind<Method>(instance));
    }

    /// @brief Returns true if `pt` hits either the trigger button or the open popup bounds.
    [[nodiscard]] bool hitTest(Point pt) const noexcept override;
    /// @brief Returns pointer cursor when `pt` hits the dropdown or open popup.
    [[nodiscard]] CursorStyle cursorAt(Point pt) const noexcept override {
      return (isVisible() && hitTest(pt)) ? CursorStyle::Pointer : CursorStyle::Default;
    }
    /// @brief Returns true when visible and at least one option is present.
    [[nodiscard]] bool isFocusable() const noexcept override {
      return isVisible() && option_count_ > 0 && effectiveEnabled();
    }
    /// @brief Returns the default preferred dimensions of the trigger button.
    [[nodiscard]] Point preferredSize() const noexcept override {
      return Point(140.0f, 34.0f);
    }
    /// @brief Advances popup open/hover animations via `tick()`.
    bool onTick(float dt) noexcept override {
      return tick(dt);
    }
    /// @brief Advances popup open/hover animations and returns true while animating.
    bool tick(float dt) noexcept;
    /// @brief Re-applies system theme colors when the window or parent theme changes.
    void onThemeChanged(const WindowTheme& theme) noexcept override {
      setTheme(theme);
    }
    /// @brief Renders the trigger button and open popup menu.
    void draw(Canvas& canvas) override;
    /// @brief Handles trigger toggle, popup hover tracking, and option selection mouse events.
    void onEvent(const MouseEvent& event) override;
    /// @brief Handles touch tap selection on the trigger and popup options.
    void onEvent(const TouchEvent& event) override;
    /// @brief Handles keyboard navigation (Up/Down/Enter/Escape) when focused.
    void onEvent(const KeyEvent& event) override;

   private:
    [[nodiscard]] bool effectiveEnabled() const noexcept {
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
      return Font{12.0f};
    }
    void pushOption(std::string_view label) noexcept {
      if (option_count_ < kInlineOptions) {
        options_[option_count_] = label;
        option_caches_[option_count_] = TextCacheHandle{};
      } else {
        overflow_options_.push_back(label);
        overflow_caches_.push_back(TextCacheHandle{});
      }
      ++option_count_;
      selection_.setCount(option_count_);
    }
    [[nodiscard]] std::string_view optionAt(std::size_t i) const noexcept {
      return (i < kInlineOptions) ? options_[i] : overflow_options_[i - kInlineOptions];
    }
    [[nodiscard]] TextCacheHandle& optionCacheAt(std::size_t i) const noexcept {
      return (i < kInlineOptions) ? option_caches_[i] : overflow_caches_[i - kInlineOptions];
    }

    [[nodiscard]] Bounds popupBounds() const noexcept;
    void selectOption(std::size_t idx) noexcept;
    bool stepAnimation(float dt) noexcept;

    std::array<std::string_view, kInlineOptions> options_{};
    std::vector<std::string_view> overflow_options_{};
    std::size_t option_count_{0};
    SelectionListState selection_{};

    mutable LazyPtr<Font> font_override_{};
    mutable TextCacheHandle selected_cache_{};
    mutable std::array<TextCacheHandle, kInlineOptions> option_caches_{};
    mutable std::vector<TextCacheHandle> overflow_caches_{};

    Color bg_color_{palette::kSurfacePanel};
    Color hover_color_{palette::kSurfaceHover};
    Color popup_bg_color_{palette::kSurfaceDeep};
    Color text_color_{palette::kTextPrimary};
    Color accent_color_{palette::kAccentPrimary};
    Color border_color_{palette::kTransparent};
    float border_width_{0.0f};
    float radius_{radii::kControl};
    float item_height_{30.0f};

    bool has_explicit_theme_{false};
    bool is_hovered_{false};
    bool dual_chevrons_{false};
    float open_progress_{0.0f};
    bool open_animated_{false};
    bool external_tick_{false};
    float hover_y_{0.0f};
    float hover_alpha_{0.0f};
    bool hover_pos_init_{false};
    ChangeCallback on_change_{};
  };

}  // namespace reflet
