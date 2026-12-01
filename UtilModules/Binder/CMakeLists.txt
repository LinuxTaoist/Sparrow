# Binder

## Build libbinder.so
aux_source_directory    (${CMAKE_CURRENT_SOURCE_DIR} SRC_BINDER_PATH)

add_library             (LibBinder SHARED ${SRC_BINDER_PATH})
set_target_properties   (LibBinder PROPERTIES OUTPUT_NAME "binder")
set_target_properties   (LibBinder PROPERTIES LINKER_LANGUAGE CXX)
target_link_libraries   (LibBinder stdc++ rt dl)
