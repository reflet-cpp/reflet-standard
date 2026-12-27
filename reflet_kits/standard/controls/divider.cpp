#include <reflet_kits/foundation/primitives/text_measure.h>
#include <reflet_kits/standard/controls/divider.h>

#include <algorithm>

namespace reflet {

  void Divider::draw(Canvas& canvas) {
    const float mid_y = bounds_.y + bounds_.height * 0.5f;

    if (label_.empty()) {
      canvas.color(line_color_).line(Point(bounds_.x, mid_y), Point(bounds_.right(), mid_y), thickness_);
      return;
    }

    Font active_font = font_override_ ? *font_override_ : Font{12.0f};
    const float fsize = active_font.size();
    const FontAtlas* fatlas = active_font.atlas();
    if (label_width_dirty_ || cached_font_size_ != fsize || cached_font_atlas_ != fatlas) {
      label_width_ = measureUtf8Width(active_font, label_);
      cached_font_size_ = fsize;
      cached_font_atlas_ = fatlas;
      label_width_dirty_ = false;
    }
    const float half_span = label_width_ * 0.5f + text_gap_;
    const float mid_x = bounds_.x + bounds_.width * 0.5f;
    const float left_end = std::max(bounds_.x, mid_x - half_span);
    const float right_start = std::min(bounds_.right(), mid_x + half_span);

    canvas.color(line_color_);
    if (left_end > bounds_.x) {
      canvas.line(Point(bounds_.x, mid_y), Point(left_end, mid_y), thickness_);
    }
    if (bounds_.right() > right_start) {
      canvas.line(Point(right_start, mid_y), Point(bounds_.right(), mid_y), thickness_);
    }

    canvas.color(text_color_)
        .pooledText(label_cache_, label_, active_font, bounds_, Alignment::Center, WrapMode::None, true,
                    VerticalAlignment::Center);
  }

}  // namespace reflet
