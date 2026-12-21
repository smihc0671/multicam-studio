cmake_minimum_required(VERSION 3.16)

project(MultiCamStudio
    VERSION 0.8.0
    LANGUAGES CXX
)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTOUIC ON)
set(CMAKE_AUTORCC ON)

find_package(Qt5 REQUIRED COMPONENTS
    Core
    Gui
    Widgets
)

find_package(OpenCV REQUIRED COMPONENTS
    core
    imgproc
    videoio
)

add_executable(MultiCamStudio
    main.cpp

    mainwindow.cpp
    mainwindow.h

    camerasettingsdialog.cpp
    camerasettingsdialog.h

    camerastream.cpp
    camerastream.h

    cameraconfig.h

    cameramodecatalog.cpp
    cameramodecatalog.h

    videowidget.cpp
    videowidget.h
)

target_include_directories(
    MultiCamStudio
    PRIVATE
        ${OpenCV_INCLUDE_DIRS}
)

target_link_libraries(
    MultiCamStudio
    PRIVATE
        Qt5::Core
        Qt5::Gui
        Qt5::Widgets
        ${OpenCV_LIBS}
)

set_target_properties(
    MultiCamStudio
    PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY
            "${CMAKE_BINARY_DIR}/bin"
)
