#pragma once

/// @file divider.h
/// @brief Zero-allocation horizontal section divider with optional centered label.
/// @ingroup reflet_widgets_controls

#include <reflet_base/memory/lazy_slot.h>
#include <reflet_graphics/color/color.h>
#include <reflet_graphics/color/theme.h>
#include <reflet_graphics/typography/font/font.h>
#include <reflet_graphics/typography/text.h>
#include <reflet_ui/frame/frame.h>

#include <string_view>

namespace reflet {

  /// @brief Zero-allocation section divider with optional centered label.
  /// @ingroup reflet_widgets_controls
  class Divider final : public Frame {
   public:
    /// @brief Constructs a Divider with an optional centered label view.
    explicit Divider(std::string_view label = {}) noexcept : label_(label) {
    }

    /// @brief Returns the compile-time static memory budget contribution.
    [[nodiscard]] static consteval BudgetContribution memoryContribution() noexcept {
      return BudgetContribution{};
    }

    /// @brief Returns the widget type name for diagnostics.
    REFLET_DEBUG_TYPE_NAME("Divider")

    /// @brief Sets the optional centered label text (non-owning view).
    Divider& setLabel(std::string_view label) noexcept {
      if (label_ != label) {
        label_ = label;
        label_width_dirty_ = true;
        redraw();
      }
      return *this;
    }

    /// @brief Sets the font used for the optional divider label.
    Divider& setFont(const Font& font) noexcept {
      if (font_override_) {
        *font_override_ = font;
      } else {
        static_cast<void>(font_override_.ensure(font));
      }
      label_width_dirty_ = true;
      redraw();
      return *this;
    }

    /// @brief Sets the divider line and label text colors.
    Divider& setColors(Color line_color, Color text_color = palette::kTextMuted) noexcept {
      line_color_ = line_color;
      text_color_ = text_color;
      redraw();
      return *this;
    }

    /// @brief Applies annotated Theme colors to the divider.
    Divider& setTheme(const Theme& theme) noexcept {
      if (applyThemeToAnnotatedFields(*this, theme) > 0u) {
        redraw();
      }
      return *this;
    }

    /// @brief Sets the horizontal line stroke thickness in pixels.
    Divider& setThickness(float px) noexcept {
      thickness_ = std::max(0.5f, px);
      redraw();
      return *this;
    }

    /// @brief Sets the horizontal gap between the label and divider lines.
    Divider& setTextGap(float gap) noexcept {
      text_gap_ = std::max(0.0f, gap);
      redraw();
      return *this;
    }

    /// @brief Returns the default preferred dimensions for layout sizing.
    [[nodiscard]] Point preferredSize() const noexcept override {
      return Point(200.0f, 20.0f);
    }
    /// @brief Renders the divider line segments and optional centered label.
    void draw(Canvas& canvas) override;

   private:
    std::string_view label_{};
    mutable LazyPtr<Font> font_override_{};
    mutable TextCacheHandle label_cache_{};
    mutable float label_width_{0.0f};
    mutable float cached_font_size_{0.0f};
    mutable const FontAtlas* cached_font_atlas_{nullptr};
    mutable bool label_width_dirty_{true};
    REFLET_ANNOTATE(ThemeBinding{"border_subtle"}) Color line_color_ { palette::kBorderSubtle };
    REFLET_ANNOTATE(ThemeBinding{"text_muted"}) Color text_color_ { palette::kTextMuted };
    float thickness_{1.0f};
    float text_gap_{spacing::kMd};
  };

}  // namespace reflet
