add_executable(build_smoke_test unit/smoke/build_smoke_test.cpp)
target_link_libraries(build_smoke_test
  PRIVATE
    GTest::gtest_main
    GTest::gtest
    Threads::Threads)
imagenote_enable_warnings(build_smoke_test)

add_test(NAME build_smoke_test COMMAND build_smoke_test)
set_tests_properties(build_smoke_test PROPERTIES LABELS "unit")
