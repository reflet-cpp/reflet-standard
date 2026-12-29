#pragma once

/// @file tooltip.h
/// @brief Composable out-of-window tooltip widget supporting plain/titled text and rich Frame previews.
/// @ingroup reflet_widgets_system

#include <reflet_base/memory/lazy_slot.h>
#include <reflet_graphics/canvas/canvas.h>
#include <reflet_graphics/color/color.h>
#include <reflet_graphics/color/theme.h>
#include <reflet_graphics/typography/font/font.h>
#include <reflet_graphics/typography/text.h>
#include <reflet_graphics/vector/shapes.h>
#include <reflet_kits/foundation/overlay/anchored_popover.h>
#include <reflet_ui/frame/frame.h>
#include <reflet_ui/frame/popup_surface.h>
#include <reflet_ui/layout/layout_types.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <string_view>

namespace reflet {

  /// @brief Composable out-of-window tooltip supporting plain/titled text and rich Frame previews.
  /// @ingroup reflet_widgets_system
  ///
  /// Uses an internal AnchoredPopover configured with focusable=false and autoDismissOutside=false
  /// so tooltips anchored near window edges automatically extend outside parent window bounds.
  class SystemTooltip : public Frame {
   public:
    /// @brief Maximum byte length of the inline tooltip title buffer.
    static constexpr std::size_t kMaxTitleBytes = 96;
    /// @brief Maximum byte length of the inline tooltip body text buffer.
    static constexpr std::size_t kMaxTextBytes = 256;

    /// @brief Constructs a SystemTooltip configured with a non-focusable AnchoredPopover.
    SystemTooltip() noexcept;
    /// @brief Destroys the tooltip and hides any active popup surface.
    ~SystemTooltip() noexcept override;

    /// @brief Returns the compile-time static memory budget contribution.
    [[nodiscard]] static consteval BudgetContribution memoryContribution() noexcept {
      return BudgetContribution{};
    }

    /// @brief Returns the widget type name for diagnostics.
    REFLET_DEBUG_TYPE_NAME("SystemTooltip")

    /// @brief Sets the optional bold tooltip title (copied into inline fixed buffer).
    SystemTooltip& setTitle(std::string_view title) noexcept;
    /// @brief Returns the tooltip title.
    [[nodiscard]] std::string_view title() const noexcept {
      return {title_.data(), title_len_};
    }

    /// @brief Sets the tooltip body text (copied into inline fixed buffer).
    SystemTooltip& setText(std::string_view text) noexcept;
    /// @brief Returns the tooltip body text.
    [[nodiscard]] std::string_view text() const noexcept {
      return {text_.data(), text_len_};
    }

    /// @brief Attaches a custom rich preview Frame as the tooltip content.
    SystemTooltip& contentFrame(Frame* f) noexcept;
    /// @brief Returns the custom preview Frame, or nullptr if using plain text.
    [[nodiscard]] Frame* contentFrame() const noexcept {
      return content_frame_;
    }

    /// @brief Binds the target Frame whose hover state triggers this tooltip.
    SystemTooltip& attachTarget(Frame* target, Frame* in_window_host = nullptr) noexcept {
      target_ = target;
      host_ = in_window_host;
      hover_elapsed_ = 0.0f;
      return *this;
    }

    /// @brief Sets the hover dwell delay in seconds before showing the tooltip.
    SystemTooltip& hoverDelay(float sec = 0.35f) noexcept {
      hover_delay_ = std::max(0.0f, sec);
      return *this;
    }
    /// @brief Returns the hover dwell delay in seconds.
    [[nodiscard]] float hoverDelay() const noexcept {
      return hover_delay_;
    }

    /// @brief Sets the preferred placement relative to the target anchor bounds.
    SystemTooltip& placement(PopoverPlacement p = PopoverPlacement::TopCenter) noexcept {
      placement_ = p;
      popover_.placement(p);
      return *this;
    }

    /// @brief Sets the overflow policy for the underlying popup surface.
    SystemTooltip& overflowMode(PopupOverflowMode mode) noexcept {
      overflow_mode_ = mode;
      popover_.overflowMode(mode);
      return *this;
    }

    /// @brief Binds the PopupSurfaceBridge used for out-of-window tooltip popups.
    SystemTooltip& bridge(PopupSurfaceBridge* b) noexcept {
      bridge_ = b;
      popover_.bridge(b);
      return *this;
    }

    /// @brief Sets the spacing gap in pixels between target anchor and tooltip.
    SystemTooltip& gap(float px = 6.0f) noexcept {
      gap_ = std::max(0.0f, px);
      popover_.gap(gap_);
      return *this;
    }

    /// @brief Sets the maximum wrapping width in pixels for plain/titled tooltip text.
    SystemTooltip& maxWidth(float w = 280.0f) noexcept {
      max_width_ = std::max(60.0f, w);
      redraw();
      return *this;
    }

    /// @brief Sets internal content padding edges inside the tooltip surface.
    SystemTooltip& padding(Edges p) noexcept {
      padding_ = p;
      onLayout();
      redraw();
      return *this;
    }

    /// @brief Enables or disables the backdrop post-effect on the tooltip card.
    SystemTooltip& backdropEffect(bool enabled, const PostEffectParams& params = PostEffectParams{6.0f}) noexcept {
      backdrop_effect_enabled_ = enabled;
      backdrop_effect_params_ = params;
      popover_.backdropEffect(enabled, params);
      redraw();
      return *this;
    }

    /// @brief Sets the tooltip card background, border color, and border width.
    SystemTooltip& surfaceColor(Color bg, Color border = palette::kBorderPill, float border_width = 1.0f) noexcept {
      surface_color_ = bg;
      border_color_ = border;
      border_width_ = std::max(0.0f, border_width);
      popover_.surfaceColor(bg, border, border_width);
      redraw();
      return *this;
    }

    /// @brief Sets the tooltip card corner radius in pixels.
    SystemTooltip& cornerRadius(float r = 8.0f) noexcept {
      corner_radius_ = std::max(0.0f, r);
      popover_.cornerRadius(corner_radius_);
      redraw();
      return *this;
    }

    /// @brief Sets the font used for tooltip body text.
    SystemTooltip& font(const Font& f) noexcept {
      if (body_font_override_) {
        *body_font_override_ = f;
      } else {
        static_cast<void>(body_font_override_.ensure(f));
      }
      redraw();
      return *this;
    }

    /// @brief Sets the font used for the optional tooltip title.
    SystemTooltip& titleFont(const Font& f) noexcept {
      if (title_font_override_) {
        *title_font_override_ = f;
      } else {
        static_cast<void>(title_font_override_.ensure(f));
      }
      redraw();
      return *this;
    }

    /// @brief Applies system theme colors to the tooltip card and text.
    SystemTooltip& setTheme(const WindowTheme& theme) noexcept;
    /// @brief Updates tooltip colors when the host theme changes.
    void onThemeChanged(const WindowTheme& theme) noexcept override;

    /// @brief Immediately shows the tooltip anchored to `local_anchor`.
    bool showFor(const Bounds& local_anchor, Frame* host = nullptr) noexcept;
    /// @brief Hides the tooltip and resets hover dwell timing.
    void hide() noexcept;

    /// @brief Returns true if the tooltip popup is currently visible.
    [[nodiscard]] bool isOpen() const noexcept {
      return shown_ && popover_.isOpen();
    }
    /// @brief Alias for `isOpen()`.
    [[nodiscard]] bool isShown() const noexcept {
      return isOpen();
    }
    /// @brief Returns a mutable reference to the internal AnchoredPopover.
    [[nodiscard]] AnchoredPopover& popover() noexcept {
      return popover_;
    }
    /// @brief Returns a const reference to the internal AnchoredPopover.
    [[nodiscard]] const AnchoredPopover& popover() const noexcept {
      return popover_;
    }

    /// @brief Updates hover dwell state from explicit pointer coordinates and shows/hides the tooltip.
    bool tick(float dt, Point mouse_pos, bool mouse_inside) noexcept;

    /// @brief Returns the preferred dimensions from rich content or wrapped text metrics.
    [[nodiscard]] Point preferredSize() const noexcept override;
    /// @brief Tooltips never take keyboard focus; always returns false.
    [[nodiscard]] bool isFocusable() const noexcept override {
      return false;
    }
    /// @brief Removes a child Frame and clears `contentFrame()` if it matches.
    Frame& removeChild(Frame* child) noexcept override;
    /// @brief Positions custom preview content inside padded tooltip bounds.
    void onLayout() noexcept override;
    /// @brief Tracks attached target hover state and updates the internal popover.
    bool onTick(float dt) noexcept override;
    /// @brief Renders the tooltip title and wrapped body text when no custom content is set.
    void draw(Canvas& canvas) override;
    /// @brief Renders the custom preview content Frame when attached.
    void drawChildren(Canvas& canvas) noexcept override;

   private:
    [[nodiscard]] float measureLineWidth(std::string_view sv, Font& font) const noexcept;
    [[nodiscard]] float estimateWrappedHeight(std::string_view sv, Font& font, float avail_w) const noexcept;

    std::array<char, kMaxTitleBytes> title_{};
    std::size_t title_len_{0};
    std::array<char, kMaxTextBytes> text_{};
    std::size_t text_len_{0};

    Frame* content_frame_{nullptr};
    Frame* target_{nullptr};
    Frame* host_{nullptr};
    PopupSurfaceBridge* bridge_{nullptr};

    PopoverPlacement placement_{PopoverPlacement::TopCenter};
    PopupOverflowMode overflow_mode_{PopupOverflowMode::MultiWindowAuto};

    float hover_delay_{0.35f};
    float hover_elapsed_{0.0f};
    float gap_{6.0f};
    float max_width_{280.0f};
    float corner_radius_{8.0f};
    float border_width_{1.0f};
    PostEffectParams backdrop_effect_params_{6.0f};
    Edges padding_{Edges::symmetric(10.0f, 7.0f)};

    mutable LazyPtr<Font> title_font_override_{};
    mutable LazyPtr<Font> body_font_override_{};
    mutable TextCacheHandle title_cache_{};

    Color surface_color_{palette::kSurfaceDeep.withAlpha(0.96f)};
    Color border_color_{palette::kBorderPill};
    Color title_color_{palette::kTextBright};
    Color text_color_{palette::kTextSecondary};

    bool backdrop_effect_enabled_{false};
    bool shown_{false};

    AnchoredPopover popover_{};
  };

}  // namespace reflet
