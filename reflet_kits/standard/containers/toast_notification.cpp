#include <reflet_kits/standard/containers/internal/popup_menu_helpers.h>
#include <reflet_kits/standard/containers/toast_notification.h>

#include <cmath>
#include <utility>

namespace reflet {

  ToastNotificationCenter::~ToastNotificationCenter() noexcept {
    clear();
    closeOverlayPopup();
    if (attached_host_ != nullptr) {
      Frame* host = attached_host_;
      attached_host_ = nullptr;
      if (parent_ == host) {
        host->removeChild(this);
      }
    }
  }

  PopupSurfaceBridge* ToastNotificationCenter::resolveBridge() const noexcept {
    return bridge_ != nullptr ? bridge_ : PopupSurfaceRegistry::defaultBridge();
  }

  constexpr Color ToastNotificationCenter::severityColor(ToastSeverity s) const noexcept {
    switch (s) {
      case ToastSeverity::Info:
        return palette::kAccentPrimary;
      case ToastSeverity::Success:
        return palette::kStatusOnline;
      case ToastSeverity::Warning:
        return palette::kWarning;
      case ToastSeverity::Danger:
        return palette::kDanger;
    }
    return palette::kAccentPrimary;
  }

  ToastNotificationCenter& ToastNotificationCenter::setTheme(const WindowTheme& theme) noexcept {
    const bool light = (theme.appearance == ThemeAppearance::Light);
    surface_color_ = light ? Color(252, 252, 254, 248)
                           : theme.window_bg.interpolateWith(Color(20, 20, 24, 255), 0.25f).withAlpha(0.96f);
    border_color_ = theme.text_primary.withAlpha(light ? 0.14f : 0.11f);
    shadow_color_ = Color(0, 0, 0, light ? 48 : 105);
    title_color_ = theme.text_primary;
    body_color_ = theme.text_muted;
    action_bg_ = theme.text_primary.withAlpha(light ? 0.08f : 0.10f);
    action_hover_bg_ = theme.text_primary.withAlpha(light ? 0.14f : 0.16f);
    redraw();
    return *this;
  }

  void ToastNotificationCenter::onThemeChanged(const WindowTheme& theme) noexcept {
    setTheme(theme);
  }

  void ToastNotificationCenter::evictOldestIfFull() noexcept {
    if (count_ >= kMaxToasts) {
      dismiss(0);
    }
  }

  ToastNotificationCenter& ToastNotificationCenter::push(std::string_view title,
                                                         std::string_view body,
                                                         ToastSeverity severity,
                                                         float duration_sec,
                                                         ActionCallback action_cb,
                                                         std::string_view action_label) noexcept {
    evictOldestIfFull();
    ToastEntry& entry = toasts_[count_++];
    entry = ToastEntry{};
    entry.severity = severity;
    detail::copyFixedString(entry.title.data(), entry.title.size(), entry.title_len, title);
    detail::copyFixedString(entry.body.data(), entry.body.size(), entry.body_len, body);
    detail::copyFixedString(entry.action_label.data(), entry.action_label.size(), entry.action_label_len, action_label);
    entry.action_cb = std::move(action_cb);
    entry.width = default_width_;
    entry.height = default_height_;
    if (entry.body_len > 64) {
      entry.height = 90.0f;
    }
    entry.persistent = (duration_sec <= 0.0f);
    entry.duration = entry.persistent ? 0.0f : duration_sec;
    entry.remaining = entry.duration;
    entry.enter_progress = 0.0f;

    syncOverlayAndLayout();
    redraw();
    return *this;
  }

  ToastNotificationCenter& ToastNotificationCenter::pushCustom(Frame* custom_toast_content,
                                                               float width,
                                                               float height,
                                                               ToastSeverity severity,
                                                               float duration_sec) noexcept {
    evictOldestIfFull();
    ToastEntry& entry = toasts_[count_++];
    entry = ToastEntry{};
    entry.severity = severity;
    entry.custom_content = custom_toast_content;
    entry.width = std::max(120.0f, width);
    entry.height = std::max(44.0f, height);
    entry.persistent = (duration_sec <= 0.0f);
    entry.duration = entry.persistent ? 0.0f : duration_sec;
    entry.remaining = entry.duration;
    entry.enter_progress = 0.0f;

    if (custom_toast_content != nullptr) {
      addChild(custom_toast_content);
    }

    syncOverlayAndLayout();
    redraw();
    return *this;
  }

  ToastNotificationCenter& ToastNotificationCenter::dismiss(std::size_t index) noexcept {
    if (index >= count_) {
      return *this;
    }
    if (toasts_[index].custom_content != nullptr) {
      Frame* cf = toasts_[index].custom_content;
      toasts_[index].custom_content = nullptr;
      removeChild(cf);
    }
    for (std::size_t i = index; i + 1 < count_; ++i) {
      toasts_[i] = std::move(toasts_[i + 1]);
    }
    toasts_[count_ - 1] = ToastEntry{};
    --count_;

    syncOverlayAndLayout();
    redraw();
    return *this;
  }

  ToastNotificationCenter& ToastNotificationCenter::clear() noexcept {
    for (std::size_t i = 0; i < count_; ++i) {
      if (toasts_[i].custom_content != nullptr) {
        Frame* cf = toasts_[i].custom_content;
        toasts_[i].custom_content = nullptr;
        removeChild(cf);
      }
      toasts_[i] = ToastEntry{};
    }
    count_ = 0;
    syncOverlayAndLayout();
    redraw();
    return *this;
  }

  Frame& ToastNotificationCenter::removeChild(Frame* child) noexcept {
    if (child != nullptr) {
      for (std::size_t i = 0; i < count_; ++i) {
        if (toasts_[i].custom_content == child) {
          toasts_[i].custom_content = nullptr;
        }
      }
    }
    return Frame::removeChild(child);
  }

  Point ToastNotificationCenter::computeStackExtent() const noexcept {
    if (count_ == 0) {
      return Point(0.0f, 0.0f);
    }
    float max_w = 0.0f;
    float sum_h = 0.0f;
    for (std::size_t i = 0; i < count_; ++i) {
      max_w = std::max(max_w, toasts_[i].width);
      sum_h += toasts_[i].height;
    }
    sum_h += toast_gap_ * static_cast<float>(count_ - 1u);
    return Point(max_w, sum_h);
  }

  Bounds ToastNotificationCenter::computeScreenOverlayBounds(PopupSurfaceBridge* b, Point ext) const noexcept {
    Bounds work_area(0.0f, 0.0f, 1920.0f, 1080.0f);
    if (b != nullptr) {
      const Bounds ps = b->parentScreenBounds();
      const Bounds wa = b->monitorWorkArea(ps.center());
      if (wa.width > 0.0f && wa.height > 0.0f) {
        work_area = wa;
      } else if (ps.width > 0.0f && ps.height > 0.0f) {
        work_area = ps;
      }
    }

    const float pad = 4.0f;
    const float w = ext.x + pad * 2.0f;
    const float h = ext.y + pad * 2.0f;
    float x = work_area.right() - w - screen_margin_;
    float y = work_area.bottom() - h - screen_margin_;

    switch (anchor_corner_) {
      case PopoverPlacement::TopStart:
        x = work_area.x + screen_margin_;
        y = work_area.y + screen_margin_;
        break;
      case PopoverPlacement::TopCenter:
        x = work_area.x + (work_area.width - w) * 0.5f;
        y = work_area.y + screen_margin_;
        break;
      case PopoverPlacement::TopEnd:
        x = work_area.right() - w - screen_margin_;
        y = work_area.y + screen_margin_;
        break;
      case PopoverPlacement::BottomStart:
        x = work_area.x + screen_margin_;
        y = work_area.bottom() - h - screen_margin_;
        break;
      case PopoverPlacement::BottomCenter:
        x = work_area.x + (work_area.width - w) * 0.5f;
        y = work_area.bottom() - h - screen_margin_;
        break;
      case PopoverPlacement::BottomEnd:
      default:
        x = work_area.right() - w - screen_margin_;
        y = work_area.bottom() - h - screen_margin_;
        break;
    }

    return Bounds(x, y, w, h);
  }

  void ToastNotificationCenter::layoutToastsInArea(const Bounds& area, bool tight_overlay) noexcept {
    if (count_ == 0) {
      return;
    }

    const bool is_top = (anchor_corner_ == PopoverPlacement::TopStart ||
                         anchor_corner_ == PopoverPlacement::TopCenter || anchor_corner_ == PopoverPlacement::TopEnd);
    const bool is_start =
        (anchor_corner_ == PopoverPlacement::TopStart || anchor_corner_ == PopoverPlacement::BottomStart);
    const bool is_center =
        (anchor_corner_ == PopoverPlacement::TopCenter || anchor_corner_ == PopoverPlacement::BottomCenter);
    const float edge_pad = tight_overlay ? 4.0f : screen_margin_;

    float y_cursor = is_top ? (area.y + edge_pad) : (area.bottom() - edge_pad);
    for (std::size_t i = 0; i < count_; ++i) {
      ToastEntry& t = toasts_[i];
      float x = area.right() - edge_pad - t.width;
      if (is_start) {
        x = area.x + edge_pad;
      } else if (is_center) {
        x = area.x + (area.width - t.width) * 0.5f;
      }

      float y = 0.0f;
      if (is_top) {
        y = y_cursor;
        y_cursor += t.height + toast_gap_;
      } else {
        y = y_cursor - t.height;
        y_cursor = y - toast_gap_;
      }

      t.bounds = Bounds(x, y, t.width, t.height);
      t.close_bounds = Bounds(t.bounds.right() - 26.0f, t.bounds.y + 8.0f, 18.0f, 18.0f);

      if (t.action_label_len > 0) {
        const float btn_w = std::clamp(static_cast<float>(t.action_label_len) * 7.5f + 16.0f, 52.0f, 120.0f);
        t.action_bounds = Bounds(t.bounds.right() - btn_w - 10.0f, t.bounds.bottom() - 30.0f, btn_w, 22.0f);
      } else {
        t.action_bounds = Bounds{};
      }

      if (t.custom_content != nullptr) {
        const Bounds inner(t.bounds.x + 10.0f, t.bounds.y + 8.0f, std::max(0.0f, t.bounds.width - 38.0f),
                           std::max(0.0f, t.bounds.height - 16.0f));
        t.custom_content->bounds(inner);
        t.custom_content->performLayout();
      }
    }
  }

  void ToastNotificationCenter::closeOverlayPopup() noexcept {
    if (popup_handle_ != kInvalidPopupHandle && active_bridge_ != nullptr) {
      active_bridge_->closePopup(popup_handle_);
    }
    popup_handle_ = kInvalidPopupHandle;
    active_bridge_ = nullptr;
    last_overlay_rect_ = Bounds{};
  }

  void ToastNotificationCenter::syncOverlayAndLayout() noexcept {
    PopupSurfaceBridge* b = resolveBridge();
    const bool can_overlay = use_screen_overlay_ && b != nullptr && b->supportsMultiWindowPopups();

    if (can_overlay) {
      if (count_ == 0) {
        closeOverlayPopup();
        visible(false);
        return;
      }

      if (attached_host_ != nullptr) {
        Frame* host = attached_host_;
        attached_host_ = nullptr;
        if (parent_ == host) {
          host->removeChild(this);
        }
      }

      const Point ext = computeStackExtent();
      const Bounds overlay_rect = computeScreenOverlayBounds(b, ext);
      visible(true);
      bounds(0.0f, 0.0f, overlay_rect.width, overlay_rect.height);

      if (popup_handle_ == kInvalidPopupHandle || active_bridge_ != b) {
        closeOverlayPopup();
        PopupSurfaceDesc desc{};
        desc.screen_bounds = overlay_rect;
        desc.transparent = true;
        desc.focusable = false;
        desc.always_on_top = true;
        desc.auto_dismiss_outside = false;
        desc.title = "RefletToasts";
        const PopupHandle handle = b->openPopup(this, desc);
        if (handle != kInvalidPopupHandle) {
          popup_handle_ = handle;
          active_bridge_ = b;
          last_overlay_rect_ = overlay_rect;
        }
      } else if (overlay_rect != last_overlay_rect_) {
        b->updatePopupBounds(popup_handle_, overlay_rect);
        last_overlay_rect_ = overlay_rect;
      }

      if (popup_handle_ != kInvalidPopupHandle) {
        layoutToastsInArea(bounds_, true);
        return;
      }
    }

    // In-window mode (or fallback when screen overlay isn't supported).
    closeOverlayPopup();
    if (host_frame_ != nullptr && parent_ != host_frame_) {
      host_frame_->addChild(this);
      attached_host_ = host_frame_;
    }

    if ((bounds_.width <= 0.0f || bounds_.height <= 0.0f) && parent_ != nullptr && parent_->width() > 0.0f &&
        parent_->height() > 0.0f) {
      bounds(parent_->bounds());
    }
    if (bounds_.width <= 0.0f || bounds_.height <= 0.0f) {
      bounds(0.0f, 0.0f, 1280.0f, 720.0f);
    }

    visible(count_ > 0);
    layoutToastsInArea(bounds_, false);
  }

  void ToastNotificationCenter::onLayout() noexcept {
    if (count_ > 0) {
      layoutToastsInArea(bounds_, popup_handle_ != kInvalidPopupHandle);
    }
  }

  bool ToastNotificationCenter::tick(float dt) noexcept {
    bool active = onTick(dt);
    for (std::size_t i = 0; i < child_count_; ++i) {
      if (Frame* child = childAt(i); child != nullptr && child->isVisible()) {
        active = child->tick(dt) || active;
      }
    }
    return active;
  }

  bool ToastNotificationCenter::onTick(float dt) noexcept {
    if (count_ == 0) {
      return false;
    }

    const float step = std::max(0.0f, dt);
    bool changed = false;
    for (std::size_t i = count_; i > 0; --i) {
      const std::size_t idx = i - 1u;
      ToastEntry& t = toasts_[idx];
      if (t.enter_progress < 1.0f) {
        t.enter_progress = std::min(1.0f, t.enter_progress + step * 7.0f);
        changed = true;
      }
      if (!t.persistent) {
        t.remaining -= step;
        changed = true;
        if (t.remaining <= 0.0f) {
          dismiss(idx);
        }
      }
    }

    if (changed) {
      redraw();
    }
    return count_ > 0;
  }

  bool ToastNotificationCenter::hitTest(Point pt) const noexcept {
    if (!visible_ || count_ == 0) {
      return false;
    }
    for (std::size_t i = 0; i < count_; ++i) {
      if (toasts_[i].bounds.contains(pt)) {
        return true;
      }
    }
    return false;
  }

  CursorStyle ToastNotificationCenter::cursorAt(Point pt) const noexcept {
    if (!visible_ || count_ == 0) {
      return CursorStyle::Default;
    }
    for (std::size_t i = 0; i < count_; ++i) {
      if (toasts_[i].close_bounds.contains(pt) ||
          (toasts_[i].action_label_len > 0 && toasts_[i].action_bounds.contains(pt))) {
        return CursorStyle::Pointer;
      }
      if (toasts_[i].custom_content != nullptr && toasts_[i].custom_content->isVisible() &&
          toasts_[i].custom_content->hitTest(pt)) {
        return toasts_[i].custom_content->cursorAt(pt);
      }
    }
    return CursorStyle::Default;
  }

  void ToastNotificationCenter::draw(Canvas& canvas) {
    if (!visible_ || count_ == 0) {
      return;
    }
    Font title_font = title_font_override_ ? *title_font_override_ : Font{13.5f};
    Font body_font = body_font_override_ ? *body_font_override_ : Font{12.0f};
    detail::bindFontPairAtlas(canvas, title_font, body_font);

    for (std::size_t i = 0; i < count_; ++i) {
      const ToastEntry& t = toasts_[i];
      if (t.bounds.width <= 0.0f || t.bounds.height <= 0.0f) {
        continue;
      }

      const Color accent = severityColor(t.severity);
      const SurfaceGeometry geom = SurfaceLayout::compute(t.bounds, EdgeStripeSide::Left, 3.5f, corner_radius_);

      detail::drawSurfaceCard(canvas, geom.card_bounds, geom.card_radii, surface_color_, border_color_, 1.0f, 10.0f,
                              shadow_color_);

      if (geom.has_stripe) {
        canvas.edgeStripe(t.bounds, EdgeStripeSide::Left, 3.5f, accent, 6.0f, corner_radius_);
      }

      // Close 'x' button
      const Bounds cb = t.close_bounds;
      if (t.hovered_close) {
        canvas.noBorder().noShadow().color(action_hover_bg_).roundedRect(cb, 4.0f);
      }
      const float cx = cb.x + cb.width * 0.5f;
      const float cy = cb.y + cb.height * 0.5f;
      const Color xcol = t.hovered_close ? title_color_ : body_color_;
      canvas.noShadow()
          .color(xcol)
          .line(Point(cx - 3.5f, cy - 3.5f), Point(cx + 3.5f, cy + 3.5f), 1.4f)
          .line(Point(cx + 3.5f, cy - 3.5f), Point(cx - 3.5f, cy + 3.5f), 1.4f);

      if (t.custom_content == nullptr) {
        const float content_x = geom.card_bounds.x + 12.0f;
        const float text_w = std::max(0.0f, cb.x - content_x - 6.0f);

        if (t.title_len > 0) {
          const Bounds title_b(content_x, t.bounds.y + 9.0f, text_w, 18.0f);
          canvas.color(title_color_)
              .pooledText(title_caches_[i], t.titleView(), title_font, title_b, Alignment::Left, WrapMode::None, true,
                          VerticalAlignment::Top);
        }

        if (t.body_len > 0) {
          const float body_y = t.title_len > 0 ? (t.bounds.y + 30.0f) : (t.bounds.y + 12.0f);
          const float body_right_pad = t.action_label_len > 0 ? (t.action_bounds.width + 18.0f) : 14.0f;
          const float body_w = std::max(0.0f, t.bounds.right() - content_x - body_right_pad);
          const float body_h = std::max(0.0f, t.bounds.bottom() - body_y - 10.0f);
          canvas.color(body_color_)
              .text(t.bodyView(), body_font, Bounds(content_x, body_y, body_w, body_h), Alignment::Left, WrapMode::Word,
                    true, VerticalAlignment::Top);
        }

        if (t.action_label_len > 0) {
          const Bounds ab = t.action_bounds;
          canvas.noBorder()
              .noShadow()
              .color(t.hovered_action ? action_hover_bg_ : action_bg_)
              .roundedRect(ab, radii::kPill)
              .color(accent)
              .pooledText(action_caches_[i], t.actionLabelView(), body_font, ab, Alignment::Center, WrapMode::None,
                          true, VerticalAlignment::Center);
        }
      }

      if (!t.persistent && t.duration > 0.0f) {
        const float ratio = std::clamp(t.remaining / t.duration, 0.0f, 1.0f);
        const float bar_w = (geom.card_bounds.width - 8.0f) * ratio;
        if (bar_w > 0.5f) {
          canvas.noBorder()
              .noShadow()
              .color(accent.withAlpha(0.75f))
              .roundedRect(Bounds(geom.card_bounds.x + 4.0f, geom.card_bounds.bottom() - 3.0f, bar_w, 2.0f), 1.0f);
        }
      }
    }

    Frame::drawChildren(canvas);
  }

  void ToastNotificationCenter::drawChildren(Canvas& /*canvas*/) noexcept {
    // Custom toast content frames are rendered inside ToastNotificationCenter::draw().
  }

  void ToastNotificationCenter::onEvent(const MouseEvent& event) {
    if (!visible_ || count_ == 0) {
      return;
    }

    if (event.type == MouseEventType::Move) {
      bool changed = false;
      for (std::size_t i = 0; i < count_; ++i) {
        const bool hc = toasts_[i].close_bounds.contains(event.position);
        const bool ha = toasts_[i].action_label_len > 0 && toasts_[i].action_bounds.contains(event.position);
        if (toasts_[i].hovered_close != hc || toasts_[i].hovered_action != ha) {
          toasts_[i].hovered_close = hc;
          toasts_[i].hovered_action = ha;
          changed = true;
        }
      }
      if (changed) {
        redraw();
      }
      return;
    }

    if (event.type == MouseEventType::Exit) {
      bool changed = false;
      for (std::size_t i = 0; i < count_; ++i) {
        if (toasts_[i].hovered_close || toasts_[i].hovered_action) {
          toasts_[i].hovered_close = false;
          toasts_[i].hovered_action = false;
          changed = true;
        }
      }
      if (changed) {
        redraw();
      }
      return;
    }

    if (event.type == MouseEventType::Down) {
      for (std::size_t i = 0; i < count_; ++i) {
        if (!toasts_[i].bounds.contains(event.position)) {
          continue;
        }
        if (toasts_[i].close_bounds.contains(event.position)) {
          dismiss(i);
          event.consumed = true;
          return;
        }
        if (toasts_[i].action_label_len > 0 && toasts_[i].action_bounds.contains(event.position)) {
          ActionCallback cb = std::move(toasts_[i].action_cb);
          dismiss(i);
          if (cb) {
            cb();
          }
          event.consumed = true;
          return;
        }
        event.consumed = true;
        return;
      }
    }
  }

}  // namespace reflet
