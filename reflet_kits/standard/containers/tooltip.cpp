#include <reflet_kits/standard/containers/internal/popup_menu_helpers.h>
#include <reflet_kits/standard/containers/tooltip.h>

#include <cmath>

namespace reflet {

  SystemTooltip::SystemTooltip() noexcept {
    popover_.focusable(false)
        .autoDismissOutside(false)
        .placement(placement_)
        .overflowMode(overflow_mode_)
        .gap(gap_)
        .cornerRadius(corner_radius_)
        .surfaceColor(surface_color_, border_color_, border_width_)
        .shadow(10.0f, Color(0, 0, 0, 100))
        .title("RefletTooltip");
  }

  SystemTooltip::~SystemTooltip() noexcept {
    hide();
    if (popover_.contentFrame() == this) {
      popover_.contentFrame(nullptr);
    }
  }

  SystemTooltip& SystemTooltip::setTitle(std::string_view title) noexcept {
    detail::copyFixedString(title_.data(), title_.size(), title_len_, title);
    redraw();
    return *this;
  }

  SystemTooltip& SystemTooltip::setText(std::string_view text) noexcept {
    detail::copyFixedString(text_.data(), text_.size(), text_len_, text);
    redraw();
    return *this;
  }

  SystemTooltip& SystemTooltip::contentFrame(Frame* f) noexcept {
    detail::replaceChildSlot(*this, content_frame_, f);
    return *this;
  }

  SystemTooltip& SystemTooltip::setTheme(const WindowTheme& theme) noexcept {
    const bool light = (theme.appearance == ThemeAppearance::Light);
    surface_color_ = light ? Color(252, 252, 254, 248)
                           : theme.window_bg.interpolateWith(Color(16, 16, 20, 255), 0.35f).withAlpha(0.96f);
    border_color_ = theme.text_primary.withAlpha(light ? 0.14f : 0.12f);
    title_color_ = theme.text_primary;
    text_color_ = theme.text_muted;
    popover_.setTheme(theme);
    redraw();
    return *this;
  }

  void SystemTooltip::onThemeChanged(const WindowTheme& theme) noexcept {
    setTheme(theme);
  }

  float SystemTooltip::measureLineWidth(std::string_view sv, Font& font) const noexcept {
    return detail::measureControlLabelWidth(sv, font);
  }

  float SystemTooltip::estimateWrappedHeight(std::string_view sv, Font& font, float avail_w) const noexcept {
    if (sv.empty()) {
      return 0.0f;
    }
    const float line_h = font.valid() ? font.lineHeight() : (font.size() * 1.3f);
    const float total_w = measureLineWidth(sv, font);
    if (avail_w <= 0.0f || total_w <= avail_w) {
      std::size_t lines = 1;
      for (char ch : sv) {
        if (ch == '\n') {
          ++lines;
        }
      }
      return static_cast<float>(lines) * line_h;
    }
    const std::size_t lines = static_cast<std::size_t>(std::ceil(total_w / avail_w));
    return static_cast<float>(std::max<std::size_t>(1, lines)) * line_h;
  }

  Point SystemTooltip::preferredSize() const noexcept {
    if (content_frame_ != nullptr) {
      const Point cp = content_frame_->preferredSize();
      const float cw = cp.x > 0.0f ? cp.x : (content_frame_->width() > 0.0f ? content_frame_->width() : 180.0f);
      const float ch = cp.y > 0.0f ? cp.y : (content_frame_->height() > 0.0f ? content_frame_->height() : 64.0f);
      return Point(cw + padding_.horizontal(), ch + padding_.vertical());
    }

    Font title_font = title_font_override_ ? *title_font_override_ : Font{13.0f};
    Font body_font = body_font_override_ ? *body_font_override_ : Font{12.0f};
    const float title_w = title_len_ > 0 ? measureLineWidth(title(), title_font) : 0.0f;
    const float text_w = text_len_ > 0 ? measureLineWidth(text(), body_font) : 0.0f;
    const float inner_max_w = std::max(40.0f, max_width_ - padding_.horizontal());
    const float content_w = std::min(inner_max_w, std::max(title_w, text_w));

    float content_h = 0.0f;
    if (title_len_ > 0) {
      content_h += title_font.valid() ? title_font.lineHeight() : (title_font.size() * 1.25f);
    }
    if (title_len_ > 0 && text_len_ > 0) {
      content_h += 3.0f;
    }
    if (text_len_ > 0) {
      content_h += estimateWrappedHeight(text(), body_font, std::max(content_w, 40.0f));
    }

    const float total_w = std::max(48.0f, content_w + padding_.horizontal());
    const float total_h = std::max(26.0f, content_h + padding_.vertical());
    return Point(total_w, total_h);
  }

  Frame& SystemTooltip::removeChild(Frame* child) noexcept {
    if (child != nullptr && child == content_frame_) {
      content_frame_ = nullptr;
    }
    return Frame::removeChild(child);
  }

  void SystemTooltip::onLayout() noexcept {
    if (content_frame_ != nullptr && content_frame_->isVisible()) {
      content_frame_->bounds(padding_.inset(bounds_));
      content_frame_->performLayout();
    }
  }

  bool SystemTooltip::showFor(const Bounds& local_anchor, Frame* host) noexcept {
    Frame* resolved_host = host != nullptr ? host : host_;
    const Point pref = preferredSize();
    visible(true);

    popover_.focusable(false)
        .autoDismissOutside(false)
        .placement(placement_)
        .overflowMode(overflow_mode_)
        .bridge(bridge_)
        .gap(gap_)
        .cornerRadius(corner_radius_)
        .backdropEffect(backdrop_effect_enabled_, backdrop_effect_params_)
        .surfaceColor(surface_color_, border_color_, border_width_)
        .preferredSize(pref.x, pref.y)
        .contentFrame(this);

    shown_ = popover_.openAnchoredTo(local_anchor, resolved_host);
    if (shown_) {
      onLayout();
      redraw();
    }
    return shown_;
  }

  void SystemTooltip::hide() noexcept {
    hover_elapsed_ = 0.0f;
    shown_ = false;
    if (popover_.isOpen()) {
      popover_.close();
    }
  }

  bool SystemTooltip::tick(float dt, Point mouse_pos, bool mouse_inside) noexcept {
    bool hovering = false;
    if (mouse_inside) {
      if (target_ != nullptr) {
        hovering = target_->isVisible() && target_->bounds().contains(mouse_pos);
      } else {
        hovering = true;
      }
    }

    if (hovering) {
      hover_elapsed_ += std::max(0.0f, dt);
      if (!shown_ && hover_elapsed_ >= hover_delay_) {
        const Bounds anchor = (target_ != nullptr) ? target_->bounds() : Bounds(mouse_pos.x, mouse_pos.y, 1.0f, 1.0f);
        showFor(anchor, host_);
      }
    } else {
      hover_elapsed_ = 0.0f;
      if (shown_) {
        hide();
      }
    }

    if (shown_) {
      popover_.onTick(dt);
      shown_ = popover_.isOpen();
    }
    return shown_ || hover_elapsed_ > 0.0f;
  }

  bool SystemTooltip::onTick(float dt) noexcept {
    if (shown_) {
      const bool anim = popover_.onTick(dt);
      shown_ = popover_.isOpen();
      return anim;
    }
    return false;
  }

  void SystemTooltip::draw(Canvas& canvas) {
    if (!visible_) {
      return;
    }
    Font title_font = title_font_override_ ? *title_font_override_ : Font{13.0f};
    Font body_font = body_font_override_ ? *body_font_override_ : Font{12.0f};
    detail::bindFontPairAtlas(canvas, title_font, body_font);

    if (parent_ != &popover_) {
      detail::drawSurfaceCard(canvas, bounds_, corner_radius_, surface_color_, border_color_, border_width_, 10.0f,
                              Color(0, 0, 0, 100), backdrop_effect_enabled_, backdrop_effect_params_);
    }

    if (content_frame_ != nullptr) {
      Frame::drawChildren(canvas);
      return;
    }

    const Bounds inner = padding_.inset(bounds_);
    float cur_y = inner.y;

    if (title_len_ > 0) {
      const float th = title_font.valid() ? title_font.lineHeight() : (title_font.size() * 1.25f);
      const Bounds tb(inner.x, cur_y, inner.width, th);
      canvas.color(title_color_)
          .pooledText(title_cache_, title(), title_font, tb, Alignment::Left, WrapMode::None, true,
                      VerticalAlignment::Top);
      cur_y += th + 3.0f;
    }

    if (text_len_ > 0) {
      const float rem_h = std::max(0.0f, inner.bottom() - cur_y);
      const Bounds body_b(inner.x, cur_y, inner.width, rem_h);
      canvas.color(text_color_)
          .text(text(), body_font, body_b, Alignment::Left, WrapMode::Word, false, VerticalAlignment::Top);
    }
  }

  void SystemTooltip::drawChildren(Canvas& /*canvas*/) noexcept {
    // Children (rich contentFrame) are rendered inside SystemTooltip::draw().
  }

}  // namespace reflet
