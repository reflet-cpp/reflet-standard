#pragma once

/// @file charts_kit.h
/// @brief Umbrella header and kit descriptor for Reflet's charting and visualization widgets.

#include <reflet_base/base/kit.h>

#if !defined(REFLET_HAS_WIDGET_GRAPH_LINE) || REFLET_HAS_WIDGET_GRAPH_LINE
#include <reflet_kits/standard/charts/graph_line.h>
#endif
#if !defined(REFLET_HAS_WIDGET_HEAT_MAP) || REFLET_HAS_WIDGET_HEAT_MAP
#include <reflet_kits/standard/charts/heat_map.h>
#endif

namespace reflet::kit {

  /// @brief Kit marker for Reflet's line graph and heat map visualization widgets.
  struct ChartsKit {
    [[nodiscard]] static consteval KitInfo info() noexcept {
      return KitInfo{
          .name = "reflet.kit.charts",
          .version = {1, 0, 0},
          .domain = "charts",
      };
    }
  };

  static_assert(reflet::RefletKit<ChartsKit>);

}  // namespace reflet::kit
