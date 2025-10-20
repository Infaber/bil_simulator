file(GLOB TEST_SOURCES "*.cpp")
add_executable(bil_simulator_tests ${TEST_SOURCES})
target_include_directories(bil_simulator_tests
    PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/../include
        ${CMAKE_CURRENT_SOURCE_DIR}/../src
)
target_link_libraries(bil_simulator_tests PRIVATE Catch2::Catch2WithMain threepp::threepp)
add_test(NAME AllTests COMMAND bil_simulator_tests)
