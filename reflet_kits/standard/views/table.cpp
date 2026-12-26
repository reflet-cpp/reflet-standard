#include <reflet_kits/standard/views/internal/virtual_data_helpers.h>
#include <reflet_kits/standard/views/table.h>

#include <algorithm>
#include <cmath>

namespace reflet {

  namespace {
    inline constexpr TableColumn kEmptyTableColumn{};
  }  // namespace

  Table::Table() noexcept {
    accessibleRole(AccessibleRole::Container);
    v_scroll_bar_.setScrollCallback(&Table::onVScroll, this);
    v_scroll_bar_.setFlushEdge(true);
    h_scroll_bar_.setScrollCallback(&Table::onHScroll, this);
    h_scroll_bar_.setFlushEdge(true);
  }

  void Table::onVScroll(float pos, void* user_data) noexcept {
    if (auto* self = static_cast<Table*>(user_data)) {
      const float clamped = std::clamp(pos, 0.0f, self->maxScrollY());
      if (self->scroll_y_ != clamped) {
        self->scroll_y_ = clamped;
        self->redraw();
      }
    }
  }

  void Table::onHScroll(float pos, void* user_data) noexcept {
    if (auto* self = static_cast<Table*>(user_data)) {
      const float clamped = std::clamp(pos, 0.0f, self->maxScrollX());
      if (self->scroll_x_ != clamped) {
        self->scroll_x_ = clamped;
        self->redraw();
      }
    }
  }

  TableColumn& Table::columnMut(std::size_t index) noexcept {
    if (index < kInlineColumns) {
      return columns_[index];
    }
    return overflow_columns_[index - kInlineColumns];
  }

  const TableColumn& Table::columnAt(std::size_t index) const noexcept {
    if (index < kInlineColumns) {
      return columns_[index];
    }
    return overflow_columns_[index - kInlineColumns];
  }

  TextCacheHandle& Table::headerCacheAt(std::size_t index) const noexcept {
    if (index < kInlineColumns) {
      return header_caches_[index];
    }
    return overflow_header_caches_[index - kInlineColumns];
  }

  void Table::invalidateBodyCaches() noexcept {
    inline_body_caches_.fill(TextCacheHandle{});
    overflow_body_caches_.clear();
    body_cache_rows_ = 0;
    body_cache_cols_ = 0;
  }

  void Table::ensureBodyCacheCapacity(std::size_t visible_rows, std::size_t cols) const noexcept {
    if (visible_rows == 0 || cols == 0) {
      return;
    }
    if (body_cache_cols_ == cols && body_cache_rows_ >= visible_rows) {
      return;
    }
    const std::size_t next_rows = (body_cache_cols_ == cols) ? std::max(body_cache_rows_, visible_rows) : visible_rows;
    const std::size_t needed = next_rows * cols;
    inline_body_caches_.fill(TextCacheHandle{});
    if (needed > kInlineBodyCacheSlots) {
      overflow_body_caches_.assign(needed - kInlineBodyCacheSlots, TextCacheHandle{});
    } else {
      overflow_body_caches_.clear();
    }
    body_cache_rows_ = next_rows;
    body_cache_cols_ = cols;
  }

  TextCacheHandle& Table::bodyCacheAt(std::size_t row, std::size_t col) const noexcept {
    const std::size_t row_slot = (body_cache_rows_ > 0) ? (row % body_cache_rows_) : 0u;
    const std::size_t slot = row_slot * body_cache_cols_ + col;
    if (slot < kInlineBodyCacheSlots) {
      return inline_body_caches_[slot];
    }
    return overflow_body_caches_[slot - kInlineBodyCacheSlots];
  }

  Table& Table::addColumn(const TableColumn& col) noexcept {
    TableColumn sanitized = col;
    sanitized.min_width = std::max(1.0f, sanitized.min_width);
    sanitized.width = std::max(sanitized.min_width, sanitized.width);
    if (column_count_ < kInlineColumns) {
      columns_[column_count_] = sanitized;
      header_caches_[column_count_] = TextCacheHandle{};
    } else {
      overflow_columns_.push_back(sanitized);
      overflow_header_caches_.push_back(TextCacheHandle{});
    }
    ++column_count_;
    invalidateBodyCaches();
    syncScrollBars();
    redraw();
    return *this;
  }

  Table& Table::clearColumns() noexcept {
    column_count_ = 0;
    overflow_columns_.clear();
    overflow_header_caches_.clear();
    invalidateBodyCaches();
    sort_column_ = std::nullopt;
    sort_direction_ = TableSortDirection::None;
    resizing_col_ = std::nullopt;
    hovered_header_col_ = std::nullopt;
    scroll_x_ = 0.0f;
    syncScrollBars();
    redraw();
    return *this;
  }

  const TableColumn& Table::column(std::size_t index) const noexcept {
    if (index >= column_count_) {
      return kEmptyTableColumn;
    }
    return columnAt(index);
  }

  Table& Table::setColumnWidth(std::size_t index, float width) noexcept {
    if (index >= column_count_) {
      return *this;
    }
    TableColumn& col = columnMut(index);
    const float clamped = std::max(col.min_width, width);
    if (col.width != clamped) {
      col.width = clamped;
      syncScrollBars();
      redraw();
    }
    return *this;
  }

  Table& Table::setRowCount(std::size_t count) noexcept {
    if (row_count_ != count) {
      row_count_ = count;
      if (selected_row_.has_value() && *selected_row_ >= row_count_) {
        selected_row_ = std::nullopt;
      }
      if (hovered_row_.has_value() && *hovered_row_ >= row_count_) {
        hovered_row_ = std::nullopt;
      }
      syncScrollBars();
      redraw();
    }
    return *this;
  }

  Table& Table::setRowHeight(float h) noexcept {
    const float next_h = std::max(1.0f, h);
    if (row_height_ != next_h) {
      row_height_ = next_h;
      syncScrollBars();
      redraw();
    }
    return *this;
  }

  Table& Table::setHeaderHeight(float h) noexcept {
    const float next_h = std::max(0.0f, h);
    if (header_height_ != next_h) {
      header_height_ = next_h;
      syncScrollBars();
      redraw();
    }
    return *this;
  }

  Table& Table::setSelectedRow(std::optional<std::size_t> row) noexcept {
    if (row.has_value() && *row >= row_count_) {
      row = std::nullopt;
    }
    if (selected_row_ != row) {
      selected_row_ = row;
      redraw();
    }
    return *this;
  }

  Table& Table::setSort(std::optional<std::size_t> col, TableSortDirection dir) noexcept {
    if (col.has_value() && *col >= column_count_) {
      col = std::nullopt;
    }
    if (!col.has_value() || dir == TableSortDirection::None) {
      col = std::nullopt;
      dir = TableSortDirection::None;
    }
    if (sort_column_ != col || sort_direction_ != dir) {
      sort_column_ = col;
      sort_direction_ = dir;
      redraw();
    }
    return *this;
  }

  float Table::totalColumnsWidth() const noexcept {
    float sum = 0.0f;
    for (std::size_t c = 0; c < column_count_; ++c) {
      sum += columnAt(c).width;
    }
    return sum;
  }

  float Table::totalBodyHeight() const noexcept {
    return static_cast<float>(static_cast<double>(row_count_) * static_cast<double>(row_height_));
  }

  float Table::viewportWidth() const noexcept {
    const float sb_w = v_scroll_bar_.isActive() ? kScrollBarThickness : 0.0f;
    return std::max(0.0f, bounds_.width - sb_w);
  }

  float Table::viewportBodyHeight() const noexcept {
    const float sb_h = h_scroll_bar_.isActive() ? kScrollBarThickness : 0.0f;
    return std::max(0.0f, bounds_.height - header_height_ - sb_h);
  }

  float Table::maxScrollX() const noexcept {
    const float total_w = totalColumnsWidth();
    const float view_w = viewportWidth();
    return (total_w > view_w) ? (total_w - view_w) : 0.0f;
  }

  float Table::maxScrollY() const noexcept {
    return detail::computeMaxScrollY(row_count_, row_height_, viewportBodyHeight());
  }

  void Table::syncScrollBars() noexcept {
    const float total_w = totalColumnsWidth();
    const float total_h = totalBodyHeight();
    const float avail_w = std::max(0.0f, bounds_.width);
    const float avail_h = std::max(0.0f, bounds_.height - header_height_);

    bool need_v = (total_h > avail_h) && (avail_h > 0.0f);
    float view_w = std::max(0.0f, avail_w - (need_v ? kScrollBarThickness : 0.0f));
    const bool need_h = (total_w > view_w) && (view_w > 0.0f);
    const float view_h = std::max(0.0f, avail_h - (need_h ? kScrollBarThickness : 0.0f));
    need_v = (total_h > view_h) && (view_h > 0.0f);
    view_w = std::max(0.0f, avail_w - (need_v ? kScrollBarThickness : 0.0f));

    scroll_x_ = std::clamp(scroll_x_, 0.0f, (total_w > view_w) ? (total_w - view_w) : 0.0f);
    scroll_y_ = std::clamp(scroll_y_, 0.0f, (total_h > view_h) ? (total_h - view_h) : 0.0f);

    v_scroll_bar_.bounds(bounds_.right() - kScrollBarThickness, bounds_.y + header_height_, kScrollBarThickness,
                         view_h);
    h_scroll_bar_.bounds(bounds_.x, bounds_.bottom() - kScrollBarThickness, view_w, kScrollBarThickness);

    v_scroll_bar_.setViewPosition(total_h, view_h, scroll_y_);
    h_scroll_bar_.setViewPosition(total_w, view_w, scroll_x_);
  }

  Table& Table::setScrollX(float x) noexcept {
    const float clamped = std::clamp(x, 0.0f, maxScrollX());
    if (scroll_x_ != clamped) {
      scroll_x_ = clamped;
      syncScrollBars();
      redraw();
    }
    return *this;
  }

  Table& Table::setScrollY(float y) noexcept {
    const float clamped = std::clamp(y, 0.0f, maxScrollY());
    if (scroll_y_ != clamped) {
      scroll_y_ = clamped;
      syncScrollBars();
      redraw();
    }
    return *this;
  }

  Table& Table::scrollToRow(std::size_t row) noexcept {
    return setScrollY(detail::computeScrollToRowY(row, row_count_, row_height_, viewportBodyHeight(), scroll_y_));
  }

  std::pair<std::size_t, std::size_t> Table::visibleRowRange() const noexcept {
    const detail::VisibleRowRange range =
        detail::computeVisibleRowRange(row_count_, row_height_, viewportBodyHeight(), static_cast<double>(scroll_y_));
    return {range.first, range.last};
  }

  Table& Table::setTheme(const WindowTheme& theme) noexcept {
    const bool light = (theme.appearance == ThemeAppearance::Light);
    detail::applyVirtualDataTheme(theme, bg_color_, hover_bg_color_, selected_bg_color_, accent_color_, border_color_,
                                  text_color_, selected_text_color_);
    header_bg_color_ = light ? theme.window_bg.interpolateWith(theme.text_primary, 0.05f)
                             : theme.window_bg.interpolateWith(Color(10, 10, 14, 255), 0.45f);
    header_hover_color_ = theme.text_primary.withAlpha(light ? 0.07f : 0.08f);
    alt_row_bg_color_ = theme.text_primary.withAlpha(0.025f);
    separator_color_ = theme.text_primary.withAlpha(light ? 0.10f : 0.09f);
    header_text_color_ = theme.text_primary;
    redraw();
    return *this;
  }

  void Table::onThemeChanged(const WindowTheme& theme) noexcept {
    setTheme(theme);
  }

  std::optional<std::size_t> Table::resizeSeparatorAt(Point pt) const noexcept {
    if (header_height_ <= 0.0f || column_count_ == 0) {
      return std::nullopt;
    }
    if (pt.y < bounds_.y || pt.y >= bounds_.y + header_height_) {
      return std::nullopt;
    }
    const float max_x = bounds_.x + viewportWidth();
    if (pt.x < bounds_.x || pt.x > max_x + kResizeHandleHalfWidth) {
      return std::nullopt;
    }
    float col_x = bounds_.x - scroll_x_;
    for (std::size_t c = 0; c < column_count_; ++c) {
      const TableColumn& col = columnAt(c);
      const float right_x = col_x + col.width;
      if (col.resizable && std::abs(pt.x - right_x) <= kResizeHandleHalfWidth) {
        return c;
      }
      col_x = right_x;
    }
    return std::nullopt;
  }

  std::optional<std::size_t> Table::headerColumnAt(Point pt) const noexcept {
    if (header_height_ <= 0.0f || column_count_ == 0) {
      return std::nullopt;
    }
    if (pt.y < bounds_.y || pt.y >= bounds_.y + header_height_) {
      return std::nullopt;
    }
    if (pt.x < bounds_.x || pt.x >= bounds_.x + viewportWidth()) {
      return std::nullopt;
    }
    float col_x = bounds_.x - scroll_x_;
    for (std::size_t c = 0; c < column_count_; ++c) {
      const float w = columnAt(c).width;
      if (pt.x >= col_x && pt.x < col_x + w) {
        return c;
      }
      col_x += w;
    }
    return std::nullopt;
  }

  std::optional<std::size_t> Table::rowAt(Point pt) const noexcept {
    const float body_w = viewportWidth();
    const Bounds body(bounds_.x, bounds_.y + header_height_, body_w, viewportBodyHeight());
    return detail::virtualRowIndexAt(body, row_count_, row_height_, scroll_y_, body_w, v_scroll_bar_.isActive(), pt);
  }

  CursorStyle Table::cursorAt(Point pt) const noexcept {
    if (!isVisible() || !bounds_.contains(pt)) {
      return CursorStyle::Default;
    }
    if (resizing_col_.has_value() || resizeSeparatorAt(pt).has_value()) {
      return CursorStyle::ResizeH;
    }
    if (const auto hcol = headerColumnAt(pt); hcol.has_value() && columnAt(*hcol).sortable) {
      return CursorStyle::Pointer;
    }
    if (rowAt(pt).has_value()) {
      return CursorStyle::Pointer;
    }
    return CursorStyle::Default;
  }

  Point Table::preferredSize() const noexcept {
    const float w =
        (layout_params_.width_value > 0.0f) ? layout_params_.width_value : std::max(240.0f, totalColumnsWidth());
    const float h = (layout_params_.height_value > 0.0f) ? layout_params_.height_value : 260.0f;
    return Point(w, h);
  }

  void Table::onLayout() noexcept {
    syncScrollBars();
  }

  bool Table::onTick(float dt) noexcept {
    const bool v = v_scroll_bar_.tick(dt);
    const bool h = h_scroll_bar_.tick(dt);
    return v || h;
  }

  void Table::selectAndNotify(std::optional<std::size_t> row) noexcept {
    if (row.has_value() && *row >= row_count_) {
      row = std::nullopt;
    }
    const bool changed = (selected_row_ != row);
    selected_row_ = row;
    if (changed) {
      redraw();
      if (selected_row_.has_value() && on_select_) {
        on_select_(*selected_row_);
      }
    }
  }

  void Table::draw(Canvas& canvas) {
    bool use_clip = false;
    if (!detail::beginVirtualDataDraw(visible_, canvas, font_, bounds_, corner_radius_, bg_color_, border_color_,
                                      border_width_, use_clip)) {
      return;
    }
    if (header_font_.atlas() == nullptr && canvas.fontAtlas() != nullptr) {
      header_font_.setAtlas(canvas.fontAtlas());
    }

    const float view_w = viewportWidth();
    const float view_body_h = viewportBodyHeight();
    const Bounds header_bounds(bounds_.x, bounds_.y, view_w, std::min(header_height_, bounds_.height));
    const Bounds body_bounds(bounds_.x, bounds_.y + header_height_, view_w, view_body_h);

    // 1. Sticky Header Row
    if (header_bounds.width > 0.0f && header_bounds.height > 0.0f) {
      if (use_clip) {
        canvas.pushClip(header_bounds);
      }
      canvas.noBorder().noShadow().color(header_bg_color_).rect(header_bounds);

      float col_x = bounds_.x - scroll_x_;
      for (std::size_t c = 0; c < column_count_; ++c) {
        const TableColumn& col = columnAt(c);
        const Bounds cell_b(col_x, header_bounds.y, col.width, header_bounds.height);
        col_x += col.width;

        if (!cell_b.intersects(header_bounds)) {
          continue;
        }

        if (hovered_header_col_.has_value() && *hovered_header_col_ == c && col.sortable) {
          canvas.noBorder().noShadow().color(header_hover_color_).rect(cell_b);
        }

        const bool is_sorted =
            sort_column_.has_value() && (*sort_column_ == c) && (sort_direction_ != TableSortDirection::None);
        const float indicator_reserve = is_sorted ? 18.0f : 0.0f;
        const Bounds text_b(cell_b.x + kCellPadX, cell_b.y,
                            std::max(0.0f, cell_b.width - kCellPadX * 2.0f - indicator_reserve), cell_b.height);
        if (!col.title.empty() && text_b.width > 0.0f) {
          canvas.noBorder()
              .noShadow()
              .color(header_text_color_)
              .pooledText(headerCacheAt(c), col.title, header_font_, text_b, col.align, WrapMode::None, true,
                          VerticalAlignment::Center);
        }

        if (is_sorted && cell_b.width >= 20.0f) {
          const float cx = cell_b.right() - 12.0f;
          const float cy = cell_b.y + cell_b.height * 0.5f;
          canvas.noBorder().noShadow().color(accent_color_);
          if (sort_direction_ == TableSortDirection::Ascending) {
            canvas.triangle(Point(cx, cy - 3.5f), Point(cx + 4.0f, cy + 2.5f), Point(cx - 4.0f, cy + 2.5f));
          } else {
            canvas.triangle(Point(cx - 4.0f, cy - 2.5f), Point(cx + 4.0f, cy - 2.5f), Point(cx, cy + 3.5f));
          }
        }

        // Column separator line in header
        canvas.noBorder()
            .noShadow()
            .color(separator_color_)
            .line(Point(cell_b.right(), cell_b.y + 4.0f), Point(cell_b.right(), cell_b.bottom() - 4.0f), 1.0f);
      }

      // Header bottom divider
      canvas.noBorder()
          .noShadow()
          .color(separator_color_)
          .line(Point(header_bounds.x, header_bounds.bottom()), Point(header_bounds.right(), header_bounds.bottom()),
                1.0f);

      if (use_clip) {
        canvas.popClip();
      }
    }

    // 2. Virtualized Body Rows & Cells
    if (body_bounds.width > 0.0f && body_bounds.height > 0.0f) {
      if (use_clip) {
        canvas.pushClip(body_bounds);
      }

      const auto [first_row, last_row] = visibleRowRange();
      const float rh = row_height_;
      const std::size_t vis_rows = (last_row > first_row) ? (last_row - first_row) : 0u;
      if (!cell_draw_cb_ && cell_text_cb_ && vis_rows > 0 && column_count_ > 0) {
        ensureBodyCacheCapacity(vis_rows, column_count_);
      }

      for (std::size_t r = first_row; r < last_row; ++r) {
        const float ry = body_bounds.y + static_cast<float>(static_cast<double>(r) * static_cast<double>(rh) -
                                                            static_cast<double>(scroll_y_));
        const Bounds row_b(body_bounds.x, ry, body_bounds.width, rh);
        if (!row_b.intersects(body_bounds)) {
          continue;
        }

        const bool selected = selected_row_.has_value() && (*selected_row_ == r);
        const bool hovered = hovered_row_.has_value() && (*hovered_row_ == r);

        if (selected || hovered) {
          detail::drawVirtualRowSelectionHighlight(canvas, row_b, selected, hovered, selected_bg_color_, accent_color_,
                                                   hover_bg_color_, 2.0f);
        } else if (alternating_rows_ && (r % 2u == 1u) && alt_row_bg_color_.a() > 0) {
          canvas.noBorder().noShadow().color(alt_row_bg_color_).rect(row_b);
        }

        float col_x = bounds_.x - scroll_x_;
        for (std::size_t c = 0; c < column_count_; ++c) {
          const TableColumn& col = columnAt(c);
          const Bounds cell_b(col_x, ry, col.width, rh);
          col_x += col.width;

          if (!cell_b.intersects(body_bounds)) {
            continue;
          }

          if (cell_draw_cb_) {
            cell_draw_cb_(canvas, r, c, cell_b, selected, hovered);
          } else if (cell_text_cb_) {
            const std::string_view cell_str = cell_text_cb_(r, c);
            if (!cell_str.empty()) {
              const Bounds text_b(cell_b.x + kCellPadX, cell_b.y, std::max(0.0f, cell_b.width - kCellPadX * 2.0f),
                                  cell_b.height);
              if (text_b.width > 0.0f) {
                canvas.noBorder()
                    .noShadow()
                    .color(selected ? selected_text_color_ : text_color_)
                    .pooledText(bodyCacheAt(r, c), cell_str, font_, text_b, col.align, WrapMode::None, true,
                                VerticalAlignment::Center);
              }
            }
          }
        }
      }

      if (use_clip) {
        canvas.popClip();
      }
    }

    if (use_clip) {
      canvas.popClip();
    }

    if (v_scroll_bar_.isActive()) {
      v_scroll_bar_.draw(canvas);
    }
    if (h_scroll_bar_.isActive()) {
      h_scroll_bar_.draw(canvas);
    }
  }

  void Table::onEvent(const MouseEvent& event) {
    if (!visible_) {
      return;
    }

    if (resizing_col_.has_value()) {
      if (event.type == MouseEventType::Move) {
        setColumnWidth(*resizing_col_, resize_start_width_ + (event.position.x - resize_start_x_));
        event.consumed = true;
        return;
      }
      if (event.type == MouseEventType::Up) {
        resizing_col_ = std::nullopt;
        event.consumed = true;
        return;
      }
    }

    if (event.type == MouseEventType::Wheel) {
      if (bounds_.contains(event.position)) {
        bool handled = false;
        if (event.wheel_delta != 0.0f && maxScrollY() > 0.0f) {
          setScrollY(scroll_y_ + event.wheel_delta * row_height_ * 2.0f);
          handled = true;
        }
        if (event.wheel_delta_x != 0.0f && maxScrollX() > 0.0f) {
          setScrollX(scroll_x_ + event.wheel_delta_x * 40.0f);
          handled = true;
        }
        if (handled) {
          event.consumed = true;
        }
      }
      return;
    }

    if (detail::routeScrollBarMouseEvent(v_scroll_bar_, *this, event) ||
        detail::routeScrollBarMouseEvent(h_scroll_bar_, *this, event)) {
      return;
    }

    if (event.type == MouseEventType::Move || event.type == MouseEventType::Enter) {
      const std::optional<std::size_t> next_hcol =
          resizeSeparatorAt(event.position).has_value() ? std::nullopt : headerColumnAt(event.position);
      const std::optional<std::size_t> next_row = rowAt(event.position);
      if (hovered_header_col_ != next_hcol || hovered_row_ != next_row) {
        hovered_header_col_ = next_hcol;
        hovered_row_ = next_row;
        redraw();
      }
    } else if (event.type == MouseEventType::Exit) {
      if (hovered_header_col_.has_value() || hovered_row_.has_value()) {
        hovered_header_col_ = std::nullopt;
        hovered_row_ = std::nullopt;
        redraw();
      }
    } else if (event.type == MouseEventType::Down && event.button == 0 && bounds_.contains(event.position)) {
      setFocused(true);
      if (const std::optional<std::size_t> sep_col = resizeSeparatorAt(event.position)) {
        resizing_col_ = *sep_col;
        resize_start_x_ = event.position.x;
        resize_start_width_ = columnAt(*sep_col).width;
        event.consumed = true;
        return;
      }

      if (const std::optional<std::size_t> hcol = headerColumnAt(event.position)) {
        if (columnAt(*hcol).sortable) {
          TableSortDirection next_dir = TableSortDirection::Ascending;
          std::optional<std::size_t> next_col = *hcol;
          if (sort_column_.has_value() && *sort_column_ == *hcol) {
            if (sort_direction_ == TableSortDirection::Ascending) {
              next_dir = TableSortDirection::Descending;
            } else if (sort_direction_ == TableSortDirection::Descending) {
              next_dir = TableSortDirection::None;
              next_col = std::nullopt;
            }
          }
          setSort(next_col, next_dir);
          if (sort_cb_) {
            sort_cb_(*hcol, next_dir);
          }
        }
        event.consumed = true;
        return;
      }

      if (const std::optional<std::size_t> hit_row = rowAt(event.position)) {
        selectAndNotify(hit_row);
        event.consumed = true;
      }
    }
  }

  void Table::onEvent(const KeyEvent& event) {
    if (!visible_ || event.type != KeyEventType::Down || (parent_ != nullptr && !isFocused())) {
      return;
    }
    if (row_count_ == 0) {
      return;
    }

    const std::size_t page_rows =
        std::max<std::size_t>(1u, static_cast<std::size_t>(viewportBodyHeight() / row_height_));

    switch (event.key) {
      case Key::Up: {
        const std::size_t next = selected_row_.has_value() ? ((*selected_row_ > 0u) ? (*selected_row_ - 1u) : 0u) : 0u;
        selectAndNotify(next);
        scrollToRow(next);
        event.consumed = true;
        break;
      }
      case Key::Down: {
        const std::size_t next = selected_row_.has_value() ? std::min(row_count_ - 1u, *selected_row_ + 1u) : 0u;
        selectAndNotify(next);
        scrollToRow(next);
        event.consumed = true;
        break;
      }
      case Key::PageUp: {
        const std::size_t cur = selected_row_.value_or(0u);
        const std::size_t next = (cur > page_rows) ? (cur - page_rows) : 0u;
        selectAndNotify(next);
        scrollToRow(next);
        event.consumed = true;
        break;
      }
      case Key::PageDown: {
        const std::size_t cur = selected_row_.value_or(0u);
        const std::size_t next = std::min(row_count_ - 1u, cur + page_rows);
        selectAndNotify(next);
        scrollToRow(next);
        event.consumed = true;
        break;
      }
      case Key::Home: {
        selectAndNotify(std::size_t{0u});
        scrollToRow(0u);
        event.consumed = true;
        break;
      }
      case Key::End: {
        const std::size_t last = row_count_ - 1u;
        selectAndNotify(last);
        scrollToRow(last);
        event.consumed = true;
        break;
      }
      default:
        break;
    }
  }

}  // namespace reflet
