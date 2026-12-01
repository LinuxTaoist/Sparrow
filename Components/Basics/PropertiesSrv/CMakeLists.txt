# PropertiesSrv

## Bin propertiessrv
aux_source_directory        (${PROJECT_PATH}/Components/Basics/PropertiesSrv        SRC_PROPERTIES_SRV_PATH)
list(APPEND SRC_PROPERTIES_SRV_PATH ${PROJECT_PATH}/Util/SharedBinaryTree.cpp)
add_executable              (BinPropertySrv ${SRC_PROPERTIES_SRV_PATH})
target_include_directories  (BinPropertySrv PRIVATE ${PROJECT_PATH}/Util
                                                    ${PROJECT_PATH}/Core
                                                    ${PROJECT_PATH}/3rdAdapter
                                                    ${PROJECT_PATH}/PrivateAPIs
                                                    ${PROJECT_PATH}/UtilModules/Binder
                                                    ${PROJECT_PATH}/UtilModules/EpollEventHandler)
set_target_properties       (BinPropertySrv PROPERTIES OUTPUT_NAME "propertiessrv")
target_link_libraries       (BinPropertySrv pthread rt LibSprCore LibSprMain LibBinder dl)
add_dependencies            (BinPropertySrv LibSprCore LibSprMain LibBinder)