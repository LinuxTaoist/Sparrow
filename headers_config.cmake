# headers_config.cmake

## 公开头文件发布配置
# 仅在Release构建时生效，用于发布对外头文件。
if (CMAKE_BUILD_TYPE STREQUAL "Release")
    # 目录白名单配置
    # 使用方法：
    #   - 在PUBLIC_HEADER_DIRS中增加需要整体发布的目录
    #   - 目录下所有 .h 文件会被递归发布
    set(PUBLIC_HEADER_DIRS
        ${PROJECT_PATH}/3rdAdapter
        ${PROJECT_PATH}/Core
        ${PROJECT_PATH}/Hardware/Common/inc
        ${PROJECT_PATH}/PublicAPIs
        ${PROJECT_PATH}/UtilModules/EpollEventHandler
        ${PROJECT_PATH}/UtilModules/Heartbeat)

    # 单文件白名单配置
    # 使用方法：
    #   - 在PUBLIC_HEADER_FILES中增加需要单独发布的文件
    #   - 适用于不希望整体开放目录的场景
    set(PUBLIC_HEADER_FILES
        ${PROJECT_PATH}/Core/SprSigList.gen
        ${PROJECT_PATH}/UtilModules/Binder/Parcel.h
        ${PROJECT_PATH}/UtilModules/Binder/BinderLog.h
        ${PROJECT_PATH}/UtilModules/Binder/BinderDefs.h
        ${PROJECT_PATH}/UtilModules/Binder/BinderInterface.h
        ${PROJECT_PATH}/UtilModules/Binder/IBinderInterface.h
        ${PROJECT_PATH}/UtilModules/CodecX/CLog.h
        ${PROJECT_PATH}/UtilModules/CodecX/CNode.h
        ${PROJECT_PATH}/UtilModules/CodecX/CField.h
        ${PROJECT_PATH}/UtilModules/CodecX/CFactory.h)

    foreach(src_dir ${PUBLIC_HEADER_DIRS})
        string(REPLACE "${PROJECT_PATH}/" "" rel_path "${src_dir}")
        set(dist_dir "${HEADERS_OUTPUT_PATH}/${rel_path}")

        file(MAKE_DIRECTORY "${dist_dir}")
        file(COPY "${src_dir}/" DESTINATION "${dist_dir}" FILES_MATCHING PATTERN "*.h")
    endforeach(src_dir)

    foreach(src_file ${PUBLIC_HEADER_FILES})
        string(REPLACE "${PROJECT_PATH}/" "" rel_file "${src_file}")
        set(dst_full "${HEADERS_OUTPUT_PATH}/${rel_file}")
        get_filename_component(dst_dir "${dst_full}" DIRECTORY)

        file(MAKE_DIRECTORY "${dst_dir}")
        file(COPY "${src_file}" DESTINATION "${dst_dir}")
    endforeach(src_file)

    message(STATUS "Publish headers to: ${HEADERS_OUTPUT_PATH}")
endif()
