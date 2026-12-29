# reflet-standard

Default styled UI widget kit for [Reflet](https://github.com/reflet-cpp/reflet), built on top of `Reflet::Kit::Foundation`, `Reflet::Ui`, `Reflet::Graphics`, and `Reflet::Platform`.

## Layout

- `reflet_kits/standard/controls/` — `Button`, `Toggle`, `Dropdown`, `TabBar`, `ProgressBar`, `Divider`, `Slider`, `RangeSlider`, `NumericInput`, `ColorPicker`, `SelectableTile`.
- `reflet_kits/standard/containers/` — `Card`, `Splitter`, `ContextMenu`, `Tooltip`, `ToastNotification`, `TrayMenu`.
- `reflet_kits/standard/views/` — `Table`, `TreeView`, `VirtualListView`.
- `reflet_kits/standard/charts/` — header-only `GraphLine`, `HeatMap`.
- `reflet_kits/standard/transitions/` — `AlphaCrossfade`, `AlphaFadeOverlay`, `AnimatedOpacity`, `FadingEdge`.

## Quick start

Place as a sibling checkout (`../reflet-standard`), submodule (`reflet_kits/standard/`), or pass `-DREFLET_KIT_STANDARD_DIR=/path/to/reflet-standard`, then link `Reflet::Kit::Standard`.

For standalone builds against an installed Reflet prefix:

```bash
cmake -S . -B build -DCMAKE_PREFIX_PATH=/path/to/reflet-install
cmake --build build
```

When `REFLET_ENABLE_TEXT=OFF` and `REFLET_WIDGETS` stays at `ALL`, widget selection degrades to `NONE` so the target remains header-only.

## Integration hooks

- Configure summary: self-registers `REFLET_WIDGETS` via `reflet_kit_register_summary_option`.
- Tests: self-registers `reflet_kit_standard_tests` (`RefletKitStandardTests`), conditional interaction tests (`test_cursor_resize_focus_keybind.cpp`, `test_headless_hooks.cpp`), and cross-kit `reflet_kit_composition_tests` (`RefletKitCompositionTests`) via `reflet_kit_register_tests`.
- Benchmarks: self-registers `benchmarks/bench_standard_pipeline.cpp` on the `pipeline` runner via `reflet_kit_register_benchmarks`.

## License

PolyForm Small Business License 1.0.0. See [LICENSE](LICENSE).
