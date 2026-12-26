#pragma once

/// @file context_menu.h
/// @brief Composable out-of-window context menu widget with detachable header/footer slots and submenus.
/// @ingroup reflet_widgets_system

#include <reflet_base/base/callback.h>
#include <reflet_graphics/canvas/canvas.h>
#include <reflet_graphics/color/color.h>
#include <reflet_graphics/color/theme.h>
#include <reflet_graphics/typography/font/font.h>
#include <reflet_graphics/typography/text.h>
#include <reflet_graphics/vector/shapes.h>
#include <reflet_kits/foundation/overlay/anchored_popover.h>
#include <reflet_ui/frame/frame.h>
#include <reflet_ui/frame/popup_surface.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <string_view>
#include <vector>

namespace reflet {

  /// @brief Composable out-of-window context menu with detachable header/footer slots
  /// (e.g. Telegram-style floating quick-action/reaction bars) and cascading submenus.
  /// @ingroup reflet_widgets_system
  ///
  /// Can be used standalone inside a Frame hierarchy OR opened at a point/anchor via
  /// its internal AnchoredPopover (automatically chromeless whenever headerFrame() or
  /// footerFrame() is attached so transparent space separates floating bars from the card).
  class ContextMenu : public Frame {
   public:
    /// @brief Number of menu items stored inline before overflowing to heap storage.
    static constexpr std::size_t kInlineItems = 32;
    /// @brief Legacy alias for `kInlineItems`.
    static constexpr std::size_t kMaxItems = kInlineItems;
    /// @brief Sentinel index representing no hovered or active menu item.
    static constexpr std::size_t kNoIndex = ~std::size_t{0};
    /// @brief Maximum byte length of an item's inline label buffer.
    static constexpr std::size_t kMaxLabelBytes = 64;
    /// @brief Maximum byte length of an item's inline shortcut hint buffer.
    static constexpr std::size_t kMaxShortcutBytes = 24;

    /// @brief Kind of entry in a ContextMenu.
    enum class ItemKind : uint8_t {
      Action = 0,  ///< Clickable command item with optional shortcut and danger styling
      Toggle,      ///< Checkable boolean toggle item
      Separator,   ///< Non-interactive horizontal divider line
      Submenu      ///< Item that opens a cascading child ContextMenu
    };

    /// @brief Callback invoked when an `ItemKind::Action` menu item is triggered.
    using ActionCallback = reflet::Callback<void()>;
    /// @brief Callback invoked when an `ItemKind::Toggle` menu item changes state.
    using ToggleCallback = reflet::Callback<void(bool)>;
    /// @brief Callback invoked when the context menu closes.
    using CloseCallback = reflet::Callback<void()>;

    /// @brief Constructs an empty ContextMenu and binds its internal AnchoredPopover.
    ContextMenu() noexcept;
    /// @brief Destroys the ContextMenu and closes any active popup or child submenu.
    ~ContextMenu() noexcept override;

    /// @brief Returns the compile-time static memory budget contribution.
    [[nodiscard]] static consteval BudgetContribution memoryContribution() noexcept {
      return BudgetContribution{};
    }

    /// @brief Returns the widget type name for diagnostics.
    REFLET_DEBUG_TYPE_NAME("ContextMenu")

    // --- Composable Slots ---

    /// @brief Attaches a floating header Frame rendered above the menu card with `gap` spacing.
    ContextMenu& headerFrame(Frame* f, float gap = 8.0f) noexcept;
    /// @brief Returns the attached header Frame, or nullptr if unset.
    [[nodiscard]] Frame* headerFrame() const noexcept {
      return header_frame_;
    }

    /// @brief Attaches a floating footer Frame rendered below the menu card with `gap` spacing.
    ContextMenu& footerFrame(Frame* f, float gap = 6.0f) noexcept;
    /// @brief Returns the attached footer Frame, or nullptr if unset.
    [[nodiscard]] Frame* footerFrame() const noexcept {
      return footer_frame_;
    }

    // --- Fixed-Capacity Item Builders ---

    /// @brief Appends a menu action item with shortcut label and callback.
    ContextMenu& addAction(std::string_view label,
                           std::string_view shortcut,
                           ActionCallback on_trigger,
                           bool danger = false) noexcept;

    /// @brief Appends a menu action item without a shortcut label.
    ContextMenu& addAction(std::string_view label, ActionCallback on_trigger = {}, bool danger = false) noexcept;

    /// @brief Appends a toggleable checkmark menu item.
    ContextMenu& addToggle(std::string_view label, bool checked, ToggleCallback on_toggle = {}) noexcept;

    /// @brief Appends a horizontal separator line.
    ContextMenu& addSeparator() noexcept;

    /// @brief Appends a cascading submenu entry.
    ContextMenu& addSubmenu(std::string_view label, ContextMenu* submenu) noexcept;

    /// @brief Removes all menu items.
    ContextMenu& clear() noexcept;

    // --- Lifecycle & Popup Configuration ---

    /// @brief Opens the context menu at `pt` (window-local or screen coordinates).
    bool openAt(Point pt, Frame* in_window_host = nullptr, bool is_screen_coords = false) noexcept;

    /// @brief Opens the context menu anchored beside `anchor` with the given placement.
    bool openBeside(const Bounds& anchor,
                    PopoverPlacement placement = PopoverPlacement::RightStart,
                    Frame* host = nullptr,
                    bool is_screen_coords = false) noexcept;

    /// @brief Closes the context menu and any open child submenus.
    void close() noexcept;

    /// @brief Returns true if the context menu is currently open.
    [[nodiscard]] bool isOpen() const noexcept {
      return is_open_;
    }

    /// @brief Binds the PopupSurfaceBridge used for native out-of-window menu popups.
    ContextMenu& bridge(PopupSurfaceBridge* b) noexcept {
      bridge_ = b;
      popover_.bridge(b);
      return *this;
    }

    /// @brief Sets the overflow policy for the underlying popup surface.
    ContextMenu& overflowMode(PopupOverflowMode mode) noexcept {
      overflow_mode_ = mode;
      popover_.overflowMode(mode);
      return *this;
    }

    /// @brief Sets the default PopoverPlacement used when opening beside an anchor.
    ContextMenu& placement(PopoverPlacement p) noexcept {
      default_placement_ = p;
      return *this;
    }

    /// @brief Sets the font used for item labels and derives the smaller shortcut font.
    ContextMenu& font(const Font& f) noexcept {
      font_ = f;
      shortcut_font_.setSize(std::max(10.0f, f.size() - 1.5f));
      if (f.atlas() != nullptr) {
        shortcut_font_.setAtlas(f.atlas());
      }
      onLayout();
      redraw();
      return *this;
    }

    /// @brief Enables or disables the backdrop post-effect on the menu card.
    ContextMenu& backdropEffect(bool enabled, const PostEffectParams& params = PostEffectParams{8.0f}) noexcept {
      backdrop_effect_enabled_ = enabled;
      backdrop_effect_params_ = params;
      popover_.backdropEffect(enabled, params);
      redraw();
      return *this;
    }

    /// @brief Sets the menu card surface fill, border color, and border width.
    ContextMenu& surfaceColor(Color bg, Color border = Color(255, 255, 255, 30), float border_width = 1.0f) noexcept {
      surface_color_ = bg;
      border_color_ = border;
      border_width_ = std::max(0.0f, border_width);
      popover_.surfaceColor(bg, border, border_width);
      redraw();
      return *this;
    }

    /// @brief Sets the menu card corner radius in pixels.
    ContextMenu& cornerRadius(float radius = 10.0f) noexcept {
      corner_radius_ = std::max(0.0f, radius);
      popover_.cornerRadius(corner_radius_);
      redraw();
      return *this;
    }

    /// @brief Registers a callback invoked when the context menu closes.
    ContextMenu& onClose(CloseCallback cb) noexcept {
      on_close_ = std::move(cb);
      return *this;
    }

    /// @brief Applies system theme colors to the menu card, hover pill, and text.
    ContextMenu& setTheme(const WindowTheme& theme) noexcept;
    /// @brief Updates menu colors when the host theme changes.
    void onThemeChanged(const WindowTheme& theme) noexcept override;

    // --- Inspection Helpers ---

    /// @brief Returns the number of items in the context menu.
    [[nodiscard]] std::size_t itemCount() const noexcept {
      return item_count_;
    }
    /// @brief Returns the currently hovered or keyboard-highlighted item index, or `kNoIndex`.
    [[nodiscard]] std::size_t hoveredIndex() const noexcept {
      return hovered_index_;
    }
    /// @brief Returns true if the toggle item at `index` is currently checked.
    [[nodiscard]] bool isItemChecked(std::size_t index) const noexcept {
      return index < item_count_ ? itemAt(index).checked : false;
    }
    /// @brief Returns the local-space bounds of menu item `index`.
    [[nodiscard]] Bounds itemBounds(std::size_t index) const noexcept;
    /// @brief Returns the local-space bounds of the main menu card excluding floating slots.
    [[nodiscard]] const Bounds& menuCardBounds() const noexcept {
      return menu_card_bounds_;
    }
    /// @brief Returns a mutable reference to the internal AnchoredPopover.
    [[nodiscard]] AnchoredPopover& popover() noexcept {
      return popover_;
    }
    /// @brief Returns a const reference to the internal AnchoredPopover.
    [[nodiscard]] const AnchoredPopover& popover() const noexcept {
      return popover_;
    }
    /// @brief Returns the currently open cascading child submenu, or nullptr if none.
    [[nodiscard]] ContextMenu* activeSubmenu() const noexcept {
      return active_submenu_;
    }

    // --- Frame Overrides ---

    /// @brief Returns the preferred total dimensions including menu card and optional slots.
    [[nodiscard]] Point preferredSize() const noexcept override;
    /// @brief Returns true if `pt` hits the menu card or an attached header/footer slot.
    [[nodiscard]] bool hitTest(Point pt) const noexcept override;
    /// @brief Returns pointer cursor over actionable menu items or default cursor.
    [[nodiscard]] CursorStyle cursorAt(Point pt) const noexcept override;
    /// @brief Returns true when visible for keyboard menu navigation.
    [[nodiscard]] bool isFocusable() const noexcept override {
      return visible_;
    }
    /// @brief Removes a child Frame and clears matching header/footer slot pointers.
    Frame& removeChild(Frame* child) noexcept override;
    /// @brief Positions the menu card and optional header/footer slots.
    void onLayout() noexcept override;
    /// @brief Advances hover pill and submenu animations and returns true while animating.
    bool tick(float dt) noexcept;
    /// @brief Advances hover pill animations and parent popover tracking.
    bool onTick(float dt) noexcept override;
    /// @brief Renders the menu card, hover pill, items, shortcuts, and submenu chevrons.
    void draw(Canvas& canvas) override;
    /// @brief Renders attached header/footer child Frames.
    void drawChildren(Canvas& canvas) noexcept override;
    /// @brief Handles item hover, click activation, and submenu opening mouse events.
    void onEvent(const MouseEvent& event) override;
    /// @brief Handles Up/Down/Left/Right/Enter/Escape keyboard menu navigation.
    void onEvent(const KeyEvent& event) override;

   private:
    struct MenuItem {
      ItemKind kind{ItemKind::Action};
      std::array<char, kMaxLabelBytes> label{};
      std::size_t label_len{0};
      std::array<char, kMaxShortcutBytes> shortcut{};
      std::size_t shortcut_len{0};
      bool checked{false};
      bool danger{false};
      bool enabled{true};
      ActionCallback on_action{};
      ToggleCallback on_toggle{};
      ContextMenu* submenu{nullptr};

      [[nodiscard]] std::string_view labelView() const noexcept {
        return {label.data(), label_len};
      }
      [[nodiscard]] std::string_view shortcutView() const noexcept {
        return {shortcut.data(), shortcut_len};
      }
      void setLabel(std::string_view sv) noexcept;
      void setShortcut(std::string_view sv) noexcept;
    };

    struct LayoutMetrics {
      float total_w{200.0f};
      float total_h{40.0f};
      float card_w{200.0f};
      float card_h{40.0f};
      float header_w{0.0f};
      float header_h{0.0f};
      float footer_w{0.0f};
      float footer_h{0.0f};
      bool has_header{false};
      bool has_footer{false};
    };

    [[nodiscard]] LayoutMetrics computeMetrics() const noexcept;
    [[nodiscard]] float rowHeight(std::size_t idx) const noexcept;
    [[nodiscard]] std::size_t itemIndexAt(Point pt) const noexcept;
    [[nodiscard]] bool isSelectableItem(std::size_t idx) const noexcept;
    void moveSelection(int delta) noexcept;
    void activateItem(std::size_t idx) noexcept;
    void openSubmenuAt(std::size_t idx) noexcept;
    void closeActiveSubmenu() noexcept;
    void closeCascade() noexcept;
    void configurePopoverBeforeOpen() noexcept;
    bool stepHoverAnimation(float dt) noexcept;

    MenuItem& appendItem() noexcept {
      if (item_count_ < kInlineItems) {
        return items_[item_count_++];
      }
      overflow_items_.emplace_back();
      overflow_label_caches_.emplace_back();
      overflow_shortcut_caches_.emplace_back();
      ++item_count_;
      return overflow_items_.back();
    }
    [[nodiscard]] MenuItem& itemAt(std::size_t i) noexcept {
      return (i < kInlineItems) ? items_[i] : overflow_items_[i - kInlineItems];
    }
    [[nodiscard]] const MenuItem& itemAt(std::size_t i) const noexcept {
      return (i < kInlineItems) ? items_[i] : overflow_items_[i - kInlineItems];
    }
    [[nodiscard]] TextCacheHandle& labelCacheAt(std::size_t i) const noexcept {
      return (i < kInlineItems) ? label_caches_[i] : overflow_label_caches_[i - kInlineItems];
    }
    [[nodiscard]] TextCacheHandle& shortcutCacheAt(std::size_t i) const noexcept {
      return (i < kInlineItems) ? shortcut_caches_[i] : overflow_shortcut_caches_[i - kInlineItems];
    }

    std::array<MenuItem, kInlineItems> items_{};
    std::vector<MenuItem> overflow_items_{};
    std::size_t item_count_{0};
    std::size_t hovered_index_{kNoIndex};

    Frame* header_frame_{nullptr};
    Frame* footer_frame_{nullptr};
    Frame* host_frame_{nullptr};
    ContextMenu* parent_menu_{nullptr};
    ContextMenu* active_submenu_{nullptr};
    std::size_t active_submenu_row_{kNoIndex};

    float header_gap_{8.0f};
    float footer_gap_{6.0f};
    float row_height_{32.0f};
    float separator_height_{9.0f};
    float card_padding_{6.0f};
    float min_width_{196.0f};
    float max_width_{340.0f};
    float corner_radius_{10.0f};
    float border_width_{1.0f};
    float shadow_spread_{12.0f};
    PostEffectParams backdrop_effect_params_{8.0f};

    Bounds menu_card_bounds_{};

    mutable Font font_{13.0f};
    mutable Font shortcut_font_{11.5f};
    mutable std::array<TextCacheHandle, kInlineItems> label_caches_{};
    mutable std::array<TextCacheHandle, kInlineItems> shortcut_caches_{};
    mutable std::vector<TextCacheHandle> overflow_label_caches_{};
    mutable std::vector<TextCacheHandle> overflow_shortcut_caches_{};

    Color surface_color_{palette::kSurfaceBase.withAlpha(0.97f)};
    Color border_color_{255, 255, 255, 28};
    Color shadow_color_{0, 0, 0, 110};
    Color hover_color_{palette::kSurfaceHover};
    Color text_color_{palette::kTextPrimary};
    Color muted_color_{palette::kTextMuted};
    Color accent_color_{palette::kAccentPrimary};
    Color danger_color_{palette::kDanger};

    float hover_y_{0.0f};
    float hover_alpha_{0.0f};
    bool hover_pos_init_{false};
    bool external_tick_{false};
    bool backdrop_effect_enabled_{false};
    bool is_open_{false};

    PopupSurfaceBridge* bridge_{nullptr};
    PopupOverflowMode overflow_mode_{PopupOverflowMode::MultiWindowAuto};
    PopoverPlacement default_placement_{PopoverPlacement::BottomStart};
    CloseCallback on_close_{};

    AnchoredPopover popover_{};
  };

}  // namespace reflet
