// SPDX-License-Identifier: GPL-2.0-or-later
// Copyright (C) EdgeTX

#if defined(COLORLCD)
#include "gtests.h"
#include "LvglWrapper.h"
#include "gui/colorlcd/fonts.h"

namespace {
class LvglBehavior : public ::testing::Test
{
 protected:
  lv_obj_t* parent = nullptr;

  void SetUp() override
  {
    parent = lv_obj_create(lv_screen_active());
    lv_obj_set_size(parent, 160, 100);
  }

  void TearDown() override { lv_obj_delete(parent); }
};

void countEvent(lv_event_t* e)
{
  ++*static_cast<int*>(lv_event_get_user_data(e));
}

TEST_F(LvglBehavior, LabelsInheritStandardFont)
{
  const auto* standard = getFont(0);
  ASSERT_NE(nullptr, standard);
  EXPECT_EQ(standard, lv_font_get_default());
  auto label = lv_label_create(parent);
  EXPECT_EQ(standard, lv_obj_get_style_text_font(label, LV_PART_MAIN));
}

TEST_F(LvglBehavior, EncoderWrapsInBothDirections)
{
  auto table = lv_table_create(parent);
  lv_table_set_row_count(table, 3);
  lv_table_set_selected_cell(table, 0, 0);
  auto group = lv_group_create();
  lv_group_add_obj(group, table);
  lv_group_set_editing(group, true);
  auto encoder = lv_indev_create();
  lv_indev_set_type(encoder, LV_INDEV_TYPE_ENCODER);
  lv_indev_set_group(encoder, group);
  int step = -1;
  lv_indev_set_user_data(encoder, &step);
  lv_indev_set_read_cb(encoder, [](lv_indev_t* dev, lv_indev_data_t* data) {
    data->state = LV_INDEV_STATE_RELEASED;
    data->enc_diff = *static_cast<int*>(lv_indev_get_user_data(dev));
  });
  int changes = 0;
  lv_obj_add_event_cb(table, countEvent, LV_EVENT_VALUE_CHANGED, &changes);
  uint32_t row, col;
  lv_indev_read(encoder);
  lv_table_get_selected_cell(table, &row, &col);
  EXPECT_EQ(2u, row);
  step = 1;
  lv_indev_read(encoder);
  lv_table_get_selected_cell(table, &row, &col);
  EXPECT_EQ(0u, row);
  EXPECT_EQ(2, changes);
  lv_indev_delete(encoder);
  lv_group_delete(group);
}

TEST_F(LvglBehavior, TableKeysWrapRowsAndColumns)
{
  auto table = lv_table_create(parent);
  lv_table_set_row_count(table, 2);
  lv_table_set_column_count(table, 3);
  lv_table_set_selected_cell(table, 0, 0);
  auto check = [table](uint32_t key, uint32_t r, uint32_t c) {
    lv_obj_send_event(table, LV_EVENT_KEY, &key);
    uint32_t row, col;
    lv_table_get_selected_cell(table, &row, &col);
    EXPECT_EQ(r, row);
    EXPECT_EQ(c, col);
  };
  check(LV_KEY_LEFT, 1, 2);
  check(LV_KEY_RIGHT, 0, 0);
  check(LV_KEY_UP, 1, 0);
  check(LV_KEY_DOWN, 0, 0);
  check(LV_KEY_RIGHT, 0, 1);
}

TEST_F(LvglBehavior, EmptyAndSingleCellTablesDoNotEmitSelectionChanges)
{
  auto table = lv_table_create(parent);
  lv_table_set_selected_cell(table, 0, 0);
  int changes = 0;
  lv_obj_add_event_cb(table, countEvent, LV_EVENT_VALUE_CHANGED, &changes);
  uint32_t key = LV_KEY_LEFT;
  lv_obj_send_event(table, LV_EVENT_KEY, &key);
  lv_table_set_row_count(table, 0);
  lv_obj_send_event(table, LV_EVENT_KEY, &key);
  EXPECT_EQ(0, changes);
}

TEST_F(LvglBehavior, ScrollReportsSignedMovement)
{
  lv_point_t delta{};
  lv_obj_add_event_cb(parent, [](lv_event_t* e) {
    auto p = static_cast<const lv_point_t*>(lv_event_get_param(e));
    ASSERT_NE(nullptr, p);
    *static_cast<lv_point_t*>(lv_event_get_user_data(e)) = *p;
  }, LV_EVENT_SCROLL, &delta);
  lv_obj_scroll_by(parent, -3, -7, LV_ANIM_OFF);
  EXPECT_EQ(-3, delta.x);
  EXPECT_EQ(-7, delta.y);
  lv_obj_scroll_by(parent, 3, 7, LV_ANIM_OFF);
  EXPECT_EQ(3, delta.x);
  EXPECT_EQ(7, delta.y);
}

TEST_F(LvglBehavior, FocusImmediatelyRevealsChild)
{
  auto child = lv_obj_create(parent);
  lv_obj_set_scroll_on_focus(child, true);
  lv_obj_set_size(child, 40, 20);
  lv_obj_set_y(child, 180);
  lv_obj_update_layout(parent);
  EXPECT_EQ(0, lv_obj_get_scroll_y(parent));
  lv_obj_send_event(child, LV_EVENT_FOCUSED, nullptr);
  EXPECT_GT(lv_obj_get_scroll_y(parent), 0);
}

TEST_F(LvglBehavior, NestedStyleRefreshRemainsPaused)
{
  int changes = 0;
  lv_obj_add_event_cb(parent, countEvent, LV_EVENT_STYLE_CHANGED, &changes);
  lv_obj_enable_style_refresh(false);
  lv_obj_delete(lv_obj_create(parent));
  changes = 0;
  lv_obj_enable_style_refresh(false);
  lv_obj_enable_style_refresh(true);
  lv_obj_refresh_style(parent, LV_PART_ANY, LV_STYLE_PROP_ANY);
  EXPECT_EQ(0, changes);
  lv_obj_enable_style_refresh(true);
  lv_obj_refresh_style(parent, LV_PART_ANY, LV_STYLE_PROP_ANY);
  EXPECT_EQ(1, changes);
}
}  // namespace
#endif
