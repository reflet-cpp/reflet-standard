#pragma once

/// @file tree_view.h
/// @brief Virtualized hierarchical tree view widget with pre-order flat projection and integrated scrollbar.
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

  /// @brief Stable numeric identifier for a node inside a TreeView.
  /// @ingroup reflet_widgets_data
  using TreeNodeId = uint32_t;
  /// @brief Sentinel node ID representing an absent or root parent node.
  /// @ingroup reflet_widgets_data
  inline constexpr TreeNodeId kInvalidNode = 0xFFFFFFFFu;

  /// @brief Hierarchical node metadata stored in TreeView.
  /// @ingroup reflet_widgets_data
  struct TreeNode {
    TreeNodeId id{0};                 ///< Unique identifier assigned to this node
    TreeNodeId parent{kInvalidNode};  ///< Parent node ID, or `kInvalidNode` for top-level roots
    std::string_view label{};         ///< Display label (non-owning view)
    bool expanded{false};             ///< Whether child nodes are currently visible
    bool has_children{false};         ///< True if at least one child node is attached
    uint32_t user_tag{0};             ///< Optional caller-defined metadata tag
  };

  /// @brief Flattened visible row entry produced by TreeView's pre-order projection.
  /// @ingroup reflet_widgets_data
  struct VisibleRow {
    TreeNodeId id{0};   ///< Node identifier at this visible row
    uint16_t depth{0};  ///< Nesting depth starting at 0 for root nodes
  };

  /// @brief Virtualized hierarchical tree view with inline 128-node / 128-visible-row
  /// fast paths, dynamic overflow, cached flat projection, and zero-alloc draw().
  /// @ingroup reflet_widgets_data
  class TreeView final : public Frame {
   public:
    /// @brief Number of tree nodes stored inline before overflowing to heap storage.
    static constexpr std::size_t kInlineNodes = 128;
    /// @brief Number of flattened visible rows stored inline before overflowing.
    static constexpr std::size_t kInlineVisible = 128;
    /// @brief Number of preallocated visible row text-cache slots.
    static constexpr std::size_t kInlineRowCaches = 64;

    /// @brief Callback invoked when a tree node is selected.
    using SelectionCallback = Callback<void(TreeNodeId id)>;
    /// @brief Callback invoked when a node is expanded or collapsed.
    using ToggleCallback = Callback<void(TreeNodeId id, bool expanded)>;
    /// @brief Custom callback to render a single visible tree row.
    using RowDrawCallback = Callback<void(Canvas& canvas,
                                          const TreeNode& node,
                                          uint16_t depth,
                                          const Bounds& row_bounds,
                                          bool selected,
                                          bool hovered)>;

    /// @brief Constructs an empty TreeView with integrated vertical scrollbar.
    TreeView() noexcept;

    /// @brief Returns the compile-time static memory budget contribution.
    [[nodiscard]] static consteval BudgetContribution memoryContribution() noexcept {
      return StaticText::memoryContribution();
    }

    /// @brief Returns the widget type name for diagnostics.
    REFLET_DEBUG_TYPE_NAME("TreeView")

    /// @brief Inserts a new node under `parent` (`kInvalidNode` for root) and returns its ID.
    TreeNodeId addNode(TreeNodeId parent, std::string_view label, uint32_t user_tag = 0) noexcept;
    /// @brief Removes all nodes and resets selection/scroll state.
    void clear() noexcept;

    /// @brief Returns the total number of nodes in the tree.
    [[nodiscard]] std::size_t nodeCount() const noexcept {
      return node_count_;
    }
    /// @brief Looks up a node by ID, or returns nullptr if not found.
    [[nodiscard]] const TreeNode* findNode(TreeNodeId id) const noexcept;

    /// @brief Expands or collapses the node with `id` and rebuilds the visible projection.
    TreeView& setExpanded(TreeNodeId id, bool expanded) noexcept;
    /// @brief Toggles the expanded state of node `id`.
    TreeView& toggleExpanded(TreeNodeId id) noexcept;
    /// @brief Returns true if node `id` is currently expanded.
    [[nodiscard]] bool isExpanded(TreeNodeId id) const noexcept;

    /// @brief Selects the node with `id` (`kInvalidNode` clears selection).
    TreeView& setSelected(TreeNodeId id) noexcept;
    /// @brief Returns the currently selected node ID, or `kInvalidNode`.
    [[nodiscard]] TreeNodeId selectedNode() const noexcept {
      return selected_id_;
    }

    /// @brief Returns the number of rows currently visible in the expanded projection.
    [[nodiscard]] std::size_t visibleRowCount() const noexcept {
      return visible_count_;
    }
    /// @brief Returns the flattened VisibleRow entry at `index`.
    [[nodiscard]] VisibleRow visibleRowAt(std::size_t index) const noexcept;

    /// @brief Sets the fixed pixel height of each row.
    TreeView& setRowHeight(float h) noexcept;
    /// @brief Returns the fixed pixel height of each row.
    [[nodiscard]] float rowHeight() const noexcept {
      return row_height_;
    }

    /// @brief Sets the per-depth horizontal indentation in pixels.
    TreeView& setIndentWidth(float w) noexcept;
    /// @brief Returns the per-depth horizontal indentation in pixels.
    [[nodiscard]] float indentWidth() const noexcept {
      return indent_width_;
    }

    /// @brief Sets the vertical scroll offset in pixels, clamped to valid range.
    TreeView& setScrollY(float y) noexcept;
    /// @brief Returns the current vertical scroll offset in pixels.
    [[nodiscard]] float scrollY() const noexcept {
      return scroll_y_;
    }
    /// @brief Returns the half-open `[first, last)` range of visible rows in the viewport.
    [[nodiscard]] std::pair<std::size_t, std::size_t> visibleViewportRange() const noexcept;

    /// @brief Sets the font used for node label rendering.
    TreeView& setFont(const Font& font) noexcept {
      if (font_override_) {
        *font_override_ = font;
      } else {
        static_cast<void>(font_override_.ensure(font));
      }
      redraw();
      return *this;
    }

    /// @brief Applies system theme colors to the tree background, rows, and chevrons.
    TreeView& setTheme(const WindowTheme& theme) noexcept;
    /// @brief Updates tree colors when the host theme changes.
    void onThemeChanged(const WindowTheme& theme) noexcept override;

    /// @brief Registers a callback invoked when a node is selected.
    TreeView& setOnSelect(SelectionCallback cb) noexcept {
      on_select_ = std::move(cb);
      return *this;
    }

    /// @brief Registers a callback invoked when a node is expanded or collapsed.
    TreeView& setOnToggle(ToggleCallback cb) noexcept {
      on_toggle_ = std::move(cb);
      return *this;
    }

    /// @brief Registers a custom row draw callback overriding default label rendering.
    TreeView& setRowDrawCallback(RowDrawCallback cb) noexcept {
      row_draw_cb_ = std::move(cb);
      redraw();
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

    /// @brief Returns true when visible to allow keyboard tree navigation.
    [[nodiscard]] bool isFocusable() const noexcept override {
      return isVisible();
    }
    /// @brief Returns pointer cursor over interactive rows/chevrons or default cursor.
    [[nodiscard]] CursorStyle cursorAt(Point pt) const noexcept override;
    /// @brief Returns the preferred dimensions of the tree view.
    [[nodiscard]] Point preferredSize() const noexcept override;

    /// @brief Updates scrollbar bounds and scroll clamping after layout changes.
    void onLayout() noexcept override;
    /// @brief Advances scrollbar animations by `dt` seconds.
    bool onTick(float dt) noexcept override;
    /// @brief Renders the tree background, visible rows, disclosure chevrons, and scrollbar.
    void draw(Canvas& canvas) override;
    /// @brief Handles row selection, chevron expand/collapse, double-click, and wheel scroll.
    void onEvent(const MouseEvent& event) override;
    /// @brief Handles Up/Down/Left/Right/Enter/Home/End keyboard tree navigation.
    void onEvent(const KeyEvent& event) override;

   private:
    struct NodeLinks {
      TreeNodeId first_child{kInvalidNode};
      TreeNodeId last_child{kInvalidNode};
      TreeNodeId prev_sibling{kInvalidNode};
      TreeNodeId next_sibling{kInvalidNode};
    };

    static constexpr float kScrollBarThickness = 12.0f;
    static constexpr float kDefaultRowHeight = 28.0f;
    static constexpr float kDefaultIndentWidth = 18.0f;
    static constexpr float kPaddingX = 8.0f;
    static constexpr float kChevronSize = 16.0f;

    void onVScroll(float pos) noexcept;

    [[nodiscard]] TreeNode* findNodeMut(TreeNodeId id) noexcept;
    [[nodiscard]] NodeLinks& linksMut(TreeNodeId id) noexcept;
    [[nodiscard]] const NodeLinks& linksAt(TreeNodeId id) const noexcept;
    void pushVisibleRow(VisibleRow row) noexcept;
    void rebuildVisibleRows() noexcept;
    void setNodeVisibleIndex(TreeNodeId id, uint32_t vis_index) noexcept;
    [[nodiscard]] uint32_t nodeVisibleIndex(TreeNodeId id) const noexcept;
    void ensureRowCacheCapacity(std::size_t visible_rows) const noexcept;
    [[nodiscard]] TextCacheHandle& rowCacheAt(std::size_t vis_index) const noexcept;
    void invalidateRowCaches() noexcept;

    [[nodiscard]] float totalContentHeight() const noexcept;
    [[nodiscard]] float contentWidth() const noexcept;
    [[nodiscard]] float maxScrollY() const noexcept;
    [[nodiscard]] std::optional<std::size_t> visibleRowIndexAt(Point pt) const noexcept;
    [[nodiscard]] std::optional<std::size_t> findVisibleIndexOfNode(TreeNodeId id) const noexcept;
    [[nodiscard]] Bounds chevronBoundsForRow(std::size_t vis_index, uint16_t depth) const noexcept;

    void syncScrollBar() noexcept;
    void scrollToVisibleIndex(std::size_t vis_index) noexcept;
    void selectAndNotify(TreeNodeId id) noexcept;

    std::array<TreeNode, kInlineNodes> nodes_{};
    std::vector<TreeNode> overflow_nodes_{};
    std::array<NodeLinks, kInlineNodes> links_{};
    std::vector<NodeLinks> overflow_links_{};
    std::size_t node_count_{0};
    TreeNodeId first_root_{kInvalidNode};
    TreeNodeId last_root_{kInvalidNode};

    std::array<VisibleRow, kInlineVisible> visible_rows_{};
    std::vector<VisibleRow> overflow_visible_rows_{};
    std::size_t visible_count_{0};

    static constexpr uint32_t kInvalidVisibleIndex = 0xFFFFFFFFu;
    std::array<uint32_t, kInlineNodes> node_to_visible_{};
    std::vector<uint32_t> overflow_node_to_visible_{};

    mutable std::array<TextCacheHandle, kInlineRowCaches> inline_row_caches_{};
    mutable std::vector<TextCacheHandle> overflow_row_caches_{};
    mutable std::size_t row_cache_slots_{0};

    ScrollBar v_scroll_bar_{ScrollBarOrientation::Vertical};

    TreeNodeId selected_id_{kInvalidNode};
    std::optional<std::size_t> hovered_vis_row_{std::nullopt};
    float row_height_{kDefaultRowHeight};
    float indent_width_{kDefaultIndentWidth};
    float scroll_y_{0.0f};

    mutable LazyPtr<Font> font_override_{};
    Color bg_color_{palette::kSurfacePanel};
    Color hover_bg_color_{palette::kSurfaceHover};
    Color selected_bg_color_{palette::kAccentPrimary.withAlpha(0.20f)};
    Color accent_color_{palette::kAccentPrimary};
    Color border_color_{palette::kBorderSubtle};
    Color chevron_color_{palette::kTextSecondary};
    Color text_color_{palette::kTextPrimary};
    Color selected_text_color_{palette::kTextBright};
    float border_width_{1.0f};
    float corner_radius_{radii::kControl};

    SelectionCallback on_select_{};
    ToggleCallback on_toggle_{};
    RowDrawCallback row_draw_cb_{};
  };

}  // namespace reflet
