#pragma once

/// @file table.h
/// @brief Virtualized multi-column data table widget with sticky sortable header, resizable columns, and 2D scrollbars.
/// @ingroup reflet_widgets_data

#include <reflet_base/base/callback.h>
#include <reflet_base/memory/lazy_slot.h>
#include <reflet_graphics/canvas/canvas.h>
#include <reflet_graphics/color/color.h>
#include <reflet_graphics/color/theme.h>
#include <reflet_graphics/typography/font/font.h>
#include <reflet_graphics/typography/text.h>
#include <reflet_graphics/vector/shapes.h>
#include <reflet_kits/foundation/scrolling/scroll_bar.h>
#include <reflet_ui/frame/frame.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string_view>
#include <utility>
#include <vector>

namespace reflet {

  /// @brief Column configuration descriptor for Table.
  /// @ingroup reflet_widgets_data
  struct TableColumn {
    std::string_view title{};          ///< Header display title (non-owning view)
    float width{120.0f};               ///< Current column width in pixels
    float min_width{40.0f};            ///< Minimum column width enforced during resizing
    Alignment align{Alignment::Left};  ///< Horizontal text alignment for header and cells
    bool sortable{true};               ///< Whether clicking the header cycles sort order
    bool resizable{true};              ///< Whether dragging the right edge resizes the column
  };

  /// @brief Sort direction state for Table header columns.
  /// @ingroup reflet_widgets_data
  enum class TableSortDirection : uint8_t {
    None = 0,   ///< Unsorted column state
    Ascending,  ///< Ascending sort order
    Descending  ///< Descending sort order
  };

  /// @brief Virtualized multi-column data table with sticky sortable header,
  /// interactive column separator drag resize, 2D scrollbars, inline 16-column
  /// fast path + dynamic overflow, and zero-alloc draw().
  /// @ingroup reflet_widgets_data
  class Table final : public Frame {
   public:
    /// @brief Number of columns stored inline before overflowing to heap storage.
    static constexpr std::size_t kInlineColumns = 16;
    /// @brief Number of preallocated body cell text-cache slots.
    static constexpr std::size_t kInlineBodyCacheSlots = 256;

    /// @brief Custom callback to draw a cell background and contents.
    using CellDrawCallback = Callback<
        void(Canvas& canvas, std::size_t row, std::size_t col, const Bounds& cell_bounds, bool selected, bool hovered)>;
    /// @brief Callback returning the display text for `(row, col)`.
    using CellTextCallback = Callback<std::string_view(std::size_t row, std::size_t col)>;
    /// @brief Callback invoked when a sortable column header is clicked.
    using SortCallback = Callback<void(std::size_t col, TableSortDirection direction)>;
    /// @brief Callback invoked when a row is selected by user interaction.
    using SelectionCallback = Callback<void(std::size_t row)>;

    /// @brief Constructs an empty Table with integrated vertical and horizontal scrollbars.
    Table() noexcept;

    /// @brief Returns the compile-time static memory budget contribution.
    [[nodiscard]] static consteval BudgetContribution memoryContribution() noexcept {
      return StaticText::memoryContribution();
    }

    /// @brief Returns the widget type name for diagnostics.
    REFLET_DEBUG_TYPE_NAME("Table")

    /// @brief Appends a column definition to the table.
    Table& addColumn(const TableColumn& col) noexcept;
    /// @brief Removes all columns and resets horizontal scroll/sort state.
    Table& clearColumns() noexcept;
    /// @brief Returns the number of configured columns.
    [[nodiscard]] std::size_t columnCount() const noexcept {
      return column_count_;
    }
    /// @brief Returns the TableColumn descriptor at `index`.
    [[nodiscard]] const TableColumn& column(std::size_t index) const noexcept;
    /// @brief Sets the pixel width of column `index`, clamped to its minimum width.
    Table& setColumnWidth(std::size_t index, float width) noexcept;

    /// @brief Sets the total number of virtualized data rows.
    Table& setRowCount(std::size_t count) noexcept;
    /// @brief Returns the total number of virtualized data rows.
    [[nodiscard]] std::size_t rowCount() const noexcept {
      return row_count_;
    }

    /// @brief Sets the uniform height of each body row in pixels.
    Table& setRowHeight(float h) noexcept;
    /// @brief Returns the current body row height in pixels.
    [[nodiscard]] float rowHeight() const noexcept {
      return row_height_;
    }

    /// @brief Sets the sticky header bar height in pixels.
    Table& setHeaderHeight(float h) noexcept;
    /// @brief Returns the current header height in pixels.
    [[nodiscard]] float headerHeight() const noexcept {
      return header_height_;
    }

    /// @brief Enables or disables alternating zebra-stripe row backgrounds.
    Table& setAlternatingRows(bool enabled) noexcept {
      if (alternating_rows_ != enabled) {
        alternating_rows_ = enabled;
        redraw();
      }
      return *this;
    }
    /// @brief Returns true if alternating row backgrounds are enabled.
    [[nodiscard]] bool alternatingRows() const noexcept {
      return alternating_rows_;
    }

    /// @brief Sets the selected row index (`std::nullopt` clears selection).
    Table& setSelectedRow(std::optional<std::size_t> row) noexcept;
    /// @brief Returns the currently selected row index, if any.
    [[nodiscard]] std::optional<std::size_t> selectedRow() const noexcept {
      return selected_row_;
    }

    /// @brief Returns the currently hovered row index, if any.
    [[nodiscard]] std::optional<std::size_t> hoveredRow() const noexcept {
      return hovered_row_;
    }

    /// @brief Returns the currently sorted column index, if any.
    [[nodiscard]] std::optional<std::size_t> sortColumn() const noexcept {
      return sort_column_;
    }
    /// @brief Returns the active sort direction for `sortColumn()`.
    [[nodiscard]] TableSortDirection sortDirection() const noexcept {
      return sort_direction_;
    }
    /// @brief Sets the sorted column and sort direction indicator.
    Table& setSort(std::optional<std::size_t> col, TableSortDirection dir) noexcept;

    /// @brief Sets the horizontal scroll offset in pixels, clamped to valid range.
    Table& setScrollX(float x) noexcept;
    /// @brief Returns the current horizontal scroll offset in pixels.
    [[nodiscard]] float scrollX() const noexcept {
      return scroll_x_;
    }
    /// @brief Sets the vertical scroll offset in pixels, clamped to valid range.
    Table& setScrollY(float y) noexcept;
    /// @brief Returns the current vertical scroll offset in pixels.
    [[nodiscard]] float scrollY() const noexcept {
      return scroll_y_;
    }
    /// @brief Scrolls the viewport minimally so `row` is visible.
    Table& scrollToRow(std::size_t row) noexcept;
    /// @brief Returns the half-open `[first, last)` range of visible body rows.
    [[nodiscard]] std::pair<std::size_t, std::size_t> visibleRowRange() const noexcept;

    /// @brief Sets the font used for both header and body cell text.
    Table& setFont(const Font& font) noexcept {
      if (font_override_) {
        *font_override_ = font;
      } else {
        static_cast<void>(font_override_.ensure(font));
      }
      redraw();
      return *this;
    }

    /// @brief Applies system theme colors to the table surfaces, header, and rows.
    Table& setTheme(const WindowTheme& theme) noexcept;
    /// @brief Updates table colors when the host theme changes.
    void onThemeChanged(const WindowTheme& theme) noexcept override;

    /// @brief Registers a custom cell rendering callback.
    Table& setCellDrawCallback(CellDrawCallback cb) noexcept {
      cell_draw_cb_ = std::move(cb);
      redraw();
      return *this;
    }

    /// @brief Registers a text provider callback for default cell text rendering.
    Table& setCellTextCallback(CellTextCallback cb) noexcept {
      cell_text_cb_ = std::move(cb);
      redraw();
      return *this;
    }

    /// @brief Registers a callback invoked when a sortable column header is clicked.
    Table& setSortCallback(SortCallback cb) noexcept {
      sort_cb_ = std::move(cb);
      return *this;
    }

    /// @brief Registers a callback invoked when a row selection changes.
    Table& setOnSelect(SelectionCallback cb) noexcept {
      on_select_ = std::move(cb);
      return *this;
    }

    /// @brief Returns a mutable reference to the vertical ScrollBar.
    [[nodiscard]] ScrollBar& verticalScrollBar() noexcept {
      return v_scroll_bar_;
    }
    /// @brief Returns a const reference to the vertical ScrollBar.
    [[nodiscard]] const ScrollBar& verticalScrollBar() const noexcept {
      return v_scroll_bar_;
    }
    /// @brief Returns a mutable reference to the horizontal ScrollBar.
    [[nodiscard]] ScrollBar& horizontalScrollBar() noexcept {
      return h_scroll_bar_;
    }
    /// @brief Returns a const reference to the horizontal ScrollBar.
    [[nodiscard]] const ScrollBar& horizontalScrollBar() const noexcept {
      return h_scroll_bar_;
    }

    /// @brief Returns true when visible to allow keyboard row navigation.
    [[nodiscard]] bool isFocusable() const noexcept override {
      return isVisible();
    }
    /// @brief Returns horizontal resize cursor over column dividers or default cursor.
    [[nodiscard]] CursorStyle cursorAt(Point pt) const noexcept override;
    /// @brief Returns the preferred dimensions of the table widget.
    [[nodiscard]] Point preferredSize() const noexcept override;

    /// @brief Updates scrollbar bounds and scroll clamping after layout changes.
    void onLayout() noexcept override;
    /// @brief Advances scrollbar fade/inertial animations by `dt` seconds.
    bool onTick(float dt) noexcept override;
    /// @brief Renders the table background, visible rows, sticky header, and scrollbars.
    void draw(Canvas& canvas) override;
    /// @brief Handles column resizing, sorting, row selection, hover, and wheel scrolling.
    void onEvent(const MouseEvent& event) override;
    /// @brief Handles Up/Down/PageUp/PageDown/Home/End keyboard row navigation.
    void onEvent(const KeyEvent& event) override;

   private:
    static constexpr float kScrollBarThickness = 12.0f;
    static constexpr float kDefaultRowHeight = 30.0f;
    static constexpr float kDefaultHeaderHeight = 34.0f;
    static constexpr float kCellPadX = 10.0f;
    static constexpr float kResizeHandleHalfWidth = 4.0f;

    void onVScroll(float pos) noexcept;
    void onHScroll(float pos) noexcept;

    [[nodiscard]] TableColumn& columnMut(std::size_t index) noexcept;
    [[nodiscard]] const TableColumn& columnAt(std::size_t index) const noexcept;
    [[nodiscard]] TextCacheHandle& headerCacheAt(std::size_t index) const noexcept;
    void ensureBodyCacheCapacity(std::size_t visible_rows, std::size_t cols) const noexcept;
    [[nodiscard]] TextCacheHandle& bodyCacheAt(std::size_t row, std::size_t col) const noexcept;
    void invalidateBodyCaches() noexcept;

    [[nodiscard]] float totalColumnsWidth() const noexcept;
    [[nodiscard]] float totalBodyHeight() const noexcept;
    [[nodiscard]] float viewportWidth() const noexcept;
    [[nodiscard]] float viewportBodyHeight() const noexcept;
    [[nodiscard]] float maxScrollX() const noexcept;
    [[nodiscard]] float maxScrollY() const noexcept;

    [[nodiscard]] std::optional<std::size_t> resizeSeparatorAt(Point pt) const noexcept;
    [[nodiscard]] std::optional<std::size_t> headerColumnAt(Point pt) const noexcept;
    [[nodiscard]] std::optional<std::size_t> rowAt(Point pt) const noexcept;

    void syncScrollBars() noexcept;
    void selectAndNotify(std::optional<std::size_t> row) noexcept;

    std::array<TableColumn, kInlineColumns> columns_{};
    std::vector<TableColumn> overflow_columns_{};
    mutable std::array<TextCacheHandle, kInlineColumns> header_caches_{};
    mutable std::vector<TextCacheHandle> overflow_header_caches_{};
    mutable std::array<TextCacheHandle, kInlineBodyCacheSlots> inline_body_caches_{};
    mutable std::vector<TextCacheHandle> overflow_body_caches_{};
    mutable std::size_t body_cache_rows_{0};
    mutable std::size_t body_cache_cols_{0};
    std::size_t column_count_{0};

    ScrollBar v_scroll_bar_{ScrollBarOrientation::Vertical};
    ScrollBar h_scroll_bar_{ScrollBarOrientation::Horizontal};

    std::size_t row_count_{0};
    float row_height_{kDefaultRowHeight};
    float header_height_{kDefaultHeaderHeight};
    float scroll_x_{0.0f};
    float scroll_y_{0.0f};
    std::optional<std::size_t> selected_row_{std::nullopt};
    std::optional<std::size_t> hovered_row_{std::nullopt};
    std::optional<std::size_t> hovered_header_col_{std::nullopt};
    std::optional<std::size_t> sort_column_{std::nullopt};
    TableSortDirection sort_direction_{TableSortDirection::None};

    std::optional<std::size_t> resizing_col_{std::nullopt};
    float resize_start_x_{0.0f};
    float resize_start_width_{0.0f};

    mutable LazyPtr<Font> font_override_{};

    Color bg_color_{palette::kSurfacePanel};
    Color header_bg_color_{palette::kSurfaceDeep};
    Color header_hover_color_{palette::kSurfaceHover};
    Color alt_row_bg_color_{palette::kSurfaceBase};
    Color hover_bg_color_{palette::kSurfaceHover};
    Color selected_bg_color_{palette::kAccentPrimary.withAlpha(0.20f)};
    Color accent_color_{palette::kAccentPrimary};
    Color border_color_{palette::kBorderSubtle};
    Color separator_color_{palette::kBorderSubtle};
    Color text_color_{palette::kTextPrimary};
    Color header_text_color_{palette::kTextBright};
    Color selected_text_color_{palette::kTextBright};
    float border_width_{1.0f};
    float corner_radius_{radii::kControl};
    bool alternating_rows_{true};

    CellDrawCallback cell_draw_cb_{};
    CellTextCallback cell_text_cb_{};
    SortCallback sort_cb_{};
    SelectionCallback on_select_{};
  };

}  // namespace reflet
