#pragma once

/// @file progress_bar.h
/// @brief Zero-allocation continuous, segmented, and indeterminate progress bar widget.
/// @ingroup reflet_widgets_controls

#include <reflet_base/memory/lazy_slot.h>
#include <reflet_graphics/color/color.h>
#include <reflet_graphics/color/theme.h>
#include <reflet_graphics/typography/font/font.h>
#include <reflet_graphics/typography/text.h>
#include <reflet_ui/context/environment.h>
#include <reflet_ui/frame/frame.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <string_view>

namespace reflet {

  /// @brief Zero-allocation continuous, segmented, and indeterminate progress bar widget.
  /// @ingroup reflet_widgets_controls
  class ProgressBar final : public Frame {
   public:
    /// @brief Constructs a ProgressBar with default track and accent fill colors.
    ProgressBar() noexcept;

    /// @brief Returns the compile-time static memory budget contribution.
    [[nodiscard]] static consteval BudgetContribution memoryContribution() noexcept {
      return StaticText::memoryContribution();
    }

    /// @brief Returns the widget type name for diagnostics.
    REFLET_DEBUG_TYPE_NAME("ProgressBar")

    /// @brief Sets the normalized progress value in `[0, 1]`.
    ProgressBar& setValue(float progress) noexcept;
    /// @brief Returns the current normalized progress value.
    [[nodiscard]] float value() const noexcept {
      return value_;
    }

    /// @brief Enables or disables animated indeterminate marquee mode.
    ProgressBar& setIndeterminate(bool indeterminate) noexcept;
    /// @brief Returns true if indeterminate marquee animation is active.
    [[nodiscard]] bool isIndeterminate() const noexcept {
      return indeterminate_;
    }
    /// @brief Returns the current indeterminate animation phase in `[0, 1]`.
    [[nodiscard]] float indeterminatePhase() const noexcept {
      return indeterminate_phase_;
    }

    /// @brief Shows or hides the formatted percentage label.
    ProgressBar& setShowPercentage(bool show) noexcept;
    /// @brief Sets an optional custom label string (non-owning view).
    ProgressBar& setLabel(std::string_view label) noexcept;
    /// @brief Sets the number of discrete segments (0 = continuous bar).
    ProgressBar& setSegmentCount(uint8_t segments) noexcept;
    /// @brief Returns the configured segment count (0 = continuous).
    [[nodiscard]] uint8_t segmentCount() const noexcept {
      return segment_count_;
    }

    /// @brief Sets the corner radius of the progress track and fill.
    ProgressBar& setCornerRadius(float radius) noexcept;
    /// @brief Sets custom track, fill, and text colors.
    ProgressBar& setColors(Color track, Color fill, Color text = palette::kTextPrimary) noexcept;
    /// @brief Applies system theme colors to the progress track, fill, and label.
    ProgressBar& setTheme(const WindowTheme& th) noexcept;
    /// @brief Applies annotated Theme colors to the progress bar.
    ProgressBar& setTheme(const Theme& theme) noexcept {
      if (applyThemeToAnnotatedFields(*this, theme) > 0u) {
        redraw();
      }
      return *this;
    }
    /// @brief Updates progress bar colors when the host theme changes.
    void onThemeChanged(const WindowTheme& theme) noexcept override;
    /// @brief Sets the font used for optional label and percentage text.
    ProgressBar& setFont(const Font& font) noexcept;

    /// @brief Advances indeterminate marquee animation phase when active.
    bool onTick(float dt) noexcept override;
    /// @brief Returns the preferred dimensions based on optional label visibility.
    [[nodiscard]] Point preferredSize() const noexcept override;
    /// @brief Progress indicators are non-focusable status displays.
    [[nodiscard]] bool isFocusable() const noexcept override {
      return false;
    }
    /// @brief Renders the progress track, fill or segments, and optional labels.
    void draw(Canvas& canvas) override;

   private:
    [[nodiscard]] Font resolvedFont() const noexcept {
      if (font_override_) {
        return *font_override_;
      }
      if (const Font* env_font = Environment::find<env::FontKey>(this); env_font != nullptr && env_font->valid()) {
        return *env_font;
      }
      return Font{12.0f};
    }

    float value_{0.0f};
    bool indeterminate_{false};
    float indeterminate_phase_{0.0f};
    bool show_percentage_{false};
    std::string_view label_{};
    uint8_t segment_count_{0};
    float corner_radius_{radii::kPill};
    bool has_explicit_theme_{false};

    mutable LazyPtr<Font> font_override_{};
    mutable TextCacheHandle label_cache_{};
    mutable TextCacheHandle pct_cache_{};
    std::array<char, 32> pct_buf_{};
    std::size_t pct_len_{0};
    bool pct_dirty_{true};

    REFLET_ANNOTATE(ThemeBinding{"track_inactive"}) Color track_color_ { palette::kTrackInactive };
    REFLET_ANNOTATE(ThemeBinding{"accent"}) Color fill_color_ { palette::kAccentPrimary };
    REFLET_ANNOTATE(ThemeBinding{"text_primary"}) Color text_color_ { palette::kTextPrimary };
  };

}  // namespace reflet
