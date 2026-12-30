# SPDX-License-Identifier: GPL-3.0-or-later
cmake_minimum_required(VERSION 3.22)
project(bismuth VERSION 0.2.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release)
endif()

find_package(ECM 6.0 REQUIRED NO_MODULE)
list(APPEND CMAKE_MODULE_PATH ${ECM_MODULE_PATH})
include(KDEInstallDirs6)

find_package(Qt6 6.6 REQUIRED COMPONENTS Core Gui Widgets DBus Network Qml Quick)
find_package(KF6 6.0 REQUIRED COMPONENTS Config CoreAddons GlobalAccel Service KIO WindowSystem)
find_package(KDecoration3 REQUIRED)

set(BISMUTH_DATA ${KDE_INSTALL_FULL_DATADIR}/bismuth)
add_compile_definitions(
    QT_NO_CAST_TO_ASCII
    BISMUTH_VERSION="${PROJECT_VERSION}"
    BISMUTH_DATADIR="${BISMUTH_DATA}"
    BISMUTH_LIBDIR="${KDE_INSTALL_FULL_LIBDIR}"
    BISMUTH_LIBEXEC="${KDE_INSTALL_FULL_LIBEXECDIR}")
add_compile_options(-Wall -Wextra)

add_library(bismuthcore SHARED
    src/core/applier.cpp src/core/bismuth.cpp src/core/config.cpp src/core/distro.cpp src/core/finder.cpp src/core/kdestore.cpp src/core/launcher.cpp src/core/look.cpp
    src/core/maths.cpp src/core/procinfo.cpp src/core/projects.cpp src/core/system.cpp src/core/tray.cpp src/core/wallpaper.cpp)
qt_add_resources(bismuthcore data PREFIX /bismuth BASE data FILES data/schema.json data/emoji.tsv)
target_include_directories(bismuthcore PUBLIC src/core)
target_link_libraries(bismuthcore PUBLIC Qt6::Gui Qt6::DBus Qt6::Network Qt6::Qml
    PRIVATE KF6::ConfigCore KF6::CoreAddons KF6::GlobalAccel KF6::Service KF6::KIOCore KF6::KIOGui)
set_target_properties(bismuthcore PROPERTIES VERSION ${PROJECT_VERSION} SOVERSION 0)

add_library(bismuthplugin MODULE src/plugin/plugin.cpp)
target_link_libraries(bismuthplugin PRIVATE bismuthcore Qt6::Qml)
set_target_properties(bismuthplugin PROPERTIES LIBRARY_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/qml/org/bismuth)

add_executable(bismuth-shell src/shell/main.cpp src/shell/plasma.cpp src/shell/shell.cpp)
target_link_libraries(bismuth-shell PRIVATE bismuthcore Qt6::Widgets Qt6::Quick KF6::ConfigCore KF6::GlobalAccel KF6::WindowSystem)
add_executable(bismuth-settings src/settings/main.cpp)
target_link_libraries(bismuth-settings PRIVATE Qt6::DBus Qt6::Quick)
add_executable(bismuth-ctl src/ctl/main.cpp)
target_link_libraries(bismuth-ctl PRIVATE bismuthcore)

add_subdirectory(src/decoration)

install(TARGETS bismuthcore LIBRARY DESTINATION ${KDE_INSTALL_LIBDIR} NAMELINK_SKIP)
install(TARGETS bismuthplugin LIBRARY DESTINATION ${KDE_INSTALL_QMLDIR}/org/bismuth)
install(TARGETS bismuth-shell bismuth-settings bismuth-ctl DESTINATION ${KDE_INSTALL_BINDIR})
install(DIRECTORY qml/org/bismuth/ DESTINATION ${KDE_INSTALL_QMLDIR}/org/bismuth)
install(DIRECTORY qml/shell qml/settings DESTINATION ${KDE_INSTALL_DATADIR}/bismuth)
install(DIRECTORY kwin/scripts/ DESTINATION ${KDE_INSTALL_DATADIR}/kwin-wayland/scripts)
install(DIRECTORY kwin/effects/ DESTINATION ${KDE_INSTALL_DATADIR}/kwin-wayland/effects)
install(DIRECTORY lockscreen/org.bismuth.shell DESTINATION ${KDE_INSTALL_DATADIR}/plasma/shells)
install(DIRECTORY login/sddm/bismuth DESTINATION ${KDE_INSTALL_DATADIR}/sddm/themes)
install(DIRECTORY login/plymouth/bismuth DESTINATION ${KDE_INSTALL_DATADIR}/plymouth/themes)
# The boot screen's pictures, in the default accent. bismuth-system-look draws them again in yours.
foreach(n RANGE 1 5)
    add_custom_command(OUTPUT step${n}.png
        COMMAND ${CMAKE_COMMAND} -E env QT_QPA_PLATFORM=offscreen sh -c "$<TARGET_FILE:bismuth-ctl> boot-image ${n} '#3fb8a9' > step${n}.png"
        DEPENDS bismuth-ctl VERBATIM)
    list(APPEND steps ${CMAKE_BINARY_DIR}/step${n}.png)
endforeach()
add_custom_command(OUTPUT default.png
    COMMAND ${CMAKE_COMMAND} -E env QT_QPA_PLATFORM=offscreen sh -c "$<TARGET_FILE:bismuth-ctl> wallpaper-image crystal '#3fb8a9' dark > default.png"
    DEPENDS bismuth-ctl VERBATIM)
add_custom_target(boot-images ALL DEPENDS ${steps} ${CMAKE_BINARY_DIR}/default.png)
install(FILES ${CMAKE_BINARY_DIR}/default.png DESTINATION ${KDE_INSTALL_DATADIR}/sddm/themes/bismuth)
install(FILES ${steps} DESTINATION ${KDE_INSTALL_DATADIR}/plymouth/themes/bismuth)
install(DIRECTORY session/xdg DESTINATION ${KDE_INSTALL_DATADIR}/bismuth)

configure_file(session/startbismuth.in startbismuth @ONLY)
configure_file(session/bismuth.desktop.in bismuth.desktop @ONLY)
configure_file(session/org.bismuth.shell.desktop.in org.bismuth.shell.desktop @ONLY)
configure_file(session/org.bismuth.policy.in org.bismuth.policy @ONLY)
install(PROGRAMS ${CMAKE_BINARY_DIR}/startbismuth DESTINATION ${KDE_INSTALL_BINDIR})
install(PROGRAMS session/bismuth-system-look DESTINATION ${KDE_INSTALL_LIBEXECDIR})
install(FILES ${CMAKE_BINARY_DIR}/bismuth.desktop DESTINATION ${KDE_INSTALL_DATADIR}/wayland-sessions)
install(FILES ${CMAKE_BINARY_DIR}/org.bismuth.shell.desktop session/org.bismuth.settings.desktop DESTINATION ${KDE_INSTALL_APPDIR})
install(FILES ${CMAKE_BINARY_DIR}/org.bismuth.policy DESTINATION ${KDE_INSTALL_DATADIR}/polkit-1/actions)

include(CTest)
if(BUILD_TESTING)
    find_package(Qt6 REQUIRED COMPONENTS Test)
    add_subdirectory(tests)
endif()
