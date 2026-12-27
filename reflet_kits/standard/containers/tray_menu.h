#pragma once

/// @file tray_menu.h
/// @brief Custom Reflet-designed system tray popup menu widget with status header and composable slots.
/// @ingroup reflet_widgets_system

#include <reflet_base/base/callback.h>
#include <reflet_base/memory/lazy_slot.h>
#include <reflet_graphics/color/color.h>
#include <reflet_graphics/color/theme.h>
#include <reflet_graphics/compositing/surface.h>
#include <reflet_graphics/compositing/surface_filter.h>
#include <reflet_graphics/typography/font/font.h>
#include <reflet_graphics/typography/text.h>
#include <reflet_ui/frame/frame.h>
#include <reflet_platform/services/tray_model.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <string_view>
#include <utility>

namespace reflet {

  class SystemTray;

  /// @brief Custom Reflet-designed system tray popup menu widget.
  /// @ingroup reflet_widgets_system
  /// Features a glassmorphic rounded surface (12px radius, subtle 1px border, optional accent
  /// EdgeStripeSide), status header with live status indicator, composable headerFrame()/bodyFrame()
  /// slots above TrayMenuModel rows, animated hover pill, toggle checkmarks, right-aligned
  /// shortcuts, danger hover highlighting, and full Up/Down/Enter/Escape keyboard navigation.
  class TrayMenuWidget : public Frame {
   public:
    /// @brief Constructs a TrayMenuWidget with default title and Active status.
    TrayMenuWidget() noexcept;
    /// @brief Constructs a TrayMenuWidget with an application title and initial TrayStatus.
    explicit TrayMenuWidget(std::string_view app_title, TrayStatus status = TrayStatus::Active) noexcept;

    /// @brief Returns the compile-time static memory budget contribution.
    [[nodiscard]] static consteval BudgetContribution memoryContribution() noexcept {
      return StaticText::memoryContribution();
    }

    /// @brief Returns the widget type name for diagnostics.
    REFLET_DEBUG_TYPE_NAME("TrayMenuWidget")

    // --- Model & Status Configuration ---

    /// @brief Copies a TrayMenuModel snapshot into the widget for display.
    TrayMenuWidget& menuModel(const TrayMenuModel& model) noexcept;
    /// @brief Alias for menuModel().
    TrayMenuWidget& setModel(const TrayMenuModel& model) noexcept {
      return menuModel(model);
    }
    /// @brief Returns the current TrayMenuModel.
    [[nodiscard]] const TrayMenuModel& menuModel() const noexcept {
      return model_;
    }
    /// @brief Returns a mutable reference to the internal TrayMenuModel.
    [[nodiscard]] TrayMenuModel& mutableMenuModel() noexcept {
      return model_;
    }

    /// @brief Sets the application title shown in the tray menu status header.
    TrayMenuWidget& appTitle(std::string_view title) noexcept;
    /// @brief Returns the application title.
    [[nodiscard]] std::string_view appTitle() const noexcept {
      return {app_title_.data(), app_title_len_};
    }

    /// @brief Sets the live TrayStatus badge shown in the header.
    TrayMenuWidget& status(TrayStatus status) noexcept;
    /// @brief Returns the current TrayStatus.
    [[nodiscard]] TrayStatus status() const noexcept {
      return status_;
    }

    // --- Composable Frame Slots ---

    /// @brief Attaches a custom header Frame rendered below the status header.
    TrayMenuWidget& headerFrame(Frame* frame) noexcept;
    /// @brief Attaches a custom body Frame rendered above the TrayMenuModel rows.
    TrayMenuWidget& bodyFrame(Frame* frame) noexcept;
    /// @brief Returns the attached header slot Frame, or nullptr if unset.
    [[nodiscard]] Frame* headerFrame() const noexcept {
      return header_frame_;
    }
    /// @brief Returns the attached body slot Frame, or nullptr if unset.
    [[nodiscard]] Frame* bodyFrame() const noexcept {
      return body_frame_;
    }

    // --- Visual Styling ---

    /// @brief Sets the font used for the status header and menu items.
    TrayMenuWidget& font(const Font& font) noexcept;
    /// @brief Sets the menu card corner radius in pixels.
    TrayMenuWidget& setCornerRadius(float radius) noexcept;
    /// @brief Sets the menu surface background fill, border color, and border width.
    TrayMenuWidget& setSurfaceColor(Color bg,
                                    Color border = Color(255, 255, 255, 28),
                                    float border_width = 1.0f) noexcept;
    /// @brief Configures drop shadow spread and color around the tray menu card.
    TrayMenuWidget& setShadow(float spread, Color color = Color(0, 0, 0, 110)) noexcept;
    /// @brief Enables or disables the backdrop post-effect.
    TrayMenuWidget& setBackdropEffect(bool enabled, const PostEffectParams& params = PostEffectParams{10.0f}) noexcept;
    /// @brief Configures an optional glowing accent stripe along one card edge.
    TrayMenuWidget& setEdgeStripe(EdgeStripeSide side,
                                  float width = 3.0f,
                                  Color color = palette::kAccentPrimary,
                                  float glow_radius = 8.0f) noexcept;
    /// @brief Sets the fixed menu width in pixels.
    TrayMenuWidget& setMenuWidth(float width) noexcept;
    /// @brief Applies system theme colors to the tray menu surface and items.
    TrayMenuWidget& setTheme(const WindowTheme& theme) noexcept;
    /// @brief Controls whether triggering an action automatically requests menu dismissal.
    TrayMenuWidget& setAutoCloseOnAction(bool enabled) noexcept;

    // --- Tray Binding & Callbacks ---

    /// @brief Binds the widget to a SystemTray instance and optional TrayMenuModel snapshot.
    TrayMenuWidget& bindToTray(SystemTray& tray, const TrayMenuModel* model = nullptr) noexcept;

    /// @brief Registers a callback invoked with the item ID when a row is triggered.
    TrayMenuWidget& onItemTriggered(Callback<void(uint32_t id)> cb) noexcept {
      on_item_triggered_ = std::move(cb);
      return *this;
    }

    /// @brief Registers a callback invoked when the menu requests dismissal (Escape or action).
    TrayMenuWidget& onDismissRequested(Callback<void()> cb) noexcept {
      on_dismiss_requested_ = std::move(cb);
      return *this;
    }

    /// @brief Returns the currently hovered or highlighted item index (`kMaxItems` if none).
    [[nodiscard]] std::size_t hoveredIndex() const noexcept {
      return hovered_index_;
    }

    // --- Frame Overrides ---

    /// @brief Returns true when visible for keyboard menu navigation.
    [[nodiscard]] bool isFocusable() const noexcept override {
      return isVisible();
    }
    /// @brief Returns the preferred dimensions derived from `menu_width_` and content height.
    [[nodiscard]] Point preferredSize() const noexcept override;
    /// @brief Returns pointer cursor over actionable menu items or default cursor.
    [[nodiscard]] CursorStyle cursorAt(Point pt) const noexcept override;
    /// @brief Computes item row rectangles and positions composable header/body slots.
    void onLayout() noexcept override;
    /// @brief Updates tray menu colors when the host theme changes.
    void onThemeChanged(const WindowTheme& theme) noexcept override;
    /// @brief Advances hover highlight pill animation by `dt` seconds.
    bool onTick(float dt) noexcept override;
    /// @brief Renders the menu surface, status header, hover pill, items, and shortcuts.
    void draw(Canvas& canvas) override;
    /// @brief Handles item hover tracking and click activation mouse events.
    void onEvent(const MouseEvent& event) override;
    /// @brief Handles touch tap activation on menu rows.
    void onEvent(const TouchEvent& event) override;
    /// @brief Handles Up/Down/Enter/Escape keyboard navigation when focused.
    void onEvent(const KeyEvent& event) override;

   private:
    static constexpr float kPadX = 8.0f;
    static constexpr float kPadY = 8.0f;
    static constexpr float kSlotGap = 6.0f;
    static constexpr float kStatusHeaderH = 34.0f;
    static constexpr float kItemHeight = 32.0f;
    static constexpr float kHeaderHeight = 24.0f;
    static constexpr float kSeparatorHeight = 9.0f;

    [[nodiscard]] float measureTotalHeight() const noexcept;
    [[nodiscard]] bool isActionableItem(std::size_t idx) const noexcept;
    [[nodiscard]] std::size_t hitTestItem(Point pt) const noexcept;
    void moveSelection(int delta) noexcept;
    void triggerItemAt(std::size_t idx) noexcept;
    bool stepAnimation(float dt) noexcept;

    TrayMenuModel model_{};
    SystemTray* bound_tray_{nullptr};
    bool auto_close_on_action_{true};

    std::array<char, 128> app_title_{"Reflet"};
    std::size_t app_title_len_{5};
    TrayStatus status_{TrayStatus::Active};

    Frame* header_frame_{nullptr};
    Frame* body_frame_{nullptr};

    mutable LazyPtr<Font> font_override_{};
    mutable TextCacheHandle title_cache_{};
    mutable TextCacheHandle status_cache_{};
    mutable std::array<TextCacheHandle, TrayMenuModel::kMaxItems> label_caches_{};
    mutable std::array<TextCacheHandle, TrayMenuModel::kMaxItems> shortcut_caches_{};

    float menu_width_{260.0f};
    float corner_radius_{12.0f};
    Color surface_color_{22, 23, 28, 236};
    Color border_color_{255, 255, 255, 28};
    float border_width_{1.0f};
    float shadow_spread_{14.0f};
    Color shadow_color_{0, 0, 0, 110};
    Color hover_color_{palette::kSurfaceHover};
    Color text_color_{palette::kTextPrimary};
    Color muted_color_{palette::kTextMuted};
    Color accent_color_{palette::kAccentPrimary};
    Color danger_color_{palette::kDanger};

    bool backdrop_effect_enabled_{true};
    PostEffectParams backdrop_effect_params_{10.0f};

    EdgeStripeSide stripe_side_{EdgeStripeSide::None};
    float stripe_width_{3.0f};
    Color stripe_color_{palette::kAccentPrimary};
    float stripe_glow_radius_{8.0f};

    Bounds status_header_rect_{};
    std::array<Bounds, TrayMenuModel::kMaxItems> item_rects_{};

    std::size_t hovered_index_{TrayMenuModel::kMaxItems};
    float hover_y_{0.0f};
    float hover_alpha_{0.0f};
    bool hover_pos_init_{false};
    bool external_tick_{false};

    Callback<void(uint32_t id)> on_item_triggered_{};
    Callback<void()> on_dismiss_requested_{};
  };

}  // namespace reflet
