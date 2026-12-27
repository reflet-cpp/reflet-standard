#include <reflet_kits/standard/containers/internal/popup_menu_helpers.h>
#include <reflet_kits/standard/containers/tray_menu.h>
#include <reflet_platform/services/system_tray.h>

#include <algorithm>
#include <cmath>

namespace reflet {

  namespace {

    [[nodiscard]] constexpr float itemHeightForKind(TrayItemKind kind) noexcept {
      switch (kind) {
        case TrayItemKind::Header:
          return 24.0f;
        case TrayItemKind::Separator:
          return 9.0f;
        case TrayItemKind::Action:
        case TrayItemKind::Toggle:
        default:
          return 32.0f;
      }
    }

    [[nodiscard]] constexpr std::string_view statusLabelText(TrayStatus status) noexcept {
      switch (status) {
        case TrayStatus::Active:
          return "Active";
        case TrayStatus::NeedsAttention:
          return "Attention";
        case TrayStatus::Passive:
        default:
          return "Idle";
      }
    }

    [[nodiscard]] constexpr Color statusDotColor(TrayStatus status, Color muted) noexcept {
      switch (status) {
        case TrayStatus::Active:
          return palette::kStatusOnline;
        case TrayStatus::NeedsAttention:
          return palette::kWarning;
        case TrayStatus::Passive:
        default:
          return muted;
      }
    }

  }  // namespace

  TrayMenuWidget::TrayMenuWidget() noexcept {
    bounds_ = Bounds(0.0f, 0.0f, menu_width_, measureTotalHeight());
  }

  TrayMenuWidget::TrayMenuWidget(std::string_view app_title, TrayStatus status) noexcept : status_(status) {
    appTitle(app_title);
    bounds_ = Bounds(0.0f, 0.0f, menu_width_, measureTotalHeight());
  }

  TrayMenuWidget& TrayMenuWidget::menuModel(const TrayMenuModel& model) noexcept {
    model_ = model;
    if (hovered_index_ >= model_.size() || !isActionableItem(hovered_index_)) {
      hovered_index_ = TrayMenuModel::kMaxItems;
      hover_pos_init_ = false;
    }
    invalidateLayout();
    onLayout();
    redraw();
    return *this;
  }

  TrayMenuWidget& TrayMenuWidget::appTitle(std::string_view title) noexcept {
    detail::copyFixedString(app_title_.data(), app_title_.size(), app_title_len_, title);
    invalidateLayout();
    onLayout();
    redraw();
    return *this;
  }

  TrayMenuWidget& TrayMenuWidget::status(TrayStatus status) noexcept {
    if (status_ != status) {
      status_ = status;
      redraw();
    }
    return *this;
  }

  TrayMenuWidget& TrayMenuWidget::headerFrame(Frame* frame) noexcept {
    detail::replaceChildSlot(*this, header_frame_, frame);
    return *this;
  }

  TrayMenuWidget& TrayMenuWidget::bodyFrame(Frame* frame) noexcept {
    detail::replaceChildSlot(*this, body_frame_, frame);
    return *this;
  }

  TrayMenuWidget& TrayMenuWidget::font(const Font& font) noexcept {
    if (font_override_) {
      *font_override_ = font;
    } else {
      static_cast<void>(font_override_.ensure(font));
    }
    redraw();
    return *this;
  }

  TrayMenuWidget& TrayMenuWidget::setCornerRadius(float radius) noexcept {
    corner_radius_ = std::max(0.0f, radius);
    redraw();
    return *this;
  }

  TrayMenuWidget& TrayMenuWidget::setSurfaceColor(Color bg, Color border, float border_width) noexcept {
    surface_color_ = bg;
    border_color_ = border;
    border_width_ = std::max(0.0f, border_width);
    redraw();
    return *this;
  }

  TrayMenuWidget& TrayMenuWidget::setShadow(float spread, Color color) noexcept {
    shadow_spread_ = std::max(0.0f, spread);
    shadow_color_ = color;
    redraw();
    return *this;
  }

  TrayMenuWidget& TrayMenuWidget::setBackdropEffect(bool enabled, const PostEffectParams& params) noexcept {
    backdrop_effect_enabled_ = enabled;
    backdrop_effect_params_ = params;
    redraw();
    return *this;
  }

  TrayMenuWidget& TrayMenuWidget::setEdgeStripe(EdgeStripeSide side,
                                                float width,
                                                Color color,
                                                float glow_radius) noexcept {
    stripe_side_ = side;
    stripe_width_ = std::max(0.0f, width);
    stripe_color_ = color;
    stripe_glow_radius_ = std::max(0.0f, glow_radius);
    invalidateLayout();
    onLayout();
    redraw();
    return *this;
  }

  TrayMenuWidget& TrayMenuWidget::setMenuWidth(float width) noexcept {
    menu_width_ = std::max(140.0f, width);
    invalidateLayout();
    onLayout();
    redraw();
    return *this;
  }

  TrayMenuWidget& TrayMenuWidget::setTheme(const WindowTheme& theme) noexcept {
    const bool light = (theme.appearance == ThemeAppearance::Light);
    constexpr Color kWhite(255, 255, 255, 255);
    surface_color_ = light ? kWhite.withAlpha(0.92f) : theme.window_bg.withAlpha(0.94f);
    border_color_ = theme.text_primary.withAlpha(light ? 0.14f : 0.12f);
    hover_color_ = theme.text_primary.withAlpha(light ? 0.08f : 0.11f);
    text_color_ = theme.text_primary;
    muted_color_ = theme.text_muted;
    accent_color_ = theme.accent;
    if (stripe_side_ != EdgeStripeSide::None) {
      stripe_color_ = theme.accent;
    }
    redraw();
    return *this;
  }

  TrayMenuWidget& TrayMenuWidget::setAutoCloseOnAction(bool enabled) noexcept {
    auto_close_on_action_ = enabled;
    return *this;
  }

  TrayMenuWidget& TrayMenuWidget::bindToTray(SystemTray& tray, const TrayMenuModel* model) noexcept {
    bound_tray_ = &tray;
    if (!tray.title().empty()) {
      appTitle(tray.title());
    }
    status(tray.status());
    if (model != nullptr) {
      menuModel(*model);
      tray.menuModel(*model);
    } else {
      menuModel(tray.menuModel());
    }
    const Point pref = preferredSize();
    tray.customPopupFrame(this, pref.x, 0.0f);
    return *this;
  }

  void TrayMenuWidget::onThemeChanged(const WindowTheme& theme) noexcept {
    setTheme(theme);
  }

  float TrayMenuWidget::measureTotalHeight() const noexcept {
    const float top_pad = kPadY + (stripe_side_ == EdgeStripeSide::Top ? stripe_width_ : 0.0f);
    const float bot_pad = kPadY + (stripe_side_ == EdgeStripeSide::Bottom ? stripe_width_ : 0.0f);
    float h = top_pad;

    if (app_title_len_ > 0) {
      h += kStatusHeaderH + 4.0f;
    }
    if (header_frame_ != nullptr && header_frame_->isVisible()) {
      const Point pref = header_frame_->preferredSize();
      const float fh = (pref.y > 0.0f) ? pref.y : (header_frame_->height() > 0.0f ? header_frame_->height() : 36.0f);
      h += fh + kSlotGap;
    }
    if (body_frame_ != nullptr && body_frame_->isVisible()) {
      const Point pref = body_frame_->preferredSize();
      const float bh = (pref.y > 0.0f) ? pref.y : (body_frame_->height() > 0.0f ? body_frame_->height() : 48.0f);
      h += bh + kSlotGap;
    }

    const auto items = model_.items();
    if ((header_frame_ != nullptr || body_frame_ != nullptr) && !items.empty()) {
      h += 4.0f;
    }
    for (const TrayMenuItem& item : items) {
      h += itemHeightForKind(item.kind);
    }
    h += bot_pad;
    return h;
  }

  Point TrayMenuWidget::preferredSize() const noexcept {
    return Point(menu_width_, measureTotalHeight());
  }

  void TrayMenuWidget::onLayout() noexcept {
    const float target_w = bounds_.width > 0.0f ? bounds_.width : menu_width_;
    const float target_h = bounds_.height > 0.0f ? bounds_.height : measureTotalHeight();
    const SurfaceGeometry geom = SurfaceLayout::compute(Bounds(bounds_.x, bounds_.y, target_w, target_h), stripe_side_,
                                                        stripe_width_, corner_radius_);

    const float left_x = geom.card_bounds.x + kPadX;
    const float inner_w = std::max(0.0f, geom.card_bounds.width - kPadX * 2.0f);
    const float top_pad = kPadY + (stripe_side_ == EdgeStripeSide::Top ? stripe_width_ : 0.0f);
    float y = bounds_.y + top_pad;

    if (app_title_len_ > 0) {
      status_header_rect_ = Bounds(left_x, y, inner_w, kStatusHeaderH);
      y += kStatusHeaderH + 4.0f;
    } else {
      status_header_rect_ = Bounds{};
    }

    if (header_frame_ != nullptr && header_frame_->isVisible()) {
      const Point pref = header_frame_->preferredSize();
      const float fh = (pref.y > 0.0f) ? pref.y : (header_frame_->height() > 0.0f ? header_frame_->height() : 36.0f);
      header_frame_->bounds(left_x, y, inner_w, fh);
      header_frame_->performLayout();
      y += fh + kSlotGap;
    }

    if (body_frame_ != nullptr && body_frame_->isVisible()) {
      const Point pref = body_frame_->preferredSize();
      const float bh = (pref.y > 0.0f) ? pref.y : (body_frame_->height() > 0.0f ? body_frame_->height() : 48.0f);
      body_frame_->bounds(left_x, y, inner_w, bh);
      body_frame_->performLayout();
      y += bh + kSlotGap;
    }

    const auto items = model_.items();
    if ((header_frame_ != nullptr || body_frame_ != nullptr) && !items.empty()) {
      y += 4.0f;
    }
    for (std::size_t i = 0; i < items.size(); ++i) {
      const float rh = itemHeightForKind(items[i].kind);
      item_rects_[i] = Bounds(left_x, y, inner_w, rh);
      y += rh;
    }
  }

  bool TrayMenuWidget::isActionableItem(std::size_t idx) const noexcept {
    const auto items = model_.items();
    if (idx >= items.size()) {
      return false;
    }
    const TrayMenuItem& item = items[idx];
    return item.enabled && (item.kind == TrayItemKind::Action || item.kind == TrayItemKind::Toggle);
  }

  std::size_t TrayMenuWidget::hitTestItem(Point pt) const noexcept {
    const auto items = model_.items();
    for (std::size_t i = 0; i < items.size(); ++i) {
      if (isActionableItem(i) && item_rects_[i].contains(pt)) {
        return i;
      }
    }
    return TrayMenuModel::kMaxItems;
  }

  void TrayMenuWidget::moveSelection(int delta) noexcept {
    const auto items = model_.items();
    if (items.empty() || delta == 0) {
      return;
    }

    const std::size_t n = items.size();
    std::size_t start = 0;
    if (hovered_index_ < n) {
      start = hovered_index_;
    } else {
      start = (delta > 0) ? (n - 1u) : 0u;
    }

    for (std::size_t step = 1u; step <= n; ++step) {
      const std::size_t candidate = (delta > 0) ? ((start + step) % n) : ((start + n - (step % n)) % n);
      if (isActionableItem(candidate)) {
        hovered_index_ = candidate;
        redraw();
        return;
      }
    }
  }

  void TrayMenuWidget::triggerItemAt(std::size_t idx) noexcept {
    if (!isActionableItem(idx)) {
      return;
    }
    const auto items = model_.items();
    const uint32_t item_id = items[idx].id;
    const TrayItemKind kind = items[idx].kind;

    if (!model_.triggerById(item_id)) {
      return;
    }

    if (bound_tray_ != nullptr && kind == TrayItemKind::Toggle) {
      if (const TrayMenuItem* updated = model_.findById(item_id)) {
        bound_tray_->syncMenuCheckedSilent(item_id, updated->checked);
      }
    }

    if (on_item_triggered_) {
      on_item_triggered_(item_id);
    }

    redraw();

    if (kind == TrayItemKind::Action && auto_close_on_action_ && bound_tray_ != nullptr) {
      bound_tray_->closeCustomPopup();
    }
  }

  bool TrayMenuWidget::stepAnimation(float dt) noexcept {
    const bool has_hover = isActionableItem(hovered_index_);
    const float target_y = has_hover ? item_rects_[hovered_index_].y : 0.0f;
    bool needs_redraw = false;
    const bool animating =
        detail::stepHoverSlide(has_hover, dt, target_y, hover_alpha_, hover_y_, hover_pos_init_, needs_redraw);
    if (needs_redraw) {
      redraw();
    }
    return animating;
  }

  bool TrayMenuWidget::onTick(float dt) noexcept {
    external_tick_ = true;
    return stepAnimation(dt);
  }

  CursorStyle TrayMenuWidget::cursorAt(Point pt) const noexcept {
    if (!visible_ || !bounds_.contains(pt)) {
      return CursorStyle::Default;
    }
    const CursorStyle child_cursor = Frame::cursorAt(pt);
    if (child_cursor != CursorStyle::Default) {
      return child_cursor;
    }
    if (hitTestItem(pt) < model_.size()) {
      return CursorStyle::Pointer;
    }
    return CursorStyle::Default;
  }

  void TrayMenuWidget::draw(Canvas& canvas) {
    if (!external_tick_) {
      constexpr float kFallbackDt = 1.0f / 60.0f;
      (void)stepAnimation(kFallbackDt);
    }

    if (layout_dirty_) {
      onLayout();
      layout_dirty_ = false;
    }

    const SurfaceGeometry geom = SurfaceLayout::compute(bounds_, stripe_side_, stripe_width_, corner_radius_);

    if (backdrop_effect_enabled_) {
      canvas.applyBackdropEffect(bounds_, backdrop_effect_params_);
    }

    detail::drawSurfaceCard(canvas, geom.card_bounds, geom.card_radii, surface_color_, border_color_, border_width_,
                            shadow_spread_, shadow_color_);

    if (geom.has_stripe) {
      canvas.edgeStripe(bounds_, stripe_side_, stripe_width_, stripe_color_, stripe_glow_radius_, corner_radius_);
    }

    Font draw_font = font_override_ ? *font_override_ : Font{13.0f};
    Font small_font(draw_font.atlas(), std::max(10.0f, draw_font.size() - 1.5f));
    detail::bindFontPairAtlas(canvas, draw_font, small_font);

    // Status Header (app title + live status dot + status badge)
    if (app_title_len_ > 0 && status_header_rect_.width > 0.0f) {
      const Color dot_col = statusDotColor(status_, muted_color_);
      const float dot_x = status_header_rect_.x + 12.0f;
      const float dot_y = status_header_rect_.y + status_header_rect_.height * 0.5f;
      canvas.color(dot_col.withAlpha(0.24f)).circle(Point(dot_x, dot_y), 7.5f);
      canvas.color(dot_col).circle(Point(dot_x, dot_y), 4.2f);

      const std::string_view status_sv = statusLabelText(status_);
      const float badge_w = std::min(76.0f, detail::measureControlLabelWidth(status_sv, small_font) + 14.0f);
      const Bounds title_b(status_header_rect_.x + 24.0f, status_header_rect_.y,
                           std::max(0.0f, status_header_rect_.width - 28.0f - badge_w), status_header_rect_.height);
      canvas.color(text_color_)
          .pooledText(title_cache_, appTitle(), draw_font, title_b, Alignment::Left, WrapMode::None, true,
                      VerticalAlignment::Center);

      const Bounds badge_b(status_header_rect_.right() - badge_w - 4.0f,
                           status_header_rect_.y + (status_header_rect_.height - 20.0f) * 0.5f, badge_w, 20.0f);
      canvas.panel(badge_b, radii::kPill, dot_col.withAlpha(0.14f), dot_col.withAlpha(0.28f), 1.0f);
      canvas.color(dot_col).pooledText(status_cache_, status_sv, small_font, badge_b, Alignment::Center, WrapMode::None,
                                       true, VerticalAlignment::Center);

      const float div_y = std::floor(status_header_rect_.bottom() + 1.0f);
      canvas.color(border_color_)
          .line(status_header_rect_.x + 4.0f, div_y, status_header_rect_.right() - 4.0f, div_y, 1.0f);
    }

    const auto items = model_.items();

    // Animated hover pill
    if (hover_alpha_ > 0.01f && hover_pos_init_ && hovered_index_ < items.size()) {
      const TrayMenuItem& hitem = items[hovered_index_];
      const Bounds& hr = item_rects_[hovered_index_];
      const Color pill_col =
          hitem.danger ? danger_color_.withAlpha(0.20f * hover_alpha_) : hover_color_.withAlpha(hover_alpha_);
      canvas.color(pill_col).roundedRect(Bounds(hr.x, hover_y_, hr.width, hr.height), radii::kControl);
    }

    bool has_gutter = false;
    for (const TrayMenuItem& item : items) {
      if (item.kind == TrayItemKind::Toggle || item.has_badge) {
        has_gutter = true;
        break;
      }
    }

    for (std::size_t i = 0; i < items.size(); ++i) {
      const TrayMenuItem& item = items[i];
      const Bounds& r = item_rects_[i];
      if (r.width <= 0.0f || r.height <= 0.0f) {
        continue;
      }

      if (item.kind == TrayItemKind::Separator) {
        const float sy = std::floor(r.y + r.height * 0.5f);
        canvas.color(border_color_).line(r.x + 6.0f, sy, r.right() - 6.0f, sy, 1.0f);
        continue;
      }

      if (item.kind == TrayItemKind::Header) {
        const Bounds hb(r.x + 10.0f, r.y, std::max(0.0f, r.width - 16.0f), r.height);
        canvas.color(muted_color_)
            .pooledText(label_caches_[i], item.labelView(), small_font, hb, Alignment::Left, WrapMode::None, true,
                        VerticalAlignment::Center);
        continue;
      }

      Color fg = text_color_;
      if (!item.enabled) {
        fg = muted_color_.withAlpha(0.45f);
      } else if (item.danger) {
        fg = (hovered_index_ == i) ? danger_color_.interpolateWith(palette::kTextBright, 0.22f) : danger_color_;
      }

      if (item.kind == TrayItemKind::Toggle) {
        const float box_sz = 14.0f;
        const Bounds cb(r.x + 9.0f, r.y + (r.height - box_sz) * 0.5f, box_sz, box_sz);
        const float alpha_scale = item.enabled ? 1.0f : 0.45f;
        if (item.checked) {
          canvas.color(accent_color_.withAlpha(alpha_scale)).roundedRect(cb, radii::kPill);
          const float cx = cb.x + cb.width * 0.5f;
          const float cy = cb.y + cb.height * 0.5f;
          detail::drawCheckmarkStroke(canvas, cx, cy, 6.7f, palette::kTextBright.withAlpha(alpha_scale), 1.8f);
        } else {
          canvas.color(Color(0, 0, 0, 0))
              .borderColor(muted_color_.withAlpha(0.55f * alpha_scale), 1.0f)
              .roundedRect(cb, radii::kPill)
              .noBorder();
        }
      } else if (item.has_badge) {
        const float bx = r.x + 16.0f;
        const float by = r.y + r.height * 0.5f;
        canvas.color(item.enabled ? item.badge_color : item.badge_color.withAlpha(0.45f)).circle(Point(bx, by), 4.0f);
      }

      const float left_inset = has_gutter ? 30.0f : 10.0f;
      const float sc_w =
          (item.shortcut_len > 0)
              ? std::min(88.0f, detail::measureControlLabelWidth(item.shortcutView(), small_font) + 12.0f)
              : 0.0f;

      const Bounds lb(r.x + left_inset, r.y, std::max(0.0f, r.width - left_inset - 8.0f - sc_w), r.height);
      canvas.color(fg).pooledText(label_caches_[i], item.labelView(), draw_font, lb, Alignment::Left, WrapMode::None,
                                  true, VerticalAlignment::Center);

      if (item.shortcut_len > 0) {
        const Bounds sb(r.right() - sc_w - 8.0f, r.y, sc_w, r.height);
        canvas.color(muted_color_.withAlpha(item.enabled ? 0.85f : 0.40f))
            .pooledText(shortcut_caches_[i], item.shortcutView(), small_font, sb, Alignment::Right, WrapMode::None,
                        true, VerticalAlignment::Center);
      }
    }
  }

  void TrayMenuWidget::onEvent(const MouseEvent& event) {
    if (!visible_) {
      return;
    }
    if (event.type == MouseEventType::Move) {
      const std::size_t hit = hitTestItem(event.position);
      if (hit != hovered_index_) {
        hovered_index_ = hit;
        redraw();
      }
    } else if (event.type == MouseEventType::Exit) {
      if (hovered_index_ != TrayMenuModel::kMaxItems) {
        hovered_index_ = TrayMenuModel::kMaxItems;
        redraw();
      }
    } else if (event.type == MouseEventType::Down && event.button == 0) {
      const std::size_t hit = hitTestItem(event.position);
      if (hit < model_.size()) {
        hovered_index_ = hit;
        triggerItemAt(hit);
        event.consumed = true;
      }
    }
  }

  void TrayMenuWidget::onEvent(const TouchEvent& event) {
    if (!visible_ || event.type != TouchEventType::Down) {
      return;
    }
    const std::size_t hit = hitTestItem(event.primaryPosition());
    if (hit < model_.size()) {
      hovered_index_ = hit;
      triggerItemAt(hit);
      event.consumed = true;
    }
  }

  void TrayMenuWidget::onEvent(const KeyEvent& event) {
    if (!visible_ || event.type != KeyEventType::Down) {
      return;
    }
    switch (event.key) {
      case Key::Down:
        moveSelection(1);
        event.consumed = true;
        break;
      case Key::Up:
        moveSelection(-1);
        event.consumed = true;
        break;
      case Key::Enter:
      case Key::Space:
        if (isActionableItem(hovered_index_)) {
          triggerItemAt(hovered_index_);
          event.consumed = true;
        }
        break;
      case Key::Escape:
        if (on_dismiss_requested_) {
          on_dismiss_requested_();
        }
        if (bound_tray_ != nullptr) {
          bound_tray_->closeCustomPopup();
        }
        event.consumed = true;
        break;
      default:
        break;
    }
  }

}  // namespace reflet
