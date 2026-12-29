if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
  cmake_minimum_required(VERSION 3.22)
  project(RefletKitStandard LANGUAGES CXX)
  include(GNUInstallDirs)
  find_package(Reflet CONFIG REQUIRED)
endif()

set(REFLET_WIDGETS "ALL" CACHE STRING
  "Standard kit widget components to build: ALL, NONE, or a semicolon-separated list")

set(_reflet_widget_components
  graph_line heat_map card splitter context_menu tooltip toast_notification tray_menu
  button divider dropdown progress_bar tab_bar toggle
  table tree_view virtual_list_view color_picker numeric_input range_slider slider
  selectable_tile alpha_crossfade alpha_fade_overlay animated_opacity fading_edge
)

# GraphLine and HeatMap are header-only templates instantiated by their callers.
set(_reflet_widget_sources_card reflet_kits/standard/containers/card.cpp)
set(_reflet_widget_sources_splitter reflet_kits/standard/containers/splitter.cpp)
set(_reflet_widget_sources_context_menu reflet_kits/standard/containers/context_menu.cpp)
set(_reflet_widget_sources_tooltip reflet_kits/standard/containers/tooltip.cpp)
set(_reflet_widget_sources_toast_notification reflet_kits/standard/containers/toast_notification.cpp)
set(_reflet_widget_sources_tray_menu reflet_kits/standard/containers/tray_menu.cpp)
set(_reflet_widget_sources_button reflet_kits/standard/controls/button.cpp)
set(_reflet_widget_sources_divider reflet_kits/standard/controls/divider.cpp)
set(_reflet_widget_sources_dropdown reflet_kits/standard/controls/dropdown.cpp)
set(_reflet_widget_sources_progress_bar reflet_kits/standard/controls/progress_bar.cpp)
set(_reflet_widget_sources_tab_bar reflet_kits/standard/controls/tab_bar.cpp)
set(_reflet_widget_sources_toggle reflet_kits/standard/controls/toggle.cpp)
set(_reflet_widget_sources_table reflet_kits/standard/views/table.cpp)
set(_reflet_widget_sources_tree_view reflet_kits/standard/views/tree_view.cpp)
set(_reflet_widget_sources_virtual_list_view reflet_kits/standard/views/virtual_list_view.cpp)
set(_reflet_widget_sources_color_picker
  reflet_kits/standard/controls/color_picker.cpp
  reflet_kits/standard/controls/internal/color_picker_draw.cpp
  reflet_kits/standard/controls/internal/color_picker_layout.cpp
)
set(_reflet_widget_sources_numeric_input reflet_kits/standard/controls/numeric_input.cpp)
set(_reflet_widget_sources_range_slider reflet_kits/standard/controls/range_slider.cpp)
set(_reflet_widget_sources_slider reflet_kits/standard/controls/slider.cpp)
set(_reflet_widget_sources_selectable_tile reflet_kits/standard/controls/selectable_tile.cpp)
set(_reflet_widget_sources_alpha_crossfade reflet_kits/standard/transitions/alpha_crossfade.cpp)
set(_reflet_widget_sources_alpha_fade_overlay reflet_kits/standard/transitions/alpha_fade_overlay.cpp)
set(_reflet_widget_sources_animated_opacity reflet_kits/standard/transitions/animated_opacity.cpp)
set(_reflet_widget_sources_fading_edge reflet_kits/standard/transitions/fading_edge.cpp)

if(REFLET_WIDGETS STREQUAL "ALL")
  if(DEFINED REFLET_ENABLE_TEXT AND NOT REFLET_ENABLE_TEXT)
    set(_reflet_selected_widgets)
    set(_reflet_effective_widgets "NONE")
  else()
    set(_reflet_selected_widgets ${_reflet_widget_components})
    set(_reflet_effective_widgets "${REFLET_WIDGETS}")
  endif()
elseif(REFLET_WIDGETS STREQUAL "NONE" OR REFLET_WIDGETS STREQUAL "")
  set(_reflet_selected_widgets)
  set(_reflet_effective_widgets "NONE")
else()
  string(REPLACE "," ";" _reflet_selected_widgets "${REFLET_WIDGETS}")
  foreach(_widget IN LISTS _reflet_selected_widgets)
    if(NOT _widget IN_LIST _reflet_widget_components)
      message(FATAL_ERROR "RefletKitStandard: Unknown widget '${_widget}'. Valid components: ${_reflet_widget_components}")
    endif()
  endforeach()
  set(_reflet_effective_widgets "${REFLET_WIDGETS}")
endif()

if("color_picker" IN_LIST _reflet_selected_widgets)
  list(APPEND _reflet_selected_widgets dropdown)
endif()
if(ANDROID OR IOS)
  list(REMOVE_ITEM _reflet_selected_widgets context_menu tooltip toast_notification tray_menu)
endif()
list(REMOVE_DUPLICATES _reflet_selected_widgets)

set(_reflet_standard_sources)
set(_reflet_widget_definitions)
foreach(_widget IN LISTS _reflet_widget_components)
  string(TOUPPER "${_widget}" _widget_upper)
  if(_widget IN_LIST _reflet_selected_widgets)
    list(APPEND _reflet_standard_sources ${_reflet_widget_sources_${_widget}})
    list(APPEND _reflet_widget_definitions "REFLET_HAS_WIDGET_${_widget_upper}=1")
  else()
    list(APPEND _reflet_widget_definitions "REFLET_HAS_WIDGET_${_widget_upper}=0")
  endif()
endforeach()
list(REMOVE_DUPLICATES _reflet_standard_sources)
set(_reflet_missing_widgets ${_reflet_widget_components})
list(REMOVE_ITEM _reflet_missing_widgets ${_reflet_selected_widgets})

set(_reflet_standard_headers
  reflet_kits/standard/standard_kit.h
  reflet_kits/standard/charts_kit.h
  reflet_kits/standard/charts/graph_line.h
  reflet_kits/standard/charts/heat_map.h
  reflet_kits/standard/containers/card.h
  reflet_kits/standard/containers/splitter.h
  reflet_kits/standard/containers/context_menu.h
  reflet_kits/standard/containers/tooltip.h
  reflet_kits/standard/containers/toast_notification.h
  reflet_kits/standard/containers/tray_menu.h
  reflet_kits/standard/containers/internal/popup_menu_helpers.h
  reflet_kits/standard/controls/button.h
  reflet_kits/standard/controls/divider.h
  reflet_kits/standard/controls/dropdown.h
  reflet_kits/standard/controls/progress_bar.h
  reflet_kits/standard/controls/tab_bar.h
  reflet_kits/standard/controls/toggle.h
  reflet_kits/standard/controls/color_picker.h
  reflet_kits/standard/controls/internal/color_picker_internal.h
  reflet_kits/standard/controls/numeric_input.h
  reflet_kits/standard/controls/range_slider.h
  reflet_kits/standard/controls/slider.h
  reflet_kits/standard/controls/selectable_tile.h
  reflet_kits/standard/views/internal/virtual_data_helpers.h
  reflet_kits/standard/views/table.h
  reflet_kits/standard/views/tree_view.h
  reflet_kits/standard/views/virtual_list_view.h
  reflet_kits/standard/transitions/alpha_crossfade.h
  reflet_kits/standard/transitions/alpha_fade_overlay.h
  reflet_kits/standard/transitions/animated_opacity.h
  reflet_kits/standard/transitions/fading_edge.h
)

set(_reflet_standard_deps
  Reflet::Kit::Foundation
  Reflet::Ui
  Reflet::Graphics
)
if(TARGET Reflet::Platform)
  list(APPEND _reflet_standard_deps Reflet::Platform)
endif()

if(_reflet_standard_sources)
  reflet_add_kit(RefletKitStandard
    ALIAS Reflet::Kit::Standard
    INCLUDE_DIRS "${CMAKE_CURRENT_SOURCE_DIR}"
    SOURCES ${_reflet_standard_sources}
    HEADERS ${_reflet_standard_headers}
    DEPENDS ${_reflet_standard_deps}
  )
  target_compile_definitions(RefletKitStandard PUBLIC ${_reflet_widget_definitions})
else()
  reflet_add_kit(RefletKitStandard
    INTERFACE
    ALIAS Reflet::Kit::Standard
    INCLUDE_DIRS "${CMAKE_CURRENT_SOURCE_DIR}"
    HEADERS ${_reflet_standard_headers}
    DEPENDS ${_reflet_standard_deps}
  )
  target_compile_definitions(RefletKitStandard INTERFACE ${_reflet_widget_definitions})
endif()

if(_reflet_missing_widgets)
  set_property(TARGET RefletKitStandard PROPERTY REFLET_WIDGETS_COMPLETE FALSE)
else()
  set_property(TARGET RefletKitStandard PROPERTY REFLET_WIDGETS_COMPLETE TRUE)
endif()

if(COMMAND reflet_kit_register_summary_option)
  reflet_kit_register_summary_option(RefletKitStandard REFLET_WIDGETS "${_reflet_effective_widgets}")
endif()

if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
  install(DIRECTORY reflet_kits
    DESTINATION "${CMAKE_INSTALL_INCLUDEDIR}"
    FILES_MATCHING PATTERN "*.h"
  )
endif()

if(COMMAND reflet_kit_register_tests)
  set(_reflet_standard_test_sources
    tests/test_widget_charts.cpp
    tests/test_widget_button_slider.cpp
    tests/test_widget_desktop_controls.cpp
    tests/test_widget_data_views.cpp
    tests/test_widget_card_color_picker.cpp
    tests/test_alpha_transitions.cpp
    tests/test_frame_visual_ext.cpp
    tests/test_widget_selection.cpp
  )
  if(NOT ANDROID AND NOT IOS AND EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_shell_widgets.cpp")
    list(APPEND _reflet_standard_test_sources tests/test_shell_widgets.cpp)
  endif()
  reflet_kit_register_tests(RefletKitStandard
    TARGET_NAME reflet_kit_standard_tests
    CTEST_NAME RefletKitStandardTests
    SOURCES ${_reflet_standard_test_sources}
    DEPENDS Reflet::Kit::Foundation RefletAttached
  )
  reflet_kit_register_tests(RefletKitStandard
    APPEND_TO reflet_kit_standard_tests
    REQUIRES_TARGETS Reflet::Kit::Interaction
    SOURCES
      tests/test_cursor_resize_focus_keybind.cpp
      tests/test_headless_hooks.cpp
    DEPENDS Reflet::Kit::Interaction
  )
  reflet_kit_register_tests(RefletKitStandard
    TARGET_NAME reflet_kit_composition_tests
    CTEST_NAME RefletKitCompositionTests
    REQUIRES_TARGETS Reflet::Kit::Vfx Reflet::Kit::Interaction Reflet::Kit::Diagnostics
    SOURCES
      tests/test_kit_concepts_and_composition.cpp
      tests/test_kit_hooks.cpp
      tests/test_kit_widgets_and_shaders.cpp
    DEPENDS
      Reflet::Kit::Foundation
      Reflet::Kit::Vfx
      Reflet::Kit::Interaction
      Reflet::Kit::Diagnostics
      $<TARGET_NAME_IF_EXISTS:Reflet::Kit::Material>
      $<TARGET_NAME_IF_EXISTS:Reflet::Kit::Cupertino>
    INCLUDE_DIRS tests
    COMPILE_DEFINITIONS
      REFLET_HAS_KIT_STANDARD=1
      REFLET_HAS_KIT_MATERIAL=$<IF:$<TARGET_EXISTS:Reflet::Kit::Material>,1,0>
      REFLET_HAS_KIT_CUPERTINO=$<IF:$<TARGET_EXISTS:Reflet::Kit::Cupertino>,1,0>
  )
endif()

if(COMMAND reflet_kit_register_benchmarks)
  reflet_kit_register_benchmarks(RefletKitStandard
    NAME widgets
    RUNNER pipeline
    SOURCES benchmarks/bench_standard_pipeline.cpp
    DEPENDS Reflet::Kit::Foundation
  )
endif()
