#pragma once

/// @file virtual_list_view.h
/// @brief O(1) virtualized vertical list view widget with integrated scrollbar and keyboard/touch navigation.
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
#include <reflet_kits/foundation/scrolling/scroll_physics.h>
#include <reflet_ui/frame/frame.h>

#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <string_view>
#include <utility>
#include <vector>

namespace reflet {

  /// @brief O(1) virtualized vertical list view with integrated scrollbar,
  /// keyboard navigation, double-click activation, and zero-alloc draw().
  /// @ingroup reflet_widgets_data
  class VirtualListView final : public Frame {
   public:
    /// @brief Number of preallocated visible row text-cache slots.
    static constexpr std::size_t kInlineRowCaches = 64;

    /// @brief Custom callback to draw an individual list row.
    using RowDrawCallback =
        Callback<void(Canvas& canvas, std::size_t index, const Bounds& row_bounds, bool selected, bool hovered)>;
    /// @brief Callback returning the display label for row `index`.
    using LabelProvider = Callback<std::string_view(std::size_t index)>;
    /// @brief Callback invoked on row selection or double-click activation.
    using SelectionCallback = Callback<void(std::size_t index)>;
    /// @brief Optional callback returning a stable identity key for row `index` (UI33/UI34).
    using KeyProvider = Callback<uint64_t(std::size_t index)>;

    /// @brief Saved top-visible-row scroll anchor for variable-height updates (UI34).
    struct ScrollAnchor {
      std::size_t index{0u};
      uint64_t key{0u};
      float offset_px{0.0f};
      bool has_key{false};
      bool valid{false};
    };

    /// @brief Constructs an empty VirtualListView with integrated vertical scrollbar.
    VirtualListView() noexcept;
    /// @brief Destroys the VirtualListView and any optional variable-height Fenwick state.
    ~VirtualListView() noexcept override;

    /// @brief Returns the compile-time static memory budget contribution.
    [[nodiscard]] static consteval BudgetContribution memoryContribution() noexcept {
      return StaticText::memoryContribution();
    }

    /// @brief Returns the widget type name for diagnostics.
    REFLET_DEBUG_TYPE_NAME("VirtualListView")

    /// @brief Sets the total number of virtualized items in the list.
    VirtualListView& setItemCount(std::size_t count) noexcept;
    /// @brief Returns the total number of items.
    [[nodiscard]] std::size_t itemCount() const noexcept {
      return item_count_;
    }

    /// @brief Sets the default/fixed pixel height of each row.
    VirtualListView& setRowHeight(float h) noexcept;
    /// @brief Returns the default/fixed pixel height of each row.
    [[nodiscard]] float rowHeight() const noexcept {
      return row_height_;
    }

    /// @brief Enables or disables O(log N) Fenwick-tree variable row heights (0 B overhead when disabled).
    VirtualListView& setVariableRowHeights(bool enabled) noexcept;
    /// @brief Updates the height of a single row in O(log N) (lazily enables variable-height mode).
    VirtualListView& setRowHeightAt(std::size_t index, float height) noexcept;
    /// @brief Returns the pixel height of row @p index (or default `rowHeight()` when uniform).
    [[nodiscard]] float rowHeightAt(std::size_t index) const noexcept;
    /// @brief Returns true when variable row-height Fenwick mode is active.
    [[nodiscard]] bool hasVariableRowHeights() const noexcept {
      return var_heights_ != nullptr;
    }

    /// @brief Sets the selected item index (`std::nullopt` clears selection).
    VirtualListView& setSelectedIndex(std::optional<std::size_t> index) noexcept;
    /// @brief Returns the currently selected item index, if any.
    [[nodiscard]] std::optional<std::size_t> selectedIndex() const noexcept {
      return selected_index_;
    }

    /// @brief Returns the currently hovered item index, if any.
    [[nodiscard]] std::optional<std::size_t> hoveredIndex() const noexcept {
      return hovered_index_;
    }

    /// @brief Scrolls the viewport minimally so `index` is visible.
    VirtualListView& scrollToIndex(std::size_t index) noexcept;
    /// @brief Sets the vertical scroll offset in pixels, clamped to `[0, maxScrollY()]`.
    VirtualListView& setScrollY(float y) noexcept;
    /// @brief Returns the current vertical scroll offset in pixels.
    [[nodiscard]] float scrollY() const noexcept {
      return scroll_y_;
    }
    /// @brief Returns the maximum vertical scroll offset in pixels.
    [[nodiscard]] float maxScrollY() const noexcept;

    /// @brief Returns the half-open `[first, last)` range of rows visible in the viewport.
    [[nodiscard]] std::pair<std::size_t, std::size_t> visibleRange() const noexcept;

    /// @brief Enables or disables alternating zebra-stripe row backgrounds.
    VirtualListView& setAlternatingRows(bool enabled) noexcept {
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

    /// @brief Sets the container border corner radius in pixels.
    VirtualListView& setCornerRadius(float radius) noexcept {
      const float next = (radius < 0.0f) ? 0.0f : radius;
      if (corner_radius_ != next) {
        corner_radius_ = next;
        redraw();
      }
      return *this;
    }

    /// @brief Sets the font used for default label rendering.
    VirtualListView& setFont(const Font& font) noexcept {
      if (font_override_) {
        *font_override_ = font;
      } else {
        static_cast<void>(font_override_.ensure(font));
      }
      redraw();
      return *this;
    }

    /// @brief Applies system theme colors to the list background and row states.
    VirtualListView& setTheme(const WindowTheme& theme) noexcept;
    /// @brief Updates list colors when the host theme changes.
    void onThemeChanged(const WindowTheme& theme) noexcept override;

    /// @brief Registers a custom row draw callback overriding default label rendering.
    VirtualListView& setRowDrawCallback(RowDrawCallback cb) noexcept {
      row_draw_cb_ = std::move(cb);
      redraw();
      return *this;
    }

    /// @brief Registers a label provider callback for default row text rendering.
    VirtualListView& setLabelProvider(LabelProvider cb) noexcept {
      label_provider_ = std::move(cb);
      redraw();
      return *this;
    }

    /// @brief Registers a callback invoked when the selected row changes.
    VirtualListView& setOnSelect(SelectionCallback cb) noexcept {
      on_select_ = std::move(cb);
      return *this;
    }

    /// @brief Registers a callback invoked when a row is double-clicked or activated via Enter.
    VirtualListView& setOnDoubleClick(SelectionCallback cb) noexcept {
      on_double_click_ = std::move(cb);
      return *this;
    }

    /// @brief Registers an optional stable row-key provider preserving selection across edits/reorders (UI33).
    VirtualListView& setKeyProvider(KeyProvider cb) noexcept {
      key_provider_ = std::move(cb);
      if (key_provider_ && selected_index_.has_value() && *selected_index_ < item_count_) {
        selected_key_ = key_provider_(*selected_index_);
      } else if (!key_provider_) {
        selected_key_.reset();
      }
      return *this;
    }

    /// @brief Returns the currently selected stable row key when a `KeyProvider` is bound.
    [[nodiscard]] std::optional<uint64_t> selectedKey() const noexcept {
      return selected_key_;
    }

    /// @brief Reconciles `selected_index_` against `selected_key_` after insert/delete/sort/filter (UI33).
    /// Returns true if the selected item is still present.
    bool reconcileSelectionByKey() noexcept;

    /// @brief Captures the top visible row and pixel offset for anchor-preserving updates (UI34).
    [[nodiscard]] ScrollAnchor captureScrollAnchor() const noexcept;

    /// @brief Restores scroll position from a previously captured `ScrollAnchor` (UI34).
    VirtualListView& restoreScrollAnchor(const ScrollAnchor& anchor) noexcept;

    /// @brief Returns a mutable reference to the vertical ScrollBar.
    [[nodiscard]] ScrollBar& verticalScrollBar() noexcept {
      return v_scroll_bar_;
    }
    /// @brief Returns a const reference to the vertical ScrollBar.
    [[nodiscard]] const ScrollBar& verticalScrollBar() const noexcept {
      return v_scroll_bar_;
    }

    /// @brief Configures the AndroidX Compose spline fling physics parameters.
    VirtualListView& setFlingConfig(const SplineFlingConfig& config) noexcept {
      fling_calculator_.setConfig(config);
      return *this;
    }
    /// @brief Returns the active `AndroidFlingCalculator` instance.
    [[nodiscard]] const AndroidFlingCalculator& flingCalculator() const noexcept {
      return fling_calculator_;
    }
    /// @brief Configures overscroll behavior when dragging or flinging past list bounds.
    VirtualListView& setOverscrollMode(ScrollOverscrollMode mode) noexcept {
      overscroll_mode_ = mode;
      return *this;
    }
    /// @brief Attaches an optional external `ScrollOverscrollEffect`.
    VirtualListView& setOverscrollEffect(ScrollOverscrollEffect* effect) noexcept {
      overscroll_effect_ = effect;
      if (overscroll_effect_ != nullptr) {
        overscroll_effect_->setViewportSize(bounds_.width, bounds_.height);
      }
      return *this;
    }
    /// @brief Stops any active touch fling immediately.
    void stopFling() noexcept {
      flinging_ = false;
      fling_velocity_y_ = 0.0f;
      fling_elapsed_s_ = 0.0f;
    }
    /// @brief Returns true while a fling deceleration animation is running.
    [[nodiscard]] bool isFlinging() const noexcept {
      return flinging_;
    }

    /// @brief Returns true when visible to allow keyboard list navigation.
    [[nodiscard]] bool isFocusable() const noexcept override {
      return isVisible();
    }
    /// @brief Returns pointer cursor over interactive rows or default cursor.
    [[nodiscard]] CursorStyle cursorAt(Point pt) const noexcept override;
    /// @brief Returns the preferred dimensions of the list view.
    [[nodiscard]] Point preferredSize() const noexcept override;

    /// @brief Updates scrollbar bounds and scroll clamping after layout changes.
    void onLayout() noexcept override;
    /// @brief Advances scrollbar animations by `dt` seconds.
    bool onTick(float dt) noexcept override;
    /// @brief Renders the list background, visible rows, and scrollbar.
    void draw(Canvas& canvas) override;
    /// @brief Handles row hover, click selection, double-click, and wheel scrolling.
    void onEvent(const MouseEvent& event) override;
    /// @brief Handles touch tap selection and touch drag scrolling.
    void onEvent(const TouchEvent& event) override;
    /// @brief Handles Up/Down/PageUp/PageDown/Home/End/Enter keyboard navigation.
    void onEvent(const KeyEvent& event) override;

   private:
    static constexpr float kScrollBarThickness = 12.0f;
    static constexpr float kDefaultRowHeight = 32.0f;
    static constexpr float kRowTextPadX = 10.0f;
    static constexpr uint64_t kDoubleClickWindowMs = 400;
    static constexpr float kDoubleClickDistSq = 36.0f;

    void onVScroll(float pos) noexcept;

    [[nodiscard]] float totalContentHeight() const noexcept;
    [[nodiscard]] float contentWidth() const noexcept;
    [[nodiscard]] std::optional<std::size_t> rowIndexAt(Point pt) const noexcept;
    void syncScrollBar() noexcept;
    void resetVelocityTracker(float y, double time_ms) noexcept;
    void pushVelocitySample(float y, double time_ms) noexcept;
    [[nodiscard]] float computeFlingVelocityY() const noexcept;
    void applyScrollDelta(float dy) noexcept;
    [[nodiscard]] bool canOverscrollY() const noexcept;
    void selectAndNotify(std::optional<std::size_t> index) noexcept;
    void updateHoverFromPoint(Point pt) noexcept;

    void ensureRowCacheCapacity(std::size_t visible_rows) const noexcept;
    [[nodiscard]] TextCacheHandle& rowCacheAt(std::size_t index) const noexcept;

    struct VariableHeightState;
    struct VelocitySample {
      float y{0.0f};
      double time_ms{0.0};
    };
    static constexpr std::size_t kVelocitySamples = 16u;
    static constexpr float kMinFlingVelocity = 50.0f;
    static constexpr float kMaxFlingVelocity = 8000.0f;

    ScrollBar v_scroll_bar_{ScrollBarOrientation::Vertical};
    AndroidFlingCalculator fling_calculator_{};
    ScrollOverscrollMode overscroll_mode_{ScrollOverscrollMode::IfContentScrolls};
    ScrollOverscrollEffect* overscroll_effect_{nullptr};
    std::array<VelocitySample, kVelocitySamples> vel_samples_{};
    std::size_t vel_head_{0u};
    std::size_t vel_count_{0u};
    bool flinging_{false};
    float fling_start_y_{0.0f};
    float fling_velocity_y_{0.0f};
    float fling_elapsed_s_{0.0f};
    float overscroll_offset_y_{0.0f};
    mutable std::array<TextCacheHandle, kInlineRowCaches> inline_row_caches_{};
    mutable std::vector<TextCacheHandle> overflow_row_caches_{};
    mutable std::size_t row_cache_slots_{0};
    std::unique_ptr<VariableHeightState> var_heights_{};
    std::size_t item_count_{0};
    float row_height_{kDefaultRowHeight};
    float scroll_y_{0.0f};
    std::optional<std::size_t> selected_index_{std::nullopt};
    std::optional<uint64_t> selected_key_{std::nullopt};
    std::optional<std::size_t> hovered_index_{std::nullopt};
    std::optional<std::size_t> pressed_index_{std::nullopt};
    std::optional<uint64_t> pressed_key_{std::nullopt};

    mutable LazyPtr<Font> font_override_{};
    Color bg_color_{palette::kSurfacePanel};
    Color alt_row_bg_color_{palette::kSurfaceBase};
    Color hover_bg_color_{palette::kSurfaceHover};
    Color selected_bg_color_{palette::kAccentPrimary.withAlpha(0.20f)};
    Color accent_color_{palette::kAccentPrimary};
    Color border_color_{palette::kBorderSubtle};
    Color text_color_{palette::kTextPrimary};
    Color selected_text_color_{palette::kTextBright};
    float border_width_{1.0f};
    float corner_radius_{radii::kControl};
    bool alternating_rows_{true};

    bool has_last_click_{false};
    std::size_t last_click_index_{0};
    std::chrono::steady_clock::time_point last_click_time_{};
    Point last_click_pos_{};
    bool touch_scrolling_{false};
    Point last_touch_pos_{};

    RowDrawCallback row_draw_cb_{};
    LabelProvider label_provider_{};
    KeyProvider key_provider_{};
    SelectionCallback on_select_{};
    SelectionCallback on_double_click_{};
  };

}  // namespace reflet
