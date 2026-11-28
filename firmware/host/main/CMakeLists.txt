set(MODULE_ABI_DIR "${CMAKE_CURRENT_LIST_DIR}/../include" CACHE PATH "ClocTeck Host ABI header")
file(GLOB POOL_CORE CONFIGURE_DEPENDS "${CMAKE_CURRENT_LIST_DIR}/../../core/*.cpp")
idf_component_register(SRCS "../host.cpp" ${POOL_CORE}
                       INCLUDE_DIRS "../../core" "${MODULE_ABI_DIR}")
target_compile_features(${COMPONENT_LIB} PRIVATE cxx_std_11)
target_compile_definitions(${COMPONENT_LIB} PRIVATE HQ_SD_POPUP)
target_compile_options(${COMPONENT_LIB} PRIVATE -Os -fPIC -fvisibility=hidden -fno-exceptions -fno-rtti -ffunction-sections -fdata-sections)
target_link_options(${COMPONENT_LIB} INTERFACE
    "-Wl,-u,module_query_v1" "-Wl,-u,module_create_v2"
    "-Wl,-u,module_luaopen_v1" "-Wl,-u,module_destroy_v1")
