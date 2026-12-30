set(BITMAP_SIZE_ARGS --size-format 2)
set(BITMAP_LZ4_ARGS ${BITMAP_SIZE_ARGS} --lz4)
set(MASK_LZ4_ARGS ${BITMAP_SIZE_ARGS} --lz4)

add_bitmaps_target(bm1280_bmps "${RADIO_SRC_DIR}/bitmaps/1280x720/bmp_*.png" "4/4/4/4" "${BITMAP_LZ4_ARGS}")
add_bitmaps_target(bm1280_masks "${RADIO_SRC_DIR}/bitmaps/1280x720/mask_*.png" 4bits-mask "${MASK_LZ4_ARGS}")

add_custom_target(bm1280_bitmaps)

add_dependencies(bm1280_bitmaps
  bm1280_bmps
  bm1280_masks
  )
