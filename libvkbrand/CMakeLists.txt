add_library(vkbrand STATIC
    src/oklch.cpp
    src/palette.cpp
    src/logo.cpp
    src/dither.cpp
    src/splash.cpp
    src/welcome.cpp
    src/about.cpp
    include/vkbrand/splash.h
    include/vkbrand/welcome.h
    include/vkbrand/about.h
    include/vkbrand/dither.h
    resources/vkbrand.qrc
)
add_library(VkBrand::vkbrand ALIAS vkbrand)

target_include_directories(vkbrand PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
    $<INSTALL_INTERFACE:include/vkbrand>
)

target_link_libraries(vkbrand PUBLIC Qt6::Core Qt6::Gui Qt6::Svg Qt6::Widgets)

target_compile_definitions(vkbrand PRIVATE
    QT_NO_CAST_FROM_ASCII
    VKBRAND_VERSION="${PROJECT_VERSION}"
)

# vkdump prints the whole scheme table so that the JavaScript port can be
# diffed against it.  Not installed; a build-time proof, not an application.
find_program(VK_NODE_EXECUTABLE NAMES node nodejs)
add_executable(vkbrand-dump tools/vkdump.cpp)
target_link_libraries(vkbrand-dump PRIVATE vkbrand)