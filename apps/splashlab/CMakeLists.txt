add_executable(splashlab
    main.cpp
    mainwindow.h
    mainwindow.cpp
)

target_link_libraries(splashlab PRIVATE VkBrand::vkbrand)