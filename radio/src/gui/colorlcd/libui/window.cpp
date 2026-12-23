/*
 * Copyright (C) EdgeTX
 *
 * Based on code named
 *   libopenui - https://github.com/opentx/libopenui
 *
 * License GPLv2: http://www.gnu.org/licenses/gpl-2.0.html
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License version 2 as
 * published by the Free Software Foundation.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 */

#include "window.h"

#include "button.h"
#include "debug.h"
#include "etx_lv_theme.h"
#include "form.h"
#include "keyboard_base.h"
#include "keys.h"
#include "pagegroup.h"
#include "static.h"

//-----------------------------------------------------------------------------

class Layer
{
  static std::list<Layer> stack;

  Window*     window;
  lv_group_t* group;
  lv_group_t* prevGroup;

 public:
  explicit Layer(Window* w, lv_group_t* g, lv_group_t* pg) :
      window(w), group(g), prevGroup(pg)
  {
  }

  ~Layer() { lv_group_del(group); }

  static void push(Window* window);
  static void pop(Window* window);
  static void resetGroup(Window* window);
  static void deleteGroup(lv_group_t* g);

  static Window* back();
  static Window* walk(std::function<bool(Window* w)> check);
};

std::list<Layer> Layer::stack;

// Something new covers a finger that is still down (a key opened it): the
// press is lost, or its release would act on the page underneath, close it
// say, with a menu of that page's on top. A press that opened the window
// itself goes on as it was.
static void losePressUnderneath()
{
  for (lv_indev_t* i = lv_indev_get_next(nullptr); i; i = lv_indev_get_next(i))
    if (lv_indev_get_type(i) == LV_INDEV_TYPE_POINTER &&
        i != lv_indev_get_act() && i->proc.types.pointer.act_obj)
      lv_indev_wait_release(i);
}

// LVGL forgets a pressed object that is deleted, but not a scrolled one,
// and walks up from it at the finger's release.
static void forgetScrolled(lv_obj_t* deleted)
{
  for (lv_indev_t* i = lv_indev_get_next(nullptr); i; i = lv_indev_get_next(i)) {
    if (lv_indev_get_type(i) != LV_INDEV_TYPE_POINTER) continue;
    auto& pointer = i->proc.types.pointer;
    for (lv_obj_t* o = pointer.scroll_obj; o; o = lv_obj_get_parent(o))
      if (o == deleted) {
        pointer.scroll_obj = nullptr;
        pointer.scroll_dir = LV_DIR_NONE;
        break;
      }
  }
}

void Layer::push(Window* w)
{
  losePressUnderneath();

  // save prev group
  auto pg = lv_group_get_default();

  // create a new group
  auto g = lv_group_create();
  w->assignLvGroup(g, true);

  // and store
  stack.emplace_back(w, g, pg);
}

void Layer::pop(Window* w)
{
  if (stack.empty()) return;

  if (back() == w) {
    lv_group_t* prevGroup = stack.back().prevGroup;
    stack.pop_back();
    w = back();
    if (w) {
      if (prevGroup) {
        w->assignLvGroup(prevGroup, true);
      } else if (!stack.empty()) {
        w->assignLvGroup(stack.back().group, true);
      } else {
        lv_group_set_default(NULL);
      }
    } else {
      lv_group_set_default(NULL);
    }
  } else {
    for (auto it = stack.begin(); it != stack.end(); it++) {
      if (it->window == w) {
        // Erasing deletes this layer's group: the layer above returns to
        // the group this one would have returned to. It may have been opened
        // on another group of this window (the quick menu has several).
        auto above = std::next(it);
        if (above != stack.end()) above->prevGroup = it->prevGroup;
        stack.erase(it);
        return;
      }
    }
    return;
  }
}

void Layer::deleteGroup(lv_group_t* g)
{
  // A layer opened on it returns to the layer below's (pop()).
  for (auto& layer : stack)
    if (layer.prevGroup == g) layer.prevGroup = nullptr;

  bool current = lv_group_get_default() == g;
  lv_group_del(g);
  if (current && !stack.empty())
    stack.back().window->assignLvGroup(stack.back().group, true);
}

Window* Layer::back()
{
  if (stack.empty()) return nullptr;
  return stack.back().window;
}

Window* Layer::walk(std::function<bool(Window* w)> check)
{
  for (auto layer = stack.crbegin(); layer != stack.crend(); layer++) {
    if (layer->window && check(layer->window))
      return layer->window;
  }

  return nullptr;
}

void Layer::resetGroup(Window* window)
{
  for (auto layer = stack.crbegin(); layer != stack.crend(); layer++) {
    if (layer->window == window) {
      window->assignLvGroup(layer->group, true);
    }
  }
}

//-----------------------------------------------------------------------------

std::list<Window *> Window::trash;

Window* Window::topWindow() { return Layer::back(); }

Window* Window::firstOpaque()
{
  Window* w = Layer::walk([=](Window *w) mutable -> bool {
    return w->hasWindowFlag(OPAQUE);
  });
  return w;
}

PageGroup* Window::pageGroup()
{
  Window* w = Layer::walk([=](Window *w) mutable -> bool {
    return w->isPageGroup();
  });
  return (PageGroup*)w;
}

//-----------------------------------------------------------------------------

const lv_obj_class_t window_base_class = {
    .base_class = &lv_obj_class,
    .constructor_cb = nullptr,
    .destructor_cb = nullptr,
    .user_data = nullptr,
    .event_cb = nullptr,
    .width_def = LV_DPI_DEF,
    .height_def = LV_DPI_DEF,
    .editable = LV_OBJ_CLASS_EDITABLE_FALSE,
    .group_def = LV_OBJ_CLASS_GROUP_DEF_FALSE,
    .instance_size = sizeof(lv_obj_t)};

lv_obj_t *window_create(lv_obj_t *parent)
{
  return etx_create(&window_base_class, parent);
}

void Window::window_event_cb(lv_event_t *e)
{
  Window *window = (Window *)lv_obj_get_user_data(lv_event_get_current_target(e));
  if (window)
    window->eventHandler(e);
}

void Window::eventHandler(lv_event_t *e)
{
  static bool _longPressed = false;

  lv_event_code_t code = lv_event_get_code(e);

  if (code == LV_EVENT_DELETE || deleted()) return;

  if (customEventHandler(code, e)) return;

  switch (code) {
    case LV_EVENT_SCROLL: {
      lv_obj_t *target = lv_event_get_target(e);
      // exclude pointer based scrolling (only focus scrolling)
      if (!lv_obj_is_scrolling(target) && ((windowFlags & NO_FORCED_SCROLL) == 0)) {
        lv_point_t *p = (lv_point_t *)lv_event_get_param(e);
        lv_coord_t scroll_y = lv_obj_get_scroll_y(target);
        lv_coord_t scroll_bottom = lv_obj_get_scroll_bottom(target);

        // Force scroll to top or bottom when near either edge.
        // Only applies when using rotary encoder or keys.
        // Limit is 2 standard size labels with some extra padding
        constexpr lv_coord_t NEAR_LIMIT =
            (EdgeTxStyles::STD_FONT_HEIGHT + PAD_TINY * 2 + PAD_OUTLINE * 2) * 2 + PAD_MEDIUM * 2;

        TRACE("SCROLL[x=%d;y=%d;top=%d;bottom=%d,limit=%d]", p->x, p->y, scroll_y,
              scroll_bottom,NEAR_LIMIT);

        lv_coord_t scroll_by = 0;
        if (scroll_y > 0 && scroll_y <= NEAR_LIMIT && p->y > 0) {
          scroll_by = scroll_y;
        } else if (scroll_bottom > 0 && scroll_bottom <= NEAR_LIMIT && p->y < 0) {
          scroll_by = -scroll_bottom;
        }
        if (scroll_by != 0) {
          lv_obj_scroll_by(target, 0, scroll_by, LV_ANIM_OFF);
          // Don't call scrollHandler until next update
          return;
        }
      }

      lv_coord_t scroll_x = lv_obj_get_scroll_x(target);
      lv_coord_t scroll_y = lv_obj_get_scroll_y(target);
      if (scrollHandler) scrollHandler(scroll_x, scroll_y);

    } break;
    case LV_EVENT_CLICKED:
      TRACE("CLICKED[%p] %d", this, _longPressed);
      // Close keyboard when clicking outside edit / keyboard windows
      if (!isEditWindow())
        Keyboard::hideKeyboard();
      if (!_longPressed) {
        onClicked();
      }
      _longPressed = false;
      break;
    case LV_EVENT_CANCEL:
      TRACE("CANCEL[%p]", this);
      onCancel();
      break;
    case LV_EVENT_FOCUSED:
      if (focusHandler) focusHandler(true);
      break;
    case LV_EVENT_DEFOCUSED:
      if (focusHandler) focusHandler(false);
      break;
    case LV_EVENT_LONG_PRESSED:
      _longPressed = onLongPress();
      TRACE("LONG PRESS[%p] %d", this, _longPressed);
      break;
    default:
      break;
  }
}

//-----------------------------------------------------------------------------

Window::Window(Window *parent, const rect_t &rect, LvglCreate objConstruct) :
    rect(rect), parent(parent)
{
  lv_obj_t *lv_parent = parent ? parent->lvobj : nullptr;

  if (objConstruct == nullptr) objConstruct = window_create;
  lvobj = objConstruct(lv_parent);

  lv_obj_set_user_data(lvobj, this);
  lv_obj_add_event_cb(lvobj, Window::window_event_cb, LV_EVENT_ALL, nullptr);

  if (rect.x || rect.y) lv_obj_set_pos(lvobj, rect.x, rect.y);
  if (rect.w) lv_obj_set_width(lvobj, rect.w);
  if (rect.h) lv_obj_set_height(lvobj, rect.h);

  lv_obj_clear_flag(lvobj, LV_OBJ_FLAG_SCROLL_ELASTIC);

  if (parent) {
    parent->addChild(this);
  }
}

void Window::delayLoader(lv_event_t* e)
{
  auto w = (Window*)lv_obj_get_user_data(lv_event_get_target(e));
  if (w && !w->loaded) {
    w->loaded = true;
    w->delayedInit();
    // Runs mid-render (invalidations dropped): resolve layout before children draw
    lv_obj_update_layout(w->lvobj);
  }
}

void Window::delayLoad()
{
  lv_obj_add_event_cb(lvobj, Window::delayLoader, LV_EVENT_DRAW_MAIN_BEGIN, nullptr);
}

#if defined(DEBUG_WINDOWS)
std::string Window::getName() const { return "Window"; }

std::string Window::getRectString() const
{
  char result[32];
  sprintf(result, "[%d, %d, %d, %d]", left(), top(), width(), height());
  return result;
}

std::string Window::getIndentString() const
{
  std::string result;
  auto tmp = parent;
  while (tmp) {
    result += "  ";
    tmp = tmp->getParent();
  }
  return result;
}

std::string Window::getWindowDebugString(const char *name) const
{
  return getName() + (name ? std::string(" [") + name + "] " : " ") +
         getRectString();
}
#endif

void Window::pushLayer(bool hideParent)
{
  if (!layerCreated) {
    parentHidden = hideParent;
    layerCreated = true;
    if (parentHidden && Window::topWindow()) Window::topWindow()->hide();
    Layer::push(this);
  }
}

void Window::popLayer()
{
  if (layerCreated) {
    Layer::pop(this);
    if (parentHidden && Window::topWindow()) Window::topWindow()->show();
    layerCreated = false;
    parentHidden = false;
  }
}

void Window::assignLvGroup(lv_group_t* g, bool setDefault)
{
  if (setDefault)
    lv_group_set_default(g);

  // associate it with all input devices
  lv_indev_t* indev = lv_indev_get_next(NULL);
  while (indev) {
    lv_indev_set_group(indev, g);
    indev = lv_indev_get_next(indev);
  }
}

void Window::deleteLvGroup(lv_group_t* g)
{
  if (g) Layer::deleteGroup(g);
}

void Window::resetGroup()
{
  Layer::resetGroup(this);
}

void Window::setWindowFlag(WindowFlags flag)
{
  windowFlags |= flag;

  // honor the no focus flag of libopenui
  if (windowFlags & NO_FOCUS)
    lv_obj_clear_flag(lvobj, LV_OBJ_FLAG_CLICK_FOCUSABLE);

  if (windowFlags & NO_SCROLL)
    lv_obj_clear_flag(lvobj, LV_OBJ_FLAG_SCROLLABLE);

  if (windowFlags & NO_CLICK)
    lv_obj_clear_flag(lvobj, LV_OBJ_FLAG_CLICKABLE);
}

void Window::clearWindowFlag(WindowFlags flag) { windowFlags &= ~flag; }

void Window::setTextFlag(LcdFlags flag) { textFlags |= flag; }
void Window::clearTextFlag(LcdFlags flag) { textFlags &= ~flag; }

void Window::attach(Window *newParent)
{
  detach();
  if (newParent) {
    parent = newParent;
    newParent->addChild(this);
  }
}

void Window::detach()
{
  if (parent) {
    parent->children.remove(this);
    parent = nullptr;
  }
}

void Window::onClosing(CloseHandler h)
{
  closeHandlers.push_back(std::move(h));
}

// Close the window, and all its children.
// Remove from LVGL and save the window pointer for later destruction.
void Window::closeWindow()
{
  TRACE_WINDOWS("Close %p %s %s", this, getWindowDebugString().c_str(), deleted() ? "DELETED" : "");
  if (!deleted()) {
    _deleted = true;

    // Recursively delete child objects
    deleteChildren();

    // Remove from parent
    detach();

    // Remove layer (if needed) before calling handlers, so any windows
    // created by a handler are added to the restored lv_group
    popLayer();

    // Call onClosing handler functions (reverse order of creation)
    for (auto it = closeHandlers.rbegin(); it != closeHandlers.rend(); ++it) {
      (*it)();
    }
    closeHandlers.clear();

    // Save for destructor call
    trash.push_back(this);

    // Remove from LVGL
    if (lvobj != nullptr) {
      auto obj = lvobj;
      lvobj = nullptr;
      lv_obj_set_user_data(obj, nullptr);
      forgetScrolled(obj);
      lv_obj_del(obj);
    }
  }
}

void Window::clear()
{
  deleteChildren();
  if (lvobj != nullptr) {
    lv_obj_clean(lvobj);
  }
  invalidate();
}

void Window::deleteChildren()
{
  while (!children.empty())
    children.back()->closeWindow();
}

bool Window::hasFocus() const
{
  return lvobj && lv_obj_has_state(lvobj, LV_STATE_FOCUSED);
}

void Window::padLeft(coord_t pad) { lv_obj_set_style_pad_left(lvobj, pad, 0); }

void Window::padRight(coord_t pad)
{
  lv_obj_set_style_pad_right(lvobj, pad, 0);
}

void Window::padTop(coord_t pad) { lv_obj_set_style_pad_top(lvobj, pad, 0); }

void Window::padBottom(coord_t pad)
{
  lv_obj_set_style_pad_bottom(lvobj, pad, 0);
}

void Window::padAll(PaddingSize pad) { etx_padding(lvobj, pad, LV_PART_MAIN); }

void Window::checkEvents()
{
  auto copy = children;
  for (auto child : copy) {
    if (!child->deleted()) {
      child->checkEvents();
    }
  }
}

void Window::onEvent(event_t event)
{
  TRACE_WINDOWS("%s received event 0x%X",
                Window::getWindowDebugString("Window").c_str(), event);
  if (parent)
    parent->onEvent(event);
}

void Window::onClicked()
{
  if (parent && !(windowFlags & OPAQUE))
    parent->onClicked();
}

void Window::onCancel()
{
  if (parent)
    parent->onCancel();
}

bool Window::onLongPress()
{
  return true;
}

void Window::addChild(Window *window)
{
  auto lv_parent = lv_obj_get_parent(window->lvobj);
  if (lv_parent && (lv_parent != lvobj)) {
    lv_obj_set_parent(window->lvobj, lvobj);
  }

  children.push_back(window);
}

void Window::invalidate()
{
  if (lvobj) lv_obj_invalidate(lvobj);
}

void Window::setFlexLayout(lv_flex_flow_t flow, lv_coord_t padding,
                           coord_t width, coord_t height)
{
  lv_obj_set_flex_flow(lvobj, flow);
  if ((_LV_FLEX_COLUMN & flow) || (_LV_FLEX_WRAP & flow)) {
    lv_obj_set_style_pad_row(lvobj, padding, LV_PART_MAIN);
  }
  if (!(_LV_FLEX_COLUMN & flow) || (_LV_FLEX_WRAP & flow)) {
    lv_obj_set_style_pad_column(lvobj, padding, LV_PART_MAIN);
  }
  lv_obj_set_width(lvobj, width);
  lv_obj_set_height(lvobj, height);
}

FormLine *Window::newLine(FlexGridLayout &layout)
{
  return new FormLine(this, layout);
}

void Window::show(bool visible)
{
  if (!deleted() && lvobj) {
    if (lv_obj_has_flag(lvobj, LV_OBJ_FLAG_HIDDEN) == visible) {
      if (visible)
        lv_obj_clear_flag(lvobj, LV_OBJ_FLAG_HIDDEN);
      else
        lv_obj_add_flag(lvobj, LV_OBJ_FLAG_HIDDEN);
    }
  }
}

bool Window::isVisible()
{
  return !deleted() && lvobj && !lv_obj_has_flag(lvobj, LV_OBJ_FLAG_HIDDEN);
}

bool Window::isOnScreen()
{
  // Check window is at least partially visible
  if (!isVisible()) return false;
  lv_area_t a;
  lv_obj_get_coords(lvobj, &a);
  return a.x2 >= 0 && a.x1 < LCD_W && a.y2 >= 0 && a.y1 < LCD_H;
}

void Window::enable(bool enabled)
{
  if (!deleted() && lvobj) {
    if (lv_obj_has_state(lvobj, LV_STATE_DISABLED) == enabled) {
      if (enabled)
        lv_obj_clear_state(lvobj, LV_STATE_DISABLED);
      else
        lv_obj_add_state(lvobj, LV_STATE_DISABLED);
    }
  }
}

void Window::warning(bool state)
{
  if (!deleted() && lvobj) {
    if (lv_obj_has_state(lvobj, ETX_STATE_WARNING) != state) {
      if (!state)
        lv_obj_clear_state(lvobj, ETX_STATE_WARNING);
      else
        lv_obj_add_state(lvobj, ETX_STATE_WARNING);
    }
  }
}

#if defined(HARDWARE_TOUCH)
void Window::addBackButton()
{
  new ButtonBase(
      this, {0, 0, EdgeTxStyles::MENU_HEADER_HEIGHT, EdgeTxStyles::MENU_HEADER_HEIGHT},
      [=]() -> uint8_t {
        onCancel();
        return 0;
      },
      window_create);
}

void Window::addCustomButton(coord_t x, coord_t y, std::function<void()> action)
{
  new ButtonBase(
    this, {x, y, EdgeTxStyles::MENU_HEADER_HEIGHT, EdgeTxStyles::MENU_HEADER_HEIGHT},
    [=]() -> uint8_t {
      action();
      return 0;
    },
    window_create);
}
#endif

//-----------------------------------------------------------------------------

void NavWindow::onEvent(event_t event)
{
  switch (event) {
#if defined(HARDWARE_KEYS)
    case EVT_KEY_BREAK(KEY_MODEL):
      onPressMDL();
      break;

    case EVT_KEY_LONG(KEY_MODEL):
      onLongPressMDL();
      break;

    case EVT_KEY_BREAK(KEY_SYS):
      onPressSYS();
      break;

    case EVT_KEY_LONG(KEY_SYS):
      onLongPressSYS();
      break;

    case EVT_KEY_BREAK(KEY_TELE):
      onPressTELE();
      break;

    case EVT_KEY_LONG(KEY_TELE):
      onLongPressTELE();
      break;

    case EVT_KEY_BREAK(KEY_PAGEDN):
      onPressPGDN();
      break;

    case EVT_KEY_BREAK(KEY_PAGEUP):
      onPressPGUP();
      break;

    case EVT_KEY_LONG(KEY_PAGEDN):
      onLongPressPGDN();
      break;

    case EVT_KEY_LONG(KEY_PAGEUP):
      onLongPressPGUP();
      break;

    case EVT_KEY_LONG(KEY_EXIT):
      onLongPressRTN();
      break;
#endif

    default:
      if (bubbleEvents()) Window::onEvent(event);
  }
}

NavWindow::NavWindow(Window *parent, const rect_t &rect,
                     LvglCreate objConstruct) :
    Window(parent, rect, objConstruct)
{
  setWindowFlag(OPAQUE | IS_NAV_WINDOW);
}

#if defined(HARDWARE_KEYS)
void NavWindow::onPressSYS() { doKeyShortcut(EVT_KEY_BREAK(KEY_SYS)); }
void NavWindow::onLongPressSYS() { doKeyShortcut(EVT_KEY_LONG(KEY_SYS)); }
void NavWindow::onPressMDL() { doKeyShortcut(EVT_KEY_BREAK(KEY_MODEL)); }
void NavWindow::onLongPressMDL() { doKeyShortcut(EVT_KEY_LONG(KEY_MODEL)); }
void NavWindow::onPressTELE() { doKeyShortcut(EVT_KEY_BREAK(KEY_TELE)); }
void NavWindow::onLongPressTELE() { doKeyShortcut(EVT_KEY_LONG(KEY_TELE)); }
#endif

//-----------------------------------------------------------------------------

class SetupTextButton : public TextButton
{
 public:
  SetupTextButton(Window* parent, const rect_t& rect, const PageButtonDef& entry) :
      TextButton(parent, rect, STR_VAL(entry.title))
  {
    setPressHandler([=] {
      entry.createPage();
      return 0;
    });
    setCheckHandler([=]() {
      if (entry.isActive) check(entry.isActive());
      if (entry.enabled) show(entry.enabled());
    });

    lv_obj_set_width(label, lv_pct(100));
    etx_obj_add_style(label, styles->text_align_center, LV_PART_MAIN);
    lv_label_set_long_mode(label, LV_LABEL_LONG_WRAP);
  }

 protected:
};

SetupButtonGroup::SetupButtonGroup(Window* parent, const rect_t& rect, int cols,
                                   const PageButtonDef* pages, coord_t btnHeight) :
    Window(parent, rect)
{
  padAll(PAD_OUTLINE);
  setFlexLayout(LV_FLEX_FLOW_ROW_WRAP, PAD_SMALL);
  lv_obj_set_flex_align(lvobj, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_SPACE_EVENLY, LV_FLEX_ALIGN_SPACE_EVENLY);

  coord_t buttonWidth = (width() - PAD_SMALL * (cols + 1) - PAD_OUTLINE * 2) / cols;

  for (int p = 0; pages[p].title; p += 1) {
    new SetupTextButton(this, {0, 0, buttonWidth, btnHeight}, pages[p]);
  }
}

SetupLine::SetupLine(Window* parent, coord_t y, coord_t col2, PaddingSize padding, const char* title,
                    std::function<void(SetupLine*, coord_t, coord_t)> createEdit, coord_t lblYOffset) :
    Window(parent, {0, y, LCD_W - padding * 2, 0})
{
  padAll(PAD_ZERO);
  coord_t titleY = PAD_LARGE + lblYOffset;
  coord_t titleH = EdgeTxStyles::STD_FONT_HEIGHT;
  coord_t h = EdgeTxStyles::UI_ELEMENT_HEIGHT + PAD_TINY * 2 + lblYOffset * 2;
  if (createEdit) {
    coord_t editY = PAD_TINY;
    coord_t lblWidth = col2 - PAD_SMALL - PAD_TINY;
    if (title) {
      if (getTextWidth(title) >= lblWidth) {
        h += PAD_MEDIUM;
        titleY = 0;
        titleH = EdgeTxStyles::UI_ELEMENT_HEIGHT + PAD_TINY + PAD_LARGE;
        editY = PAD_SMALL + 1;
      }
      new StaticText(this, {PAD_TINY, titleY, lblWidth, titleH}, title);
    }
    setHeight(h);
    createEdit(this, col2, editY);
  } else {
    setHeight(h);
    new StaticText(this, {0, titleY, 0, titleH}, title, COLOR_THEME_PRIMARY1_INDEX, FONT(BOLD));
  }
}

coord_t SetupLine::showLines(Window* parent, coord_t y, coord_t col2, PaddingSize padding, const SetupLineDef* setupLines)
{
  Window* w;

  for (int i = 0; setupLines[i].title || setupLines[i].createEdit; i += 1) {
#if !defined(ALL_LANGS)
    w = new SetupLine(parent, y, col2, padding, setupLines[i].title, setupLines[i].createEdit);
#else
    w = new SetupLine(parent, y, col2, padding, setupLines[i].title ? setupLines[i].title() : nullptr, setupLines[i].createEdit);
#endif
    y += w->height() + padding;
  }

  return y;
}

//-----------------------------------------------------------------------------
