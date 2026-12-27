#pragma once

/// @file selectable_tile.h
/// @brief Zero-allocation desktop-style selectable tile widget with procedural vector icon and checkbox indicator.
/// @ingroup reflet_widgets_system

#include <reflet_base/base/callback.h>
#include <reflet_base/memory/lazy_slot.h>
#include <reflet_graphics/canvas/canvas.h>
#include <reflet_graphics/color/color.h>
#include <reflet_graphics/color/theme.h>
#include <reflet_graphics/typography/font/font.h>
#include <reflet_graphics/typography/text.h>
#include <reflet_graphics/vector/shapes.h>
#include <reflet_kits/interaction/cursor/cursor.h>
#include <reflet_ui/frame/frame.h>
#include <reflet_ui/interaction/cursor_style.h>

#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <string_view>

namespace reflet {

  /// @brief Built-in procedural vector icon styles for SelectableTile.
  /// @ingroup reflet_widgets_system
  enum class TileIconKind : uint8_t {
    App = 0,   ///< Rounded application emblem icon
    Folder,    ///< Folder icon
    Document,  ///< Document sheet icon
    Terminal,  ///< Command prompt terminal icon
    Widget,    ///< UI widget grid icon
    Media,     ///< Media playback icon
    Custom     ///< User-supplied `IconPainter` callback
  };

  /// @brief Zero-allocation Windows-11 / Fluent desktop-style selectable tile widget.
  /// @ingroup reflet_widgets_system
  /// Displays a procedural vector icon badge (or custom icon painter), title, optional
  /// subtitle, glass hover plate, accent selection fill/border, top-right selection
  /// checkbox indicator, and double-click activation.
  class SelectableTile : public Frame {
   public:
    /// @brief Maximum byte length for the inline title and subtitle buffers.
    static constexpr std::size_t kMaxTextLen = 64;
    /// @brief Callback invoked when the tile is activated via double-click or `activate()`.
    using ActivateCallback = Callback<void()>;
    /// @brief Custom icon painter callback receiving the canvas and icon badge bounds.
    using IconPainter = Callback<void(Canvas&, Bounds)>;

    /// @brief Constructs an empty SelectableTile with default App icon style.
    SelectableTile() noexcept;
    /// @brief Constructs a SelectableTile with title, icon kind, and optional subtitle.
    explicit SelectableTile(std::string_view title,
                            TileIconKind kind = TileIconKind::App,
                            std::string_view subtitle = {}) noexcept;

    /// @brief Returns the compile-time static memory budget contribution.
    [[nodiscard]] static consteval BudgetContribution memoryContribution() noexcept {
      return BudgetContribution{};
    }

    /// @brief Returns the widget type name for diagnostics.
    REFLET_DEBUG_TYPE_NAME("SelectableTile")

    /// @brief Sets the primary tile title (copied into inline fixed buffer).
    SelectableTile& title(std::string_view title) noexcept;
    /// @brief Returns the tile title.
    [[nodiscard]] std::string_view title() const noexcept {
      return {title_.data(), title_len_};
    }

    /// @brief Sets the optional secondary subtitle (copied into inline fixed buffer).
    SelectableTile& subtitle(std::string_view subtitle) noexcept;
    /// @brief Returns the tile subtitle.
    [[nodiscard]] std::string_view subtitle() const noexcept {
      return {subtitle_.data(), subtitle_len_};
    }

    /// @brief Sets the built-in procedural vector icon kind.
    SelectableTile& iconKind(TileIconKind kind) noexcept {
      if (icon_kind_ != kind) {
        icon_kind_ = kind;
        redraw();
      }
      return *this;
    }
    /// @brief Returns the currently selected built-in or custom TileIconKind.
    [[nodiscard]] TileIconKind iconKind() const noexcept {
      return icon_kind_;
    }

    /// @brief Sets a custom icon draw callback (automatically switches kind to Custom).
    SelectableTile& iconPainter(IconPainter painter) noexcept {
      icon_painter_ = std::move(painter);
      if (icon_painter_) {
        icon_kind_ = TileIconKind::Custom;
      }
      redraw();
      return *this;
    }

    /// @brief Sets a custom accent color for the icon badge.
    SelectableTile& badgeColor(Color c) noexcept {
      badge_color_ = c;
      has_custom_badge_color_ = true;
      redraw();
      return *this;
    }
    /// @brief Returns the configured custom badge color.
    [[nodiscard]] Color badgeColor() const noexcept {
      return badge_color_;
    }

    /// @brief Sets the tile card corner radius in pixels.
    SelectableTile& cornerRadius(float r) noexcept {
      corner_radius_ = (r < 0.0f) ? 0.0f : r;
      redraw();
      return *this;
    }
    /// @brief Returns the tile card corner radius in pixels.
    [[nodiscard]] float cornerRadius() const noexcept {
      return corner_radius_;
    }

    /// @brief Sets the font used for the primary tile title.
    SelectableTile& font(const Font& title_font) noexcept {
      if (title_font_override_) {
        *title_font_override_ = title_font;
      } else {
        static_cast<void>(title_font_override_.ensure(title_font));
      }
      redraw();
      return *this;
    }

    /// @brief Sets the font used for the secondary tile subtitle.
    SelectableTile& subtitleFont(const Font& sub_font) noexcept {
      if (subtitle_font_override_) {
        *subtitle_font_override_ = sub_font;
      } else {
        static_cast<void>(subtitle_font_override_.ensure(sub_font));
      }
      redraw();
      return *this;
    }

    /// @brief Applies system theme colors to the tile hover, selection, and text states.
    SelectableTile& setTheme(const WindowTheme& theme) noexcept;

    /// @brief Registers a callback invoked on double-click or explicit activation.
    SelectableTile& onActivate(ActivateCallback cb) noexcept {
      on_activate_ = std::move(cb);
      return *this;
    }

    /// @brief Binds a member function pointer as the activation callback.
    template <auto Method, typename T>
    SelectableTile& onActivate(T* instance) noexcept {
      return onActivate(ActivateCallback::bind<Method>(instance));
    }

    /// @brief Invokes the activation callback if one is registered.
    void activate() noexcept {
      if (on_activate_) {
        on_activate_();
      }
    }

    /// @brief Returns true if the pointer is currently hovering over the tile.
    [[nodiscard]] bool isHovered() const noexcept {
      return hovered_;
    }

    /// @brief Returns the preferred dimensions for the tile card.
    [[nodiscard]] Point preferredSize() const noexcept override;
    /// @brief Returns true when visible for keyboard focus.
    [[nodiscard]] bool isFocusable() const noexcept override {
      return isVisible();
    }
    /// @brief Returns pointer cursor when visible and containing `pt`.
    [[nodiscard]] CursorStyle cursorAt(Point pt) const noexcept override {
      return (isVisible() && bounds_.contains(pt)) ? CursorStyle::Pointer : CursorStyle::Default;
    }

    /// @brief Renders the tile plate, selection checkbox, icon badge, title, and subtitle.
    void draw(Canvas& canvas) override;
    /// @brief Handles hover, click selection, and double-click activation mouse events.
    void onEvent(const MouseEvent& event) override;
    /// @brief Handles touch selection and double-tap activation events.
    void onEvent(const TouchEvent& event) override;
    /// @brief Requests a redraw when the tile selection state changes.
    void onSelectionChanged(bool selected) noexcept override;
    /// @brief Updates tile colors when the host theme changes.
    void onThemeChanged(const WindowTheme& theme) noexcept override;

   private:
    static void assignText(std::array<char, kMaxTextLen>& dst, std::size_t& dst_len, std::string_view src) noexcept;
    [[nodiscard]] Color resolvedBadgeColor() const noexcept;
    void drawIconBadge(Canvas& canvas, const Bounds& icon_bounds) const noexcept;
    void drawSelectionCheckbox(Canvas& canvas) const noexcept;

    std::array<char, kMaxTextLen> title_{};
    std::size_t title_len_{0};
    std::array<char, kMaxTextLen> subtitle_{};
    std::size_t subtitle_len_{0};

    mutable LazyPtr<Font> title_font_override_{};
    mutable LazyPtr<Font> subtitle_font_override_{};
    mutable TextCacheHandle title_cache_{};
    mutable TextCacheHandle subtitle_cache_{};

    TileIconKind icon_kind_{TileIconKind::App};
    IconPainter icon_painter_{};

    Color accent_color_{palette::kAccentPrimary};
    Color badge_color_{palette::kAccentPrimary};
    Color hover_bg_{255, 255, 255, 16};
    Color hover_border_{255, 255, 255, 34};
    Color selected_bg_{palette::kAccentPrimary.withAlpha(0.18f)};
    Color selected_border_{palette::kAccentPrimary.withAlpha(0.90f)};
    Color title_color_{palette::kTextPrimary};
    Color subtitle_color_{palette::kTextMuted};
    Color checkbox_bg_{22, 22, 26, 200};
    Color checkbox_border_{255, 255, 255, 110};
    float corner_radius_{radii::kCard};

    bool has_custom_badge_color_{false};
    bool hovered_{false};
    bool light_theme_{false};
    bool has_last_click_{false};
    std::chrono::steady_clock::time_point last_click_time_{};
    Point last_click_pos_{};
    bool has_last_touch_{false};
    std::chrono::steady_clock::time_point last_touch_time_{};
    Point last_touch_pos_{};

    ActivateCallback on_activate_{};
  };

}  // namespace reflet
