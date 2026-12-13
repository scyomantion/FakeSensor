CMAKE_MINIMUM_REQUIRED ( VERSION 3.15)
cmake_policy(SET CMP0091 NEW)
project(FakeSensor VERSION 0.1.4)

add_library (FakeSensor SHARED source/dccmtr.cpp source/dccmtrx.cpp source/dllmain.cpp source/pch.cpp source/Process.cpp source/fslog.cpp)
set_property(TARGET FakeSensor PROPERTY MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

# Wrappers for JVC Projector Calibration Software 14 (Autocal), stdcall, 32 bit only:
#   dcxmtr.dll  SpyderX interface (DCX_*)
#   dc24mtr.dll Spyder PRO interface (DC24_*), the one Autocal 14 v2.0 accepts
# Build with -A Win32. The tested build path is build-mingw.ps1 (llvm-mingw), see AUTOCAL14.md.
if(CMAKE_SIZEOF_VOID_P EQUAL 4)
    foreach(wrapper dcxmtr dc24mtr)
        add_library(${wrapper} SHARED source/dcxmtr.cpp source/dccmtr.cpp source/dllmain.cpp source/pch.cpp source/Process.cpp source/fslog.cpp source/${wrapper}.def)
        target_compile_definitions(${wrapper} PRIVATE FS_NO_DC_EXPORT)
        set_property(TARGET ${wrapper} PROPERTY MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
    endforeach()
    target_compile_definitions(dc24mtr PRIVATE FS_DC24)
endif()

add_executable(sensortest source/sensortest.cpp)
target_link_libraries(sensortest FakeSensor)

add_executable(parametertest source/parametertest.cpp source/Process.cpp source/fslog.cpp)

add_custom_command(
        TARGET FakeSensor POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy
                ${CMAKE_SOURCE_DIR}/autocal.ini
                ${CMAKE_CURRENT_BINARY_DIR}/$(Configuration)/autocal.ini)

add_custom_command(
        TARGET FakeSensor POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy
                ${CMAKE_SOURCE_DIR}/README.md
                ${CMAKE_CURRENT_BINARY_DIR}/$(Configuration)/README.md)

add_custom_command(
        TARGET FakeSensor POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy
                ${CMAKE_SOURCE_DIR}/LICENSE
                ${CMAKE_CURRENT_BINARY_DIR}/$(Configuration)/LICENSE)

add_custom_target(
        create_zip
        COMMAND ${CMAKE_COMMAND} -E tar "cfv" "../${CMAKE_PROJECT_NAME}-${CMAKE_VS_PLATFORM_NAME}-v${CMAKE_PROJECT_VERSION}.zip" --format=zip
                "FakeSensor.dll"
                "autocal.ini"
                "LICENSE"
                "README.md"
                "sensortest.exe"
        WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/Release)
