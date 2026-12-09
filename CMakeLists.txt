cmake_minimum_required(VERSION 3.16)
project(stemware_guardian C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)

add_library(stemware_guardian guardian/src/guardian.c)
target_include_directories(stemware_guardian PUBLIC guardian/include)

include(CTest)
if(BUILD_TESTING)
    add_executable(test_guardian tests/test_guardian.c)
    target_link_libraries(test_guardian PRIVATE stemware_guardian)
    add_test(NAME guardian_health_supervision COMMAND test_guardian)
endif()
