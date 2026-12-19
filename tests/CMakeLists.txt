# Pruebas de seguridad del gestor de contraseñas y su sincronización. Proyecto
# aparte: no compila Mitis. Con ASan y UBSan (salvo la de páginas: el motor web
# no los admite). Todo, desde la raíz:
#   cmake -S tests -B build-tests -G Ninja && cmake --build build-tests
#   ctest --test-dir build-tests -j4 --output-on-failure
cmake_minimum_required(VERSION 3.21)
project(MitisPruebas LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
find_package(Qt6 6.8 REQUIRED COMPONENTS Core Gui Qml Network Test)
find_package(Qt6 QUIET COMPONENTS WebEngineCore)
enable_testing()

set(RAIZ "${CMAKE_CURRENT_SOURCE_DIR}/..")
add_library(boveda STATIC
    ${RAIZ}/third_party/monocypher/monocypher.c
    ${RAIZ}/src/vault.h ${RAIZ}/src/vault.cpp
    ${RAIZ}/src/passwords.h ${RAIZ}/src/passwords.cpp
    ${RAIZ}/src/passwordsync.h ${RAIZ}/src/passwordsync.cpp)
target_include_directories(boveda PUBLIC ${RAIZ}/src ${RAIZ}/third_party/monocypher)
target_compile_definitions(boveda PRIVATE MITIS_BOVEDA="https://boveda.invalid")
target_link_libraries(boveda PUBLIC Qt6::Core Qt6::Gui Qt6::Qml Qt6::Network)
if(NOT MSVC)
    target_compile_options(boveda PUBLIC -g -O2 -Wall -Wextra -fsanitize=address,undefined -fno-sanitize-recover=all)
    # Argon2id, sin UBSan y optimizado: si no, se lleva casi todo el tiempo
    set_source_files_properties(${RAIZ}/third_party/monocypher/monocypher.c PROPERTIES
        COMPILE_OPTIONS "-O3;-fno-sanitize=undefined")
    target_link_options(boveda PUBLIC -fsanitize=address,undefined)
endif()

foreach(prueba vault passwords sync)
    add_executable(tst_${prueba} tst_${prueba}.cpp)
    target_link_libraries(tst_${prueba} PRIVATE boveda Qt6::Test)
    add_test(NAME ${prueba} COMMAND tst_${prueba})
    # Las fugas que se ven son de Qt (complementos); los demás errores, sí
    set_tests_properties(${prueba} PROPERTIES TIMEOUT 300
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen;ASAN_OPTIONS=detect_leaks=0")
endforeach()

# Con el servicio de verdad (Go y Docker)
add_test(NAME servicio COMMAND ${CMAKE_CURRENT_SOURCE_DIR}/boveda.sh)
add_test(NAME sync_servicio COMMAND ${CMAKE_CURRENT_SOURCE_DIR}/boveda.sh $<TARGET_FILE:tst_sync>
    twoDevices changeMasterEverywhere recoverOnNewDevice)
set_tests_properties(sync_servicio PROPERTIES TIMEOUT 300
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen;ASAN_OPTIONS=detect_leaks=0")

if(Qt6WebEngineCore_FOUND)
    add_executable(tst_pages tst_pages.cpp)
    target_compile_definitions(tst_pages PRIVATE MITIS_SCRIPTS="${RAIZ}/assets/scripts")
    target_link_libraries(tst_pages PRIVATE Qt6::WebEngineCore Qt6::Test)
    add_test(NAME pages COMMAND tst_pages)
    set_tests_properties(pages PROPERTIES TIMEOUT 120
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QTWEBENGINE_CHROMIUM_FLAGS=--disable-gpu")
endif()
