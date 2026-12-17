# Robin brauzer oynasi — Qt 6 Widgets + WebEngine
# Qt 6.8+ tavsiya etiladi (Windows). Kod Qt 6.4+ bilan ham yig'iladi (konteyner sinovlari uchun).

find_package(Qt6 6.4 REQUIRED COMPONENTS Core Gui Widgets Network Sql Svg Pdf WebEngineCore WebEngineWidgets)
find_package(Qt6 QUIET COMPONENTS LinguistTools)

set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)

# Brauzer mantiqi va interfeys — bitta statik kutubxona (sinovlar ham shuni ishlatadi)
add_library(robin_browser STATIC
    browser/BrowserTab.h            browser/BrowserTab.cpp
    browser/CaptureScript.h         browser/CaptureScript.cpp
    browser/DictHighlight.h         browser/DictHighlight.cpp
    browser/DictScript.h            browser/DictScript.cpp
    browser/DictionaryStore.h       browser/DictionaryStore.cpp
    browser/DownloadManager.h       browser/DownloadManager.cpp
    browser/FocusController.h       browser/FocusController.cpp
    browser/Graphics.h              browser/Graphics.cpp
    browser/KidsMode.h              browser/KidsMode.cpp
    browser/MemoryCapture.h         browser/MemoryCapture.cpp
    browser/MemoryStore.h           browser/MemoryStore.cpp
    browser/MemoryText.h            browser/MemoryText.cpp
    browser/LiveStore.h             browser/LiveStore.cpp
    browser/LiveScript.h            browser/LiveScript.cpp
    browser/LivePicker.h            browser/LivePicker.cpp
    browser/LiveChecker.h           browser/LiveChecker.cpp
    browser/NavigationController.h  browser/NavigationController.cpp
    browser/OcrEngine.h             browser/OcrEngine.cpp
    browser/ProcessStats.h          browser/ProcessStats.cpp
    browser/ProfileManager.h        browser/ProfileManager.cpp
    browser/SafeFile.h              browser/SafeFile.cpp
    browser/SessionStore.h          browser/SessionStore.cpp
    browser/SiteEditor.h            browser/SiteEditor.cpp
    browser/SiteScript.h            browser/SiteScript.cpp
    browser/SiteStyleController.h   browser/SiteStyleController.cpp
    browser/SiteStyleStore.h        browser/SiteStyleStore.cpp
    browser/Settings.h              browser/Settings.cpp
    browser/Storage.h               browser/Storage.cpp
    browser/UrlInput.h              browser/UrlInput.cpp
    browser/WebPage.h               browser/WebPage.cpp
    browser/WebView.h               browser/WebView.cpp
    ui/BrowserWindow.h              ui/BrowserWindow.cpp
    ui/BrowserWindowMemory.cpp
    ui/BrowserWindowSession.cpp
    ui/SessionKeeper.h              ui/SessionKeeper.cpp
    ui/Notice.h                     ui/Notice.cpp
    ui/CaptureController.h          ui/CaptureController.cpp
    ui/CaptureDialog.h              ui/CaptureDialog.cpp
    ui/CaptureOverlay.h             ui/CaptureOverlay.cpp
    ui/CommandPalette.h             ui/CommandPalette.cpp
    ui/DictDialog.h                 ui/DictDialog.cpp
    ui/DictReview.h                 ui/DictReview.cpp
    ui/DictionaryPanel.h            ui/DictionaryPanel.cpp
    ui/ErrorView.h                  ui/ErrorView.cpp
    ui/AuthDialog.h                 ui/AuthDialog.cpp
    ui/FlowLayout.h
    ui/FocusPopup.h                 ui/FocusPopup.cpp
    ui/Icons.h                      ui/Icons.cpp
    ui/KidsHome.h                   ui/KidsHome.cpp
    ui/KidsSettings.h               ui/KidsSettings.cpp
    ui/KidsTheme.h                  ui/KidsTheme.cpp
    ui/KidsWindow.h                 ui/KidsWindow.cpp
    ui/MemoryPanel.h                ui/MemoryPanel.cpp
    ui/LiveCards.h                  ui/LiveCards.cpp
    ui/LiveDialog.h                 ui/LiveDialog.cpp
    ui/NewTabPage.h                 ui/NewTabPage.cpp
    ui/DesignPicker.h               ui/DesignPicker.cpp
    ui/Overlays.h                   ui/Overlays.cpp
    ui/Panels.h                     ui/Panels.cpp
    ui/SettingsKit.h                ui/SettingsKit.cpp
    ui/SettingsPage.h               ui/SettingsPage.cpp
    ui/SiteDialogs.h                ui/SiteDialogs.cpp
    ui/SiteEditBar.h                ui/SiteEditBar.cpp
    ui/Sidebar.h                    ui/Sidebar.cpp
    ui/Suggestions.h                ui/Suggestions.cpp
    ui/Theme.h                      ui/Theme.cpp
    ui/Toolbar.h                    ui/Toolbar.cpp
    app/AppInit.h                   app/AppInit.cpp
    app/BuildInfo.h                 app/BuildInfo.cpp
    ${CMAKE_SOURCE_DIR}/resources/robin.qrc
)
target_include_directories(robin_browser PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/core
    ${CMAKE_CURRENT_SOURCE_DIR}/browser
    ${CMAKE_CURRENT_SOURCE_DIR}/ui
    ${CMAKE_CURRENT_SOURCE_DIR}/app
)
# Yig'ish belgisi (tahlil J05): CI'da GITHUB_SHA, uyda git; topilmasa bo'sh — «noma'lum» ko'rinadi.
set(ROBIN_COMMIT "$ENV{GITHUB_SHA}")
if(NOT ROBIN_COMMIT)
    find_package(Git QUIET)
    if(GIT_FOUND)
        execute_process(COMMAND "${GIT_EXECUTABLE}" rev-parse --short=7 HEAD
                        WORKING_DIRECTORY "${PROJECT_SOURCE_DIR}"
                        OUTPUT_VARIABLE ROBIN_COMMIT OUTPUT_STRIP_TRAILING_WHITESPACE ERROR_QUIET)
    endif()
endif()
string(SUBSTRING "${ROBIN_COMMIT}" 0 7 ROBIN_COMMIT_SHORT)
string(TIMESTAMP ROBIN_BUILD_DATE "%Y-%m-%d" UTC)
message(STATUS "Robin ${PROJECT_VERSION} · commit ${ROBIN_COMMIT_SHORT} · ${ROBIN_BUILD_DATE}")
target_compile_definitions(robin_browser PUBLIC
    ROBIN_VERSION="${PROJECT_VERSION}"
    ROBIN_COMMIT="${ROBIN_COMMIT_SHORT}"
    ROBIN_BUILD_DATE="${ROBIN_BUILD_DATE}")
target_link_libraries(robin_browser PUBLIC
    robin_core
    Qt6::Core Qt6::Gui Qt6::Widgets Qt6::Network Qt6::Sql Qt6::Svg Qt6::Pdf
    Qt6::WebEngineCore Qt6::WebEngineWidgets
)
if(WIN32)
    # Rasmdan matn tanish: Windows'ning o'z OCR xizmati (C++/WinRT, Windows SDK bilan keladi).
    target_sources(robin_browser PRIVATE browser/OcrWindows.h browser/OcrWindows.cpp)
    target_link_libraries(robin_browser PUBLIC dwmapi psapi windowsapp)
endif()

# Dastur
add_executable(Robin app/main.cpp)
if(WIN32)
    # Ikona yo'li to'liq yo'l bilan yoziladi — rc.exe nisbiy yo'llarni ishonchsiz topadi.
    set(ROBIN_ICON_PATH "${CMAKE_SOURCE_DIR}/assets/Robin.ico")
    configure_file(${CMAKE_SOURCE_DIR}/resources/robin.rc.in ${CMAKE_CURRENT_BINARY_DIR}/robin.rc @ONLY)
    target_sources(Robin PRIVATE ${CMAKE_CURRENT_BINARY_DIR}/robin.rc)
    set_target_properties(Robin PROPERTIES WIN32_EXECUTABLE ON)
endif()
target_link_libraries(Robin PRIVATE robin_browser)

# Tarjimalar: manba til — o'zbekcha. ru/en fayllari hozircha bo'sh (tarjima tayyor emas).
if(TARGET Qt6::lupdate)
    qt_add_translations(Robin
        TS_FILES
            ${CMAKE_SOURCE_DIR}/translations/robin_ru.ts
            ${CMAKE_SOURCE_DIR}/translations/robin_en.ts
        RESOURCE_PREFIX /robin/i18n
        LUPDATE_OPTIONS -no-obsolete)
endif()

# Windows ishga tushirgichi: paket ustidagi kichik Robin.exe («dastur\Robin.exe» ni ochadi).
# Qt'ga bog'liq emas, MSVC runtime ichiga statik ulangan — yonida DLL kerak emas.
if(WIN32 AND MSVC)
    add_executable(RobinLauncher WIN32 launcher/launcher.cpp ${CMAKE_CURRENT_BINARY_DIR}/robin.rc)
    set_target_properties(RobinLauncher PROPERTIES
        OUTPUT_NAME Robin
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/launcher
        MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
endif()
