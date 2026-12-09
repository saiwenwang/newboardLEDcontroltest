cmake_minimum_required(VERSION 3.16)

project(Multi-ChannelController VERSION 0.1 LANGUAGES CXX)

set(CMAKE_AUTOUIC ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# 1. 明确只查找 Qt5 组件
find_package(Qt5 REQUIRED COMPONENTS Widgets SerialPort Network)

set(PROJECT_SOURCES
        main.cpp
        widget.cpp
        widget.h
        widget.ui
)

# 2. 针对 Qt5 的可执行文件定义
if(ANDROID)
    add_library(LEDcontrol SHARED ${PROJECT_SOURCES})
else()
    add_executable(LEDcontrol ${PROJECT_SOURCES}
        setting.h setting.cpp setting.ui
        work.h work.cpp
        control.h control.cpp
        pluse.h pluse.cpp pluse.ui

    )
endif()

# 3. 关键修复：在这里链接 SerialPort 和 Network 模块
target_link_libraries(LEDcontrol PRIVATE
    Qt5::Widgets
    Qt5::SerialPort
    Qt5::Network
)

# --- 以下是平台相关属性设置 ---
set_target_properties(LEDcontrol PROPERTIES
    MACOSX_BUNDLE_BUNDLE_VERSION ${PROJECT_VERSION}
    MACOSX_BUNDLE_SHORT_VERSION_STRING ${PROJECT_VERSION_MAJOR}.${PROJECT_VERSION_MINOR}
    MACOSX_BUNDLE TRUE
    WIN32_EXECUTABLE TRUE
)

include(GNUInstallDirs)
install(TARGETS LEDcontrol
    BUNDLE DESTINATION .
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
)
