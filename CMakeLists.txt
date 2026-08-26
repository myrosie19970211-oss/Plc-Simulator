cmake_minimum_required(VERSION 3.19)

project(PlcSimulatorStandalone LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(Qt6 6.5 REQUIRED COMPONENTS Core Widgets Network)

qt_standard_project_setup()

qt_add_executable(PlcSimulator
    main.cpp
    mainwindow.h
    mainwindow.cpp
    modbustcpclient.h
    modbustcpclient.cpp
    modbustcpserver.h
    modbustcpserver.cpp
    plcdatamemory.h
    plcdatamemory.cpp
    plclogicengine.h
    plclogicengine.cpp
    simulatorconfig.h
    simulatorconfig.cpp
    plcvaluecodec.h
    plcvaluecodec.cpp
    pointwriteplanner.h
    pointwriteplanner.cpp
    pointtable.h
    resources/app.qrc
)

if(WIN32)
    target_sources(PlcSimulator PRIVATE resources/app.rc)
endif()

set_target_properties(PlcSimulator PROPERTIES
    WIN32_EXECUTABLE TRUE
    OUTPUT_NAME "上下位机模拟软件"
)

target_include_directories(PlcSimulator PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})

target_link_libraries(PlcSimulator PRIVATE
    Qt::Core
    Qt::Widgets
    Qt::Network
)

if(MSVC)
    target_compile_options(PlcSimulator PRIVATE
        /W3
        /D_CRT_SECURE_NO_WARNINGS
        /Zc:__cplusplus
        /utf-8
    )
endif()

if(WIN32)
    add_custom_command(TARGET PlcSimulator POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E make_directory "$<TARGET_FILE_DIR:PlcSimulator>/data"
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${CMAKE_CURRENT_SOURCE_DIR}/data/simulator_config.json"
            "$<TARGET_FILE_DIR:PlcSimulator>/data/simulator_config.json"
        COMMENT "Copy simulator config"
    )
endif()
