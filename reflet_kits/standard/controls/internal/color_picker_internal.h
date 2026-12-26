#pragma once

#include <reflet_graphics/canvas/canvas.h>
#include <reflet_graphics/color/theme.h>
#include <reflet_kits/standard/controls/color_picker.h>

#include <algorithm>
#include <array>
#include <charconv>
#include <cmath>
#include <cstddef>
#include <string_view>

namespace reflet::color_picker_detail {

  inline constexpr std::array<Color, 16> kPresetColors = {
      Color(255, 69, 58, 255),   Color(255, 122, 47, 255),  Color(255, 190, 46, 255),  Color(48, 209, 88, 255),
      Color(34, 211, 238, 255),  Color(2, 134, 255, 255),   Color(124, 92, 255, 255),  Color(244, 63, 142, 255),
      Color(255, 138, 128, 255), Color(255, 179, 107, 255), Color(255, 224, 102, 255), Color(110, 231, 183, 255),
      Color(125, 211, 252, 255), Color(167, 139, 250, 255), Color(226, 232, 240, 255), Color(255, 255, 255, 255),
  };

  inline constexpr std::size_t kPresetColumns = 8;
  inline constexpr std::size_t kPresetRows = 2;
  inline constexpr float kSvThumbRadius = 7.5f;
  inline constexpr float kSvThumbMargin = 5.0f;
  inline constexpr float kBarThumbMargin = 2.2f;
  inline constexpr float kCheckerSizeAlpha = 5.5f;
  inline constexpr float kCheckerSizeSwatch = 6.0f;
  inline constexpr float kCheckerSizeHeader = 4.0f;
  inline constexpr float kSwatchRadius = 7.0f;
  inline constexpr float kHeaderSwatchRadius = 5.0f;
  inline constexpr float kPresetTileRadius = 5.0f;
  inline constexpr float kPopupAnimSpeed = 20.0f;

  std::size_t formatHexColor(char* buf, std::size_t cap, Color c, bool include_alpha) noexcept;
  std::size_t formatPercent(char* buf, std::size_t cap, int pct) noexcept;
  std::size_t formatHeaderLabel(char* buf, std::size_t cap, Color c, bool alpha_enabled, int pct) noexcept;
  std::size_t formatRgb(char* buf, std::size_t cap, Color c) noexcept;
  std::size_t formatThreeIntsPercent(char* buf, std::size_t cap, int a, int b, int c) noexcept;
  bool parseHexColor(std::string_view text, bool alpha_enabled, Color& out_color) noexcept;
  bool parseTriplet(std::string_view text, std::array<int, 3>& out_vals) noexcept;
  constexpr void hsvToHsl(float /*h*/, float s, float v, float& out_s, float& out_l) noexcept {
    out_l = v * (1.0f - s * 0.5f);
    if (out_l <= 0.0001f || out_l >= 0.9999f) {
      out_s = 0.0f;
    } else {
      out_s = (v - out_l) / std::min(out_l, 1.0f - out_l);
    }
  }
  constexpr void hslToHsv(float /*h*/, float s, float l, float& out_s, float& out_v) noexcept {
    out_v = l + s * std::min(l, 1.0f - l);
    out_s = (out_v <= 0.0001f) ? 0.0f : 2.0f * (1.0f - l / out_v);
  }
  void drawCheckerboard(Canvas& canvas,
                        const Bounds& rect,
                        float cell_size,
                        float radius,
                        float alpha_scale,
                        Color dark_c,
                        Color light_c) noexcept;
  void drawSleekThumb(Canvas& canvas, Point center, float radius, Color fill_color, float alpha_scale) noexcept;

}  // namespace reflet::color_picker_detail
