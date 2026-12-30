cmake_minimum_required(VERSION 3.14)
project(yt-tui LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(FETCHCONTENT_QUIET OFF)

include(FetchContent)
FetchContent_Declare(ftxui
  GIT_REPOSITORY https://github.com/ArthurSonzogni/FTXUI
  GIT_TAG v6.1.9)
FetchContent_MakeAvailable(ftxui)

find_package(Threads REQUIRED)
add_executable(yt-tui src/main.cpp src/reproducir.cpp)
target_link_libraries(yt-tui PRIVATE ftxui::component ftxui::dom ftxui::screen Threads::Threads)
