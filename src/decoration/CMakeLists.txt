# SPDX-License-Identifier: GPL-3.0-or-later
add_library(bismuthdecoration MODULE decoration.cpp)
set_target_properties(bismuthdecoration PROPERTIES OUTPUT_NAME org.bismuth.decoration PREFIX "")
target_link_libraries(bismuthdecoration PRIVATE bismuthcore KDecoration3::KDecoration KF6::CoreAddons KF6::ConfigCore Qt6::DBus)
install(TARGETS bismuthdecoration LIBRARY DESTINATION ${KDE_INSTALL_QTPLUGINDIR}/org.kde.kdecoration3)
