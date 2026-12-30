/*
 * Copyright (C) EdgeTX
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

#include <string.h>

#include "etx_lv_theme.h"
#include "rtif/ui/rtif_ui.h"

void rtifUiShowBanner(const char* text)
{
  static lv_obj_t* banner;
  if (!banner) {
    if (!text) return;
    // Above every page, dialog and popup. A label takes no touch events.
    banner = etx_label_create(lv_layer_sys(), FONT_BOLD_INDEX);
    etx_solid_bg(banner, COLOR_THEME_WARNING_INDEX);
    etx_txt_color(banner, COLOR_THEME_PRIMARY2_INDEX);
    etx_padding(banner, PAD_SMALL);
    lv_obj_align(banner, LV_ALIGN_TOP_MID, 0, 0);
  }
  if (!text) {
    lv_obj_add_flag(banner, LV_OBJ_FLAG_HIDDEN);
    return;
  }
  lv_obj_clear_flag(banner, LV_OBJ_FLAG_HIDDEN);
  // Setting a text draws the label again
  if (!strcmp(lv_label_get_text(banner), text)) return;
  lv_label_set_text(banner, text);
  // Only a label with a fixed width wraps its text
  lv_obj_set_width(banner, LV_SIZE_CONTENT);
  lv_obj_update_layout(banner);
  if (lv_obj_get_width(banner) > LCD_W) lv_obj_set_width(banner, LCD_W);
}
