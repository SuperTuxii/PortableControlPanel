file(GLOB CPPFILES "*.cpp")
file(GLOB CFILES "*.c")
file(GLOB HFILES "*.h")

if(IDF_TARGET)
idf_component_register(SRCS ${CPPFILES} ${CFILES} ${HFILES} ${PROTOCOL_HEADERS}
                       PRIV_REQUIRES spi_flash
                       REQUIRES esp_driver_i2c esp_driver_ledc esp_driver_ppa esp_netif lwip flatbuffers
                       INCLUDE_DIRS "." ${PROTOCOL_INCLUDE_DIR})

add_dependencies(${COMPONENT_LIB} protocol_gen)
else()
find_package(Flatbuffers REQUIRED)
add_subdirectory(${CMAKE_SOURCE_DIR}/../protocol protocol)

add_library(panel_lib
        "lv_control_grid.cpp"
        "lv_control_grid.h"
        "connection.cpp"
        "connection.h"
)

target_include_directories(panel_lib PUBLIC
        ${CMAKE_CURRENT_LIST_DIR} ${LVGL_DIR} ${PROTOCOL_INCLUDE_DIR}
)

target_link_libraries(panel_lib PUBLIC lvgl flatbuffers)
add_dependencies(panel_lib protocol_gen)
endif()