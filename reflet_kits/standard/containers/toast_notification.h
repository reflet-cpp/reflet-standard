#pragma once

/// @file toast_notification.h
/// @brief Zero-allocation fixed-capacity toast notification stack with optional screen-overlay popup support.
/// @ingroup reflet_widgets_system

#include <reflet_base/base/callback.h>
#include <reflet_base/memory/lazy_slot.h>
#include <reflet_graphics/canvas/canvas.h>
#include <reflet_graphics/color/color.h>
#include <reflet_graphics/color/theme.h>
#include <reflet_graphics/compositing/surface.h>
#include <reflet_graphics/typography/font/font.h>
#include <reflet_graphics/typography/text.h>
#include <reflet_graphics/vector/shapes.h>
#include <reflet_ui/frame/frame.h>
#include <reflet_ui/frame/popup_surface.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <string_view>

namespace reflet {

  /// @brief Visual severity level for ToastNotificationCenter entries.
  /// @ingroup reflet_widgets_system
  enum class ToastSeverity : uint8_t {
    Info = 0,  ///< Informational accent stripe
    Success,   ///< Positive/completion green stripe
    Warning,   ///< Caution amber stripe
    Danger     ///< Error/destructive red stripe
  };

  /// @brief Zero-allocation fixed-capacity toast notification stack.
  /// @ingroup reflet_widgets_system
  ///
  /// Supports standard titled/body toasts with optional action button, as well as
  /// custom composable Frame toast cards via pushCustom(). Can float as an
  /// out-of-window screen-corner overlay via PopupSurfaceBridge OR render inside
  /// a parent window.
  class ToastNotificationCenter : public Frame {
   public:
    /// @brief Maximum number of concurrent toast notifications in the stack.
    static constexpr std::size_t kMaxToasts = 8;
    /// @brief Maximum byte length of an inline toast title buffer.
    static constexpr std::size_t kMaxTitleBytes = 96;
    /// @brief Maximum byte length of an inline toast body buffer.
    static constexpr std::size_t kMaxBodyBytes = 256;
    /// @brief Maximum byte length of an inline action button label buffer.
    static constexpr std::size_t kMaxActionBytes = 40;

    /// @brief Callback invoked when a toast's optional action button is clicked.
    using ActionCallback = reflet::Callback<void()>;

    /// @brief Constructs an empty ToastNotificationCenter.
    ToastNotificationCenter() noexcept = default;
    /// @brief Destroys the notification center and closes any active screen overlay popup.
    ~ToastNotificationCenter() noexcept override;

    /// @brief Returns the compile-time static memory budget contribution.
    [[nodiscard]] static consteval BudgetContribution memoryContribution() noexcept {
      return BudgetContribution{};
    }

    /// @brief Returns the widget type name for diagnostics.
    REFLET_DEBUG_TYPE_NAME("ToastNotificationCenter")

    /// @brief Enqueues a standard titled/body toast notification with optional action button.
    ToastNotificationCenter& push(std::string_view title,
                                  std::string_view body,
                                  ToastSeverity severity = ToastSeverity::Info,
                                  float duration_sec = 4.0f,
                                  ActionCallback action_cb = {},
                                  std::string_view action_label = {}) noexcept;

    /// @brief Enqueues a custom composable Frame as a toast card.
    ToastNotificationCenter& pushCustom(Frame* custom_toast_content,
                                        float width,
                                        float height,
                                        ToastSeverity severity = ToastSeverity::Info,
                                        float duration_sec = 4.0f) noexcept;

    /// @brief Dismisses the active toast at `index`.
    ToastNotificationCenter& dismiss(std::size_t index) noexcept;
    /// @brief Dismisses all active toast notifications.
    ToastNotificationCenter& clear() noexcept;

    /// @brief Returns the number of currently active toast notifications.
    [[nodiscard]] std::size_t activeCount() const noexcept {
      return count_;
    }

    /// @brief Sets the screen or host corner where the toast stack is anchored.
    ToastNotificationCenter& anchorCorner(PopoverPlacement corner) noexcept {
      anchor_corner_ = corner;
      syncOverlayAndLayout();
      redraw();
      return *this;
    }
    /// @brief Returns the configured stack anchor corner placement.
    [[nodiscard]] PopoverPlacement anchorCorner() const noexcept {
      return anchor_corner_;
    }

    /// @brief Binds the PopupSurfaceBridge used for native screen-overlay toasts.
    ToastNotificationCenter& bridge(PopupSurfaceBridge* b) noexcept {
      bridge_ = b;
      syncOverlayAndLayout();
      return *this;
    }

    /// @brief Enables or disables floating screen-overlay popup mode.
    ToastNotificationCenter& useScreenOverlay(bool enable) noexcept {
      use_screen_overlay_ = enable;
      syncOverlayAndLayout();
      return *this;
    }
    /// @brief Returns true if floating screen-overlay mode is enabled.
    [[nodiscard]] bool useScreenOverlay() const noexcept {
      return use_screen_overlay_;
    }

    /// @brief Sets the parent host Frame used for bridge discovery and in-window layout.
    ToastNotificationCenter& attachHost(Frame* host) noexcept {
      host_frame_ = host;
      syncOverlayAndLayout();
      return *this;
    }

    /// @brief Sets the default toast card width in pixels.
    ToastNotificationCenter& toastWidth(float w) noexcept {
      default_width_ = std::max(180.0f, w);
      syncOverlayAndLayout();
      return *this;
    }

    /// @brief Sets the vertical spacing gap between stacked toast cards in pixels.
    ToastNotificationCenter& spacing(float gap) noexcept {
      toast_gap_ = std::max(0.0f, gap);
      syncOverlayAndLayout();
      return *this;
    }

    /// @brief Sets the margin from screen or host edges in pixels.
    ToastNotificationCenter& screenMargin(float margin) noexcept {
      screen_margin_ = std::max(0.0f, margin);
      syncOverlayAndLayout();
      return *this;
    }

    /// @brief Sets the body and title fonts used for standard toast cards.
    ToastNotificationCenter& font(const Font& body, const Font& title = Font{13.0f}) noexcept {
      Font resolved_title = title;
      if (resolved_title.atlas() == nullptr && body.atlas() != nullptr) {
        resolved_title.setAtlas(body.atlas());
      }
      if (body_font_override_) {
        *body_font_override_ = body;
      } else {
        static_cast<void>(body_font_override_.ensure(body));
      }
      if (title_font_override_) {
        *title_font_override_ = resolved_title;
      } else {
        static_cast<void>(title_font_override_.ensure(resolved_title));
      }
      redraw();
      return *this;
    }

    /// @brief Applies system theme colors to toast cards, borders, and text.
    ToastNotificationCenter& setTheme(const WindowTheme& theme) noexcept;
    /// @brief Updates toast colors when the host theme changes.
    void onThemeChanged(const WindowTheme& theme) noexcept override;

    // --- Inspection Helpers ---

    /// @brief Returns true if an out-of-window screen overlay popup is currently open.
    [[nodiscard]] bool isUsingScreenOverlayPopup() const noexcept {
      return popup_handle_ != kInvalidPopupHandle;
    }
    /// @brief Returns the active PopupHandle for the screen overlay, if open.
    [[nodiscard]] PopupHandle activePopupHandle() const noexcept {
      return popup_handle_;
    }
    /// @brief Returns the ToastSeverity of the toast at `index`.
    [[nodiscard]] ToastSeverity severityAt(std::size_t index) const noexcept {
      return index < count_ ? toasts_[index].severity : ToastSeverity::Info;
    }
    /// @brief Returns the title string of the toast at `index`.
    [[nodiscard]] std::string_view titleAt(std::size_t index) const noexcept {
      return index < count_ ? toasts_[index].titleView() : std::string_view{};
    }
    /// @brief Returns the bounds of the toast card at `index`.
    [[nodiscard]] Bounds toastBounds(std::size_t index) const noexcept {
      return index < count_ ? toasts_[index].bounds : Bounds{};
    }
    /// @brief Returns the hit bounds of the action button for the toast at `index`.
    [[nodiscard]] Bounds actionBounds(std::size_t index) const noexcept {
      return index < count_ ? toasts_[index].action_bounds : Bounds{};
    }
    /// @brief Returns the hit bounds of the close button for the toast at `index`.
    [[nodiscard]] Bounds closeBounds(std::size_t index) const noexcept {
      return index < count_ ? toasts_[index].close_bounds : Bounds{};
    }

    // --- Frame Overrides ---

    /// @brief Returns true if `pt` hits any active toast card.
    [[nodiscard]] bool hitTest(Point pt) const noexcept override;
    /// @brief Returns pointer cursor over toast close/action buttons or default cursor.
    [[nodiscard]] CursorStyle cursorAt(Point pt) const noexcept override;
    /// @brief Removes a child Frame and dismisses any custom toast hosting it.
    Frame& removeChild(Frame* child) noexcept override;
    /// @brief Computes stacked toast card positions inside current bounds.
    void onLayout() noexcept override;
    /// @brief Advances toast entrance animations and auto-dismiss timers.
    bool tick(float dt) noexcept;
    /// @brief Advances toast timers and entrance animations via `tick()`.
    bool onTick(float dt) noexcept override;
    /// @brief Renders all active standard and custom toast cards.
    void draw(Canvas& canvas) override;
    /// @brief Renders custom child toast Frames.
    void drawChildren(Canvas& canvas) noexcept override;
    /// @brief Handles hover and click events on toast action and close buttons.
    void onEvent(const MouseEvent& event) override;

   private:
    struct ToastEntry {
      ToastSeverity severity{ToastSeverity::Info};
      std::array<char, kMaxTitleBytes> title{};
      std::size_t title_len{0};
      std::array<char, kMaxBodyBytes> body{};
      std::size_t body_len{0};
      std::array<char, kMaxActionBytes> action_label{};
      std::size_t action_label_len{0};
      ActionCallback action_cb{};
      Frame* custom_content{nullptr};

      float width{320.0f};
      float height{72.0f};
      float duration{4.0f};
      float remaining{4.0f};
      float enter_progress{0.0f};
      bool persistent{false};

      Bounds bounds{};
      Bounds close_bounds{};
      Bounds action_bounds{};
      bool hovered_close{false};
      bool hovered_action{false};

      [[nodiscard]] std::string_view titleView() const noexcept {
        return {title.data(), title_len};
      }
      [[nodiscard]] std::string_view bodyView() const noexcept {
        return {body.data(), body_len};
      }
      [[nodiscard]] std::string_view actionLabelView() const noexcept {
        return {action_label.data(), action_label_len};
      }
    };

    [[nodiscard]] PopupSurfaceBridge* resolveBridge() const noexcept;
    [[nodiscard]] constexpr Color severityColor(ToastSeverity s) const noexcept;
    [[nodiscard]] Point computeStackExtent() const noexcept;
    [[nodiscard]] Bounds computeScreenOverlayBounds(PopupSurfaceBridge* b, Point ext) const noexcept;
    void layoutToastsInArea(const Bounds& area, bool tight_overlay) noexcept;
    void syncOverlayAndLayout() noexcept;
    void closeOverlayPopup() noexcept;
    void evictOldestIfFull() noexcept;

    std::array<ToastEntry, kMaxToasts> toasts_{};
    std::size_t count_{0};

    PopoverPlacement anchor_corner_{PopoverPlacement::BottomEnd};
    PopupSurfaceBridge* bridge_{nullptr};
    PopupSurfaceBridge* active_bridge_{nullptr};
    PopupHandle popup_handle_{kInvalidPopupHandle};
    Frame* host_frame_{nullptr};
    Frame* attached_host_{nullptr};

    float default_width_{320.0f};
    float default_height_{74.0f};
    float toast_gap_{10.0f};
    float screen_margin_{16.0f};
    float corner_radius_{10.0f};

    Bounds last_overlay_rect_{};

    mutable LazyPtr<Font> title_font_override_{};
    mutable LazyPtr<Font> body_font_override_{};
    mutable std::array<TextCacheHandle, kMaxToasts> title_caches_{};
    mutable std::array<TextCacheHandle, kMaxToasts> action_caches_{};

    Color surface_color_{palette::kSurfaceBase.withAlpha(0.96f)};
    Color border_color_{255, 255, 255, 26};
    Color shadow_color_{0, 0, 0, 105};
    Color title_color_{palette::kTextBright};
    Color body_color_{palette::kTextSecondary};
    Color action_bg_{palette::kSurfaceChip};
    Color action_hover_bg_{palette::kSurfaceHover};

    bool use_screen_overlay_{false};
  };

}  // namespace reflet
