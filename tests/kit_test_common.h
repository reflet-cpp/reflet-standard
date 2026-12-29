#pragma once

#include <reflet_tests/internal/test_framework.h>

#include <gtest/gtest.h>

#include <bgfx/bgfx.h>

#ifndef REFLET_HAS_KIT_MATERIAL
#define REFLET_HAS_KIT_MATERIAL 1
#endif
#ifndef REFLET_HAS_KIT_CUPERTINO
#define REFLET_HAS_KIT_CUPERTINO 1
#endif

#if REFLET_HAS_KIT_CUPERTINO
#include <cupertino_kit_shaders.h>
#endif
#include <interaction_kit_shaders.h>
#if REFLET_HAS_KIT_MATERIAL
#include <material_kit_shaders.h>
#endif
#include <vfx_kit_shaders.h>

#include <reflet_base/base/engine_events.h>
#include <reflet_base/base/kit.h>
#include <reflet_graphics/canvas/canvas.h>
#include <reflet_graphics/color/theme.h>
#include <reflet_graphics/rendering/base/graphics_events.h>
#include <reflet_graphics/rendering/batching/retained_batch.h>
#if REFLET_HAS_KIT_CUPERTINO
#include <reflet_kits/cupertino/cupertino_kit.h>
#endif
#include <reflet_kits/diagnostics/diagnostics_kit.h>
#include <reflet_kits/foundation/foundation_kit.h>
#include <reflet_kits/interaction/interaction_kit.h>
#if REFLET_HAS_KIT_MATERIAL
#include <reflet_kits/material/material_kit.h>
#endif
#include <reflet_kits/standard/standard_kit.h>
#include <reflet_kits/vfx/vfx_kit.h>
#include <reflet_ui/feature_flags.h>
#include <reflet_ui/frame/frame.h>
#include <reflet_ui/frame/ui_events.h>
#include <reflet_ui/input/event_router.h>
#include <reflet_ui/input/events.h>
#include <reflet_ui/kit/design_system.h>

#include <array>
#include <concepts>
#include <cstdint>
#include <memory>
#include <string_view>

namespace reflet::test {

  struct EmptyKit {};

  [[nodiscard]] inline reflet::MouseEvent makeMouseEvent(reflet::MouseEventType type, reflet::Point pos) noexcept {
    reflet::MouseEvent ev{};
    ev.type = type;
    ev.position = pos;
    return ev;
  }

}  // namespace reflet::test
