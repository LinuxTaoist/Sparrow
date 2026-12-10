# PrivateAPIs
set(PRIVATE_APIS_PATH       ${CMAKE_CURRENT_SOURCE_DIR})

include_directories         (${PROJECT_PATH}/Core)
include_directories         (${PROJECT_PATH}/Util)
include_directories         (${PROJECT_PATH}/3rdAdapter)
include_directories         (${PROJECT_PATH}/UtilModules/Binder)
include_directories         (${PROJECT_PATH}/Components/Basics/BindHubSrv)
aux_source_directory        (${PROJECT_PATH}/Util           SRC_BINDER_LIB_PATH)

## Build libmediatorapi.so
set(SRC_MEDIATOR_API_FILES  ${PRIVATE_APIS_PATH}/SprMediatorInterface.cpp)
add_library                 (LibMediatorAPI SHARED ${SRC_MEDIATOR_API_FILES})
set_target_properties       (LibMediatorAPI PROPERTIES OUTPUT_NAME "mediatorapi")
set_target_properties       (LibMediatorAPI PROPERTIES LINKER_LANGUAGE CXX)
target_link_libraries       (LibMediatorAPI stdc++ rt dl LibBinder LibSprCore)
add_dependencies            (LibMediatorAPI LibBinder LibSprCore)

## Build libdebugapi.so
set(SRC_DEBUG_API_FILES     ${PRIVATE_APIS_PATH}/DebugInterface.cpp)
add_library                 (LibDebugAPI SHARED ${SRC_DEBUG_API_FILES})
set_target_properties       (LibDebugAPI PROPERTIES OUTPUT_NAME "debugapi")
set_target_properties       (LibDebugAPI PROPERTIES LINKER_LANGUAGE CXX)
target_link_libraries       (LibDebugAPI stdc++ rt dl LibBinder LibSprCore)
add_dependencies            (LibDebugAPI LibBinder LibSprCore)
