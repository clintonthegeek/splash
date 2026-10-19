cmake_minimum_required(VERSION 3.21)
project(vkbrand LANGUAGES CXX VERSION 0.1.0)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE RelWithDebInfo CACHE STRING "" FORCE)
endif()

find_package(Qt6 6.5 REQUIRED COMPONENTS Core Gui Svg Widgets)

add_subdirectory(libvkbrand)
add_subdirectory(apps/splashlab)

enable_testing()
add_test(NAME parity
         COMMAND ${CMAKE_COMMAND} -E env
                 VK_NODE=${VK_NODE_EXECUTABLE}
                 ${CMAKE_CURRENT_SOURCE_DIR}/tools/check-parity.sh
                 $<TARGET_FILE:vkbrand-dump>)