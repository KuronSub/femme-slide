cmake_minimum_required(VERSION 3.20)

project(femme-slide
    VERSION 1.0.1
    DESCRIPTION "Lightweight native Wayland desktop overlay sprite using GTK4 and gtk4-layer-shell. Added some fixes as this guy is a lazy bum."
    LANGUAGES C
)

set(CMAKE_C_STANDARD 17)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

find_package(PkgConfig REQUIRED)
pkg_check_modules(GTK4 REQUIRED IMPORTED_TARGET gtk4)
pkg_check_modules(GTK4_LAYER_SHELL REQUIRED IMPORTED_TARGET gtk4-layer-shell-0)
pkg_check_modules(CAIRO REQUIRED IMPORTED_TARGET cairo)
pkg_check_modules(GDK_PIXBUF REQUIRED IMPORTED_TARGET gdk-pixbuf-2.0)
pkg_check_modules(GLIB REQUIRED IMPORTED_TARGET glib-2.0)
pkg_check_modules(GIO REQUIRED IMPORTED_TARGET gio-2.0)

add_executable(${PROJECT_NAME}
    src/main.c
    src/app.c
    src/config.c
    src/sprite.c
    src/animation.c
    src/overlay.c
)

target_include_directories(${PROJECT_NAME}
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/include
)

target_compile_definitions(${PROJECT_NAME}
    PRIVATE
        APP_NAME="${PROJECT_NAME}"
        APP_VERSION="${PROJECT_VERSION}"
        APP_NAMESPACE="femme-slide"
        APP_DEFAULT_ASSET="/usr/local/share/femme-slide/femmeslide.gif"
)

target_compile_options(${PROJECT_NAME}
    PRIVATE
        -Wall
        -Wextra
        -Wpedantic
        -Wshadow
        -Wstrict-prototypes
        -Wformat=2
        -Wundef
        -fno-common
)

# Link gtk4-layer-shell BEFORE gtk4 with --no-as-needed so libgtk4-layer-shell.so
# precedes libgtk-4.so in DT_NEEDED, removing the need for LD_PRELOAD at runtime.
target_link_options(${PROJECT_NAME}
    PRIVATE
        -Wl,--no-as-needed
)

target_link_libraries(${PROJECT_NAME}
    PRIVATE
        PkgConfig::GTK4_LAYER_SHELL
        PkgConfig::GTK4
        PkgConfig::CAIRO
        PkgConfig::GDK_PIXBUF
        PkgConfig::GLIB
        PkgConfig::GIO
        m
)

include(GNUInstallDirs)

install(TARGETS ${PROJECT_NAME}
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
)

install(FILES assets/femmeslide.gif
    DESTINATION ${CMAKE_INSTALL_DATADIR}/${PROJECT_NAME}
)
