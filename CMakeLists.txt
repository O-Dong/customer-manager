cmake_minimum_required(VERSION 3.16)

project(CustomerManager VERSION 1.1 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTORCC ON)

# 소스의 한글 문자열을 MSVC가 UTF-8로 읽도록
if(MSVC)
    add_compile_options(/utf-8)
endif()

option(BUILD_TESTING "단위 테스트 빌드" ON)

find_package(Qt6 REQUIRED COMPONENTS Widgets)
qt_standard_project_setup()

# ── 데이터 로직 (UI 없음) : 앱과 테스트가 함께 사용 ──
add_library(customercore STATIC
    src/customer.h
    src/customer.cpp
    src/customerstore.h
    src/customerstore.cpp
)
target_include_directories(customercore PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_link_libraries(customercore PUBLIC Qt6::Core)

# ── 앱 ──
qt_add_executable(CustomerManager
    src/main.cpp
    src/mainwindow.h
    src/mainwindow.cpp
    resources/resources.qrc
)
target_link_libraries(CustomerManager PRIVATE customercore Qt6::Widgets)

# 웹(WASM) 빌드는 한글 폰트가 없으므로 나눔고딕을 함께 넣음 (SIL OFL 1.1)
if(EMSCRIPTEN)
    qt_add_resources(CustomerManager "webfonts"
        PREFIX "/"
        BASE resources
        FILES resources/fonts/NanumGothic.ttf
    )
endif()

set_target_properties(CustomerManager PROPERTIES
    WIN32_EXECUTABLE ON
    MACOSX_BUNDLE ON
)

# ── 단위 테스트 (ctest로 실행) ──
if(BUILD_TESTING AND NOT EMSCRIPTEN)
    enable_testing()
    find_package(Qt6 REQUIRED COMPONENTS Test)
    qt_add_executable(tst_customerstore tests/tst_customerstore.cpp)
    target_link_libraries(tst_customerstore PRIVATE customercore Qt6::Test)
    add_test(NAME tst_customerstore COMMAND tst_customerstore)
endif()
