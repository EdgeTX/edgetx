
project(datamodels)

set(${PROJECT_NAME}_NAMES
  compounditemmodels
  filtereditemmodels
  itemmodeleventhandler
  itemmodelpicker
  labels
  modelslist
)

AddHeadersSources()

# AUTOMOC does not detect so manually process
qt_wrap_cpp(${PROJECT_NAME}_SRCS
  ${${PROJECT_NAME}_HDRS}
)

add_library(${PROJECT_NAME}
  ${${PROJECT_NAME}_HDRS}
  ${${PROJECT_NAME}_SRCS}
)

target_link_libraries(${PROJECT_NAME}
  PRIVATE
    ${CPN_COMMON_LIB}
)

target_include_directories(${PROJECT_NAME}
  PRIVATE
    "${CMAKE_SOURCE_DIR}"
    "${CMAKE_CURRENT_BINARY_DIR}"
    "${COMPANION_SRC_DIRECTORY}"
  PUBLIC
    "${CMAKE_CURRENT_LIST_DIR}"
)
