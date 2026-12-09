cmake_minimum_required(VERSION 3.16)
project(stemware_firmware_core C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)

add_library(stemware_core
    firmware/src/app.c
    guardian/src/guardian.c
)
target_include_directories(stemware_core PUBLIC
    firmware/include
    guardian/include
    platform/sp01/include
)

include(CTest)
if(BUILD_TESTING)
    add_executable(test_guardian tests/test_guardian.c)
    target_link_libraries(test_guardian PRIVATE stemware_core)
    add_test(NAME guardian_health_supervision COMMAND test_guardian)

    add_executable(test_app tests/test_app.c)
    target_link_libraries(test_app PRIVATE stemware_core)
    add_test(NAME application_service_supervision COMMAND test_app)
endif()
