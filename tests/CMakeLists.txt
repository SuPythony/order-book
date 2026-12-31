include(FetchContent)
FetchContent_Declare(
  googletest
  URL https://github.com/google/googletest/archive/03597a01ee50ed33e9dfd640b249b4be3799d395.zip
)
set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)
FetchContent_MakeAvailable(googletest)

add_executable(ob_tests object_pool_test.cpp order_book_test.cpp baseline_book_test.cpp)
target_link_libraries(ob_tests PRIVATE ob GTest::gtest_main)

include(GoogleTest)
gtest_discover_tests(ob_tests)