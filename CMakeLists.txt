cmake_minimum_required(VERSION 3.25)
project(AsyncHttpProxy VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

set(CMAKE_PREFIX_PATH "/usr/lib/x86_64-linux-gnu/cmake")

# Ищем необходимые библиотеки
find_package(Boost REQUIRED)
find_package(GTest REQUIRED)
file(GLOB HEADER_FILES "${CMAKE_SOURCE_DIR}/include/*.h")


# Создаём статическую библиотеку
add_library(${PROJECT_NAME}_impl STATIC
  "${CMAKE_SOURCE_DIR}/src/main.cpp"
  "${CMAKE_SOURCE_DIR}/src/headers_parser.cpp"
  ${HEADER_FILES})

# Добавляем в проект используемые сторонние библиотеки
target_include_directories(${PROJECT_NAME}_impl PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/include
    ${Boost_INCLUDE_DIRS}
)
target_link_libraries(${PROJECT_NAME}_impl PRIVATE ${Boost_LIBRARIES})

# Создаём исполняемый таргет и линкуем к нему статическую библиотеку
add_executable(${PROJECT_NAME}
  "${CMAKE_SOURCE_DIR}/src/main.cpp"
  "${CMAKE_SOURCE_DIR}/src/headers_parser.cpp")
target_link_libraries(${PROJECT_NAME} PRIVATE ${PROJECT_NAME}_impl)

file(GLOB TEST_SRC_FILES "${CMAKE_SOURCE_DIR}/tests/*.cpp")

add_executable(unit_tests "${TEST_SRC_FILES}")
target_include_directories(unit_tests PUBLIC
    /usr/include/c++/14
)
target_link_libraries(unit_tests PRIVATE ${PROJECT_NAME}_impl GTest::GTest GTest::Main)

# Включаем тестирование
enable_testing()
add_test(NAME Tests COMMAND unit_tests)
