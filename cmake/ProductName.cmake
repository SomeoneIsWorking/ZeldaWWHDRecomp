# The product's name for players (tools/product.json), as CMake variables and as WWHD_PRODUCT_NAME in product_name.h,
# and the ZeldaWWHDRecomp release it matches for mods (WWHD_PORT_VERSION)
set(WWHD_PRODUCT_FILE "${CMAKE_CURRENT_LIST_DIR}/../tools/product.json")
file(READ "${WWHD_PRODUCT_FILE}" WWHD_PRODUCT_JSON)
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${WWHD_PRODUCT_FILE}")
string(JSON WWHD_PRODUCT_NAME GET "${WWHD_PRODUCT_JSON}" name)
string(JSON WWHD_PORT_VERSION GET "${WWHD_PRODUCT_JSON}" port)
string(JSON WWHD_PRODUCT_REPOSITORY GET "${WWHD_PRODUCT_JSON}" repository)
configure_file("${CMAKE_CURRENT_LIST_DIR}/product_name.h.in" "${CMAKE_BINARY_DIR}/product/product_name.h" @ONLY)
