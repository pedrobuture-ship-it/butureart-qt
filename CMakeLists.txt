cmake_minimum_required(VERSION 3.21)
project(butureart VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()

option(BUTUREART_TESTS "Build the test suite" ON)
set(qt_components Core Gui Network Qml Quick QuickControls2 Svg Concurrent)
if(UNIX AND NOT APPLE)
  list(APPEND qt_components DBus)   # só o seletor de arquivos do portal usa (Linux)
endif()
if(BUTUREART_TESTS)
  list(APPEND qt_components Test)
endif()
find_package(Qt6 REQUIRED COMPONENTS ${qt_components})

# Everything but main.cpp, shared by the app and the tests, so each source
# compiles once and a new file in src/ needs no line here.
file(GLOB_RECURSE butureart_sources CONFIGURE_DEPENDS src/*.cpp src/*.h)
list(REMOVE_ITEM butureart_sources ${CMAKE_SOURCE_DIR}/src/main.cpp)
add_library(butureart_core STATIC ${butureart_sources})
target_include_directories(butureart_core PUBLIC src)
# Qt6::Svg: o logo é SVG, e o plugin de imagem precisa ir junto no pacote.
target_link_libraries(butureart_core PUBLIC
  Qt6::Core Qt6::Gui Qt6::Network Qt6::Qml Qt6::Quick Qt6::QuickControls2 Qt6::Svg Qt6::Concurrent)
if(UNIX AND NOT APPLE)
  target_link_libraries(butureart_core PUBLIC Qt6::DBus)
endif()
if(MSVC)
  target_compile_options(butureart_core PUBLIC /W3 /utf-8 /permissive-)
  target_compile_definitions(butureart_core PUBLIC _USE_MATH_DEFINES NOMINMAX)
else()
  target_compile_options(butureart_core PUBLIC -Wall -Wextra)
endif()
target_compile_definitions(butureart_core PUBLIC BUTUREART_VERSION="${PROJECT_VERSION}")

set(butureart_app_sources src/main.cpp src/resources.qrc)
if(WIN32)
  list(APPEND butureart_app_sources packaging/windows/butureart.rc)   # ícone e versão do .exe
endif()
add_executable(butureart WIN32 ${butureart_app_sources})
target_link_libraries(butureart PRIVATE butureart_core)

# The tests load the real Main.qml, so they carry the resources too.
if(BUTUREART_TESTS)
  enable_testing()
  add_executable(butureart_tests tests/butureart_tests.cpp src/resources.qrc)
  target_link_libraries(butureart_tests PRIVATE butureart_core Qt6::Test)
  target_compile_definitions(butureart_tests PRIVATE BUTUREART_SOURCE_DIR="${CMAKE_SOURCE_DIR}")
  add_test(NAME butureart_tests COMMAND butureart_tests)
  set_tests_properties(butureart_tests PROPERTIES ENVIRONMENT QT_QPA_PLATFORM=offscreen)
endif()

# `cmake --install build --prefix ~/.local` puts the app in the launcher
# before it is packaged; a package installs the same files under /usr.
include(GNUInstallDirs)
install(TARGETS butureart RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
install(FILES share/butureart.desktop DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)
install(FILES share/butureart.svg DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/scalable/apps)
install(FILES share/butureart.metainfo.xml DESTINATION ${CMAKE_INSTALL_DATADIR}/metainfo)
install(FILES LICENSE DESTINATION ${CMAKE_INSTALL_DATADIR}/licenses/butureart)
