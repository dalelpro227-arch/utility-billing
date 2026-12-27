cmake_minimum_required(VERSION 3.16)
project(utility_billing VERSION 1.0 LANGUAGES CXX)

add_library(billing STATIC billing.cpp)
target_compile_features(billing PUBLIC cxx_std_17)
set_target_properties(billing PROPERTIES CXX_EXTENSIONS OFF)

add_executable(utility-billing-check check.cpp)
target_link_libraries(utility-billing-check PRIVATE billing)

if(WIN32)
    add_executable(utility-billing WIN32 gui.cpp)
    target_link_libraries(utility-billing PRIVATE billing user32 gdi32)
    if(MINGW)
        target_link_options(utility-billing PRIVATE -municode)
    endif()
endif()

if(MSVC)
    target_compile_options(billing PUBLIC /utf-8)
endif()

enable_testing()
add_test(NAME billing-cases COMMAND utility-billing-check --self-test)
if(WIN32)
    add_test(NAME windows-controls COMMAND utility-billing --smoke-ui)
endif()
