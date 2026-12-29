#include <reflet_graphics/animation/easing.h>
#include <reflet_kits/standard/views/internal/virtual_data_helpers.h>
#include <reflet_kits/standard/views/virtual_list_view.h>

#include <algorithm>
#include <bit>
#include <cmath>

namespace reflet {

  /// @brief Lazy Binary Indexed Tree (Fenwick tree) for O(log N) variable row-height scrolling.
  struct VirtualListView::VariableHeightState {
    std::vector<float> heights{};
    std::vector<double> fenwick{};
    std::size_t bit_top{0};
    double total_height{0.0};

    void reset(std::size_t count, float default_h) noexcept {
      heights.assign(count, default_h);
      fenwick.assign(count + 1u, 0.0);
      for (std::size_t i = 1u; i <= count; ++i) {
        fenwick[i] += static_cast<double>(default_h);
        const std::size_t parent = i + (i & (~i + 1u));
        if (parent <= count) {
          fenwick[parent] += fenwick[i];
        }
      }
      bit_top = (count > 0u) ? std::bit_floor(count) : 0u;
      total_height = static_cast<double>(count) * static_cast<double>(default_h);
    }

    void resizeKeepPrefix(std::size_t count, float default_h) noexcept {
      heights.resize(count, default_h);
      fenwick.assign(count + 1u, 0.0);
      double total = 0.0;
      for (std::size_t i = 1u; i <= count; ++i) {
        const double h = static_cast<double>(heights[i - 1u]);
        fenwick[i] += h;
        total += h;
        const std::size_t parent = i + (i & (~i + 1u));
        if (parent <= count) {
          fenwick[parent] += fenwick[i];
        }
      }
      bit_top = (count > 0u) ? std::bit_floor(count) : 0u;
      total_height = total;
    }

    bool update(std::size_t index, float new_h) noexcept {
      if (index >= heights.size()) {
        return false;
      }
      const float clamped = std::max(1.0f, new_h);
      if (heights[index] == clamped) {
        return false;
      }
      const double delta = static_cast<double>(clamped) - static_cast<double>(heights[index]);
      heights[index] = clamped;
      total_height += delta;
      const std::size_t n = heights.size();
      for (std::size_t i = index + 1u; i <= n; i += (i & (~i + 1u))) {
        fenwick[i] += delta;
      }
      return true;
    }

    [[nodiscard]] double prefixSum(std::size_t count_items) const noexcept {
      double sum = 0.0;
      for (std::size_t i = std::min(count_items, heights.size()); i > 0u; i -= (i & (~i + 1u))) {
        sum += fenwick[i];
      }
      return sum;
    }

    [[nodiscard]] std::size_t findRowAtOffset(double target_y, double& out_row_top) const noexcept {
      const std::size_t n = heights.size();
      if (n == 0u || target_y <= 0.0) {
        out_row_top = 0.0;
        return 0u;
      }
      std::size_t idx = 0u;
      double sum = 0.0;
      for (std::size_t mask = bit_top; mask > 0u; mask >>= 1u) {
        const std::size_t next = idx + mask;
        if (next <= n && (sum + fenwick[next]) <= target_y) {
          idx = next;
          sum += fenwick[next];
        }
      }
      out_row_top = sum;
      return idx;
    }
  };

  VirtualListView::VirtualListView() noexcept {
    accessibleRole(AccessibleRole::Container);
    v_scroll_bar_.setScrollCallback(ScrollBar::ScrollCallback::bind<&VirtualListView::onVScroll>(this));
    v_scroll_bar_.setFlushEdge(true);
  }

  VirtualListView::~VirtualListView() noexcept = default;

  void VirtualListView::onVScroll(float pos) noexcept {
    stopFling();
    const float clamped = std::clamp(pos, 0.0f, maxScrollY());
    if (scroll_y_ != clamped) {
      scroll_y_ = clamped;
      redraw();
    }
  }

  void VirtualListView::resetVelocityTracker(float y, double time_ms) noexcept {
    vel_head_ = 0u;
    vel_count_ = 0u;
    pushVelocitySample(y, time_ms);
  }

  void VirtualListView::pushVelocitySample(float y, double time_ms) noexcept {
    vel_samples_[vel_head_] = VelocitySample{y, time_ms};
    vel_head_ = (vel_head_ + 1u) % kVelocitySamples;
    if (vel_count_ < kVelocitySamples) {
      ++vel_count_;
    }
  }

  float VirtualListView::computeFlingVelocityY() const noexcept {
    if (vel_count_ < 2u) {
      return 0.0f;
    }
    const std::size_t newest_idx = (vel_head_ + kVelocitySamples - 1u) % kVelocitySamples;
    const VelocitySample newest = vel_samples_[newest_idx];
    double oldest_t = newest.time_ms;
    float oldest_y = newest.y;
    bool found_span = false;
    bool all_zero_ts = (newest.time_ms == 0.0);

    for (std::size_t i = 1u; i < vel_count_; ++i) {
      const std::size_t idx = (vel_head_ + kVelocitySamples - 1u - i) % kVelocitySamples;
      const VelocitySample s = vel_samples_[idx];
      if (s.time_ms != 0.0) {
        all_zero_ts = false;
      }
      if (!all_zero_ts) {
        const double age_ms = newest.time_ms - s.time_ms;
        if (age_ms > 150.0) {
          break;
        }
      }
      oldest_t = s.time_ms;
      oldest_y = s.y;
      found_span = true;
    }

    if (!found_span) {
      return 0.0f;
    }
    float dt_s = 0.0f;
    if (all_zero_ts) {
      dt_s = static_cast<float>(vel_count_ - 1u) * (1.0f / 60.0f);
    } else {
      const double span_ms = newest.time_ms - oldest_t;
      if (span_ms < 4.0) {
        return 0.0f;
      }
      dt_s = static_cast<float>(span_ms * 0.001);
    }
    // Positive scroll velocity moves content upward (finger moving up => negative dy => positive scroll delta).
    const float raw_v = (oldest_y - newest.y) / dt_s;
    if (!std::isfinite(raw_v) || std::abs(raw_v) < kMinFlingVelocity) {
      return 0.0f;
    }
    return std::clamp(raw_v, -kMaxFlingVelocity, kMaxFlingVelocity);
  }

  bool VirtualListView::canOverscrollY() const noexcept {
    switch (overscroll_mode_) {
      case ScrollOverscrollMode::Always:
        return true;
      case ScrollOverscrollMode::Never:
        return false;
      case ScrollOverscrollMode::IfContentScrolls:
        return maxScrollY() > 0.0f;
    }
    return false;
  }

  void VirtualListView::applyScrollDelta(float dy) noexcept {
    Point delta(0.0f, dy);
    if (overscroll_effect_ != nullptr && canOverscrollY()) {
      delta = overscroll_effect_->onPreScroll(delta);
    }
    const float max_y = maxScrollY();
    const float target = scroll_y_ + delta.y;
    const float clamped = std::clamp(target, 0.0f, max_y);
    const float unconsumed = target - clamped;
    if (clamped != scroll_y_) {
      scroll_y_ = clamped;
      syncScrollBar();
      redraw();
    }
    if (unconsumed != 0.0f && canOverscrollY()) {
      if (overscroll_effect_ != nullptr) {
        overscroll_effect_->onPostScroll(Point(0.0f, unconsumed));
      } else {
        overscroll_offset_y_ = std::clamp(overscroll_offset_y_ + unconsumed * 0.35f, -64.0f, 64.0f);
      }
      redraw();
    }
  }

  float VirtualListView::totalContentHeight() const noexcept {
    if (var_heights_ != nullptr) [[unlikely]] {
      return static_cast<float>(var_heights_->total_height);
    }
    return static_cast<float>(static_cast<double>(item_count_) * static_cast<double>(row_height_));
  }

  float VirtualListView::maxScrollY() const noexcept {
    if (var_heights_ != nullptr) [[unlikely]] {
      const double view_h = static_cast<double>(std::max(0.0f, bounds_.height));
      return (var_heights_->total_height > view_h) ? static_cast<float>(var_heights_->total_height - view_h) : 0.0f;
    }
    return detail::computeMaxScrollY(item_count_, row_height_, bounds_.height);
  }

  float VirtualListView::contentWidth() const noexcept {
    const float sb_w = v_scroll_bar_.isActive() ? kScrollBarThickness : 0.0f;
    return std::max(0.0f, bounds_.width - sb_w);
  }

  void VirtualListView::ensureRowCacheCapacity(std::size_t visible_rows) const noexcept {
    if (visible_rows == 0u) {
      return;
    }
    std::size_t target_slots = visible_rows;
    if (visible_rows <= kInlineRowCaches) {
      target_slots = kInlineRowCaches;
    } else if (var_heights_ == nullptr && row_height_ > 0.0f && bounds_.height > 0.0f) {
      const std::size_t max_vis =
          static_cast<std::size_t>(std::ceil(static_cast<double>(bounds_.height) / static_cast<double>(row_height_))) +
          2u;
      target_slots = std::max(target_slots, max_vis);
    }
    detail::ensureInlineOverflowRowCacheCapacity(target_slots, row_cache_slots_, inline_row_caches_,
                                                 overflow_row_caches_);
  }

  TextCacheHandle& VirtualListView::rowCacheAt(std::size_t index) const noexcept {
    const std::size_t slot = (row_cache_slots_ > 0) ? (index % row_cache_slots_) : 0u;
    if (slot < kInlineRowCaches) {
      return inline_row_caches_[slot];
    }
    return overflow_row_caches_[slot - kInlineRowCaches];
  }

  void VirtualListView::syncScrollBar() noexcept {
    const float total_h = totalContentHeight();
    const float view_h = std::max(0.0f, bounds_.height);
    scroll_y_ = std::clamp(scroll_y_, 0.0f, maxScrollY());
    v_scroll_bar_.setViewPosition(total_h, view_h, scroll_y_);
  }

  VirtualListView& VirtualListView::setItemCount(std::size_t count) noexcept {
    if (item_count_ != count) {
      item_count_ = count;
      if (var_heights_ != nullptr) [[unlikely]] {
        var_heights_->resizeKeepPrefix(count, row_height_);
      }
      if (key_provider_ && selected_key_.has_value()) {
        static_cast<void>(reconcileSelectionByKey());
      } else if (selected_index_.has_value() && *selected_index_ >= item_count_) {
        selected_index_ = std::nullopt;
        selected_key_ = std::nullopt;
      }
      if (hovered_index_.has_value() && *hovered_index_ >= item_count_) {
        hovered_index_ = std::nullopt;
      }
      if (pressed_index_.has_value() && *pressed_index_ >= item_count_) {
        pressed_index_.reset();
        pressed_key_.reset();
      }
      has_last_click_ = false;
      syncScrollBar();
      redraw();
    }
    return *this;
  }

  VirtualListView& VirtualListView::setRowHeight(float h) noexcept {
    const float next_h = std::max(1.0f, h);
    if (row_height_ != next_h) {
      row_height_ = next_h;
      syncScrollBar();
      redraw();
    }
    return *this;
  }

  VirtualListView& VirtualListView::setVariableRowHeights(bool enabled) noexcept {
    if (enabled) {
      if (var_heights_ == nullptr) {
        var_heights_ = std::make_unique<VariableHeightState>();
        var_heights_->reset(item_count_, row_height_);
        syncScrollBar();
        redraw();
      }
    } else if (var_heights_ != nullptr) {
      var_heights_.reset();
      syncScrollBar();
      redraw();
    }
    return *this;
  }

  VirtualListView& VirtualListView::setRowHeightAt(std::size_t index, float height) noexcept {
    if (index >= item_count_) {
      return *this;
    }
    const float clamped = std::max(1.0f, height);
    if (var_heights_ == nullptr) {
      if (clamped == row_height_) {
        return *this;
      }
      var_heights_ = std::make_unique<VariableHeightState>();
      var_heights_->reset(item_count_, row_height_);
    }
    if (var_heights_->update(index, clamped)) {
      syncScrollBar();
      redraw();
    }
    return *this;
  }

  float VirtualListView::rowHeightAt(std::size_t index) const noexcept {
    if (var_heights_ != nullptr && index < var_heights_->heights.size()) [[unlikely]] {
      return var_heights_->heights[index];
    }
    return row_height_;
  }

  VirtualListView& VirtualListView::setSelectedIndex(std::optional<std::size_t> index) noexcept {
    if (index.has_value() && *index >= item_count_) {
      index = std::nullopt;
    }
    const std::optional<uint64_t> next_key =
        (index.has_value() && key_provider_) ? std::optional<uint64_t>{key_provider_(*index)} : std::nullopt;
    if (selected_index_ != index || selected_key_ != next_key) {
      selected_index_ = index;
      selected_key_ = next_key;
      redraw();
    }
    return *this;
  }

  bool VirtualListView::reconcileSelectionByKey() noexcept {
    if (!key_provider_ || !selected_key_.has_value()) {
      return selected_index_.has_value();
    }
    const uint64_t target_key = *selected_key_;
    for (std::size_t i = 0u; i < item_count_; ++i) {
      if (key_provider_(i) == target_key) {
        if (selected_index_ != i) {
          selected_index_ = i;
          redraw();
        }
        return true;
      }
    }
    selected_index_.reset();
    selected_key_.reset();
    redraw();
    return false;
  }

  VirtualListView::ScrollAnchor VirtualListView::captureScrollAnchor() const noexcept {
    ScrollAnchor anchor{};
    if (item_count_ == 0u || bounds_.height <= 0.0f) {
      return anchor;
    }
    const double sy = std::max(0.0, static_cast<double>(scroll_y_));
    double row_top = 0.0;
    std::size_t first = 0u;
    if (var_heights_ != nullptr) {
      first = var_heights_->findRowAtOffset(sy, row_top);
    } else {
      first = static_cast<std::size_t>(std::floor(sy / static_cast<double>(std::max(1.0f, row_height_))));
      row_top = static_cast<double>(first) * static_cast<double>(std::max(1.0f, row_height_));
    }
    if (first >= item_count_) {
      first = item_count_ - 1u;
      row_top = (var_heights_ != nullptr)
                    ? var_heights_->prefixSum(first)
                    : (static_cast<double>(first) * static_cast<double>(std::max(1.0f, row_height_)));
    }
    anchor.index = first;
    anchor.offset_px = static_cast<float>(std::max(0.0, sy - row_top));
    if (key_provider_) {
      anchor.key = key_provider_(first);
      anchor.has_key = true;
    }
    anchor.valid = true;
    return anchor;
  }

  VirtualListView& VirtualListView::restoreScrollAnchor(const ScrollAnchor& anchor) noexcept {
    if (!anchor.valid || item_count_ == 0u) {
      return setScrollY(0.0f);
    }
    std::size_t target_idx = std::min(anchor.index, item_count_ - 1u);
    if (anchor.has_key && key_provider_) {
      bool found = false;
      for (std::size_t i = 0u; i < item_count_; ++i) {
        if (key_provider_(i) == anchor.key) {
          target_idx = i;
          found = true;
          break;
        }
      }
      if (!found) {
        target_idx = std::min(anchor.index, item_count_ - 1u);
      }
    }
    const double row_top = (var_heights_ != nullptr)
                               ? var_heights_->prefixSum(target_idx)
                               : (static_cast<double>(target_idx) * static_cast<double>(std::max(1.0f, row_height_)));
    return setScrollY(static_cast<float>(row_top + static_cast<double>(std::max(0.0f, anchor.offset_px))));
  }

  VirtualListView& VirtualListView::scrollToIndex(std::size_t index) noexcept {
    if (var_heights_ != nullptr) [[unlikely]] {
      if (item_count_ == 0u || index >= item_count_ || bounds_.height <= 0.0f) {
        return *this;
      }
      const double row_top = var_heights_->prefixSum(index);
      const double row_bottom = row_top + static_cast<double>(var_heights_->heights[index]);
      const double view_h = static_cast<double>(bounds_.height);
      const double cur_y = static_cast<double>(scroll_y_);
      if (row_top < cur_y) {
        return setScrollY(static_cast<float>(row_top));
      }
      if (row_bottom > cur_y + view_h) {
        return setScrollY(static_cast<float>(row_bottom - view_h));
      }
      return *this;
    }
    return setScrollY(detail::computeScrollToRowY(index, item_count_, row_height_, bounds_.height, scroll_y_));
  }

  VirtualListView& VirtualListView::setScrollY(float y) noexcept {
    stopFling();
    const float clamped = std::clamp(y, 0.0f, maxScrollY());
    if (scroll_y_ != clamped) {
      scroll_y_ = clamped;
      syncScrollBar();
      redraw();
    }
    return *this;
  }

  std::pair<std::size_t, std::size_t> VirtualListView::visibleRange() const noexcept {
    if (var_heights_ != nullptr) [[unlikely]] {
      if (item_count_ == 0u || bounds_.height <= 0.0f) {
        return {0u, 0u};
      }
      const double sy = std::max(0.0, static_cast<double>(scroll_y_));
      double row_top = 0.0;
      const std::size_t first = var_heights_->findRowAtOffset(sy, row_top);
      if (first >= item_count_) {
        return {item_count_, item_count_};
      }
      const double view_bottom = sy + static_cast<double>(bounds_.height);
      std::size_t last = first;
      double y = row_top;
      while (last < item_count_ && y < view_bottom) {
        y += static_cast<double>(var_heights_->heights[last]);
        ++last;
      }
      return {first, last};
    }
    const detail::VisibleRowRange range =
        detail::computeVisibleRowRange(item_count_, row_height_, bounds_.height, static_cast<double>(scroll_y_));
    return {range.first, range.last};
  }

  VirtualListView& VirtualListView::setTheme(const WindowTheme& theme) noexcept {
    detail::applyVirtualDataTheme(theme, bg_color_, hover_bg_color_, selected_bg_color_, accent_color_, border_color_,
                                  text_color_, selected_text_color_);
    alt_row_bg_color_ = theme.text_primary.withAlpha(0.025f);
    redraw();
    return *this;
  }

  void VirtualListView::onThemeChanged(const WindowTheme& theme) noexcept {
    setTheme(theme);
  }

  CursorStyle VirtualListView::cursorAt(Point pt) const noexcept {
    if (!isVisible() || !bounds_.contains(pt)) {
      return CursorStyle::Default;
    }
    if (v_scroll_bar_.isActive() && v_scroll_bar_.bounds().contains(pt)) {
      return CursorStyle::Default;
    }
    if (rowIndexAt(pt).has_value()) {
      return CursorStyle::Pointer;
    }
    return CursorStyle::Default;
  }

  Point VirtualListView::preferredSize() const noexcept {
    const float w = (layout_params_.width_value > 0.0f) ? layout_params_.width_value : 260.0f;
    const float h = (layout_params_.height_value > 0.0f) ? layout_params_.height_value : 240.0f;
    return Point(w, h);
  }

  void VirtualListView::onLayout() noexcept {
    const float sb_x = bounds_.right() - kScrollBarThickness;
    v_scroll_bar_.bounds(sb_x, bounds_.y, kScrollBarThickness, std::max(0.0f, bounds_.height));
    if (overscroll_effect_ != nullptr) {
      overscroll_effect_->setViewportSize(bounds_.width, bounds_.height);
    }
    syncScrollBar();
  }

  bool VirtualListView::onTick(float dt) noexcept {
    bool animating = v_scroll_bar_.tick(dt);
    if (flinging_ && dt > 0.0f) {
      fling_elapsed_s_ += dt;
      const ScrollFlingSample sample = fling_calculator_.sample(fling_velocity_y_, fling_elapsed_s_);
      const float max_y = maxScrollY();
      const float next_y = fling_start_y_ + sample.offset;
      const float clamped = std::clamp(next_y, 0.0f, max_y);
      if (clamped != scroll_y_) {
        scroll_y_ = clamped;
        syncScrollBar();
        redraw();
      }
      if (next_y != clamped) {
        if (overscroll_effect_ != nullptr && canOverscrollY()) {
          overscroll_effect_->onAbsorb(Point(0.0f, sample.velocity));
        }
        stopFling();
      } else if (sample.finished) {
        stopFling();
      } else {
        animating = true;
      }
    }
    if (overscroll_effect_ != nullptr) {
      if (overscroll_effect_->tick(dt)) {
        redraw();
        animating = true;
      }
    } else if (!touch_scrolling_ && std::abs(overscroll_offset_y_) > 0.1f && dt > 0.0f) {
      overscroll_offset_y_ *= (1.0f - expDecayAlpha(18.0f, dt));
      if (std::abs(overscroll_offset_y_) <= 0.1f) {
        overscroll_offset_y_ = 0.0f;
      }
      redraw();
      animating = true;
    }
    return animating;
  }

  std::optional<std::size_t> VirtualListView::rowIndexAt(Point pt) const noexcept {
    if (var_heights_ != nullptr) [[unlikely]] {
      if (!bounds_.contains(pt) || item_count_ == 0u) {
        return std::nullopt;
      }
      if (v_scroll_bar_.isActive() && pt.x >= bounds_.x + contentWidth()) {
        return std::nullopt;
      }
      const double rel_y = static_cast<double>(pt.y - bounds_.y) + static_cast<double>(scroll_y_);
      if (rel_y < 0.0) {
        return std::nullopt;
      }
      double row_top = 0.0;
      const std::size_t idx = var_heights_->findRowAtOffset(rel_y, row_top);
      return (idx < item_count_) ? std::optional<std::size_t>{idx} : std::nullopt;
    }
    return detail::virtualRowIndexAt(bounds_, item_count_, row_height_, scroll_y_, contentWidth(),
                                     v_scroll_bar_.isActive(), pt);
  }

  void VirtualListView::selectAndNotify(std::optional<std::size_t> index) noexcept {
    if (index.has_value() && *index >= item_count_) {
      index = std::nullopt;
    }
    const std::optional<uint64_t> next_key =
        (index.has_value() && key_provider_) ? std::optional<uint64_t>{key_provider_(*index)} : std::nullopt;
    const bool changed = (selected_index_ != index || selected_key_ != next_key);
    selected_index_ = index;
    selected_key_ = next_key;
    if (changed) {
      redraw();
      if (selected_index_.has_value() && on_select_) {
        on_select_(*selected_index_);
      }
    }
  }

  void VirtualListView::updateHoverFromPoint(Point pt) noexcept {
    const std::optional<std::size_t> next = rowIndexAt(pt);
    if (hovered_index_ != next) {
      hovered_index_ = next;
      redraw();
    }
  }

  void VirtualListView::draw(Canvas& canvas) {
    bool use_clip = false;
    Font active_font = font_override_ ? *font_override_ : Font{13.0f};
    if (!detail::beginVirtualDataDraw(visible_, canvas, active_font, bounds_, corner_radius_, bg_color_, border_color_,
                                      border_width_, use_clip)) {
      return;
    }

    std::size_t first = 0u;
    std::size_t last = 0u;
    double first_row_top = 0.0;
    const bool use_var = (var_heights_ != nullptr);
    if (use_var) [[unlikely]] {
      const double sy = std::max(0.0, static_cast<double>(scroll_y_));
      first = var_heights_->findRowAtOffset(sy, first_row_top);
      if (first < item_count_) {
        const double view_bottom = sy + static_cast<double>(bounds_.height);
        last = first;
        double y = first_row_top;
        while (last < item_count_ && y < view_bottom) {
          y += static_cast<double>(var_heights_->heights[last]);
          ++last;
        }
      } else {
        last = item_count_;
      }
    } else {
      const detail::VisibleRowRange range =
          detail::computeVisibleRowRange(item_count_, row_height_, bounds_.height, static_cast<double>(scroll_y_));
      first = range.first;
      last = range.last;
      first_row_top = static_cast<double>(first) * static_cast<double>(row_height_);
    }

    const std::size_t vis_rows = (last > first) ? (last - first) : 0u;
    if (!row_draw_cb_ && label_provider_ && vis_rows > 0u) {
      ensureRowCacheCapacity(vis_rows);
    }
    const float row_w = contentWidth();
    const float default_rh = row_height_;
    const float overscroll_y =
        (overscroll_effect_ != nullptr) ? overscroll_effect_->renderParams().offset_y : -overscroll_offset_y_;
    float ry = bounds_.y + static_cast<float>(first_row_top - static_cast<double>(scroll_y_)) + overscroll_y;

    if (!row_draw_cb_) {
      canvas.noBorder().noShadow();
    }

    for (std::size_t i = first; i < last; ++i) {
      const float rh = use_var ? var_heights_->heights[i] : default_rh;
      const Bounds row_bounds(bounds_.x, ry, row_w, rh);
      ry += rh;
      if (!row_bounds.intersects(bounds_)) {
        continue;
      }

      const bool selected = selected_index_.has_value() && (*selected_index_ == i);
      const bool hovered = hovered_index_.has_value() && (*hovered_index_ == i);

      if (row_draw_cb_) {
        row_draw_cb_(canvas, i, row_bounds, selected, hovered);
      } else {
        if (selected || hovered) {
          detail::drawVirtualRowSelectionHighlight(canvas, row_bounds, selected, hovered, selected_bg_color_,
                                                   accent_color_, hover_bg_color_);
        } else if (alternating_rows_ && (i % 2u == 1u) && alt_row_bg_color_.a() > 0) {
          canvas.color(alt_row_bg_color_).rect(row_bounds);
        }

        if (label_provider_) {
          const std::string_view label = label_provider_(i);
          if (!label.empty()) {
            const Bounds text_bounds(row_bounds.x + kRowTextPadX, row_bounds.y,
                                     std::max(0.0f, row_bounds.width - kRowTextPadX * 2.0f), row_bounds.height);
            canvas.color(selected ? selected_text_color_ : text_color_)
                .pooledText(rowCacheAt(i), label, active_font, text_bounds, Alignment::Left, WrapMode::None, true,
                            VerticalAlignment::Center);
          }
        }
      }
    }

    if (use_clip) {
      canvas.popClip();
    }

    if (v_scroll_bar_.isActive()) {
      v_scroll_bar_.draw(canvas);
    }
  }

  void VirtualListView::onEvent(const MouseEvent& event) {
    if (detail::handleVirtualWheelEvent(visible_, event, bounds_, maxScrollY(), scroll_y_, row_height_,
                                        [&](float next_y) noexcept {
                                          setScrollY(next_y);
                                          updateHoverFromPoint(event.position);
                                        })) {
      return;
    }

    if (detail::routeScrollBarMouseEvent(v_scroll_bar_, *this, event)) {
      if (event.type == MouseEventType::Down && hovered_index_.has_value()) {
        hovered_index_ = std::nullopt;
        redraw();
      }
      return;
    }

    if (event.type == MouseEventType::Move || event.type == MouseEventType::Enter) {
      updateHoverFromPoint(event.position);
    } else if (event.type == MouseEventType::Exit) {
      if (hovered_index_.has_value()) {
        hovered_index_ = std::nullopt;
        redraw();
      }
    } else if (event.type == MouseEventType::Up && event.button == 0) {
      pressed_index_.reset();
      pressed_key_.reset();
    } else if (event.type == MouseEventType::Down && event.button == 0 && bounds_.contains(event.position)) {
      setFocused(true);
      const std::optional<std::size_t> hit = rowIndexAt(event.position);
      if (hit.has_value()) {
        const std::size_t idx = *hit;
        const bool same_key =
            !key_provider_ || !has_last_click_ || !pressed_key_.has_value() || (*pressed_key_ == key_provider_(idx));
        pressed_index_ = idx;
        pressed_key_ = key_provider_ ? std::optional<uint64_t>{key_provider_(idx)} : std::nullopt;
        selectAndNotify(idx);

        const auto now = std::chrono::steady_clock::now();
        const float dx = event.position.x - last_click_pos_.x;
        const float dy = event.position.y - last_click_pos_.y;
        const auto elapsed_ms = std::chrono::duration_cast<std::chrono::milliseconds>(now - last_click_time_).count();
        const bool is_double = has_last_click_ && last_click_index_ == idx && same_key && elapsed_ms >= 0 &&
                               static_cast<uint64_t>(elapsed_ms) <= kDoubleClickWindowMs &&
                               ((dx * dx) + (dy * dy)) <= kDoubleClickDistSq;
        if (is_double) {
          has_last_click_ = false;
          if (on_double_click_) {
            on_double_click_(idx);
          }
        } else {
          has_last_click_ = true;
          last_click_index_ = idx;
          last_click_time_ = now;
          last_click_pos_ = event.position;
        }
        event.consumed = true;
      }
    }
  }

  void VirtualListView::onEvent(const TouchEvent& event) {
    if (!visible_ || event.count == 0) {
      return;
    }
    const Point pt = event.primaryPosition();
    if (v_scroll_bar_.isActive() && (v_scroll_bar_.isDragging() || v_scroll_bar_.bounds().contains(pt))) {
      v_scroll_bar_.onEvent(event);
      event.consumed = true;
      return;
    }

    switch (event.type) {
      case TouchEventType::Down:
        if (bounds_.contains(pt)) {
          setFocused(true);
          stopFling();
          if (overscroll_effect_ != nullptr) {
            static_cast<void>(overscroll_effect_->onDragStart());
          }
          const double ts_ms = event.timestampMsPrecise();
          resetVelocityTracker(pt.y, ts_ms);
          last_touch_pos_ = pt;
          touch_scrolling_ = true;
          if (const auto hit = rowIndexAt(pt)) {
            selectAndNotify(hit);
          }
          event.consumed = true;
        }
        break;
      case TouchEventType::Move:
        if (touch_scrolling_) {
          const float dy = pt.y - last_touch_pos_.y;
          last_touch_pos_ = pt;
          pushVelocitySample(pt.y, event.timestampMsPrecise());
          applyScrollDelta(-dy);
          event.consumed = true;
        }
        break;
      case TouchEventType::Up:
        if (touch_scrolling_) {
          touch_scrolling_ = false;
          const float vel_y = computeFlingVelocityY();
          if (overscroll_effect_ != nullptr) {
            overscroll_effect_->onDragEnd(Point(0.0f, vel_y));
          }
          if (std::abs(vel_y) >= kMinFlingVelocity && maxScrollY() > 0.0f) {
            flinging_ = true;
            fling_start_y_ = scroll_y_;
            fling_velocity_y_ = vel_y;
            fling_elapsed_s_ = 0.0f;
            redraw();
          }
          event.consumed = true;
        }
        break;
      case TouchEventType::Cancel:
        touch_scrolling_ = false;
        stopFling();
        break;
    }
  }

  void VirtualListView::onEvent(const KeyEvent& event) {
    if (!visible_ || event.type != KeyEventType::Down || (parent_ != nullptr && !isFocused())) {
      return;
    }
    if (item_count_ == 0) {
      return;
    }

    const std::size_t page_rows =
        std::max<std::size_t>(1u, static_cast<std::size_t>(std::max(0.0f, bounds_.height) / row_height_));

    switch (event.key) {
      case Key::Up: {
        const std::size_t next =
            selected_index_.has_value() ? ((*selected_index_ > 0u) ? (*selected_index_ - 1u) : 0u) : 0u;
        selectAndNotify(next);
        scrollToIndex(next);
        event.consumed = true;
        break;
      }
      case Key::Down: {
        const std::size_t next = selected_index_.has_value() ? std::min(item_count_ - 1u, *selected_index_ + 1u) : 0u;
        selectAndNotify(next);
        scrollToIndex(next);
        event.consumed = true;
        break;
      }
      case Key::PageUp: {
        const std::size_t cur = selected_index_.value_or(0u);
        const std::size_t next = (cur > page_rows) ? (cur - page_rows) : 0u;
        selectAndNotify(next);
        scrollToIndex(next);
        event.consumed = true;
        break;
      }
      case Key::PageDown: {
        const std::size_t cur = selected_index_.value_or(0u);
        const std::size_t next = std::min(item_count_ - 1u, cur + page_rows);
        selectAndNotify(next);
        scrollToIndex(next);
        event.consumed = true;
        break;
      }
      case Key::Home: {
        selectAndNotify(std::size_t{0u});
        scrollToIndex(0u);
        event.consumed = true;
        break;
      }
      case Key::End: {
        const std::size_t last = item_count_ - 1u;
        selectAndNotify(last);
        scrollToIndex(last);
        event.consumed = true;
        break;
      }
      case Key::Enter: {
        if (selected_index_.has_value() && *selected_index_ < item_count_) {
          if (key_provider_ && selected_key_.has_value() && key_provider_(*selected_index_) != *selected_key_) {
            if (!reconcileSelectionByKey()) {
              event.consumed = true;
              break;
            }
          }
          if (on_double_click_) {
            on_double_click_(*selected_index_);
          }
          event.consumed = true;
        }
        break;
      }
      default:
        break;
    }
  }

}  // namespace reflet
