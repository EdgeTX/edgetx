/*
 * Copyright (C) EdgeTX
 *
 * Based on code named
 *   opentx - https://github.com/opentx/opentx
 *   th9x - http://code.google.com/p/th9x
 *   er9x - http://code.google.com/p/er9x
 *   gruvin9x - http://code.google.com/p/gruvin9x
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

#include "LvglWrapper.h"
#include "file_browser.h"
#include "lib_file.h"
#include "fonts.h"
#include "sdcard.h"

#include <list>
#include <string>

#define CELL_CTRL_DIR  LV_TABLE_CELL_CTRL_CUSTOM_1
#define CELL_CTRL_FILE LV_TABLE_CELL_CTRL_CUSTOM_2

static int strnatcasecmp(char const *s1, char const *s2)
{
  int i1, i2;
  char c1, c2;

  i1 = i2 = 0;
  while (true) {
    c1 = s1[i1]; c2 = s2[i2];

    if (c1 == 0 && c2 == 0) {
      return 0;
    }

    if (isdigit(c1) && isdigit(c2)) {
      int num_cmp = 0;
      while (true) {
        if (!num_cmp) {
          if (c1 < c2) {
            num_cmp = -1;
          } else if (c1 > c2) {
            num_cmp = 1;
          }
        }
        i1 += 1; i2 += 1;
        c1 = s1[i1]; c2 = s2[i2];
        if (!isdigit(c1) && !isdigit(c2))
          break;
        if (!isdigit(c1)) {
          num_cmp = -1;
          break;
        }
        if (!isdigit(c2)) {
          num_cmp = 1;
          break;
        }
      }
      if (num_cmp)
        return num_cmp;
    }

    c1 = toupper(c1);
    c2 = toupper(c2);

    if (c1 < c2)
      return -1;

    if (c1 > c2)
      return +1;

    i1 += 1; i2 += 1;
  }
}

// natural comparison, not case sensitive.
static bool natural_compare_nocase(const std::string & first, const std::string & second)
{
  return strnatcasecmp(first.c_str(), second.c_str()) < 0;
}

int FileBrowser::scan_files(std::list<std::string>& files,
                      std::list<std::string>& directories)
{
  FILINFO fno;
  DIR dir;

  // A Lua script can chdir() behind the browser's back: point FatFs back at
  // the tracked folder and list that, so the list and file actions agree.
  if (etxChdir(currentPath.c_str()) != FR_OK) {
    currentPath = ROOT_PATH;
    etxChdir(currentPath.c_str());
  }

  FRESULT res = f_opendir(&dir, currentPath.c_str()); // Open the directory
  if (res != FR_OK) return -1;

  // read all entries
  bool firstTime = true;
  for (;;) {
    if (firstTime && currentPath != ROOT_PATH) {
      strcpy(fno.fname, "..");
      fno.fattrib = AM_DIR;
    } else {
      res = f_readdir(&dir, &fno);

      if (res != FR_OK || fno.fname[0] == 0)
        break; // Break on error or end of dir
      if (fno.fattrib & (AM_HID|AM_SYS)) continue;    /* Ignore hidden and system files */
      if (fno.fname[0] == '.') continue;              // Ignore hidden files under UNIX
    }
    firstTime = false;

    if (fno.fattrib & AM_DIR) {
      directories.push_back((char*)fno.fname);
    } else {
      files.push_back((char*)fno.fname);
    }
  }

  directories.sort(natural_compare_nocase);
  files.sort(natural_compare_nocase);

  return 0;
}

void FileBrowser::setFullPath(const char* name)
{
  if (currentPath.back() == '/')
    fullPathBuf = currentPath + name;
  else
    fullPathBuf = currentPath + "/" + name;
}

FileBrowser::FileBrowser(Window* parent, const rect_t& rect, const char* dir) :
    TableField(parent, rect), currentPath((dir && dir[0]) ? dir : "/")
{
  // Normalize once: drop any trailing slash (except root) so the join/parent
  // logic never has to deal with it later.
  while (currentPath.size() > 1 && currentPath.back() == '/') currentPath.pop_back();

  if (etxChdir(currentPath.c_str()) != FR_OK) {
    currentPath = ROOT_PATH;  // keep currentPath in sync with the FatFs CWD
    etxChdir(currentPath.c_str());
  }

  setAutoEdit();

  setLongPressHandler([=]() {
    int row = getSelected();
    bool is_dir = lv_table_has_cell_ctrl(lvobj, row, 0, CELL_CTRL_DIR);
    onPressLong(lv_table_get_cell_value(lvobj, row, 0), is_dir);
  });
}

void FileBrowser::setFileAction(FileAction fct) { fileAction = std::move(fct); }
void FileBrowser::setFileSelected(FileAction fct) { fileSelected = std::move(fct); }

void FileBrowser::refresh()
{
  std::list<std::string> files;
  std::list<std::string> directories;
  if (scan_files(files, directories) < 0) return;

  setRowCount(files.size() + directories.size());

  uint16_t row = 0;
  for (const auto& name: directories) {

    // LV_SYMBOL_DIRECTORY
    lv_table_set_cell_value(lvobj, row, 0, name.c_str());
    lv_table_set_cell_ctrl(lvobj, row, 0, CELL_CTRL_DIR);
    row++;
  }

  for (const auto& name: files) {
    // LV_SYMBOL_FILE
    lv_table_set_cell_value(lvobj, row, 0, name.c_str());
    lv_table_clear_cell_ctrl(lvobj, row, 0, CELL_CTRL_DIR);
    row++;
  }

  select(0, 0);
}

void FileBrowser::adjustWidth()
{
  lv_obj_update_layout(lvobj);
  setColumnWidth(0, lv_obj_get_width(lvobj));
}

void FileBrowser::onSelected(uint16_t row, uint16_t col)
{
  bool is_dir = lv_table_has_cell_ctrl(lvobj, row, col, CELL_CTRL_DIR);
  onSelected(lv_table_get_cell_value(lvobj, row, col), is_dir);
}

void FileBrowser::onPress(uint16_t row, uint16_t col)
{
  bool is_dir = lv_table_has_cell_ctrl(lvobj, row, col, CELL_CTRL_DIR);
  onPress(lv_table_get_cell_value(lvobj, row, col), is_dir);
}

void FileBrowser::onDrawBegin(uint16_t row, uint16_t col, TableDrawPart* dsc)
{
  lv_coord_t cell_left = lv_obj_get_style_pad_left(lvobj, LV_PART_ITEMS);
  dsc->label_dsc->ofs_x = getFontHeight(FONT(STD)) + cell_left;
}

void FileBrowser::onDrawEnd(uint16_t row, uint16_t col, TableDrawPart* dsc)
{
  const char* sym = nullptr;
  if (lv_table_has_cell_ctrl(lvobj, row, 0, CELL_CTRL_DIR)) {
    // dir
    const char* dir = lv_table_get_cell_value(lvobj, row, 0);
    if (dir[0] == '.')
      sym = LV_SYMBOL_LEFT;
    else
      sym = LV_SYMBOL_DIRECTORY;
  } else {
    // file
    sym = LV_SYMBOL_FILE;
  }

  lv_area_t coords;
  lv_coord_t area_h = lv_area_get_height(dsc->draw_area);

  lv_coord_t font_h = getFontHeight(FONT(STD));

  coords.x1 = dsc->draw_area->x1;
  coords.x2 = coords.x1 + font_h - 1;
  coords.y1 = dsc->draw_area->y1 + (area_h - font_h) / 2;
  coords.y2 = coords.y1 + font_h - 1;

  // The queued filename still needs its offset when the renderer runs.
  auto icon = *dsc->label_dsc;
  icon.base.obj = nullptr;
  icon.ofs_x = 0;
  icon.text = sym;
  icon.text_length = LV_TEXT_LEN_MAX;
  icon.text_local = 0;
  lv_draw_label(dsc->draw_ctx, &icon, &coords);
}

void FileBrowser::onSelected(const char* name, bool is_dir)
{
  if (is_dir) {
    if (fileSelected) fileSelected(nullptr, nullptr, nullptr, is_dir);
    selected = nullptr;
    return;
  }

  setFullPath(name);
  if (fileSelected) fileSelected(currentPath.c_str(), name, fullPathBuf.c_str(), is_dir);
  selected = name;
}

void FileBrowser::onPress(const char* name, bool is_dir)
{
  if (is_dir) {
    std::string nextPath = currentPath;
    if (strcmp(name, "..") == 0) {
      // Go up: trim last segment (f_chdir("..") / f_getcwd are no-ops on exFAT).
      auto pos = nextPath.find_last_of('/');
      nextPath = (pos == 0 || pos == std::string::npos) ? "/" : nextPath.substr(0, pos);
    } else {
      setFullPath(name);
      nextPath = fullPathBuf;
    }
    // Only commit the tracked path if the CWD actually changed.
    if (etxChdir(nextPath.c_str()) == FR_OK) currentPath = nextPath;
    if (fileSelected) fileSelected(nullptr, nullptr, nullptr, is_dir);
    selected = nullptr;
    refresh();
    return;
  }

  if (!selected || (selected != name)) {
    onSelected(name, is_dir);
    return;
  }

  if (fileAction){
    setFullPath(name);
    fileAction(currentPath.c_str(), name, fullPathBuf.c_str(), is_dir);
  }
}

void FileBrowser::onPressLong(const char* name, bool is_dir)
{
  // the synthetic parent-directory row is navigation-only
  if (strcmp(name, "..") == 0) return;

  if (!selected || (selected != name)) {
    onSelected(name, is_dir);
  }

  if (fileAction){
    setFullPath(name);
    fileAction(currentPath.c_str(), name, fullPathBuf.c_str(), is_dir);
  }
}
