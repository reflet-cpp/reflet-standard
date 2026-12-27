#include <reflet_kits/foundation/primitives/control_event_utils.h>
#include <reflet_kits/standard/controls/tab_bar.h>

#include <algorithm>
#include <cassert>
#include <utility>

namespace reflet {

  namespace {
    constexpr float kTabGap = 2.0f;
    constexpr float kTabPadX = 12.0f;
    constexpr float kCloseSize = 14.0f;
    constexpr float kCloseGap = 6.0f;
    constexpr float kIndicatorHeight = 2.0f;
    constexpr float kWheelScrollStep = 32.0f;
  }  // namespace

  TabBar::TabBar() noexcept {
    accessibleRole(AccessibleRole::Tab);
    bounds_ = Bounds(0.0f, 0.0f, 360.0f, tab_height_);
  }

  TabBar& TabBar::addTab(std::string_view label, bool closable, uint32_t id) noexcept {
    const TabItem item{label, closable, true, id};
    if (tab_count_ < kInlineTabs) {
      inline_tabs_[tab_count_] = item;
      inline_caches_[tab_count_] = TextCacheHandle{};
    } else {
      overflow_tabs_.push_back(item);
      overflow_caches_.push_back(TextCacheHandle{});
    }
    if (tab_count_ == 0) {
      active_tab_ = 0;
    }
    ++tab_count_;
    selection_.setCount(tab_count_);
    invalidateWidths();
    redraw();
    return *this;
  }

  TabBar& TabBar::removeTab(std::size_t index) noexcept {
    if (index >= tab_count_) {
      return *this;
    }

    if (index < kInlineTabs) {
      const std::size_t inline_end = std::min(tab_count_, kInlineTabs);
      for (std::size_t j = index; j + 1 < inline_end; ++j) {
        inline_tabs_[j] = inline_tabs_[j + 1];
        inline_caches_[j] = inline_caches_[j + 1];
      }
      if (!overflow_tabs_.empty()) {
        inline_tabs_[kInlineTabs - 1] = overflow_tabs_.front();
        inline_caches_[kInlineTabs - 1] = overflow_caches_.front();
        overflow_tabs_.erase(overflow_tabs_.begin());
        overflow_caches_.erase(overflow_caches_.begin());
      } else {
        inline_tabs_[inline_end - 1] = TabItem{};
        inline_caches_[inline_end - 1] = TextCacheHandle{};
      }
    } else {
      const std::size_t ov = index - kInlineTabs;
      const auto diff = static_cast<std::ptrdiff_t>(ov);
      overflow_tabs_.erase(overflow_tabs_.begin() + diff);
      overflow_caches_.erase(overflow_caches_.begin() + diff);
    }

    --tab_count_;
    selection_.setCount(tab_count_);
    if (tab_count_ == 0) {
      active_tab_ = 0;
    } else if (index < active_tab_) {
      --active_tab_;
    } else if (active_tab_ >= tab_count_) {
      active_tab_ = tab_count_ - 1;
    }
    static_cast<void>(selection_.setSelected(active_tab_));

    hovered_tab_ = kNoIndex;
    hovered_close_ = kNoIndex;
    invalidateWidths();
    scroll_offset_ = std::clamp(scroll_offset_, 0.0f, maxScrollOffset());
    redraw();
    return *this;
  }

  TabBar& TabBar::clearTabs() noexcept {
    inline_tabs_.fill(TabItem{});
    inline_caches_.fill(TextCacheHandle{});
    inline_widths_.fill(0.0f);
    inline_prefix_x_.fill(0.0f);
    overflow_tabs_.clear();
    overflow_caches_.clear();
    overflow_widths_.clear();
    overflow_prefix_x_.clear();
    tab_count_ = 0;
    selection_.clear();
    cached_total_width_ = 0.0f;
    widths_dirty_ = false;
    active_tab_ = 0;
    hovered_tab_ = kNoIndex;
    hovered_close_ = kNoIndex;
    scroll_offset_ = 0.0f;
    redraw();
    return *this;
  }

  TabBar& TabBar::setActiveTab(std::size_t index) noexcept {
    if (index < tab_count_ && tabAt(index).enabled && active_tab_ != index) {
      active_tab_ = index;
      static_cast<void>(selection_.setSelected(index));
      ensureTabVisible(active_tab_);
      redraw();
    }
    return *this;
  }

  const TabItem& TabBar::tabAt(std::size_t index) const noexcept {
    static constexpr TabItem kEmptyTab{};
    assert(index < tab_count_ && "TabBar::tabAt index out of bounds");
    if (index >= tab_count_) {
      return kEmptyTab;
    }
    return (index < kInlineTabs) ? inline_tabs_[index] : overflow_tabs_[index - kInlineTabs];
  }

  TabItem& TabBar::mutableTabAt(std::size_t index) noexcept {
    return (index < kInlineTabs) ? inline_tabs_[index] : overflow_tabs_[index - kInlineTabs];
  }

  TextCacheHandle& TabBar::tabCacheAt(std::size_t index) const noexcept {
    return (index < kInlineTabs) ? inline_caches_[index] : overflow_caches_[index - kInlineTabs];
  }

  TabBar& TabBar::setTabEnabled(std::size_t index, bool enabled) noexcept {
    if (index < tab_count_) {
      TabItem& item = mutableTabAt(index);
      if (item.enabled != enabled) {
        item.enabled = enabled;
        redraw();
      }
    }
    return *this;
  }

  TabBar& TabBar::setTabHeight(float height) noexcept {
    const float next = std::max(18.0f, height);
    if (tab_height_ != next) {
      tab_height_ = next;
      redraw();
    }
    return *this;
  }

  TabBar& TabBar::setTabMinWidth(float min_width) noexcept {
    const float next = std::max(24.0f, min_width);
    if (tab_min_width_ != next) {
      tab_min_width_ = next;
      invalidateWidths();
      scroll_offset_ = std::clamp(scroll_offset_, 0.0f, maxScrollOffset());
      redraw();
    }
    return *this;
  }

  TabBar& TabBar::setScrollOffset(float offset) noexcept {
    const float clamped = std::clamp(offset, 0.0f, maxScrollOffset());
    if (scroll_offset_ != clamped) {
      scroll_offset_ = clamped;
      redraw();
    }
    return *this;
  }

  TabBar& TabBar::setOnTabChanged(TabChangedCallback cb) noexcept {
    on_tab_changed_ = std::move(cb);
    return *this;
  }

  TabBar& TabBar::setOnTabClose(TabCloseCallback cb) noexcept {
    on_tab_close_ = std::move(cb);
    return *this;
  }

  TabBar& TabBar::setFont(const Font& font) noexcept {
    if (font_override_) {
      *font_override_ = font;
    } else {
      static_cast<void>(font_override_.ensure(font));
    }
    invalidateWidths();
    redraw();
    return *this;
  }

  TabBar& TabBar::setTheme(const WindowTheme& th) noexcept {
    const bool light = (th.appearance == ThemeAppearance::Light);
    bg_color_ = light ? th.titlebar_bg : th.window_bg.interpolateWith(Color(0, 0, 0, 255), 0.16f);
    active_bg_color_ = th.window_bg;
    hover_bg_color_ = th.text_primary.withAlpha(light ? 0.06f : 0.08f);
    text_color_ = th.text_muted;
    active_text_color_ = th.text_primary;
    accent_color_ = th.accent;
    border_color_ = th.titlebar_border;
    close_hover_color_ = th.text_primary.withAlpha(light ? 0.12f : 0.14f);
    has_explicit_theme_ = true;
    redraw();
    return *this;
  }

  void TabBar::onThemeChanged(const WindowTheme& theme) noexcept {
    setTheme(theme);
  }

  Point TabBar::preferredSize() const noexcept {
    const float w = std::max(tab_min_width_, totalTabsWidth());
    return Point(w, tab_height_);
  }

  void TabBar::invalidateWidths() noexcept {
    widths_dirty_ = true;
  }

  void TabBar::ensureTabWidths() const noexcept {
    Font active_font = resolvedFont();
    const float fsize = active_font.size();
    const FontAtlas* fatlas = active_font.atlas();
    if (!widths_dirty_ && cached_font_size_ == fsize && cached_font_atlas_ == fatlas) {
      return;
    }

    const std::size_t overflow_count = (tab_count_ > kInlineTabs) ? (tab_count_ - kInlineTabs) : 0u;
    if (overflow_widths_.size() < overflow_count) {
      overflow_widths_.resize(overflow_count, 0.0f);
    }
    if (overflow_prefix_x_.size() < overflow_count) {
      overflow_prefix_x_.resize(overflow_count, 0.0f);
    }

    float total = 0.0f;
    for (std::size_t i = 0; i < tab_count_; ++i) {
      const TabItem& item = tabAt(i);
      const float text_w = detail::measureControlLabelWidth(item.label, active_font);
      const float close_w = item.closable ? (kCloseSize + kCloseGap) : 0.0f;
      const float w = std::max(tab_min_width_, text_w + kTabPadX * 2.0f + close_w);
      if (i < kInlineTabs) {
        inline_prefix_x_[i] = total;
        inline_widths_[i] = w;
      } else {
        overflow_prefix_x_[i - kInlineTabs] = total;
        overflow_widths_[i - kInlineTabs] = w;
      }
      total += w;
      if (i + 1 < tab_count_) {
        total += kTabGap;
      }
    }

    cached_total_width_ = total;
    cached_font_size_ = fsize;
    cached_font_atlas_ = fatlas;
    widths_dirty_ = false;
  }

  float TabBar::computeTabWidth(std::size_t index) const noexcept {
    ensureTabWidths();
    if (index >= tab_count_) {
      return tab_min_width_;
    }
    return (index < kInlineTabs) ? inline_widths_[index] : overflow_widths_[index - kInlineTabs];
  }

  float TabBar::tabOffsetAt(std::size_t index) const noexcept {
    ensureTabWidths();
    if (index >= tab_count_) {
      return cached_total_width_;
    }
    return (index < kInlineTabs) ? inline_prefix_x_[index] : overflow_prefix_x_[index - kInlineTabs];
  }

  float TabBar::totalTabsWidth() const noexcept {
    ensureTabWidths();
    return cached_total_width_;
  }

  float TabBar::maxScrollOffset() const noexcept {
    return std::max(0.0f, totalTabsWidth() - bounds_.width);
  }

  Bounds TabBar::tabBoundsAt(std::size_t index) const noexcept {
    const float cur_x = bounds_.x - scroll_offset_ + tabOffsetAt(index);
    const float h = (bounds_.height > 0.0f) ? bounds_.height : tab_height_;
    return Bounds(cur_x, bounds_.y, computeTabWidth(index), h);
  }

  Bounds TabBar::closeButtonBounds(const Bounds& tab_bounds) const noexcept {
    const float cx = tab_bounds.right() - kTabPadX * 0.5f - kCloseSize;
    const float cy = tab_bounds.y + (tab_bounds.height - kCloseSize) * 0.5f;
    return Bounds(cx, cy, kCloseSize, kCloseSize);
  }

  std::size_t TabBar::tabIndexAtPoint(Point pt) const noexcept {
    if (!bounds_.contains(pt)) {
      return kNoIndex;
    }
    float cur_x = bounds_.x - scroll_offset_;
    const float h = (bounds_.height > 0.0f) ? bounds_.height : tab_height_;
    for (std::size_t i = 0; i < tab_count_; ++i) {
      const float w = computeTabWidth(i);
      const Bounds tb(cur_x, bounds_.y, w, h);
      if (tb.contains(pt)) {
        return i;
      }
      cur_x += w + kTabGap;
    }
    return kNoIndex;
  }

  void TabBar::ensureTabVisible(std::size_t index) noexcept {
    if (index >= tab_count_ || bounds_.width <= 0.0f) {
      return;
    }
    const float tab_left = tabOffsetAt(index);
    const float tab_right = tab_left + computeTabWidth(index);
    if (tab_left < scroll_offset_) {
      scroll_offset_ = tab_left;
    } else if (tab_right > scroll_offset_ + bounds_.width) {
      scroll_offset_ = tab_right - bounds_.width;
    }
    scroll_offset_ = std::clamp(scroll_offset_, 0.0f, maxScrollOffset());
  }

  void TabBar::selectTabFromUser(std::size_t index) noexcept {
    if (index >= tab_count_ || !tabAt(index).enabled) {
      return;
    }
    const bool changed = (active_tab_ != index);
    active_tab_ = index;
    ensureTabVisible(active_tab_);
    if (changed && on_tab_changed_) {
      on_tab_changed_(active_tab_);
    }
    redraw();
  }

  void TabBar::triggerTabClose(std::size_t index) noexcept {
    if (index >= tab_count_) {
      return;
    }
    if (on_tab_close_) {
      on_tab_close_(index);
    } else {
      removeTab(index);
    }
  }

  CursorStyle TabBar::cursorAt(Point pt) const noexcept {
    if (!isVisible() || !bounds_.contains(pt)) {
      return CursorStyle::Default;
    }
    const std::size_t idx = tabIndexAtPoint(pt);
    if (idx != kNoIndex) {
      return tabAt(idx).enabled ? CursorStyle::Pointer : CursorStyle::NotAllowed;
    }
    return CursorStyle::Default;
  }

  void TabBar::draw(Canvas& canvas) {
    if (bounds_.width <= 0.0f || bounds_.height <= 0.0f) {
      return;
    }

    Color bg_col = bg_color_;
    Color active_bg_col = active_bg_color_;
    Color hover_bg_col = hover_bg_color_;
    Color text_col = text_color_;
    Color active_text_col = active_text_color_;
    Color accent_col = accent_color_;
    Color border_col = border_color_;
    Color close_hover_col = close_hover_color_;
    if (!has_explicit_theme_) {
      if (const WindowTheme* th = Environment::find<env::ThemeKey>(this)) {
        const bool light = (th->appearance == ThemeAppearance::Light);
        bg_col = light ? th->titlebar_bg : th->window_bg.interpolateWith(Color(0, 0, 0, 255), 0.16f);
        active_bg_col = th->window_bg;
        hover_bg_col = th->text_primary.withAlpha(light ? 0.06f : 0.08f);
        text_col = th->text_muted;
        active_text_col = th->text_primary;
        accent_col = th->accent;
        border_col = th->titlebar_border;
        close_hover_col = th->text_primary.withAlpha(light ? 0.12f : 0.14f);
      }
    }
    Font active_font = resolvedFont();

    canvas.noBorder().noShadow().color(bg_col).rect(bounds_);
    if (border_col.a() > 0) {
      canvas.color(border_col).rect(Bounds(bounds_.x, bounds_.bottom() - 1.0f, bounds_.width, 1.0f));
    }

    const bool needs_clip = (scroll_offset_ > 0.0f) || (totalTabsWidth() > bounds_.width);
    if (needs_clip) {
      canvas.pushClip(bounds_);
    }

    float cur_x = bounds_.x - scroll_offset_;
    for (std::size_t i = 0; i < tab_count_; ++i) {
      const float tab_w = computeTabWidth(i);
      const Bounds tb(cur_x, bounds_.y, tab_w, bounds_.height);
      cur_x += tab_w + kTabGap;

      // Early CPU culling for tabs scrolled outside viewport
      if (tb.right() < bounds_.x || tb.x > bounds_.right()) {
        continue;
      }

      const TabItem& item = tabAt(i);
      const bool is_active = (i == active_tab_);
      const bool is_hovered = (i == hovered_tab_) && item.enabled;

      if (is_active) {
        const CornerRadii tab_radii(radii::kControl, radii::kControl, 0.0f, 0.0f);
        canvas.color(active_bg_col).roundedRect(tb, tab_radii);
        canvas.color(accent_col)
            .rect(
                Bounds(tb.x + 4.0f, tb.bottom() - kIndicatorHeight, std::max(0.0f, tb.width - 8.0f), kIndicatorHeight));
      } else if (is_hovered) {
        const CornerRadii tab_radii(radii::kControl, radii::kControl, 0.0f, 0.0f);
        canvas.color(hover_bg_col).roundedRect(tb, tab_radii);
      }

      Color fg = is_active ? active_text_col : text_col;
      if (!item.enabled) {
        fg = fg.withAlpha(0.38f);
      }

      const float right_reserve = item.closable ? (kCloseSize + kCloseGap + kTabPadX * 0.5f) : kTabPadX;
      const Bounds label_bounds(tb.x + kTabPadX, tb.y, std::max(0.0f, tb.width - kTabPadX - right_reserve), tb.height);
      const Alignment text_align = item.closable ? Alignment::Left : Alignment::Center;
      canvas.color(fg).pooledText(tabCacheAt(i), item.label, active_font, label_bounds, text_align, WrapMode::None,
                                  true, VerticalAlignment::Center);

      if (item.closable) {
        const Bounds cb = closeButtonBounds(tb);
        if (hovered_close_ == i && item.enabled) {
          canvas.color(close_hover_col).roundedRect(cb, radii::kPill);
        }
        const float cx = cb.x + cb.width * 0.5f;
        const float cy = cb.y + cb.height * 0.5f;
        const float r = 3.2f;
        const Color x_col = (hovered_close_ == i && item.enabled) ? active_text_color_ : fg.withAlpha(0.75f);
        canvas.color(x_col)
            .line(Point(cx - r, cy - r), Point(cx + r, cy + r), 1.3f)
            .line(Point(cx + r, cy - r), Point(cx - r, cy + r), 1.3f);
      }
    }

    if (needs_clip) {
      canvas.popClip();
    }
  }

  void TabBar::onEvent(const MouseEvent& event) {
    if (event.type == MouseEventType::Exit) {
      if (hovered_tab_ != kNoIndex || hovered_close_ != kNoIndex) {
        hovered_tab_ = kNoIndex;
        hovered_close_ = kNoIndex;
        redraw();
      }
      return;
    }

    if (event.type == MouseEventType::Move) {
      const std::size_t idx = tabIndexAtPoint(event.position);
      std::size_t next_close = kNoIndex;
      if (idx != kNoIndex && tabAt(idx).closable && closeButtonBounds(tabBoundsAt(idx)).contains(event.position)) {
        next_close = idx;
      }
      if (hovered_tab_ != idx || hovered_close_ != next_close) {
        hovered_tab_ = idx;
        hovered_close_ = next_close;
        redraw();
      }
      return;
    }

    if (event.type == MouseEventType::Wheel && bounds_.contains(event.position)) {
      const float delta = (event.wheel_delta_x != 0.0f) ? event.wheel_delta_x : event.wheel_delta;
      if (delta != 0.0f && maxScrollOffset() > 0.0f) {
        setScrollOffset(scroll_offset_ - delta * kWheelScrollStep);
        event.consumed = true;
      }
      return;
    }

    if (event.type == MouseEventType::Down && bounds_.contains(event.position)) {
      const std::size_t idx = tabIndexAtPoint(event.position);
      if (idx != kNoIndex && tabAt(idx).enabled) {
        const TabItem& item = tabAt(idx);
        if (item.closable && closeButtonBounds(tabBoundsAt(idx)).contains(event.position)) {
          triggerTabClose(idx);
        } else {
          selectTabFromUser(idx);
        }
        event.consumed = true;
      }
    }
  }

  void TabBar::onEvent(const TouchEvent& event) {
    if (event.type == TouchEventType::Down && event.count > 0) {
      const Point pt = event.primaryPosition();
      const std::size_t idx = tabIndexAtPoint(pt);
      if (idx != kNoIndex && tabAt(idx).enabled) {
        const TabItem& item = tabAt(idx);
        if (item.closable && closeButtonBounds(tabBoundsAt(idx)).contains(pt)) {
          triggerTabClose(idx);
        } else {
          selectTabFromUser(idx);
        }
        event.consumed = true;
      }
    }
  }

  void TabBar::onEvent(const KeyEvent& event) {
    if (!isFocused() || event.type != KeyEventType::Down || tab_count_ == 0) {
      return;
    }

    if (event.key == Key::Left) {
      for (std::size_t i = active_tab_; i > 0; --i) {
        if (tabAt(i - 1).enabled) {
          selectTabFromUser(i - 1);
          break;
        }
      }
      event.consumed = true;
    } else if (event.key == Key::Right) {
      for (std::size_t i = active_tab_ + 1; i < tab_count_; ++i) {
        if (tabAt(i).enabled) {
          selectTabFromUser(i);
          break;
        }
      }
      event.consumed = true;
    } else if (event.key == Key::Home) {
      for (std::size_t i = 0; i < tab_count_; ++i) {
        if (tabAt(i).enabled) {
          selectTabFromUser(i);
          break;
        }
      }
      event.consumed = true;
    } else if (event.key == Key::End) {
      for (std::size_t i = tab_count_; i > 0; --i) {
        if (tabAt(i - 1).enabled) {
          selectTabFromUser(i - 1);
          break;
        }
      }
      event.consumed = true;
    }
  }

}  // namespace reflet
