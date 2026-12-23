cmake_minimum_required(VERSION 3.16)
project(joy_camera_ctrl CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# =============================================================================
# 自动定位当前用户家目录下的依赖（不再写死 /home/ubuntu）
# 依赖布局约定：
#   $HOME/Programs/{cyclonedds, cyclonedds-cxx}
#   $HOME/workspace/joy_camera_ctrl              (本项目，即 CMAKE_CURRENT_SOURCE_DIR)
# =============================================================================
set(HOME_DIR "$ENV{HOME}")
if(NOT HOME_DIR)
    set(HOME_DIR "$ENV{USERPROFILE}")   # Windows 兜底
endif()
message(STATUS "当前用户家目录: ${HOME_DIR}")

set(PROGRAMS_DIR "${HOME_DIR}/Programs")

# -----------------------------------------------------------------------------
# 目录归位：把随包提供的库复制到 $HOME/Programs/（若存在且未归位）
# 假设本 CMakeLists 位于迁移包内的 joy_camera_ctrl/，其同级目录即为库所在
# -----------------------------------------------------------------------------
set(PKG_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/..")
foreach(lib cyclonedds cyclonedds-cxx)
    if(EXISTS "${PKG_ROOT}/${lib}" AND NOT EXISTS "${PROGRAMS_DIR}/${lib}")
        message(STATUS "归位依赖: ${lib} -> ${PROGRAMS_DIR}/${lib}")
        file(COPY "${PKG_ROOT}/${lib}" DESTINATION "${PROGRAMS_DIR}")
    endif()
endforeach()

# -----------------------------------------------------------------------------
# 依赖路径（全部基于 $HOME/Programs）
# -----------------------------------------------------------------------------
list(APPEND CMAKE_PREFIX_PATH
    "${PROGRAMS_DIR}/cyclonedds"
    "${PROGRAMS_DIR}/cyclonedds-cxx"
)
link_directories(
    "${PROGRAMS_DIR}/cyclonedds/lib"
    "${PROGRAMS_DIR}/cyclonedds-cxx/lib"
)

find_package(CycloneDDS REQUIRED)
find_package(CycloneDDS-CXX REQUIRED)
find_package(yaml-cpp REQUIRED)

set(IDL_DIR "${CMAKE_CURRENT_SOURCE_DIR}/idl")

idlcxx_generate(TARGET joy_idl
    FILES
        "${IDL_DIR}/Time_.idl"
        "${IDL_DIR}/Header_.idl"
        "${IDL_DIR}/Joy_.idl"
    INCLUDES ${IDL_DIR}
)

add_executable(joy_camera_ctrl
    src/main.cpp
)

target_include_directories(joy_camera_ctrl PRIVATE
    ${PROGRAMS_DIR}/cyclonedds/include
    ${PROGRAMS_DIR}/cyclonedds-cxx/include/ddscxx
    ${CMAKE_CURRENT_SOURCE_DIR}/include
)

target_link_libraries(joy_camera_ctrl
    CycloneDDS-CXX::ddscxx
    CycloneDDS::ddsc
    joy_idl
    pthread
    yaml-cpp
)

set_target_properties(joy_camera_ctrl PROPERTIES
    BUILD_RPATH "${PROGRAMS_DIR}/cyclonedds/lib"
    INSTALL_RPATH "$ORIGIN/../lib"
)
