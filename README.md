# reflet-standard

Default styled UI widget kit for [Reflet](https://github.com/reflet-cpp/reflet), built purely on top of `Reflet::Kit::Foundation`, `Reflet::Ui`, `Reflet::Graphics`, and `Reflet::Platform`.

## Layout

- `reflet_kits/standard/controls/` — `Button`, `Toggle`, `Dropdown`, `TabBar`, `ProgressBar`, `Divider`, `Slider`, `RangeSlider`, `NumericInput`, `ColorPicker`, `SelectableTile`.
- `reflet_kits/standard/containers/` — `Card`, `Splitter`, `ContextMenu`, `Tooltip`, `ToastNotification`, `TrayMenu`.
- `reflet_kits/standard/views/` — `Table`, `TreeView`, `VirtualListView`.
- `reflet_kits/standard/charts/` — header-only `GraphLine`, `HeatMap`.

## Usage

Place as a sibling checkout (`../reflet-standard`), submodule (`reflet_kits/standard/`), or pass `-DREFLET_KIT_STANDARD_DIR=/path/to/reflet-standard`.
Link `Reflet::Kit::Standard`.
