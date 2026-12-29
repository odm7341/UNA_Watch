cmake_minimum_required(VERSION 3.21)

set(APP_NAME "WatchTemp")
set(APP_USER_NAME "Watch Temp")
set(APP_FILE_NAME "WatchTemp")
set(APP_TYPE "Glance")
set(APP_USE_ICONS Off)
set(DEV_ID "Owen")
set(APP_ID "C532AA7824B14EFA")

include($ENV{UNA_SDK}/cmake/una-app.cmake)
include($ENV{UNA_SDK}/cmake/una-sdk.cmake)

project(${APP_NAME})
una_app_setup_version(BUILD_VERSION ${CMAKE_CURRENT_SOURCE_DIR})

set(SERVICE_SOURCES
    ${CMAKE_CURRENT_SOURCE_DIR}/../../Libs/Sources/Service.cpp
    ${UNA_SDK_SOURCES_COMMON}
    ${UNA_SDK_SOURCES_SERVICE}
)
set(SERVICE_INCLUDE_DIRS
    ${CMAKE_CURRENT_SOURCE_DIR}/../../Libs/Header
    ${UNA_SDK_INCLUDE_DIRS_COMMON}
    ${UNA_SDK_INCLUDE_DIRS_SERVICE}
)
una_app_build_service(${APP_NAME}Service.elf)
una_app_build_app()
