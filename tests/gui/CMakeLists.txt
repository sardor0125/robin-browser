# GUI sinovlari (Qt Test). Vaqtinchalik profil ishlatiladi — haqiqiy ma'lumotlaringizga tegmaydi.
find_package(Qt6 REQUIRED COMPONENTS Test)
set(CMAKE_AUTOMOC ON)

# Sinov oynalari qaysi platformada ochiladi. offscreen — ekranda oyna ko'rinmaydi.
# Windows'da WebEngine offscreen rejimda chizmasa: -DROBIN_GUI_TEST_PLATFORM=windows
set(ROBIN_GUI_TEST_PLATFORM "offscreen" CACHE STRING "GUI sinovlari uchun Qt platforma plagini (offscreen yoki windows/xcb)")

# Har bir sinov natijasi build/test-results/<nom>.txt fayliga ham yoziladi (CI xatoni ko'rsatishi uchun).
file(MAKE_DIRECTORY ${CMAKE_BINARY_DIR}/test-results)

function(robin_gui_test name)
    add_executable(${name} ${name}.cpp)
    target_link_libraries(${name} PRIVATE robin_browser Qt6::Test)
    target_compile_definitions(${name} PRIVATE ROBIN_TEST_PAGES="${CMAKE_CURRENT_SOURCE_DIR}/pages")
    add_test(NAME ${name} COMMAND ${name} -platform ${ROBIN_GUI_TEST_PLATFORM}
        -o ${CMAKE_BINARY_DIR}/test-results/${name}.txt,txt -o -,txt)
    set_tests_properties(${name} PROPERTIES
        LABELS "gui"
        ENVIRONMENT "QTWEBENGINE_CHROMIUM_FLAGS=--disable-gpu;ROBIN_TEST=1"
        TIMEOUT 180)
endfunction()

robin_gui_test(test_urlinput)
robin_gui_test(test_storage_session)
robin_gui_test(test_palette)
robin_gui_test(test_browser)
robin_gui_test(test_memory)
robin_gui_test(test_kids)
robin_gui_test(test_tahlil)

# Skrinshotlar uchun yordamchi dastur (ctest'ga kirmaydi)
add_executable(robin_shots shots.cpp)
target_link_libraries(robin_shots PRIVATE robin_browser)
add_executable(robin_shots_b shots_b.cpp)
target_link_libraries(robin_shots_b PRIVATE robin_browser)
add_executable(robin_shots_kids shots_kids.cpp)
target_link_libraries(robin_shots_kids PRIVATE robin_browser)
add_executable(robin_shots_settings shots_settings.cpp)
target_link_libraries(robin_shots_settings PRIVATE robin_browser)
add_executable(robin_shots_designs shots_designs.cpp)
target_link_libraries(robin_shots_designs PRIVATE robin_browser)
