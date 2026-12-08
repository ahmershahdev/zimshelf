# SPDX-License-Identifier: GPL-3.0-or-later
find_package(Python3 REQUIRED COMPONENTS Interpreter)

add_executable(zimshelf-journey journeys.cpp)
target_link_libraries(zimshelf-journey PRIVATE zimshelf_core)

foreach(persona IN ITEMS reader curator librarian downloader returning-reader)
    add_test(NAME journey-${persona}
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/journey.py"
            "${persona}" "$<TARGET_FILE:zimshelf-journey>" "$<TARGET_FILE:zimshelf>"
            "${PROJECT_SOURCE_DIR}")
    set_tests_properties(journey-${persona} PROPERTIES TIMEOUT 300)
endforeach()
