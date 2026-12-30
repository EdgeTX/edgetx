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

#include "form.h"
#include "keyboard_base.h"

#include "etx_lv_theme.h"

const lv_coord_t default_row_dsc[] = {LV_GRID_CONTENT, LV_GRID_CONTENT,
                                     LV_GRID_TEMPLATE_LAST};

FlexGridLayout::FlexGridLayout(const lv_coord_t col_dsc[],
                PaddingSize padding) :
    col_dsc(col_dsc), padding(padding)
{
}

FlexGridLayout::FlexGridLayout(const FlexGridLayout& g) :
    col_dsc(g.col_dsc), padding(g.padding)
{
}

void FlexGridLayout::apply(Window* w)
{
  w->padAll(padding);

  // layout
  lv_obj_set_layout(w->getLvObj(), LV_LAYOUT_GRID);
  if (col_dsc) {
    lv_obj_set_grid_dsc_array(w->getLvObj(), col_dsc, default_row_dsc);
  }
}

void FlexGridLayout::add(Window* w)
{
  if (col_dsc) {
    lv_obj_set_grid_cell(w->getLvObj(), LV_GRID_ALIGN_START, col_pos, col_span,
                         LV_GRID_ALIGN_CENTER, row_pos, row_span);
  }
}

void FlexGridLayout::resetPos()
{
  col_pos = 0;
  row_pos = 0;
}

void FlexGridLayout::nextColumn()
{
  col_pos += col_span;
}

void FlexGridLayout::nextRow()
{
  row_pos += row_span;
  col_pos = 0;
}

void FlexGridLayout::nextCell()
{
  nextColumn();
  if (col_dsc[col_pos] == LV_GRID_TEMPLATE_LAST) {
    nextRow();
  }
}

FormField::FormField(Window* parent, const rect_t& rect, LvglCreate objConstruct) :
    Window(parent, rect, objConstruct)
{
  setTextFlag(textFlags);
  lv_obj_add_flag(lvobj, LV_OBJ_FLAG_SCROLL_ON_FOCUS);

  onClosing([=]() {
    // Hide keyboard before parent windows finish closing
    Keyboard::fieldClosing(this);
    if (isEditMode()) setEditMode(false);
  });
}

void FormField::setEditMode(bool newEditMode)
{
  editMode = newEditMode;

  if (lvobj != nullptr) {
    lv_group_t* grp = (lv_group_t*)lv_obj_get_group(lvobj);
    if (grp != nullptr) lv_group_set_editing(grp, editMode);
  }
}

void FormField::onClicked()
{
  lv_indev_type_t indev_type = lv_indev_get_type(lv_indev_get_act());
  if (indev_type != LV_INDEV_TYPE_POINTER) {
    setEditMode(!editMode);
  }
}

void FormField::onCancel()
{
  if (isEditMode()) {
    setEditMode(false);
  } else {
    Window::onCancel();
  }
}

FormLine::FormLine(Window* parent, FlexGridLayout& layout) :
    Window(parent, rect_t{}), layout(layout)
{
  setWindowFlag(NO_FOCUS);

  layout.resetPos();
  layout.apply(this);

  lv_obj_set_width(lvobj, lv_pct(100));
  lv_obj_set_height(lvobj, LV_SIZE_CONTENT);
}

void FormLine::addChild(Window* window)
{
  Window::addChild(window);
  layout.add(window);
  layout.nextCell();
}
