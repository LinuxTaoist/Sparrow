cmake_minimum_required(VERSION 2.8)
project(Sparrow)

# 兼容CMAKE旧版本
cmake_policy(SET CMP0046 OLD)

## 设置全局位置无关代码标志
set(CMAKE_POSITION_INDEPENDENT_CODE ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

## 保存输出路径
set(ETC_OUTPUT_PATH         ${OUTPUT_PATH}/Etc)
set(HEADERS_OUTPUT_PATH     ${OUTPUT_PATH}/Inc)
set(LIBRARY_OUTPUT_PATH     ${OUTPUT_PATH}/Lib)
set(EXECUTABLE_OUTPUT_PATH  ${OUTPUT_PATH}/Bin)

## 路径设置
set(PROJECT_PATH ${CMAKE_CURRENT_SOURCE_DIR})
set(PLATFORM_OPTIONS_PATH ${PROJECT_PATH}/Platform/${PROJECT_PLATFORM}/Build/Options)

## 包含配置文件
include(${PROJECT_PATH}/version.cmake)
include(${PROJECT_PATH}/headers_config.cmake)
include(${PROJECT_PATH}/modules_config.cmake)
include(${PLATFORM_OPTIONS_PATH}/${PROJECT_PLATFORM}_modules_config.cmake)
include(${PLATFORM_OPTIONS_PATH}/${PROJECT_PLATFORM}_compile_options.cmake)

## 链接库路径
link_directories(${OUTPUT_PATH}/Lib)

## 设置编译选项
set(CMAKE_CXX_STANDARD          11)
set(CMAKE_WARNING_FLAGS         "-Wextra -Werror -Wno-unused-parameter -Wno-ignored-qualifiers")
set(CMAKE_C_FLAGS               "${CMAKE_C_FLAGS} -Wall -g3 ${CMAKE_WARNING_FLAGS}")
set(CMAKE_CXX_FLAGS             "${CMAKE_CXX_FLAGS} -Wall -g3 ${CMAKE_WARNING_FLAGS}")
set(CMAKE_EXE_LINKER_FLAGS      "${CMAKE_EXE_LINKER_FLAGS} -Wl,-rpath-link=${LIBRARY_OUTPUT_PATH}")
set(CMAKE_SHARED_LINKER_FLAGS   "${CMAKE_SHARED_LINKER_FLAGS} -Wl,-rpath-link=${LIBRARY_OUTPUT_PATH}")

## 工程信息
string(TIMESTAMP CURRENT_TIME "%Y-%m-%d %H:%M:%S UTC" UTC)
cmake_host_system_information(RESULT HOSTNAME QUERY HOSTNAME)

## 打印工程信息
message("======================================================================")
message("Project        : ${PROJECT_NAME} ${VERSION_MAJOR}.${VERSION_MINOR}.${VERSION_REVISION}-${VERSION_PRELEASE}")
message("C++ Standard   : ${CMAKE_CXX_STANDARD}")
message("G++ Version    : ${CMAKE_CXX_COMPILER_VERSION}")
message("Gcc Version    : ${CMAKE_C_COMPILER_VERSION}")
message("Run Platform   : ${PROJECT_PLATFORM}")
message("HAL Family     : ${HAL_FAMILY}")
message("Build Time     : ${CURRENT_TIME}")
message("Build Type     : ${CMAKE_BUILD_TYPE}")
message("Build Host     : ${HOSTNAME}")
message("Build Platform : ${CMAKE_SYSTEM_NAME} ${CMAKE_SYSTEM_VERSION} ${CMAKE_SYSTEM_PROCESSOR}")
message("Module Config  : ${MODULE_CONFIG_VERSION}")
message("OUTPUT_PATH    : ${OUTPUT_PATH}")
message("======================================================================")

## 打印编译开关
message(STATUS "[Build Options]")
message(STATUS "BUILD_DEBUG     = ${BUILD_DEBUG}")
message(STATUS "BUILD_TESTCASE  = ${BUILD_TESTCASE}")
message(STATUS "BUILD_CURL      = ${BUILD_CURL}")
message(STATUS "BUILD_GDB       = ${BUILD_GDB}")
message(STATUS "BUILD_I2C_TOOLS = ${BUILD_I2C_TOOLS}")
message(STATUS "BUILD_STRACE    = ${BUILD_STRACE}")
message(STATUS "BUILD_EXAMPLES  = ${BUILD_EXAMPLES}")
message(STATUS "BUILD_COVERAGE  = ${BUILD_COVERAGE}")
message(STATUS "BUILD_ASAN      = ${BUILD_ASAN}")
message(STATUS "BUILD_STRIP     = ${BUILD_STRIP}")

## 版本构建说明文件
set(VERSION_TXT "${OUTPUT_PATH}/Version")
file(WRITE "${VERSION_TXT}" "")
file(APPEND "${VERSION_TXT}" "Version    : ${VERSION_MAJOR}.${VERSION_MINOR}.${VERSION_REVISION}-${VERSION_PRELEASE}\n")
file(APPEND "${VERSION_TXT}" "Build Date : ${CURRENT_TIME}\n")

add_definitions(-DPROJECT_INFO="${PROJECT_NAME} ${VERSION_MAJOR}.${VERSION_MINOR}.${VERSION_REVISION}-${VERSION_PRELEASE}")
add_definitions(-DCXX_STANDARD="${CMAKE_CXX_STANDARD}")
add_definitions(-DGXX_VERSION="${CMAKE_CXX_COMPILER_VERSION}")
add_definitions(-DGCC_VERSION="${CMAKE_C_COMPILER_VERSION}")
add_definitions(-DPROJECT_PLATFORM="${PROJECT_PLATFORM}")
add_definitions(-DBUILD_TIME="${CURRENT_TIME}")
add_definitions(-DBUILD_TYPE="${CMAKE_BUILD_TYPE}")
add_definitions(-DBUILD_HOST="${HOSTNAME}")
add_definitions(-DBUILD_PLATFORM="${CMAKE_SYSTEM_NAME} ${CMAKE_SYSTEM_VERSION}")
add_definitions(-DMODULE_CONFIG_VERSION="${MODULE_CONFIG_VERSION}")
add_definitions(-DHAL_FAMILY="${HAL_FAMILY}")

add_subdirectory(3rdParty)
add_subdirectory(3rdAdapter)
add_subdirectory(UtilModules)
add_subdirectory(Components)
add_subdirectory(Core)
add_subdirectory(Hardware)
add_subdirectory(PrivateAPIs)
add_subdirectory(PublicAPIs)

## 可选模块
if (BUILD_DEBUG)
    add_subdirectory(Debug)
endif()

if (BUILD_EXAMPLES)
    add_subdirectory(Examples)
endif()

if(BUILD_TESTCASE)
    add_subdirectory(TestCase)
endif()
