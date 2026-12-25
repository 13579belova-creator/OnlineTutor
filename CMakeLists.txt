cmake_minimum_required(VERSION 3.20)
project(onlineTutor LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(NOT WIN32 AND NOT APPLE)
    message(FATAL_ERROR "The application currently supports Windows and macOS cryptography only.")
endif()

add_executable(School
    src/main.cpp src/school.cpp src/booking.cpp src/auth.cpp src/teaching.cpp
    src/catalog.cpp src/pages.cpp
    tests/checks.cpp tests/booking_checks.cpp tests/auth_checks.cpp
    tests/teaching_checks.cpp tests/catalog_checks.cpp third_party/sqlite3.c)
target_include_directories(School PRIVATE include third_party)
if(MSVC)
    target_compile_definitions(School PRIVATE NOMINMAX _WIN32_WINNT=0x0A00 _CRT_SECURE_NO_WARNINGS)
    target_compile_options(School PRIVATE /utf-8 /bigobj)
    target_link_libraries(School PRIVATE ws2_32 shell32 iphlpapi bcrypt)
    set_property(TARGET School PROPERTY MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
elseif(APPLE)
    find_package(Threads REQUIRED)
    target_link_libraries(School PRIVATE Threads::Threads)
endif()
set_property(TARGET School PROPERTY VS_DEBUGGER_WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}")
enable_testing()
add_test(NAME school_checks COMMAND School --test)
set_tests_properties(school_checks PROPERTIES WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}")
