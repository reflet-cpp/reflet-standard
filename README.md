# reflet-standard

[![CI](https://github.com/reflet-cpp/reflet-standard/actions/workflows/ci.yml/badge.svg)](https://github.com/reflet-cpp/reflet-standard/actions/workflows/ci.yml)
[![OpenSSF Scorecard](https://api.scorecard.dev/projects/github.com/reflet-cpp/reflet-standard/badge)](https://scorecard.dev/viewer/?uri=github.com/reflet-cpp/reflet-standard)
[![C++20/23/26](https://img.shields.io/badge/C%2B%2B-20%2F23%2F26-blue.svg)](https://en.cppreference.com/w/cpp/23)
[![Platforms](https://img.shields.io/badge/Platforms-Linux%20%7C%20Windows%20%7C%20macOS%20%7C%20Android%20%7C%20Web-lightgrey.svg)](#connect-with-cmake)
[![License](https://img.shields.io/badge/License-PolyForm_Small_Business_1.0.0-blue.svg)](LICENSE)

Cross-platform standard UI widget kit for [Reflet](https://github.com/reflet-cpp/reflet), built on top of `Reflet::Kit::Foundation`, `Reflet::Ui`, `Reflet::Graphics`, and `Reflet::Platform`.

## Layout

- `reflet_kits/standard/controls/` — `Button`, `Toggle`, `Dropdown`, `TabBar`, `ProgressBar`, `Divider`, `Slider`, `RangeSlider`, `NumericInput`, `ColorPicker`, `SelectableTile`.
- `reflet_kits/standard/containers/` — `Card`, `Splitter`, `ContextMenu`, `Tooltip`, `ToastNotification`, `TrayMenu`.
- `reflet_kits/standard/views/` — `Table`, `TreeView`, `VirtualListView`.
- `reflet_kits/standard/charts/` — header-only `GraphLine`, `HeatMap`.
- `reflet_kits/standard/transitions/` — `AlphaCrossfade`, `AlphaFadeOverlay`, `AnimatedOpacity`, `FadingEdge`.

## Connect with `reflet` CLI

Run inside a project directory with `reflet.toml`:

```bash
reflet kit add standard                    # sibling ../reflet-standard
reflet kit add standard --source github    # fetch from GitHub via CMake
reflet kit add standard --source submodule # vendor into kits/standard
```

This updates `reflet.toml` and regenerates `reflet.config.cmake` and `reflet.kits.cmake`:

```toml
[kits]
source = "github"
enabled = ["standard"]
```

Link the target in `CMakeLists.txt`:

```cmake
target_link_libraries(my_app PRIVATE Reflet::Kit::Standard)
```

See [kits-and-registry.md](https://github.com/reflet-cpp/reflet-buildtools/blob/main/docs/kits-and-registry.md) for registry sync and custom kit options.

## Connect with CMake

Enable the kit via `reflet_configure(KITS STANDARD)` or `-DREFLET_KITS=STANDARD`. Reflet resolves it from `-DREFLET_KIT_STANDARD_DIR=/path/to/reflet-standard`, submodule `reflet_kits/standard/`, sibling `../reflet-standard`, `CMAKE_PREFIX_PATH`, or GitHub when `REFLET_OFFLINE=OFF`:

```cmake
reflet_configure(KITS STANDARD)
target_link_libraries(my_app PRIVATE Reflet::Kit::Standard)
```

Standalone build against an installed Reflet prefix:

```bash
cmake -S . -B build -DCMAKE_PREFIX_PATH=/path/to/reflet-install
cmake --build build
```

When `REFLET_ENABLE_TEXT=OFF` and `REFLET_WIDGETS` stays at `ALL`, widget selection degrades to `NONE` so the target remains header-only.

## Minimal usage

```cpp
#include <reflet_kits/standard/standard_kit.h>
```

## Integration hooks

- Configure summary: self-registers `REFLET_WIDGETS` via `reflet_kit_register_summary_option`.
- Tests: self-registers `reflet_kit_standard_tests` (`RefletKitStandardTests`), conditional interaction tests, and cross-kit `reflet_kit_composition_tests` via `reflet_kit_register_tests`.
- Benchmarks: self-registers `benchmarks/bench_standard_pipeline.cpp` on the `pipeline` runner via `reflet_kit_register_benchmarks`.

## License

PolyForm Small Business License 1.0.0. See [LICENSE](LICENSE).
