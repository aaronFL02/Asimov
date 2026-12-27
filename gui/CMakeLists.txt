cmake_minimum_required(VERSION 3.19)
project(gui LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(Qt6 6.7 REQUIRED COMPONENTS Core Widgets)

qt_standard_project_setup()
set(CMAKE_AUTORCC ON)

include(FetchContent)
FetchContent_Declare(NeoQCP
    GIT_REPOSITORY https://github.com/SciQLop/NeoQCP.git
    GIT_TAG main
)
find_package(Qt6 6.7 REQUIRED COMPONENTS
    Core
    Gui
    GuiPrivate
    Widgets
    Svg
    PrintSupport
)
FetchContent_MakeAvailable(NeoQCP)

qt_add_executable(gui
    WIN32 MACOSX_BUNDLE
    main.cpp
    mainwindow.cpp
    mainwindow.h
    mainwindow.ui
    arcgaugewidget.h
    arcgaugewidget.cpp
    mazewidget.h
    mazewidget.cpp
    graphpanelwidget.h
    graphpanelwidget.cpp
    segmentedtoggle.h
    segmentedtoggle.cpp
    resources.qrc
    schemas/variables.json
    telemetryschema.h telemetryschema.cpp
    telemetrysession.h telemetrysession.cpp
    schemas/schemas.json
    telemetrytablemodel.h telemetrytablemodel.cpp
)

target_link_libraries(gui
    PRIVATE
        Qt::Core
        Qt::Widgets
        NeoQCP::NeoQCP
)

target_include_directories(gui
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}
)

include(GNUInstallDirs)

install(TARGETS gui
    BUNDLE  DESTINATION .
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
)

qt_generate_deploy_app_script(
    TARGET gui
    OUTPUT_SCRIPT deploy_script
    NO_UNSUPPORTED_PLATFORM_ERROR
)
install(SCRIPT ${deploy_script})
