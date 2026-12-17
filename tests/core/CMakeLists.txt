add_executable(robin_core_tests test_history.cpp MiniJson.h)
target_link_libraries(robin_core_tests PRIVATE robin_core)

set(ROBIN_CASES_JSON "${PROJECT_SOURCE_DIR}/tests/data/HistoryCases.json")

# HistoryCases.json dagi oltita holat — har biri alohida CTest sinovi
foreach(id RANGE 1 6)
    add_test(NAME tarix_json_${id}
             COMMAND robin_core_tests case ${id} ${ROBIN_CASES_JSON})
    set_tests_properties(tarix_json_${id} PROPERTIES LABELS "core;offline")
endforeach()

# Qo'shimcha chegaraviy sinovlar
set(ROBIN_CORE_EXTRA
    bosh_tarix bitta_element chap_chegara ong_chegara bitta_kesish ikkita_kesish
    takroriy_url yangilash_qoshmaydi redirect_bitta_yozuv xato_va_bekor
    yangi_vs_oldinga kutilgan_otish spa_tarixi qayta_tiklash takroriy_signal
    varaqlar_mustaqil iterator_umri siljish_va_qoshnilar sarlavha_va_tiklash
    uxlatish_qoidasi jonli_son_ajratish jonli_chegara_va_oraliq
    sayt_qoidalari lugat_qoidalari hudud_qoidalari hudud_masshtab tarix_tolganda oldinga_redirect
    tasodifiy_etalon)
foreach(nom IN LISTS ROBIN_CORE_EXTRA)
    add_test(NAME tarix_${nom} COMMAND robin_core_tests ${nom})
    set_tests_properties(tarix_${nom} PROPERTIES LABELS "core;offline")
endforeach()

# «Robin Kids» qoidalari (ruxsatli va umumiy saytlar, reklama, xavfsiz qidiruv, kunlik vaqt)
add_executable(robin_kids_tests test_kids.cpp)
target_link_libraries(robin_kids_tests PRIVATE robin_core)
foreach(nom domen_tozalash ruxsatli_saytlar xavfsiz_qidiruv umumiy_saytlar reklama_va_kattalar youtube_pleyer
            kunlik_vaqt)
    add_test(NAME bolalar_${nom} COMMAND robin_kids_tests ${nom})
    set_tests_properties(bolalar_${nom} PROPERTIES LABELS "core;offline")
endforeach()
