#pragma once

/// @file heat_map.h
/// @brief Zero-allocation 2D grid heat map widget with gradient lookup and run-length batched rendering.
/// @ingroup reflet_widgets_charts

#include <reflet_graphics/canvas/canvas.h>
#include <reflet_graphics/vector/gradient.h>
#include <reflet_ui/frame/frame.h>

#include <algorithm>
#include <array>
#include <cstddef>
#if __has_include(<mdspan>)
#include <mdspan>
#endif

namespace reflet {

  namespace detail {
#if defined(__cpp_lib_mdspan) && __cpp_lib_mdspan >= 202207L
    template <typename T, std::size_t Stride>
    using GridSpan2D = std::mdspan<T, std::extents<std::size_t, std::dynamic_extent, Stride>>;
#else
    template <typename T, std::size_t Stride>
    struct GridSpan2D {
      T* data{nullptr};
      std::size_t rows{0};

      constexpr GridSpan2D(T* ptr, std::size_t r) noexcept : data(ptr), rows(r) {
      }

      [[nodiscard]] constexpr T& at(std::size_t r, std::size_t c) const noexcept {
        return data[r * Stride + c];
      }
    };
#endif

    template <typename View>
    [[nodiscard]] constexpr decltype(auto) gridAt(const View& view, std::size_t r, std::size_t c) noexcept {
#if defined(__cpp_lib_mdspan) && __cpp_lib_mdspan >= 202207L
      return view[r, c];
#else
      return view.at(r, c);
#endif
    }
  }  // namespace detail

  /// @brief High-performance 2D Heat Map widget mapped through a zero-allocation Gradient.
  /// @ingroup reflet_widgets_charts
  template <std::size_t MaxCols = 32, std::size_t MaxRows = 32>
  class HeatMap final : public Frame {
   public:
    /// @brief Maximum supported column count.
    static constexpr std::size_t kMaxCols = MaxCols;
    /// @brief Maximum supported row count.
    static constexpr std::size_t kMaxRows = MaxRows;

    /// @brief Constructs a HeatMap with default 8x8 active grid and Viridis gradient.
    HeatMap() noexcept {
      bounds_ = {0.0f, 0.0f, 256.0f, 256.0f};
      gradient_ = DefaultGradient::viridis();
      grid_.fill(0.0f);
    }

    /// @brief Returns the compile-time static memory budget contribution.
    [[nodiscard]] static consteval BudgetContribution memoryContribution() noexcept {
      return BudgetContribution{.max_shapes = MaxCols * MaxRows};
    }

    /// @brief Returns the widget type name for diagnostics.
    REFLET_DEBUG_TYPE_NAME("HeatMap")

    /// @brief Renders the color-mapped grid with horizontal same-color run merging.
    void draw(Canvas& canvas) override;

    /// @brief Sets the active grid dimensions, clamped to `[MaxCols, MaxRows]`.
    HeatMap& setDimensions(std::size_t cols, std::size_t rows) noexcept {
      cols_ = std::min(cols, MaxCols);
      rows_ = std::min(rows, MaxRows);
      gradient_dirty_ = true;
      redraw();
      return *this;
    }

    /// @brief Sets the color gradient used to map normalized cell values `[0, 1]`.
    HeatMap& setGradient(DefaultGradient gradient) noexcept {
      gradient_ = gradient;
      gradient_dirty_ = true;
      redraw();
      return *this;
    }

    /// @brief Sets a normalized value `[0, 1]` at `(col, row)` and marks dirty if changed.
    HeatMap& set(std::size_t col, std::size_t row, float val) noexcept {
      if (col < cols_ && row < rows_) {
        const float clamped = std::clamp(val, 0.0f, 1.0f);
        float& cell = detail::gridAt(gridView(), row, col);
        if (cell != clamped) {
          cell = clamped;
          if (!gradient_dirty_) {
            detail::gridAt(colorView(), row, col) = gradient_.sample(clamped);
          }
          redraw();
        }
      }
      return *this;
    }

    /// @brief Returns the normalized cell value at `(col, row)` (0 if out of bounds).
    [[nodiscard]] float at(std::size_t col, std::size_t row) const noexcept {
      if (col < cols_ && row < rows_) {
        return detail::gridAt(gridView(), row, col);
      }
      return 0.0f;
    }

    /// @brief Returns the active column count.
    [[nodiscard]] std::size_t cols() const noexcept {
      return cols_;
    }
    /// @brief Returns the active row count.
    [[nodiscard]] std::size_t rows() const noexcept {
      return rows_;
    }

   private:
    [[nodiscard]] detail::GridSpan2D<float, MaxCols> gridView() noexcept {
      return detail::GridSpan2D<float, MaxCols>(grid_.data(), rows_);
    }
    [[nodiscard]] detail::GridSpan2D<const float, MaxCols> gridView() const noexcept {
      return detail::GridSpan2D<const float, MaxCols>(grid_.data(), rows_);
    }
    [[nodiscard]] detail::GridSpan2D<Color, MaxCols> colorView() const noexcept {
      return detail::GridSpan2D<Color, MaxCols>(cached_colors_.data(), rows_);
    }

    void rebuildColorCache() const noexcept {
      const auto grid = gridView();
      const auto colors = colorView();
      for (std::size_t r = 0; r < rows_; ++r) {
        for (std::size_t c = 0; c < cols_; ++c) {
          detail::gridAt(colors, r, c) = gradient_.sample(detail::gridAt(grid, r, c));
        }
      }
      gradient_dirty_ = false;
    }

    std::array<float, MaxCols * MaxRows> grid_{};
    mutable std::array<Color, MaxCols * MaxRows> cached_colors_{};
    std::size_t cols_{8};
    std::size_t rows_{8};
    DefaultGradient gradient_{};
    mutable bool gradient_dirty_{true};
  };

  template <std::size_t MaxCols, std::size_t MaxRows>
  void HeatMap<MaxCols, MaxRows>::draw(Canvas& canvas) {
    if (cols_ == 0 || rows_ == 0) {
      return;
    }

    if (gradient_dirty_) {
      rebuildColorCache();
    }

    const float x = bounds_.x;
    const float y = bounds_.y;
    const float cell_w = bounds_.width / static_cast<float>(cols_);
    const float cell_h = bounds_.height / static_cast<float>(rows_);

    const auto colors = colorView();
    canvas.noBorder().noShadow();
    for (std::size_t r = 0; r < rows_; ++r) {
      const float ry = y + static_cast<float>(r) * cell_h;
      std::size_t c = 0;
      while (c < cols_) {
        const Color color = detail::gridAt(colors, r, c);
        std::size_t run_end = c + 1;
        while (run_end < cols_ && detail::gridAt(colors, r, run_end) == color) {
          ++run_end;
        }
        canvas.color(color).rect(
            Bounds(x + static_cast<float>(c) * cell_w, ry, static_cast<float>(run_end - c) * cell_w, cell_h));
        c = run_end;
      }
    }
  }

  /// @brief Default 32x32 specialization of HeatMap.
  /// @ingroup reflet_widgets_charts
  using DefaultHeatMap = HeatMap<32, 32>;

}  // namespace reflet
