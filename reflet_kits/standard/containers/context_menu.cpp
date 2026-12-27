#include <reflet_kits/standard/containers/context_menu.h>
#include <reflet_kits/standard/containers/internal/popup_menu_helpers.h>

#include <cmath>
#include <utility>

namespace reflet {

  void ContextMenu::MenuItem::setLabel(std::string_view sv) noexcept {
    detail::copyFixedString(label.data(), label.size(), label_len, sv);
  }

  void ContextMenu::MenuItem::setShortcut(std::string_view sv) noexcept {
    detail::copyFixedString(shortcut.data(), shortcut.size(), shortcut_len, sv);
  }

  ContextMenu::ContextMenu() noexcept {
    popover_.focusable(true)
        .autoDismissOutside(true)
        .placement(default_placement_)
        .overflowMode(overflow_mode_)
        .cornerRadius(corner_radius_)
        .surfaceColor(surface_color_, border_color_, border_width_)
        .title("RefletContextMenu");
    popover_.onOpenChange([this](bool open) noexcept {
      if (!open && is_open_) {
        is_open_ = false;
        closeActiveSubmenu();
        if (parent_menu_ != nullptr && parent_menu_->active_submenu_ == this) {
          parent_menu_->active_submenu_ = nullptr;
          parent_menu_->active_submenu_row_ = kNoIndex;
        }
        parent_menu_ = nullptr;
        hovered_index_ = kNoIndex;
        hover_pos_init_ = false;
        hover_alpha_ = 0.0f;
        if (on_close_) {
          on_close_();
        }
      }
    });
  }

  ContextMenu::~ContextMenu() noexcept {
    close();
    if (popover_.contentFrame() == this) {
      popover_.contentFrame(nullptr);
    }
  }

  ContextMenu& ContextMenu::headerFrame(Frame* f, float gap) noexcept {
    header_gap_ = std::max(0.0f, gap);
    if (!detail::replaceChildSlot(*this, header_frame_, f)) {
      onLayout();
      redraw();
    }
    return *this;
  }

  ContextMenu& ContextMenu::footerFrame(Frame* f, float gap) noexcept {
    footer_gap_ = std::max(0.0f, gap);
    if (!detail::replaceChildSlot(*this, footer_frame_, f)) {
      onLayout();
      redraw();
    }
    return *this;
  }

  ContextMenu& ContextMenu::addAction(std::string_view label,
                                      std::string_view shortcut,
                                      ActionCallback on_trigger,
                                      bool danger) noexcept {
    MenuItem& item = appendItem();
    item = MenuItem{};
    item.kind = ItemKind::Action;
    item.danger = danger;
    item.setLabel(label);
    item.setShortcut(shortcut);
    item.on_action = std::move(on_trigger);
    onLayout();
    redraw();
    return *this;
  }

  ContextMenu& ContextMenu::addAction(std::string_view label, ActionCallback on_trigger, bool danger) noexcept {
    return addAction(label, std::string_view{}, std::move(on_trigger), danger);
  }

  ContextMenu& ContextMenu::addToggle(std::string_view label, bool checked, ToggleCallback on_toggle) noexcept {
    MenuItem& item = appendItem();
    item = MenuItem{};
    item.kind = ItemKind::Toggle;
    item.checked = checked;
    item.setLabel(label);
    item.on_toggle = std::move(on_toggle);
    onLayout();
    redraw();
    return *this;
  }

  ContextMenu& ContextMenu::addSeparator() noexcept {
    MenuItem& item = appendItem();
    item = MenuItem{};
    item.kind = ItemKind::Separator;
    item.enabled = false;
    onLayout();
    redraw();
    return *this;
  }

  ContextMenu& ContextMenu::addSubmenu(std::string_view label, ContextMenu* submenu) noexcept {
    MenuItem& item = appendItem();
    item = MenuItem{};
    item.kind = ItemKind::Submenu;
    item.setLabel(label);
    item.submenu = submenu;
    onLayout();
    redraw();
    return *this;
  }

  ContextMenu& ContextMenu::clear() noexcept {
    closeActiveSubmenu();
    for (std::size_t i = 0; i < std::min(item_count_, kInlineItems); ++i) {
      itemAt(i) = MenuItem{};
    }
    overflow_items_.clear();
    overflow_label_caches_.clear();
    overflow_shortcut_caches_.clear();
    item_count_ = 0;
    hovered_index_ = kNoIndex;
    hover_pos_init_ = false;
    hover_alpha_ = 0.0f;
    onLayout();
    redraw();
    return *this;
  }

  ContextMenu& ContextMenu::setTheme(const WindowTheme& theme) noexcept {
    const bool light = (theme.appearance == ThemeAppearance::Light);
    surface_color_ = light ? Color(252, 252, 254, 246)
                           : theme.window_bg.interpolateWith(Color(18, 18, 22, 255), 0.30f).withAlpha(0.97f);
    border_color_ = theme.text_primary.withAlpha(light ? 0.14f : 0.11f);
    hover_color_ = theme.text_primary.withAlpha(light ? 0.08f : 0.10f);
    text_color_ = theme.text_primary;
    muted_color_ = theme.text_muted;
    accent_color_ = theme.accent;
    shadow_color_ = Color(0, 0, 0, light ? 48 : 110);
    popover_.setTheme(theme);
    redraw();
    return *this;
  }

  void ContextMenu::onThemeChanged(const WindowTheme& theme) noexcept {
    setTheme(theme);
  }

  float ContextMenu::rowHeight(std::size_t idx) const noexcept {
    if (idx >= item_count_) {
      return 0.0f;
    }
    return itemAt(idx).kind == ItemKind::Separator ? separator_height_ : row_height_;
  }

  ContextMenu::LayoutMetrics ContextMenu::computeMetrics() const noexcept {
    LayoutMetrics m{};

    bool has_toggle_col = false;
    bool has_trailing_col = false;
    float max_row_w = 0.0f;
    float card_items_h = 0.0f;

    for (std::size_t i = 0; i < item_count_; ++i) {
      const MenuItem& item = itemAt(i);
      if (item.kind == ItemKind::Separator) {
        card_items_h += separator_height_;
        continue;
      }
      card_items_h += row_height_;
      if (item.kind == ItemKind::Toggle) {
        has_toggle_col = true;
      }
      if (item.kind == ItemKind::Submenu || item.shortcut_len > 0) {
        has_trailing_col = true;
      }
      Font label_font = font_override_ ? *font_override_ : Font{13.0f};
      Font shortcut_font(label_font.atlas(), std::max(10.0f, label_font.size() - 1.5f));
      const float lw = detail::measureControlLabelWidth(item.labelView(), label_font);
      const float sw = item.shortcut_len > 0
                           ? (detail::measureControlLabelWidth(item.shortcutView(), shortcut_font) + 20.0f)
                           : (item.kind == ItemKind::Submenu ? 22.0f : 0.0f);
      const float leading_w = has_toggle_col ? 22.0f : 0.0f;
      const float row_w = (card_padding_ * 2.0f) + 20.0f + leading_w + lw + sw;
      max_row_w = std::max(max_row_w, row_w);
    }

    if (has_toggle_col || has_trailing_col) {
      max_row_w = std::max(max_row_w, min_width_);
    }

    m.card_w = std::clamp(max_row_w, min_width_, max_width_);
    m.card_h = std::max(row_height_ + card_padding_ * 2.0f, card_items_h + card_padding_ * 2.0f);

    if (header_frame_ != nullptr && header_frame_->isVisible()) {
      m.has_header = true;
      const Point hp = header_frame_->preferredSize();
      m.header_w = hp.x > 0.0f ? hp.x : (header_frame_->width() > 0.0f ? header_frame_->width() : m.card_w);
      m.header_h = hp.y > 0.0f ? hp.y : (header_frame_->height() > 0.0f ? header_frame_->height() : 38.0f);
    }

    if (footer_frame_ != nullptr && footer_frame_->isVisible()) {
      m.has_footer = true;
      const Point fp = footer_frame_->preferredSize();
      m.footer_w = fp.x > 0.0f ? fp.x : (footer_frame_->width() > 0.0f ? footer_frame_->width() : m.card_w);
      m.footer_h = fp.y > 0.0f ? fp.y : (footer_frame_->height() > 0.0f ? footer_frame_->height() : 34.0f);
    }

    m.total_w = std::max(m.card_w, std::max(m.header_w, m.footer_w));
    m.total_h = m.card_h;
    if (m.has_header) {
      m.total_h += m.header_h + header_gap_;
    }
    if (m.has_footer) {
      m.total_h += footer_gap_ + m.footer_h;
    }
    return m;
  }

  Point ContextMenu::preferredSize() const noexcept {
    const LayoutMetrics m = computeMetrics();
    return Point(m.total_w, m.total_h);
  }

  Frame& ContextMenu::removeChild(Frame* child) noexcept {
    if (child != nullptr) {
      if (child == header_frame_) {
        header_frame_ = nullptr;
      }
      if (child == footer_frame_) {
        footer_frame_ = nullptr;
      }
    }
    return Frame::removeChild(child);
  }

  void ContextMenu::onLayout() noexcept {
    const LayoutMetrics m = computeMetrics();
    float cur_y = bounds_.y;
    if (m.has_header && header_frame_ != nullptr) {
      header_frame_->bounds(bounds_.x, cur_y, m.header_w, m.header_h);
      header_frame_->performLayout();
      cur_y += m.header_h + header_gap_;
    }

    const float card_w = (bounds_.width > 0.0f) ? std::min(m.card_w, bounds_.width) : m.card_w;
    menu_card_bounds_ = Bounds(bounds_.x, cur_y, card_w, m.card_h);
    cur_y += m.card_h;

    if (m.has_footer && footer_frame_ != nullptr) {
      cur_y += footer_gap_;
      footer_frame_->bounds(bounds_.x, cur_y, m.footer_w, m.footer_h);
      footer_frame_->performLayout();
    }
  }

  Bounds ContextMenu::itemBounds(std::size_t index) const noexcept {
    if (index >= item_count_) {
      return Bounds{};
    }
    float y = menu_card_bounds_.y + card_padding_;
    for (std::size_t i = 0; i < index; ++i) {
      y += rowHeight(i);
    }
    const float h = rowHeight(index);
    const float w = std::max(0.0f, menu_card_bounds_.width - card_padding_ * 2.0f);
    return Bounds(menu_card_bounds_.x + card_padding_, y, w, h);
  }

  std::size_t ContextMenu::itemIndexAt(Point pt) const noexcept {
    if (!menu_card_bounds_.contains(pt)) {
      return kNoIndex;
    }
    float y = menu_card_bounds_.y + card_padding_;
    for (std::size_t i = 0; i < item_count_; ++i) {
      const float h = rowHeight(i);
      if (pt.y >= y && pt.y < y + h) {
        return i;
      }
      y += h;
    }
    return kNoIndex;
  }

  bool ContextMenu::isSelectableItem(std::size_t idx) const noexcept {
    return idx < item_count_ && itemAt(idx).kind != ItemKind::Separator && itemAt(idx).enabled;
  }

  void ContextMenu::configurePopoverBeforeOpen() noexcept {
    const LayoutMetrics m = computeMetrics();
    const bool has_detachable_slot = m.has_header || m.has_footer;
    popover_.bridge(bridge_)
        .overflowMode(overflow_mode_)
        .chromeless(has_detachable_slot)
        .backdropEffect(backdrop_effect_enabled_, backdrop_effect_params_)
        .surfaceColor(surface_color_, border_color_, border_width_)
        .cornerRadius(corner_radius_)
        .preferredSize(m.total_w, m.total_h)
        .contentFrame(this);
  }

  bool ContextMenu::openAt(Point pt, Frame* in_window_host, bool is_screen_coords) noexcept {
    closeActiveSubmenu();
    host_frame_ = in_window_host;
    hovered_index_ = kNoIndex;
    hover_pos_init_ = false;
    hover_alpha_ = 0.0f;
    visible(true);

    configurePopoverBeforeOpen();
    popover_.placement(default_placement_);
    is_open_ = popover_.openAtPoint(pt, is_screen_coords, in_window_host);
    if (is_open_) {
      onLayout();
      redraw();
    }
    return is_open_;
  }

  bool ContextMenu::openBeside(const Bounds& anchor,
                               PopoverPlacement placement,
                               Frame* host,
                               bool is_screen_coords) noexcept {
    closeActiveSubmenu();
    host_frame_ = host;
    hovered_index_ = kNoIndex;
    hover_pos_init_ = false;
    hover_alpha_ = 0.0f;
    visible(true);

    configurePopoverBeforeOpen();
    popover_.placement(placement);
    is_open_ = is_screen_coords ? popover_.openAnchoredToScreen(anchor, host) : popover_.openAnchoredTo(anchor, host);
    if (is_open_) {
      onLayout();
      redraw();
    }
    return is_open_;
  }

  void ContextMenu::close() noexcept {
    closeActiveSubmenu();
    const bool was_open = is_open_;
    is_open_ = false;
    hovered_index_ = kNoIndex;
    hover_pos_init_ = false;
    hover_alpha_ = 0.0f;
    if (parent_menu_ != nullptr && parent_menu_->active_submenu_ == this) {
      parent_menu_->active_submenu_ = nullptr;
      parent_menu_->active_submenu_row_ = kNoIndex;
    }
    parent_menu_ = nullptr;
    if (popover_.isOpen()) {
      popover_.close();
    } else if (was_open && on_close_) {
      on_close_();
    }
  }

  void ContextMenu::closeActiveSubmenu() noexcept {
    if (active_submenu_ != nullptr) {
      ContextMenu* sub = active_submenu_;
      active_submenu_ = nullptr;
      active_submenu_row_ = kNoIndex;
      sub->close();
    }
  }

  void ContextMenu::closeCascade() noexcept {
    ContextMenu* root = this;
    while (root->parent_menu_ != nullptr) {
      root = root->parent_menu_;
    }
    root->close();
  }

  void ContextMenu::openSubmenuAt(std::size_t idx) noexcept {
    if (idx >= item_count_ || itemAt(idx).kind != ItemKind::Submenu || itemAt(idx).submenu == nullptr) {
      closeActiveSubmenu();
      return;
    }
    ContextMenu* sub = itemAt(idx).submenu;
    if (active_submenu_ == sub && sub->isOpen() && active_submenu_row_ == idx) {
      return;
    }
    closeActiveSubmenu();

    if (sub->bridge_ == nullptr && bridge_ != nullptr) {
      sub->bridge(bridge_);
    }
    sub->overflowMode(overflow_mode_);
    sub->parent_menu_ = this;

    const Bounds row_b = itemBounds(idx);
    active_submenu_ = sub;
    active_submenu_row_ = idx;

    if (popover_.isUsingMultiWindowPopup()) {
      const Bounds pop_sc = popover_.activeScreenBounds();
      const Bounds screen_row(pop_sc.x + row_b.x, pop_sc.y + row_b.y, row_b.width, row_b.height);
      sub->openBeside(screen_row, PopoverPlacement::RightStart, host_frame_, true);
    } else {
      sub->openBeside(row_b, PopoverPlacement::RightStart, host_frame_, false);
    }
  }

  void ContextMenu::moveSelection(int delta) noexcept {
    if (item_count_ == 0) {
      return;
    }
    std::size_t start = hovered_index_;
    for (std::size_t step = 0; step < item_count_; ++step) {
      if (start >= item_count_) {
        start = (delta > 0) ? 0 : (item_count_ - 1u);
      } else if (delta > 0) {
        start = (start + 1u) % item_count_;
      } else {
        start = (start == 0) ? (item_count_ - 1u) : (start - 1u);
      }
      if (isSelectableItem(start)) {
        hovered_index_ = start;
        if (active_submenu_ != nullptr && active_submenu_row_ != hovered_index_) {
          closeActiveSubmenu();
        }
        redraw();
        return;
      }
    }
  }

  void ContextMenu::activateItem(std::size_t idx) noexcept {
    if (!isSelectableItem(idx)) {
      return;
    }
    MenuItem& item = itemAt(idx);
    if (item.kind == ItemKind::Action) {
      closeCascade();
      if (item.on_action) {
        item.on_action();
      }
    } else if (item.kind == ItemKind::Toggle) {
      item.checked = !item.checked;
      if (item.on_toggle) {
        item.on_toggle(item.checked);
      }
      redraw();
    } else if (item.kind == ItemKind::Submenu) {
      openSubmenuAt(idx);
    }
  }

  bool ContextMenu::stepHoverAnimation(float dt) noexcept {
    const bool has_hover = isSelectableItem(hovered_index_);
    const float target_y = has_hover ? itemBounds(hovered_index_).y : 0.0f;
    bool needs_redraw = false;
    const bool animating =
        detail::stepHoverSlide(has_hover, dt, target_y, hover_alpha_, hover_y_, hover_pos_init_, needs_redraw);
    if (needs_redraw) {
      redraw();
    }
    return animating;
  }

  bool ContextMenu::tick(float dt) noexcept {
    external_tick_ = true;
    bool anim = onTick(dt);
    for (std::size_t i = 0; i < child_count_; ++i) {
      if (Frame* child = childAt(i); child != nullptr && child->isVisible()) {
        anim = child->tick(dt) || anim;
      }
    }
    return anim;
  }

  bool ContextMenu::onTick(float dt) noexcept {
    bool anim = stepHoverAnimation(dt);
    if (popover_.isOpen()) {
      anim = popover_.onTick(dt) || anim;
    }
    if (active_submenu_ != nullptr) {
      if (active_submenu_->isOpen()) {
        anim = active_submenu_->tick(dt) || anim;
      } else {
        active_submenu_ = nullptr;
        active_submenu_row_ = kNoIndex;
      }
    }
    return anim;
  }

  bool ContextMenu::hitTest(Point pt) const noexcept {
    if (!visible_) {
      return false;
    }
    if (menu_card_bounds_.contains(pt)) {
      return true;
    }
    if (header_frame_ != nullptr && header_frame_->isVisible() && header_frame_->hitTest(pt)) {
      return true;
    }
    if (footer_frame_ != nullptr && footer_frame_->isVisible() && footer_frame_->hitTest(pt)) {
      return true;
    }
    return false;
  }

  CursorStyle ContextMenu::cursorAt(Point pt) const noexcept {
    if (!visible_ || !hitTest(pt)) {
      return CursorStyle::Default;
    }
    if (header_frame_ != nullptr && header_frame_->isVisible() && header_frame_->hitTest(pt)) {
      return header_frame_->cursorAt(pt);
    }
    if (footer_frame_ != nullptr && footer_frame_->isVisible() && footer_frame_->hitTest(pt)) {
      return footer_frame_->cursorAt(pt);
    }
    const std::size_t idx = itemIndexAt(pt);
    return isSelectableItem(idx) ? CursorStyle::Pointer : CursorStyle::Default;
  }

  void ContextMenu::draw(Canvas& canvas) {
    if (!visible_) {
      return;
    }
    Font label_font = font_override_ ? *font_override_ : Font{13.0f};
    Font shortcut_font(label_font.atlas(), std::max(10.0f, label_font.size() - 1.5f));
    detail::bindFontPairAtlas(canvas, label_font, shortcut_font);
    if (!external_tick_) {
      constexpr float kFallbackDt = 1.0f / 60.0f;
      if (stepHoverAnimation(kFallbackDt)) {
        redraw();
      }
    }

    const bool draw_own_card = (parent_ != &popover_) || popover_.isChromeless();
    if (draw_own_card && menu_card_bounds_.width > 0.0f && menu_card_bounds_.height > 0.0f) {
      detail::drawSurfaceCard(canvas, menu_card_bounds_, corner_radius_, surface_color_, border_color_, border_width_,
                              shadow_spread_, shadow_color_,
                              backdrop_effect_enabled_ && !popover_.isUsingMultiWindowPopup(), backdrop_effect_params_);
    }

    if (isSelectableItem(hovered_index_)) {
      const float pill_y = hover_pos_init_ ? hover_y_ : itemBounds(hovered_index_).y;
      const float alpha = hover_pos_init_ ? hover_alpha_ : 1.0f;
      if (alpha > 0.01f) {
        const Bounds pill_b(menu_card_bounds_.x + card_padding_, pill_y,
                            std::max(0.0f, menu_card_bounds_.width - card_padding_ * 2.0f), row_height_);
        const Color hcol = itemAt(hovered_index_).danger ? danger_color_.withAlpha(0.18f * alpha)
                                                         : hover_color_.withAlpha(hover_color_.aFloat() * alpha);
        canvas.noBorder().noShadow().color(hcol).roundedRect(pill_b, radii::kControl);
      }
    }

    bool has_toggle = false;
    for (std::size_t i = 0; i < item_count_; ++i) {
      if (itemAt(i).kind == ItemKind::Toggle) {
        has_toggle = true;
        break;
      }
    }

    const float text_inset_left = has_toggle ? 28.0f : 12.0f;
    for (std::size_t i = 0; i < item_count_; ++i) {
      const MenuItem& item = itemAt(i);
      const Bounds rb = itemBounds(i);
      if (rb.width <= 0.0f || rb.height <= 0.0f) {
        continue;
      }

      if (item.kind == ItemKind::Separator) {
        const float line_y = rb.y + rb.height * 0.5f;
        canvas.noShadow()
            .color(border_color_.a() > 0 ? border_color_ : palette::kBorderSubtle)
            .line(rb.x + 8.0f, line_y, rb.right() - 8.0f, line_y, 1.0f);
        continue;
      }

      const bool is_hovered = (i == hovered_index_);
      Color fg = item.danger ? danger_color_ : text_color_;
      if (!item.enabled) {
        fg = fg.withAlpha(0.45f);
      }

      if (item.kind == ItemKind::Toggle && item.checked) {
        const float cx = rb.x + 14.0f;
        const float cy = rb.y + rb.height * 0.5f;
        detail::drawCheckmarkStroke(canvas, cx, cy, 8.5f, accent_color_, 1.8f);
      }

      const float right_reserve = item.kind == ItemKind::Submenu ? 24.0f : (item.shortcut_len > 0 ? 72.0f : 10.0f);
      const Bounds label_b(rb.x + text_inset_left, rb.y, std::max(0.0f, rb.width - text_inset_left - right_reserve),
                           rb.height);
      canvas.color(fg).pooledText(labelCacheAt(i), item.labelView(), label_font, label_b, Alignment::Left,
                                  WrapMode::None, true, VerticalAlignment::Center);

      if (item.shortcut_len > 0) {
        const Bounds sc_b(rb.x + text_inset_left, rb.y, std::max(0.0f, rb.width - text_inset_left - 10.0f), rb.height);
        canvas.color(is_hovered ? fg.withAlpha(0.8f) : muted_color_)
            .pooledText(shortcutCacheAt(i), item.shortcutView(), shortcut_font, sc_b, Alignment::Right, WrapMode::None,
                        true, VerticalAlignment::Center);
      } else if (item.kind == ItemKind::Submenu) {
        const float cx = rb.right() - 12.0f;
        const float cy = rb.y + rb.height * 0.5f;
        canvas.noShadow()
            .color(is_hovered ? fg : muted_color_)
            .line(Point(cx - 2.5f, cy - 4.0f), Point(cx + 2.0f, cy), 1.5f)
            .line(Point(cx + 2.0f, cy), Point(cx - 2.5f, cy + 4.0f), 1.5f);
      }
    }

    Frame::drawChildren(canvas);
  }

  void ContextMenu::drawChildren(Canvas& /*canvas*/) noexcept {
    // Children (headerFrame/footerFrame) are rendered inside ContextMenu::draw().
  }

  void ContextMenu::onEvent(const MouseEvent& event) {
    if (!visible_) {
      return;
    }

    if (header_frame_ != nullptr && header_frame_->isVisible() && header_frame_->hitTest(event.position)) {
      if (hovered_index_ != kNoIndex) {
        hovered_index_ = kNoIndex;
        redraw();
      }
      return;
    }
    if (footer_frame_ != nullptr && footer_frame_->isVisible() && footer_frame_->hitTest(event.position)) {
      if (hovered_index_ != kNoIndex) {
        hovered_index_ = kNoIndex;
        redraw();
      }
      return;
    }

    if (event.type == MouseEventType::Move) {
      const std::size_t idx = itemIndexAt(event.position);
      if (isSelectableItem(idx)) {
        if (hovered_index_ != idx) {
          hovered_index_ = idx;
          if (!hover_pos_init_) {
            hover_y_ = itemBounds(idx).y;
            hover_alpha_ = 1.0f;
            hover_pos_init_ = true;
          }
          if (itemAt(idx).kind == ItemKind::Submenu) {
            openSubmenuAt(idx);
          } else {
            closeActiveSubmenu();
          }
          redraw();
        }
      } else if (hovered_index_ != kNoIndex) {
        hovered_index_ = kNoIndex;
        redraw();
      }
    } else if (event.type == MouseEventType::Down) {
      if (menu_card_bounds_.contains(event.position)) {
        const std::size_t idx = itemIndexAt(event.position);
        if (isSelectableItem(idx)) {
          hovered_index_ = idx;
          activateItem(idx);
          event.consumed = true;
        }
      } else if (is_open_ && !hitTest(event.position)) {
        close();
      }
    } else if (event.type == MouseEventType::Exit) {
      if (active_submenu_ == nullptr && hovered_index_ != kNoIndex) {
        hovered_index_ = kNoIndex;
        redraw();
      }
    }
  }

  void ContextMenu::onEvent(const KeyEvent& event) {
    if (!visible_ || event.type != KeyEventType::Down) {
      return;
    }

    if (active_submenu_ != nullptr && active_submenu_->isOpen()) {
      active_submenu_->onEvent(event);
      if (event.consumed) {
        return;
      }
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
      case Key::Right:
        if (hovered_index_ < item_count_ && itemAt(hovered_index_).kind == ItemKind::Submenu &&
            itemAt(hovered_index_).submenu != nullptr) {
          openSubmenuAt(hovered_index_);
          if (active_submenu_ != nullptr) {
            active_submenu_->moveSelection(1);
          }
          event.consumed = true;
        }
        break;
      case Key::Left:
        if (parent_menu_ != nullptr) {
          close();
          event.consumed = true;
        }
        break;
      case Key::Enter:
      case Key::Space:
        if (isSelectableItem(hovered_index_)) {
          activateItem(hovered_index_);
          event.consumed = true;
        }
        break;
      case Key::Escape:
        close();
        event.consumed = true;
        break;
      default:
        break;
    }
  }

}  // namespace reflet
