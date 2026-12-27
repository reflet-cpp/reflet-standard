#include <reflet_kits/standard/views/internal/virtual_data_helpers.h>
#include <reflet_kits/standard/views/tree_view.h>

#include <algorithm>
#include <cmath>

namespace reflet {

  TreeView::TreeView() noexcept {
    accessibleRole(AccessibleRole::Container);
    v_scroll_bar_.setScrollCallback(ScrollBar::ScrollCallback::bind<&TreeView::onVScroll>(this));
    v_scroll_bar_.setFlushEdge(true);
  }

  void TreeView::onVScroll(float pos) noexcept {
    const float clamped = std::clamp(pos, 0.0f, maxScrollY());
    if (scroll_y_ != clamped) {
      scroll_y_ = clamped;
      redraw();
    }
  }

  namespace {
    template <typename Self>
    auto findTreeNodeImpl(Self& self_nodes,
                          std::size_t node_count,
                          std::size_t inline_cap,
                          auto& overflow_nodes,
                          TreeNodeId id) noexcept -> decltype(&self_nodes[0]) {
      if (id == kInvalidNode || static_cast<std::size_t>(id) >= node_count) {
        return nullptr;
      }
      const std::size_t idx = static_cast<std::size_t>(id);
      if (idx < inline_cap) {
        return &self_nodes[idx];
      }
      return &overflow_nodes[idx - inline_cap];
    }
  }  // namespace

  TreeNode* TreeView::findNodeMut(TreeNodeId id) noexcept {
    return findTreeNodeImpl(nodes_, node_count_, kInlineNodes, overflow_nodes_, id);
  }

  const TreeNode* TreeView::findNode(TreeNodeId id) const noexcept {
    return findTreeNodeImpl(nodes_, node_count_, kInlineNodes, overflow_nodes_, id);
  }

  TreeView::NodeLinks& TreeView::linksMut(TreeNodeId id) noexcept {
    const std::size_t idx = static_cast<std::size_t>(id);
    if (idx < kInlineNodes) {
      return links_[idx];
    }
    return overflow_links_[idx - kInlineNodes];
  }

  const TreeView::NodeLinks& TreeView::linksAt(TreeNodeId id) const noexcept {
    const std::size_t idx = static_cast<std::size_t>(id);
    if (idx < kInlineNodes) {
      return links_[idx];
    }
    return overflow_links_[idx - kInlineNodes];
  }

  void TreeView::pushVisibleRow(VisibleRow row) noexcept {
    if (visible_count_ < kInlineVisible) {
      visible_rows_[visible_count_] = row;
    } else {
      overflow_visible_rows_.push_back(row);
    }
    setNodeVisibleIndex(row.id, static_cast<uint32_t>(visible_count_));
    ++visible_count_;
  }

  void TreeView::setNodeVisibleIndex(TreeNodeId id, uint32_t vis_index) noexcept {
    if (id == kInvalidNode || static_cast<std::size_t>(id) >= node_count_) {
      return;
    }
    const std::size_t idx = static_cast<std::size_t>(id);
    if (idx < kInlineNodes) {
      node_to_visible_[idx] = vis_index;
    } else if (idx - kInlineNodes < overflow_node_to_visible_.size()) {
      overflow_node_to_visible_[idx - kInlineNodes] = vis_index;
    }
  }

  uint32_t TreeView::nodeVisibleIndex(TreeNodeId id) const noexcept {
    if (id == kInvalidNode || static_cast<std::size_t>(id) >= node_count_) {
      return kInvalidVisibleIndex;
    }
    const std::size_t idx = static_cast<std::size_t>(id);
    if (idx < kInlineNodes) {
      return node_to_visible_[idx];
    }
    if (idx - kInlineNodes < overflow_node_to_visible_.size()) {
      return overflow_node_to_visible_[idx - kInlineNodes];
    }
    return kInvalidVisibleIndex;
  }

  void TreeView::invalidateRowCaches() noexcept {
    inline_row_caches_.fill(TextCacheHandle{});
    overflow_row_caches_.clear();
    row_cache_slots_ = 0;
  }

  void TreeView::ensureRowCacheCapacity(std::size_t visible_rows) const noexcept {
    detail::ensureInlineOverflowRowCacheCapacity(visible_rows, row_cache_slots_, inline_row_caches_,
                                                 overflow_row_caches_);
  }

  TextCacheHandle& TreeView::rowCacheAt(std::size_t vis_index) const noexcept {
    const std::size_t slot = (row_cache_slots_ > 0) ? (vis_index % row_cache_slots_) : 0u;
    if (slot < kInlineRowCaches) {
      return inline_row_caches_[slot];
    }
    return overflow_row_caches_[slot - kInlineRowCaches];
  }

  void TreeView::rebuildVisibleRows() noexcept {
    visible_count_ = 0;
    overflow_visible_rows_.clear();
    const std::size_t inline_count = std::min(node_count_, kInlineNodes);
    std::fill_n(node_to_visible_.begin(), inline_count, kInvalidVisibleIndex);
    std::fill(overflow_node_to_visible_.begin(), overflow_node_to_visible_.end(), kInvalidVisibleIndex);
    if (node_count_ == 0 || first_root_ == kInvalidNode) {
      return;
    }

    constexpr std::size_t kInlineDfsStack = 128;
    std::array<VisibleRow, kInlineDfsStack> inline_stack{};
    std::vector<VisibleRow> overflow_stack;
    std::size_t stack_size = 0;

    auto push_dfs = [&](VisibleRow entry) noexcept {
      if (stack_size < kInlineDfsStack) {
        inline_stack[stack_size] = entry;
      } else {
        overflow_stack.push_back(entry);
      }
      ++stack_size;
    };

    auto pop_dfs = [&]() noexcept -> VisibleRow {
      --stack_size;
      if (stack_size < kInlineDfsStack) {
        return inline_stack[stack_size];
      }
      VisibleRow out = overflow_stack.back();
      overflow_stack.pop_back();
      return out;
    };

    for (TreeNodeId r = last_root_; r != kInvalidNode; r = linksAt(r).prev_sibling) {
      push_dfs(VisibleRow{r, 0u});
    }

    while (stack_size > 0) {
      const VisibleRow cur = pop_dfs();
      pushVisibleRow(cur);
      const TreeNode* node = findNode(cur.id);
      if (node != nullptr && node->expanded && node->has_children) {
        const NodeLinks& nl = linksAt(cur.id);
        const uint16_t child_depth = static_cast<uint16_t>(cur.depth + 1u);
        for (TreeNodeId c = nl.last_child; c != kInvalidNode; c = linksAt(c).prev_sibling) {
          push_dfs(VisibleRow{c, child_depth});
        }
      }
    }
  }

  TreeNodeId TreeView::addNode(TreeNodeId parent, std::string_view label, uint32_t user_tag) noexcept {
    if (parent != kInvalidNode && static_cast<std::size_t>(parent) >= node_count_) {
      return kInvalidNode;
    }

    const TreeNodeId new_id = static_cast<TreeNodeId>(node_count_);
    TreeNode node{};
    node.id = new_id;
    node.parent = parent;
    node.label = label;
    node.expanded = false;
    node.has_children = false;
    node.user_tag = user_tag;

    if (node_count_ < kInlineNodes) {
      nodes_[node_count_] = node;
      links_[node_count_] = NodeLinks{};
      node_to_visible_[node_count_] = kInvalidVisibleIndex;
    } else {
      overflow_nodes_.push_back(node);
      overflow_links_.emplace_back();
      overflow_node_to_visible_.push_back(kInvalidVisibleIndex);
    }
    ++node_count_;

    if (parent == kInvalidNode) {
      if (first_root_ == kInvalidNode) {
        first_root_ = new_id;
        last_root_ = new_id;
      } else {
        linksMut(last_root_).next_sibling = new_id;
        linksMut(new_id).prev_sibling = last_root_;
        last_root_ = new_id;
      }
    } else {
      TreeNode* p_node = findNodeMut(parent);
      NodeLinks& p_links = linksMut(parent);
      p_node->has_children = true;
      if (p_links.first_child == kInvalidNode) {
        p_links.first_child = new_id;
        p_links.last_child = new_id;
      } else {
        linksMut(p_links.last_child).next_sibling = new_id;
        linksMut(new_id).prev_sibling = p_links.last_child;
        p_links.last_child = new_id;
      }
    }

    rebuildVisibleRows();
    syncScrollBar();
    redraw();
    return new_id;
  }

  void TreeView::clear() noexcept {
    node_count_ = 0;
    overflow_nodes_.clear();
    overflow_links_.clear();
    overflow_node_to_visible_.clear();
    node_to_visible_.fill(kInvalidVisibleIndex);
    invalidateRowCaches();
    first_root_ = kInvalidNode;
    last_root_ = kInvalidNode;
    visible_count_ = 0;
    overflow_visible_rows_.clear();
    selected_id_ = kInvalidNode;
    hovered_vis_row_ = std::nullopt;
    scroll_y_ = 0.0f;
    syncScrollBar();
    redraw();
  }

  TreeView& TreeView::setExpanded(TreeNodeId id, bool expanded) noexcept {
    TreeNode* node = findNodeMut(id);
    if (!node || !node->has_children || node->expanded == expanded) {
      return *this;
    }
    node->expanded = expanded;
    rebuildVisibleRows();
    syncScrollBar();
    redraw();
    if (on_toggle_) {
      on_toggle_(id, expanded);
    }
    return *this;
  }

  TreeView& TreeView::toggleExpanded(TreeNodeId id) noexcept {
    const TreeNode* node = findNode(id);
    if (!node || !node->has_children) {
      return *this;
    }
    return setExpanded(id, !node->expanded);
  }

  bool TreeView::isExpanded(TreeNodeId id) const noexcept {
    const TreeNode* node = findNode(id);
    return node ? node->expanded : false;
  }

  TreeView& TreeView::setSelected(TreeNodeId id) noexcept {
    if (id != kInvalidNode && findNode(id) == nullptr) {
      id = kInvalidNode;
    }
    if (selected_id_ != id) {
      selected_id_ = id;
      redraw();
    }
    return *this;
  }

  VisibleRow TreeView::visibleRowAt(std::size_t index) const noexcept {
    if (index >= visible_count_) {
      return VisibleRow{kInvalidNode, 0u};
    }
    if (index < kInlineVisible) {
      return visible_rows_[index];
    }
    return overflow_visible_rows_[index - kInlineVisible];
  }

  TreeView& TreeView::setRowHeight(float h) noexcept {
    const float next_h = std::max(1.0f, h);
    if (row_height_ != next_h) {
      row_height_ = next_h;
      syncScrollBar();
      redraw();
    }
    return *this;
  }

  TreeView& TreeView::setIndentWidth(float w) noexcept {
    const float next_w = std::max(4.0f, w);
    if (indent_width_ != next_w) {
      indent_width_ = next_w;
      redraw();
    }
    return *this;
  }

  float TreeView::totalContentHeight() const noexcept {
    return static_cast<float>(static_cast<double>(visible_count_) * static_cast<double>(row_height_));
  }

  float TreeView::maxScrollY() const noexcept {
    return detail::computeMaxScrollY(visible_count_, row_height_, bounds_.height);
  }

  float TreeView::contentWidth() const noexcept {
    const float sb_w = v_scroll_bar_.isActive() ? kScrollBarThickness : 0.0f;
    return std::max(0.0f, bounds_.width - sb_w);
  }

  void TreeView::syncScrollBar() noexcept {
    const float total_h = totalContentHeight();
    const float view_h = std::max(0.0f, bounds_.height);
    scroll_y_ = std::clamp(scroll_y_, 0.0f, maxScrollY());
    v_scroll_bar_.setViewPosition(total_h, view_h, scroll_y_);
  }

  TreeView& TreeView::setScrollY(float y) noexcept {
    const float clamped = std::clamp(y, 0.0f, maxScrollY());
    if (scroll_y_ != clamped) {
      scroll_y_ = clamped;
      syncScrollBar();
      redraw();
    }
    return *this;
  }

  void TreeView::scrollToVisibleIndex(std::size_t vis_index) noexcept {
    setScrollY(detail::computeScrollToRowY(vis_index, visible_count_, row_height_, bounds_.height, scroll_y_));
  }

  std::pair<std::size_t, std::size_t> TreeView::visibleViewportRange() const noexcept {
    const detail::VisibleRowRange range =
        detail::computeVisibleRowRange(visible_count_, row_height_, bounds_.height, static_cast<double>(scroll_y_));
    return {range.first, range.last};
  }

  TreeView& TreeView::setTheme(const WindowTheme& theme) noexcept {
    detail::applyVirtualDataTheme(theme, bg_color_, hover_bg_color_, selected_bg_color_, accent_color_, border_color_,
                                  text_color_, selected_text_color_);
    chevron_color_ = theme.text_muted;
    redraw();
    return *this;
  }

  void TreeView::onThemeChanged(const WindowTheme& theme) noexcept {
    setTheme(theme);
  }

  std::optional<std::size_t> TreeView::visibleRowIndexAt(Point pt) const noexcept {
    return detail::virtualRowIndexAt(bounds_, visible_count_, row_height_, scroll_y_, contentWidth(),
                                     v_scroll_bar_.isActive(), pt);
  }

  std::optional<std::size_t> TreeView::findVisibleIndexOfNode(TreeNodeId id) const noexcept {
    const uint32_t vis_idx = nodeVisibleIndex(id);
    if (vis_idx == kInvalidVisibleIndex || static_cast<std::size_t>(vis_idx) >= visible_count_) {
      return std::nullopt;
    }
    return static_cast<std::size_t>(vis_idx);
  }

  Bounds TreeView::chevronBoundsForRow(std::size_t vis_index, uint16_t depth) const noexcept {
    const float ry = bounds_.y + static_cast<float>(static_cast<double>(vis_index) * static_cast<double>(row_height_) -
                                                    static_cast<double>(scroll_y_));
    const float cx = bounds_.x + kPaddingX + static_cast<float>(depth) * indent_width_;
    return Bounds(cx, ry, kChevronSize, row_height_);
  }

  CursorStyle TreeView::cursorAt(Point pt) const noexcept {
    if (!isVisible() || !bounds_.contains(pt)) {
      return CursorStyle::Default;
    }
    if (v_scroll_bar_.isActive() && v_scroll_bar_.bounds().contains(pt)) {
      return CursorStyle::Default;
    }
    if (visibleRowIndexAt(pt).has_value()) {
      return CursorStyle::Pointer;
    }
    return CursorStyle::Default;
  }

  Point TreeView::preferredSize() const noexcept {
    const float w = (layout_params_.width_value > 0.0f) ? layout_params_.width_value : 260.0f;
    const float h = (layout_params_.height_value > 0.0f) ? layout_params_.height_value : 240.0f;
    return Point(w, h);
  }

  void TreeView::onLayout() noexcept {
    v_scroll_bar_.bounds(bounds_.right() - kScrollBarThickness, bounds_.y, kScrollBarThickness,
                         std::max(0.0f, bounds_.height));
    syncScrollBar();
  }

  bool TreeView::onTick(float dt) noexcept {
    return v_scroll_bar_.tick(dt);
  }

  void TreeView::selectAndNotify(TreeNodeId id) noexcept {
    if (id != kInvalidNode && findNode(id) == nullptr) {
      id = kInvalidNode;
    }
    const bool changed = (selected_id_ != id);
    selected_id_ = id;
    if (changed) {
      redraw();
      if (selected_id_ != kInvalidNode && on_select_) {
        on_select_(selected_id_);
      }
    }
  }

  void TreeView::draw(Canvas& canvas) {
    bool use_clip = false;
    Font active_font = font_override_ ? *font_override_ : Font{13.0f};
    if (!detail::beginVirtualDataDraw(visible_, canvas, active_font, bounds_, corner_radius_, bg_color_, border_color_,
                                      border_width_, use_clip)) {
      return;
    }

    const auto [first, last] = visibleViewportRange();
    const std::size_t vis_rows = (last > first) ? (last - first) : 0u;
    if (!row_draw_cb_ && vis_rows > 0) {
      ensureRowCacheCapacity(vis_rows);
    }
    const float row_w = contentWidth();
    const float rh = row_height_;

    for (std::size_t i = first; i < last; ++i) {
      const VisibleRow vr = visibleRowAt(i);
      const TreeNode* node = findNode(vr.id);
      if (!node) {
        continue;
      }

      const float ry = bounds_.y + static_cast<float>(static_cast<double>(i) * static_cast<double>(rh) -
                                                      static_cast<double>(scroll_y_));
      const Bounds row_bounds(bounds_.x, ry, row_w, rh);
      if (!row_bounds.intersects(bounds_)) {
        continue;
      }

      const bool selected = (selected_id_ == node->id);
      const bool hovered = hovered_vis_row_.has_value() && (*hovered_vis_row_ == i);

      if (row_draw_cb_) {
        row_draw_cb_(canvas, *node, vr.depth, row_bounds, selected, hovered);
      } else {
        detail::drawVirtualRowSelectionHighlight(canvas, row_bounds, selected, hovered, selected_bg_color_,
                                                 accent_color_, hover_bg_color_);

        const float x_start = bounds_.x + kPaddingX + static_cast<float>(vr.depth) * indent_width_;
        const float mid_y = row_bounds.y + row_bounds.height * 0.5f;

        if (node->has_children) {
          const float cx = x_start + kChevronSize * 0.5f;
          canvas.noBorder().noShadow().color(selected ? selected_text_color_ : chevron_color_);
          if (node->expanded) {
            canvas.triangle(Point(cx - 4.0f, mid_y - 2.5f), Point(cx + 4.0f, mid_y - 2.5f), Point(cx, mid_y + 3.5f));
          } else {
            canvas.triangle(Point(cx - 2.5f, mid_y - 4.0f), Point(cx + 3.5f, mid_y), Point(cx - 2.5f, mid_y + 4.0f));
          }
        }

        const float label_x = x_start + kChevronSize + 4.0f;
        const float label_w = std::max(0.0f, row_bounds.right() - label_x - kPaddingX);
        if (!node->label.empty() && label_w > 0.0f) {
          const Bounds text_b(label_x, row_bounds.y, label_w, row_bounds.height);
          canvas.noBorder()
              .noShadow()
              .color(selected ? selected_text_color_ : text_color_)
              .pooledText(rowCacheAt(i), node->label, active_font, text_b, Alignment::Left, WrapMode::None, true,
                          VerticalAlignment::Center);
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

  void TreeView::onEvent(const MouseEvent& event) {
    if (detail::handleVirtualWheelEvent(visible_, event, bounds_, maxScrollY(), scroll_y_, row_height_,
                                        [&](float next_y) noexcept {
                                          setScrollY(next_y);
                                          hovered_vis_row_ = visibleRowIndexAt(event.position);
                                        })) {
      return;
    }

    if (detail::routeScrollBarMouseEvent(v_scroll_bar_, *this, event)) {
      return;
    }

    if (event.type == MouseEventType::Move || event.type == MouseEventType::Enter) {
      const std::optional<std::size_t> next_hov = visibleRowIndexAt(event.position);
      if (hovered_vis_row_ != next_hov) {
        hovered_vis_row_ = next_hov;
        redraw();
      }
    } else if (event.type == MouseEventType::Exit) {
      if (hovered_vis_row_.has_value()) {
        hovered_vis_row_ = std::nullopt;
        redraw();
      }
    } else if (event.type == MouseEventType::Down && event.button == 0 && bounds_.contains(event.position)) {
      setFocused(true);
      if (const std::optional<std::size_t> vis_idx = visibleRowIndexAt(event.position)) {
        const VisibleRow vr = visibleRowAt(*vis_idx);
        const TreeNode* node = findNode(vr.id);
        if (node != nullptr) {
          const Bounds chev_b = chevronBoundsForRow(*vis_idx, vr.depth).expanded(2.0f, 0.0f);
          if (node->has_children && chev_b.contains(event.position)) {
            toggleExpanded(vr.id);
          } else {
            selectAndNotify(vr.id);
          }
          event.consumed = true;
        }
      }
    }
  }

  void TreeView::onEvent(const KeyEvent& event) {
    if (!visible_ || event.type != KeyEventType::Down || (parent_ != nullptr && !isFocused())) {
      return;
    }
    if (visible_count_ == 0) {
      return;
    }

    const std::optional<std::size_t> cur_vis = findVisibleIndexOfNode(selected_id_);
    const std::size_t page_rows =
        std::max<std::size_t>(1u, static_cast<std::size_t>(std::max(0.0f, bounds_.height) / row_height_));

    switch (event.key) {
      case Key::Up: {
        const std::size_t next_vis = cur_vis.has_value() ? ((*cur_vis > 0u) ? (*cur_vis - 1u) : 0u) : 0u;
        selectAndNotify(visibleRowAt(next_vis).id);
        scrollToVisibleIndex(next_vis);
        event.consumed = true;
        break;
      }
      case Key::Down: {
        const std::size_t next_vis = cur_vis.has_value() ? std::min(visible_count_ - 1u, *cur_vis + 1u) : 0u;
        selectAndNotify(visibleRowAt(next_vis).id);
        scrollToVisibleIndex(next_vis);
        event.consumed = true;
        break;
      }
      case Key::PageUp: {
        const std::size_t cur = cur_vis.value_or(0u);
        const std::size_t next_vis = (cur > page_rows) ? (cur - page_rows) : 0u;
        selectAndNotify(visibleRowAt(next_vis).id);
        scrollToVisibleIndex(next_vis);
        event.consumed = true;
        break;
      }
      case Key::PageDown: {
        const std::size_t cur = cur_vis.value_or(0u);
        const std::size_t next_vis = std::min(visible_count_ - 1u, cur + page_rows);
        selectAndNotify(visibleRowAt(next_vis).id);
        scrollToVisibleIndex(next_vis);
        event.consumed = true;
        break;
      }
      case Key::Home: {
        selectAndNotify(visibleRowAt(0u).id);
        scrollToVisibleIndex(0u);
        event.consumed = true;
        break;
      }
      case Key::End: {
        const std::size_t last = visible_count_ - 1u;
        selectAndNotify(visibleRowAt(last).id);
        scrollToVisibleIndex(last);
        event.consumed = true;
        break;
      }
      case Key::Right: {
        if (!cur_vis.has_value()) {
          selectAndNotify(visibleRowAt(0u).id);
          scrollToVisibleIndex(0u);
        } else {
          const VisibleRow cur_vr = visibleRowAt(*cur_vis);
          const TreeNode* node = findNode(cur_vr.id);
          if (node != nullptr && node->has_children) {
            if (!node->expanded) {
              setExpanded(node->id, true);
            } else if (*cur_vis + 1u < visible_count_ && visibleRowAt(*cur_vis + 1u).depth > cur_vr.depth) {
              selectAndNotify(visibleRowAt(*cur_vis + 1u).id);
              scrollToVisibleIndex(*cur_vis + 1u);
            }
          }
        }
        event.consumed = true;
        break;
      }
      case Key::Left: {
        if (cur_vis.has_value()) {
          const VisibleRow cur_vr = visibleRowAt(*cur_vis);
          const TreeNode* node = findNode(cur_vr.id);
          if (node != nullptr) {
            if (node->has_children && node->expanded) {
              setExpanded(node->id, false);
            } else if (node->parent != kInvalidNode) {
              selectAndNotify(node->parent);
              if (const auto parent_vis = findVisibleIndexOfNode(node->parent)) {
                scrollToVisibleIndex(*parent_vis);
              }
            }
          }
        }
        event.consumed = true;
        break;
      }
      case Key::Enter:
      case Key::Space: {
        if (const TreeNode* node = findNode(selected_id_)) {
          if (node->has_children) {
            toggleExpanded(node->id);
            event.consumed = true;
          }
        }
        break;
      }
      default:
        break;
    }
  }

}  // namespace reflet
