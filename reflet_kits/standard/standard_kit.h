#pragma once

/// @file standard_kit.h
/// @brief Design-system kit descriptor exposing Reflet's built-in standard controls and theme info.

#include <reflet_base/base/kit.h>
#include <reflet_graphics/color/theme.h>
#include <reflet_kits/standard/charts_kit.h>

#if !defined(REFLET_HAS_WIDGET_BUTTON) || REFLET_HAS_WIDGET_BUTTON
#include <reflet_kits/standard/controls/button.h>
#endif
#if !defined(REFLET_HAS_WIDGET_TOGGLE) || REFLET_HAS_WIDGET_TOGGLE
#include <reflet_kits/standard/controls/toggle.h>
#endif
#if !defined(REFLET_HAS_WIDGET_SLIDER) || REFLET_HAS_WIDGET_SLIDER
#include <reflet_kits/standard/controls/slider.h>
#endif
#if !defined(REFLET_HAS_WIDGET_CARD) || REFLET_HAS_WIDGET_CARD
#include <reflet_kits/standard/containers/card.h>
#endif
#if !defined(REFLET_HAS_WIDGET_TEXT_EDITOR) || REFLET_HAS_WIDGET_TEXT_EDITOR
#include <reflet_kits/foundation/text/text_editor.h>
#endif
#if !defined(REFLET_HAS_WIDGET_LIVE_TEXT) || REFLET_HAS_WIDGET_LIVE_TEXT
#include <reflet_kits/foundation/text/live_text.h>
#endif
#if !defined(REFLET_HAS_WIDGET_PROGRESS_BAR) || REFLET_HAS_WIDGET_PROGRESS_BAR
#include <reflet_kits/standard/controls/progress_bar.h>
#endif
#if !defined(REFLET_HAS_WIDGET_TAB_BAR) || REFLET_HAS_WIDGET_TAB_BAR
#include <reflet_kits/standard/controls/tab_bar.h>
#endif
#if !defined(REFLET_HAS_WIDGET_DROPDOWN) || REFLET_HAS_WIDGET_DROPDOWN
#include <reflet_kits/standard/controls/dropdown.h>
#endif
#if !defined(REFLET_HAS_WIDGET_ALPHA_CROSSFADE) || REFLET_HAS_WIDGET_ALPHA_CROSSFADE
#include <reflet_kits/standard/transitions/alpha_crossfade.h>
#endif
#if !defined(REFLET_HAS_WIDGET_ALPHA_FADE_OVERLAY) || REFLET_HAS_WIDGET_ALPHA_FADE_OVERLAY
#include <reflet_kits/standard/transitions/alpha_fade_overlay.h>
#endif
#if !defined(REFLET_HAS_WIDGET_ANIMATED_OPACITY) || REFLET_HAS_WIDGET_ANIMATED_OPACITY
#include <reflet_kits/standard/transitions/animated_opacity.h>
#endif
#if !defined(REFLET_HAS_WIDGET_FADING_EDGE) || REFLET_HAS_WIDGET_FADING_EDGE
#include <reflet_kits/standard/transitions/fading_edge.h>
#endif

namespace reflet::kit {

  /// @brief Built-in design-system kit exposing standard Reflet widgets and system theme defaults.
  struct StandardKit {
#if !defined(REFLET_HAS_WIDGET_BUTTON) || REFLET_HAS_WIDGET_BUTTON
    using Button = reflet::Button;
#endif
#if !defined(REFLET_HAS_WIDGET_TOGGLE) || REFLET_HAS_WIDGET_TOGGLE
    using Toggle = reflet::Toggle;
#endif
#if !defined(REFLET_HAS_WIDGET_SLIDER) || REFLET_HAS_WIDGET_SLIDER
    using Slider = reflet::Slider;
#endif
#if !defined(REFLET_HAS_WIDGET_CARD) || REFLET_HAS_WIDGET_CARD
    using Card = reflet::Card;
#endif
#if !defined(REFLET_HAS_WIDGET_TEXT_EDITOR) || REFLET_HAS_WIDGET_TEXT_EDITOR
    using TextInput = reflet::TextEditor;
#endif
#if !defined(REFLET_HAS_WIDGET_LIVE_TEXT) || REFLET_HAS_WIDGET_LIVE_TEXT
    using LiveText = reflet::LiveText;
#endif
#if !defined(REFLET_HAS_WIDGET_PROGRESS_BAR) || REFLET_HAS_WIDGET_PROGRESS_BAR
    using Progress = reflet::ProgressBar;
#endif
#if !defined(REFLET_HAS_WIDGET_TAB_BAR) || REFLET_HAS_WIDGET_TAB_BAR
    using TabBar = reflet::TabBar;
#endif
#if !defined(REFLET_HAS_WIDGET_DROPDOWN) || REFLET_HAS_WIDGET_DROPDOWN
    using Dropdown = reflet::Dropdown;
#endif
#if !defined(REFLET_HAS_WIDGET_ALPHA_CROSSFADE) || REFLET_HAS_WIDGET_ALPHA_CROSSFADE
    using AlphaCrossfade = reflet::AlphaCrossfade;
#endif
#if !defined(REFLET_HAS_WIDGET_ALPHA_FADE_OVERLAY) || REFLET_HAS_WIDGET_ALPHA_FADE_OVERLAY
    using AlphaFadeOverlay = reflet::AlphaFadeOverlay;
#endif
#if !defined(REFLET_HAS_WIDGET_ANIMATED_OPACITY) || REFLET_HAS_WIDGET_ANIMATED_OPACITY
    using AnimatedOpacity = reflet::AnimatedOpacity;
#endif
#if !defined(REFLET_HAS_WIDGET_FADING_EDGE) || REFLET_HAS_WIDGET_FADING_EDGE
    using FadingEdge = reflet::FadingEdge;
#endif
    using Theme = reflet::WindowTheme;

    [[nodiscard]] static consteval KitInfo info() noexcept {
      return KitInfo{
          .name = "reflet.kit.standard",
          .version = {1, 0, 0},
          .domain = "design-system",
      };
    }

    [[nodiscard]] static constexpr Theme defaultTheme() noexcept {
      return Theme{};
    }
  };

  static_assert(reflet::RefletKit<StandardKit>);

}  // namespace reflet::kit
