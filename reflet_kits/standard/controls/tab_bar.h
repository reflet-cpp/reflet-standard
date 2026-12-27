#pragma once

/// @file tab_bar.h
/// @brief Horizontal desktop tab bar widget with inline 16-tab fast path, close buttons, and horizontal scroll.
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
#include <cstddef>
#include <cstdint>
#include <string_view>
#include <vector>

namespace reflet {

  /// @brief Descriptor for a single tab entry in TabBar.
  /// @ingroup reflet_widgets_controls
  struct TabItem {
    std::string_view label{};  ///< Non-owning display label for the tab
    bool closable{false};      ///< Whether a close button is shown on the tab
    bool enabled{true};        ///< Whether the tab can be selected by user input
    uint32_t id{0};            ///< Caller-assigned tab identifier
  };

  /// @brief Horizontal desktop tab bar with inline 16-tab fast path and dynamic overflow.
  /// @ingroup reflet_widgets_controls
  class TabBar final : public Frame {
   public:
    /// @brief Number of tabs stored inline before overflowing to heap storage.
    static constexpr std::size_t kInlineTabs = 16;
    /// @brief Sentinel index representing no active or hovered tab.
    static constexpr std::size_t kNoIndex = SelectionListState::kNoIndex;

    /// @brief Callback invoked when the active tab selection changes.
    using TabChangedCallback = reflet::Callback<void(std::size_t index)>;
    /// @brief Callback invoked when a closable tab's close button is triggered.
    using TabCloseCallback = reflet::Callback<void(std::size_t index)>;

    /// @brief Constructs an empty TabBar with default sizing and surface colors.
    TabBar() noexcept;

    /// @brief Returns the compile-time static memory budget contribution.
    [[nodiscard]] static consteval BudgetContribution memoryContribution() noexcept {
      return StaticText::memoryContribution();
    }

    /// @brief Returns the widget type name for diagnostics.
    REFLET_DEBUG_TYPE_NAME("TabBar")

    /// @brief Appends a new tab with optional close button and user ID.
    TabBar& addTab(std::string_view label, bool closable = false, uint32_t id = 0) noexcept;
    /// @brief Removes the tab at `index`.
    TabBar& removeTab(std::size_t index) noexcept;
    /// @brief Removes all tabs and resets scroll/active state.
    TabBar& clearTabs() noexcept;
    /// @brief Activates the tab at `index` and invokes the change callback.
    TabBar& setActiveTab(std::size_t index) noexcept;

    /// @brief Returns the active tab index, or `kNoIndex` if empty.
    [[nodiscard]] std::size_t activeTab() const noexcept {
      return active_tab_;
    }

    /// @brief Returns the total number of tabs.
    [[nodiscard]] std::size_t tabCount() const noexcept {
      return tab_count_;
    }

    /// @brief Returns the TabItem descriptor at `index`.
    [[nodiscard]] const TabItem& tabAt(std::size_t index) const noexcept;

    /// @brief Enables or disables interaction on the tab at `index`.
    TabBar& setTabEnabled(std::size_t index, bool enabled) noexcept;
    /// @brief Sets the uniform tab strip height in pixels.
    TabBar& setTabHeight(float height) noexcept;
    /// @brief Sets the minimum tab width in pixels.
    TabBar& setTabMinWidth(float min_width) noexcept;
    /// @brief Sets the horizontal scroll offset in pixels when tabs overflow.
    TabBar& setScrollOffset(float offset) noexcept;

    /// @brief Returns the current horizontal scroll offset.
    [[nodiscard]] float scrollOffset() const noexcept {
      return scroll_offset_;
    }

    /// @brief Registers a callback invoked when the active tab changes.
    TabBar& setOnTabChanged(TabChangedCallback cb) noexcept;
    /// @brief Registers a callback invoked when a closable tab's close button is clicked.
    TabBar& setOnTabClose(TabCloseCallback cb) noexcept;
    /// @brief Sets the font used for tab labels and recalculates tab widths.
    TabBar& setFont(const Font& font) noexcept;
    /// @brief Applies system theme colors to the tab strip and active indicator.
    TabBar& setTheme(const WindowTheme& th) noexcept;
    /// @brief Applies annotated Theme colors to the tab bar.
    TabBar& setTheme(const Theme& theme) noexcept {
      if (applyThemeToAnnotatedFields(*this, theme) > 0u) {
        redraw();
      }
      return *this;
    }
    /// @brief Updates tab bar colors when the host theme changes.
    void onThemeChanged(const WindowTheme& theme) noexcept override;

    /// @brief Returns the preferred dimensions based on tab widths and `tab_height_`.
    [[nodiscard]] Point preferredSize() const noexcept override;
    /// @brief Returns pointer cursor over interactive tabs and close buttons.
    [[nodiscard]] CursorStyle cursorAt(Point pt) const noexcept override;
    /// @brief Returns true when visible to allow keyboard tab switching.
    [[nodiscard]] bool isFocusable() const noexcept override {
      return isVisible();
    }

    /// @brief Renders the tab strip background, tab items, close buttons, and active underline.
    void draw(Canvas& canvas) override;
    /// @brief Handles tab hover, click selection, close button activation, and wheel scroll.
    void onEvent(const MouseEvent& event) override;
    /// @brief Handles touch tap selection and close button activation.
    void onEvent(const TouchEvent& event) override;
    /// @brief Handles Left/Right/Home/End/Ctrl+W keyboard navigation.
    void onEvent(const KeyEvent& event) override;

   private:
    [[nodiscard]] Font resolvedFont() const noexcept {
      if (font_override_) {
        return *font_override_;
      }
      if (const Font* env_font = Environment::find<env::FontKey>(this); env_font != nullptr && env_font->valid()) {
        return *env_font;
      }
      return Font{13.0f};
    }
    [[nodiscard]] TabItem& mutableTabAt(std::size_t index) noexcept;
    [[nodiscard]] TextCacheHandle& tabCacheAt(std::size_t index) const noexcept;
    void invalidateWidths() noexcept;
    void ensureTabWidths() const noexcept;
    [[nodiscard]] float computeTabWidth(std::size_t index) const noexcept;
    [[nodiscard]] float tabOffsetAt(std::size_t index) const noexcept;
    [[nodiscard]] float totalTabsWidth() const noexcept;
    [[nodiscard]] float maxScrollOffset() const noexcept;
    [[nodiscard]] Bounds tabBoundsAt(std::size_t index) const noexcept;
    [[nodiscard]] Bounds closeButtonBounds(const Bounds& tab_bounds) const noexcept;
    [[nodiscard]] std::size_t tabIndexAtPoint(Point pt) const noexcept;
    void ensureTabVisible(std::size_t index) noexcept;
    void selectTabFromUser(std::size_t index) noexcept;
    void triggerTabClose(std::size_t index) noexcept;

    std::array<TabItem, kInlineTabs> inline_tabs_{};
    std::vector<TabItem> overflow_tabs_{};
    mutable std::array<TextCacheHandle, kInlineTabs> inline_caches_{};
    mutable std::vector<TextCacheHandle> overflow_caches_{};
    mutable std::array<float, kInlineTabs> inline_widths_{};
    mutable std::vector<float> overflow_widths_{};
    mutable std::array<float, kInlineTabs> inline_prefix_x_{};
    mutable std::vector<float> overflow_prefix_x_{};
    mutable float cached_total_width_{0.0f};
    mutable float cached_font_size_{0.0f};
    mutable const FontAtlas* cached_font_atlas_{nullptr};
    mutable bool widths_dirty_{true};
    std::size_t tab_count_{0};
    std::size_t active_tab_{0};
    std::size_t hovered_tab_{kNoIndex};
    std::size_t hovered_close_{kNoIndex};
    SelectionListState selection_{};
    bool has_explicit_theme_{false};

    mutable LazyPtr<Font> font_override_{};
    float tab_height_{34.0f};
    float tab_min_width_{72.0f};
    float scroll_offset_{0.0f};

    REFLET_ANNOTATE(ThemeBinding{"surface_deep"}) Color bg_color_ { palette::kSurfaceDeep };
    REFLET_ANNOTATE(ThemeBinding{"surface_base"}) Color active_bg_color_ { palette::kSurfaceBase };
    REFLET_ANNOTATE(ThemeBinding{"surface_hover"}) Color hover_bg_color_ { palette::kSurfaceHover };
    REFLET_ANNOTATE(ThemeBinding{"text_secondary"}) Color text_color_ { palette::kTextSecondary };
    Color active_text_color_{palette::kTextBright};
    REFLET_ANNOTATE(ThemeBinding{"accent"}) Color accent_color_ { palette::kAccentPrimary };
    REFLET_ANNOTATE(ThemeBinding{"border_subtle"}) Color border_color_ { palette::kBorderSubtle };
    REFLET_ANNOTATE(ThemeBinding{"surface_chip"}) Color close_hover_color_ { palette::kSurfaceChip };

    TabChangedCallback on_tab_changed_{};
    TabCloseCallback on_tab_close_{};
  };

}  // namespace reflet
