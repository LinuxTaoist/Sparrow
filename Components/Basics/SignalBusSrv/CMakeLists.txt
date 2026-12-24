# SignalBusSrv

## Bin signalbussrv
aux_source_directory        (${PROJECT_PATH}/Components/Basics/SignalBusSrv      SRC_SIGNAL_BUS_PATH)
add_executable              (BinSignalBusSrv ${SRC_SIGNAL_BUS_PATH})
set_target_properties       (BinSignalBusSrv PROPERTIES OUTPUT_NAME              "signalbussrv")
target_include_directories  (BinSignalBusSrv PRIVATE    ${PROJECT_PATH}/Util
                                                        ${PROJECT_PATH}/Core
                                                        ${PROJECT_PATH}/3rdAdapter
                                                        ${PROJECT_PATH}/PublicAPIs
                                                        ${PROJECT_PATH}/UtilModules/Binder
                                                        ${PROJECT_PATH}/UtilModules/EpollEventHandler)
target_link_libraries       (BinSignalBusSrv pthread dl LibSprCore LibSprMain LibBinder atomic)
add_dependencies            (BinSignalBusSrv LibSprCore LibSprMain LibBinder)
