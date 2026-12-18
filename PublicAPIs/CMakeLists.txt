# PublicAPIs

include_directories         (${PROJECT_PATH}/Core)
include_directories         (${PROJECT_PATH}/Util)
include_directories         (${PROJECT_PATH}/UtilModules/Binder)

## Build libpowermapi.so
set (SRC_POWERM_API_PATH    ${PROJECT_PATH}/PublicAPIs/PowerManagerInterface.cpp)
add_library                 (LibPowerManagerAPI SHARED ${SRC_POWERM_API_PATH})
set_target_properties       (LibPowerManagerAPI PROPERTIES OUTPUT_NAME "powermapi")
set_target_properties       (LibPowerManagerAPI PROPERTIES LINKER_LANGUAGE CXX)
target_link_libraries       (LibPowerManagerAPI stdc++ rt dl LibBinder)
add_dependencies            (LibPowerManagerAPI LibBinder)

## Build libpropertyapi.so
set (SRC_PROPERTY_API_PATH  ${PROJECT_PATH}/PublicAPIs/PropertyInterface.cpp)
add_library                 (LibPropertyAPI SHARED ${SRC_PROPERTY_API_PATH})
set_target_properties       (LibPropertyAPI PROPERTIES OUTPUT_NAME "propertyapi")
set_target_properties       (LibPropertyAPI PROPERTIES LINKER_LANGUAGE CXX)
target_link_libraries       (LibPropertyAPI stdc++ rt dl LibBinder LibSprCore)
add_dependencies            (LibPropertyAPI LibBinder LibSprCore)

## Build libstatusmonitorapi.so
set (SRC_STATUS_MONITOR_API_PATH ${PROJECT_PATH}/PublicAPIs/StatusMonitorInterface.cpp)
add_library                 (LibStatusMonitorAPI SHARED ${SRC_STATUS_MONITOR_API_PATH})
set_target_properties       (LibStatusMonitorAPI PROPERTIES OUTPUT_NAME "statusmonitorapi")
set_target_properties       (LibStatusMonitorAPI PROPERTIES LINKER_LANGUAGE CXX)
target_link_libraries       (LibStatusMonitorAPI stdc++ rt dl LibBinder LibSprCore)
add_dependencies            (LibStatusMonitorAPI LibBinder LibSprCore)

## Build libconfigapi.so
set (SRC_CONFIG_API_PATH    ${PROJECT_PATH}/PublicAPIs/ConfigInterface.cpp)
add_library                 (LibConfigAPI SHARED ${SRC_CONFIG_API_PATH})
set_target_properties       (LibConfigAPI PROPERTIES OUTPUT_NAME "configapi")
set_target_properties       (LibConfigAPI PROPERTIES LINKER_LANGUAGE CXX)
target_link_libraries       (LibConfigAPI stdc++ rt dl LibBinder LibSprCore)
add_dependencies            (LibConfigAPI LibBinder LibSprCore)

## Build libsignalbusapi.so
set (SRC_SIGNAL_BUS_API_PATH ${PROJECT_PATH}/PublicAPIs/SignalBusInterface.cpp)
add_library                 (LibSignalBusAPI SHARED ${SRC_SIGNAL_BUS_API_PATH})
set_target_properties       (LibSignalBusAPI PROPERTIES OUTPUT_NAME "signalbusapi")
set_target_properties       (LibSignalBusAPI PROPERTIES LINKER_LANGUAGE CXX)
target_link_libraries       (LibSignalBusAPI stdc++ rt dl LibBinder LibSprCore)
add_dependencies            (LibSignalBusAPI LibBinder LibSprCore)

## Build libsprmain.so
set(SRC_SPR_MAIN_FILES      ${PROJECT_PATH}/Util/Backtrace.cpp
							${PROJECT_PATH}/Util/GeneralUtils.cpp
							${PROJECT_PATH}/PublicAPIs/SprMainInterface.cpp)
add_library                 (LibSprMain SHARED  ${SRC_SPR_MAIN_FILES})
target_include_directories  (LibSprMain PRIVATE ${PROJECT_PATH}/3rdAdapter
												${PROJECT_PATH}/UtilModules/EpollEventHandler)
set_target_properties       (LibSprMain PROPERTIES OUTPUT_NAME "sprmain")
set_target_properties       (LibSprMain PROPERTIES LINKER_LANGUAGE CXX)
target_link_libraries       (LibSprMain stdc++ LibSprCore rt dl)
add_dependencies            (LibSprMain LibSprCore)
