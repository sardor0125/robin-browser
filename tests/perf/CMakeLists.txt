# Tezlik o'lchovlari (ctest'ga kirmaydi, paketga ham kirmaydi).
# robin_perf — Robin'ning o'zi; bare_perf — taqqoslash uchun oddiy QWebEngineView.
find_package(Qt6 REQUIRED COMPONENTS Widgets WebEngineCore WebEngineWidgets)
set(CMAKE_AUTOMOC ON)
add_executable(robin_perf robin_perf.cpp PerfCommon.h)
target_link_libraries(robin_perf PRIVATE robin_browser)
add_executable(bare_perf bare_perf.cpp PerfCommon.h)
target_link_libraries(bare_perf PRIVATE Qt6::Widgets Qt6::WebEngineWidgets)
