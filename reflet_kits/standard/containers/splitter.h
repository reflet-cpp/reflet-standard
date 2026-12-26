#pragma once

/// @file splitter.h
/// @brief Resizable two-pane split container with minimum pane clamping and draggable sash.
/// @ingroup reflet_widgets_containers

#include <reflet_base/base/callback.h>
#include <reflet_graphics/color/color.h>
#include <reflet_graphics/color/theme.h>
#include <reflet_ui/frame/frame.h>

#include <cstdint>
#include <string_view>

namespace reflet {

  /// @brief Split axis orientation for Splitter.
  /// @ingroup reflet_widgets_containers
  enum class SplitOrientation : uint8_t {
    Horizontal = 0,  ///< Left | Right panes
    Vertical = 1     ///< Top / Bottom panes
  };

  /// @brief Resizable two-pane split container with minimum pane clamping and sash drag/double-click reset.
  /// @ingroup reflet_widgets_containers
  class Splitter final : public Frame {
   public:
    /// @brief Callback invoked when the user drags or resets the split ratio.
    using RatioChangedCallback = reflet::Callback<void(float ratio)>;

    /// @brief Constructs a horizontal Splitter with a 0.5 default split ratio.
    Splitter() noexcept;

    /// @brief Returns the compile-time static memory budget contribution.
    [[nodiscard]] static consteval BudgetContribution memoryContribution() noexcept {
      return BudgetContribution{};
    }

    /// @brief Returns the widget type name for diagnostics.
    REFLET_DEBUG_TYPE_NAME("Splitter")

    /// @brief Sets the split axis orientation (Horizontal or Vertical).
    Splitter& setOrientation(SplitOrientation orientation) noexcept;
    /// @brief Returns the current split orientation.
    [[nodiscard]] SplitOrientation orientation() const noexcept {
      return orientation_;
    }

    /// @brief Assigns the first and second child pane Frames.
    Splitter& setPanes(Frame* first, Frame* second) noexcept;
    /// @brief Returns the first pane Frame.
    [[nodiscard]] Frame* firstPane() const noexcept {
      return first_;
    }
    /// @brief Returns the second pane Frame.
    [[nodiscard]] Frame* secondPane() const noexcept {
      return second_;
    }

    /// @brief Sets the split ratio in `[0, 1]`, clamped to minimum pane sizes.
    Splitter& setSplitRatio(float ratio) noexcept;
    /// @brief Returns the current split ratio in `[0, 1]`.
    [[nodiscard]] float splitRatio() const noexcept {
      return split_ratio_;
    }

    /// @brief Sets the default split ratio restored on sash double-click.
    Splitter& setDefaultRatio(float ratio) noexcept;
    /// @brief Returns the default split ratio.
    [[nodiscard]] float defaultRatio() const noexcept {
      return default_ratio_;
    }

    /// @brief Sets minimum pixel sizes for the first and second panes.
    Splitter& setMinPaneSizes(float first_min, float second_min) noexcept;
    /// @brief Sets the visual/interactive sash thickness in pixels.
    Splitter& setSashThickness(float thickness) noexcept;
    /// @brief Returns the local-space bounds of the draggable sash divider.
    [[nodiscard]] Bounds sashBounds() const noexcept;
    /// @brief Resets the split ratio to `defaultRatio()`.
    Splitter& resetToDefault() noexcept;

    /// @brief Registers a callback invoked when the user drags or resets the split ratio.
    Splitter& setOnRatioChanged(RatioChangedCallback cb) noexcept;
    /// @brief Applies system theme colors to the splitter sash and grip.
    Splitter& setTheme(const WindowTheme& th) noexcept;
    /// @brief Applies annotated Theme colors to the splitter sash and grip.
    Splitter& setTheme(const Theme& theme) noexcept {
      if (applyThemeToAnnotatedFields(*this, theme) > 0u) {
        sash_hover_color_ = sash_drag_color_.withAlpha(0.55f);
        redraw();
      }
      return *this;
    }
    /// @brief Updates splitter colors when the host theme changes.
    void onThemeChanged(const WindowTheme& theme) noexcept override;

    /// @brief Removes a child Frame and clears matching pane references.
    Frame& removeChild(Frame* child) noexcept override;
    /// @brief Positions the two panes around the sash within current bounds.
    void onLayout() noexcept override;
    /// @brief Returns the sash owner or hit child Frame at `pt`.
    [[nodiscard]] Frame* frameAtPoint(Point pt) noexcept override;
    /// @brief Returns a default preferred size for the split container.
    [[nodiscard]] Point preferredSize() const noexcept override {
      return Point(400.0f, 300.0f);
    }
    /// @brief Returns false; focus moves to panes inside the splitter.
    [[nodiscard]] bool isFocusable() const noexcept override {
      return false;
    }
    /// @brief Returns a resize cursor over the sash or delegates to default cursor handling.
    [[nodiscard]] CursorStyle cursorAt(Point pt) const noexcept override;

    /// @brief Renders the splitter background, sash divider, and grip indicator.
    void draw(Canvas& canvas) override;
    /// @brief Handles sash hover, drag, and double-click reset mouse events.
    void onEvent(const MouseEvent& event) override;
    /// @brief Handles sash drag touch events.
    void onEvent(const TouchEvent& event) override;

   private:
    [[nodiscard]] float clampRatio(float ratio) const noexcept;
    [[nodiscard]] Bounds sashHitBounds() const noexcept;
    void updateRatioFromPoint(Point pt, float grab_offset, bool notify) noexcept;

    SplitOrientation orientation_{SplitOrientation::Horizontal};
    Frame* first_{nullptr};
    Frame* second_{nullptr};

    float split_ratio_{0.5f};
    float default_ratio_{0.5f};
    float min_first_{40.0f};
    float min_second_{40.0f};
    float sash_thickness_{6.0f};

    bool is_sash_hovered_{false};
    bool is_dragging_{false};
    float drag_grab_offset_{0.0f};
    uint64_t last_click_ms_{0};
    Point last_click_pos_{};

    Color bg_color_{palette::kTransparent};
    REFLET_ANNOTATE(ThemeBinding{"border_subtle"}) Color sash_color_ { palette::kBorderSubtle };
    Color sash_hover_color_{palette::kAccentPrimary.withAlpha(0.55f)};
    REFLET_ANNOTATE(ThemeBinding{"accent"}) Color sash_drag_color_ { palette::kAccentPrimary };
    REFLET_ANNOTATE(ThemeBinding{"text_muted"}) Color grip_color_ { palette::kTextMuted };

    RatioChangedCallback on_ratio_changed_{};
  };

}  // namespace reflet
