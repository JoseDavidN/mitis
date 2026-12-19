cmake_minimum_required(VERSION 3.21)

project(Mitis
    VERSION 0.29.0
    DESCRIPTION "Navegador web ligero, multiplataforma y con interfaz propia"
    LANGUAGES C CXX
)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Pdf (con su módulo QML, QtQuick.Pdf) y PrintSupport: imprimir y guardar como
# PDF (src/printing.*, PrintDialog.qml)
find_package(Qt6 6.8 REQUIRED COMPONENTS Quick Network Sql WebEngineCore WebEngineQuick Svg Pdf PdfQuick PrintSupport)

qt_standard_project_setup(REQUIRES 6.8)


# Servidor de descargas (sin barra final): version.txt y los paquetes. Mitis
# lo consulta para actualizarse (src/updater.*). Para pruebas, MITIS_SERVIDOR
# en el entorno (o -DMITIS_SERVIDOR=… al configurar) lo sustituye
# Servicio que sincroniza las contraseñas (servidor/, src/passwordsync.*).
# Para pruebas, MITIS_BOVEDA en el entorno lo sustituye
set(MITIS_BOVEDA "https://boveda.startcode.com.co" CACHE STRING "Servicio de contraseñas sincronizadas")
set(MITIS_SERVIDOR "https://mitis.startcode.com.co/download" CACHE STRING "Servidor de descargas de Mitis")

# Windows: <windows.h> (memorymonitor.cpp) no debe definir min/max, y MSVC
# debe leer el código como UTF-8 (textos con tildes)
if(WIN32)
    add_compile_definitions(NOMINMAX)
endif()
if(MSVC)
    add_compile_options(/utf-8)
endif()

# Símbolos también en Release, aparte del ejecutable (no cambian el código ni
# el tamaño de lo que se distribuye): traducen la pila de los informes de
# cierres (src/crashreporter.*) a funciones. Windows: Mitis.pdb; macOS: el
# workflow saca el .dSYM antes de que macdeployqt recorte el ejecutable
if(MSVC)
    add_compile_options($<$<CONFIG:Release>:/Z7>)
    add_link_options($<$<CONFIG:Release>:/DEBUG> $<$<CONFIG:Release>:/OPT:REF> $<$<CONFIG:Release>:/OPT:ICF>)
elseif(APPLE)
    add_compile_options($<$<CONFIG:Release>:-g>)
endif()

qt_add_executable(mitis
    src/main.cpp
    src/devreloader.h
    src/devreloader.cpp
    src/iconprovider.h
    src/iconprovider.cpp
    src/networkfactory.h
    src/networkfactory.cpp
    src/requestinterceptor.h
    src/requestinterceptor.cpp
    src/filterengine.h
    src/filterengine.cpp
    src/contentblocker.h
    src/contentblocker.cpp
    src/enginebridge.h
    src/enginebridge.cpp
    src/widevine.h
    src/widevine.cpp
    src/notifier.h
    src/notifier.cpp
    src/windowstyle.h
    src/windowstyle.cpp
    src/screencapture.h
    src/screencapture.cpp
    third_party/qrcodegen/qrcodegen.hpp
    third_party/qrcodegen/qrcodegen.cpp
)
target_include_directories(mitis PRIVATE third_party/qrcodegen)

# Notificaciones del sistema (src/notifier.*): D-Bus en Linux,
# UserNotifications en macOS; en Windows, Shell_NotifyIcon (shell32)
if(APPLE)
    enable_language(OBJCXX)
    target_sources(mitis PRIVATE src/notifier_mac.mm src/windowstyle_mac.mm)
    set_source_files_properties(src/notifier_mac.mm src/windowstyle_mac.mm PROPERTIES COMPILE_OPTIONS "-fobjc-arc")
    target_link_libraries(mitis PRIVATE "-framework Foundation" "-framework UserNotifications"
                          "-framework AppKit" "-framework QuartzCore")
elseif(WIN32)
    # shell32: notificaciones; dwmapi: esquinas redondeadas (windowstyle.cpp)
    target_link_libraries(mitis PRIVATE shell32 dwmapi)
else()
    find_package(Qt6 REQUIRED COMPONENTS DBus)
    target_link_libraries(mitis PRIVATE Qt6::DBus)
    target_compile_definitions(mitis PRIVATE MITIS_DBUS_NOTIFICATIONS)

    # Compartir pantalla propio en Wayland (src/waylandcapture.*): protocolos
    # estándar de captura, en third_party/wayland-protocols (las distribuciones
    # con wayland-protocols < 1.37 no los traen). Sin wayland-client o
    # wayland-scanner, Mitis se compila sin él (el portal de siempre)
    find_package(PkgConfig QUIET)
    if(PkgConfig_FOUND)
        pkg_check_modules(WAYLAND_CLIENT IMPORTED_TARGET wayland-client)
    endif()
    find_program(WAYLAND_SCANNER wayland-scanner)
    if(WAYLAND_CLIENT_FOUND AND WAYLAND_SCANNER)
        set(MITIS_WL_DIR "${CMAKE_CURRENT_BINARY_DIR}/wayland")
        file(MAKE_DIRECTORY "${MITIS_WL_DIR}")
        foreach(protocol ext-image-capture-source-v1 ext-image-copy-capture-v1 ext-foreign-toplevel-list-v1)
            set(xml "${CMAKE_CURRENT_SOURCE_DIR}/third_party/wayland-protocols/${protocol}.xml")
            add_custom_command(
                OUTPUT "${MITIS_WL_DIR}/${protocol}-client-protocol.h" "${MITIS_WL_DIR}/${protocol}-protocol.c"
                COMMAND ${WAYLAND_SCANNER} client-header "${xml}" "${MITIS_WL_DIR}/${protocol}-client-protocol.h"
                COMMAND ${WAYLAND_SCANNER} private-code "${xml}" "${MITIS_WL_DIR}/${protocol}-protocol.c"
                DEPENDS "${xml}")
            target_sources(mitis PRIVATE "${MITIS_WL_DIR}/${protocol}-client-protocol.h" "${MITIS_WL_DIR}/${protocol}-protocol.c")
        endforeach()
        target_sources(mitis PRIVATE src/waylandcapture.h src/waylandcapture.cpp)
        target_include_directories(mitis PRIVATE "${MITIS_WL_DIR}")
        target_link_libraries(mitis PRIVATE PkgConfig::WAYLAND_CLIENT)
        target_compile_definitions(mitis PRIVATE MITIS_WAYLAND_CAPTURE)
    else()
        message(WARNING "Sin wayland-client o wayland-scanner: compartir pantalla en Wayland usará el portal del escritorio")
    endif()

    # Llaves de acceso con el móvil (src/hybrid.*): OpenSSL (P-256, AES) y
    # BlueZ por D-Bus. Qt WebEngine no trae el modo «usar un teléfono» en Linux
    find_package(OpenSSL QUIET COMPONENTS Crypto)
    if(OpenSSL_FOUND)
        target_sources(mitis PRIVATE src/hybrid.h src/hybrid.cpp)
        target_link_libraries(mitis PRIVATE OpenSSL::Crypto)
        target_compile_definitions(mitis PRIVATE MITIS_HYBRID)
    else()
        message(WARNING "Sin OpenSSL: las llaves de acceso del móvil no estarán disponibles")
    endif()
endif()

# Tipos de C++ para QML (Settings…), en un módulo propio, Mitis.Core: el modo
# --dev carga los QML desde qml/ y no ve los tipos del módulo Mitis, pero sí
# puede importar este (va en el ejecutable, en qrc:/qt/qml/Mitis/Core)
qt_add_library(mitiscore STATIC)
qt_add_qml_module(mitiscore
    URI Mitis.Core
    VERSION 1.0
    OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/Mitis/Core"
    SOURCES
        src/settings.h
        src/settings.cpp
        src/history.h
        src/history.cpp
        src/bookmarks.h
        src/bookmarks.cpp
        src/memorymonitor.h
        src/memorymonitor.cpp
        src/links.h
        src/links.cpp
        src/profiles.h
        src/profiles.cpp
        src/captureindicator.h
        src/captureindicator.cpp
        src/screenshot.h
        src/screenshot.cpp
        src/crashreporter.h
        src/crashreporter.cpp
        src/updater.h
        src/updater.cpp
        src/navigationgestures.h
        src/navigationgestures.cpp
        src/printing.h
        src/printing.cpp
        src/themecolors.h
        src/themecolors.cpp
        src/passwords.h
        src/passwords.cpp
        src/vault.h
        src/vault.cpp
        src/passwordsync.h
        src/passwordsync.cpp
        src/defaultbrowser.h
        src/defaultbrowser.cpp
        src/screenawake.h
        src/screenawake.cpp
)
# Cifrado del gestor de contraseñas (src/vault.*): Monocypher, en C, copiado
# en third_party/ (CC0 o BSD de 2 cláusulas: licencias/AVISOS.md)
target_sources(mitiscore PRIVATE third_party/monocypher/monocypher.c)
target_include_directories(mitiscore PRIVATE third_party/monocypher)
# Deslizar entre páginas: el ajuste del sistema (src/navigationgestures_mac.mm)
if(APPLE)
    target_sources(mitiscore PRIVATE src/navigationgestures_mac.mm src/defaultbrowser_mac.mm)
    set_source_files_properties(src/navigationgestures_mac.mm src/defaultbrowser_mac.mm PROPERTIES COMPILE_OPTIONS "-fobjc-arc")
    # IOKit: pantalla encendida durante un vídeo (src/screenawake.cpp)
    target_link_libraries(mitiscore PRIVATE "-framework AppKit" "-framework UniformTypeIdentifiers"
                          "-framework IOKit" "-framework CoreFoundation")
endif()
# Pantalla encendida durante un vídeo, por D-Bus en Linux (src/screenawake.cpp)
if(UNIX AND NOT APPLE)
    find_package(Qt6 REQUIRED COMPONENTS DBus)
    target_link_libraries(mitiscore PRIVATE Qt6::DBus)
    # En Wayland, con el protocolo idle-inhibit sobre la ventana (Hyprland,
    # Sway, niri… no traen el servicio de D-Bus). Necesita la superficie de
    # la ventana, que Qt solo da por su interfaz de plataforma (GuiPrivate).
    # Sin wayland-client, wayland-scanner o GuiPrivate: solo D-Bus
    find_package(PkgConfig QUIET)
    if(PkgConfig_FOUND)
        pkg_check_modules(MITIS_IDLE_WAYLAND IMPORTED_TARGET wayland-client)
    endif()
    find_program(MITIS_IDLE_SCANNER wayland-scanner)
    set(QT_NO_PRIVATE_MODULE_WARNING ON)
    find_package(Qt6 QUIET COMPONENTS GuiPrivate)
    if(MITIS_IDLE_WAYLAND_FOUND AND MITIS_IDLE_SCANNER AND TARGET Qt6::GuiPrivate)
        set(MITIS_IDLE_DIR "${CMAKE_CURRENT_BINARY_DIR}/wayland-idle")
        file(MAKE_DIRECTORY "${MITIS_IDLE_DIR}")
        set(xml "${CMAKE_CURRENT_SOURCE_DIR}/third_party/wayland-protocols/idle-inhibit-unstable-v1.xml")
        add_custom_command(
            OUTPUT "${MITIS_IDLE_DIR}/idle-inhibit-unstable-v1-client-protocol.h" "${MITIS_IDLE_DIR}/idle-inhibit-unstable-v1-protocol.c"
            COMMAND ${MITIS_IDLE_SCANNER} client-header "${xml}" "${MITIS_IDLE_DIR}/idle-inhibit-unstable-v1-client-protocol.h"
            COMMAND ${MITIS_IDLE_SCANNER} private-code "${xml}" "${MITIS_IDLE_DIR}/idle-inhibit-unstable-v1-protocol.c"
            DEPENDS "${xml}")
        target_sources(mitiscore PRIVATE "${MITIS_IDLE_DIR}/idle-inhibit-unstable-v1-client-protocol.h"
                                         "${MITIS_IDLE_DIR}/idle-inhibit-unstable-v1-protocol.c")
        target_include_directories(mitiscore PRIVATE "${MITIS_IDLE_DIR}")
        target_link_libraries(mitiscore PRIVATE PkgConfig::MITIS_IDLE_WAYLAND Qt6::GuiPrivate)
        target_compile_definitions(mitiscore PRIVATE MITIS_WAYLAND_IDLE)
    else()
        message(WARNING "Sin wayland-client, wayland-scanner o Qt GuiPrivate: la pantalla encendida con vídeo solo irá por D-Bus")
    endif()
endif()
# Navegador predeterminado: preguntar a Windows quién abre los enlaces (src/defaultbrowser.cpp)
if(WIN32)
    target_link_libraries(mitiscore PRIVATE shlwapi)
endif()
# El registro de tipos generado incluye "settings.h" sin ruta
target_include_directories(mitiscore PRIVATE src)
target_compile_definitions(mitiscore PRIVATE MITIS_SERVIDOR="${MITIS_SERVIDOR}" MITIS_BOVEDA="${MITIS_BOVEDA}")
target_link_libraries(mitiscore PRIVATE Qt6::Sql Qt6::Network Qt6::Gui Qt6::Quick Qt6::Svg Qt6::Pdf Qt6::PrintSupport)

# Iconos SVG (Lucide, ISC: assets/icons/LICENSE), empaquetados en :/icons
file(GLOB MITIS_ICON_FILES RELATIVE "${CMAKE_CURRENT_SOURCE_DIR}" CONFIGURE_DEPENDS assets/icons/*.svg)
qt_add_resources(mitis "icons"
    PREFIX "/icons"
    BASE assets/icons
    FILES ${MITIS_ICON_FILES}
)

# Scripts que Mitis inyecta en las páginas (puente multimedia), en :/scripts
# Icono de la aplicación: ventana en todos los sistemas (:/branding/mitis.png)
# y, en Windows, el del ejecutable. Nombre de Mitis (sin icono) en la barra
# de título; logo completo al pie del índice de Configuración (versiones para
# temas oscuros y claros), y el de StartCode al final de sus ajustes
qt_add_resources(mitis "branding"
    PREFIX "/branding"
    BASE assets/branding
    FILES assets/branding/mitis.png assets/branding/mitis-logo-dark.png
          assets/branding/mitis-logo-light.png assets/branding/startcode.png
          assets/branding/startcode-light.png assets/branding/mitis-wordmark-dark.png
          assets/branding/mitis-wordmark-light.png
)
if(WIN32)
    # Icono y datos de la versión (nombre «Mitis» en las notificaciones)
    set(MITIS_BRANDING_DIR "${CMAKE_CURRENT_SOURCE_DIR}/assets/branding")
    configure_file(assets/branding/mitis.rc.in mitis.rc @ONLY)
    target_sources(mitis PRIVATE "${CMAKE_CURRENT_BINARY_DIR}/mitis.rc")
endif()

qt_add_resources(mitis "scripts"
    PREFIX "/scripts"
    BASE assets/scripts
    FILES assets/scripts/media.js assets/scripts/devtools.js assets/scripts/drm.js assets/scripts/google.js
          assets/scripts/swipe.js assets/scripts/preload.js assets/scripts/passwords.js
          assets/scripts/h264.js assets/scripts/screenshare.js assets/scripts/webauthn.js assets/scripts/scriptlets.js
)

# Cambios de cada versión: la pestaña de novedades tras actualizarse
# (Updates.takeReleaseNotes) lee la sección de la versión, en :/CHANGELOG.md
qt_add_resources(mitis "changelog"
    PREFIX "/"
    FILES CHANGELOG.md
)

# Fuente de la interfaz: Nunito (SIL OFL: assets/fonts/OFL.txt), en :/fonts
qt_add_resources(mitis "fonts"
    PREFIX "/fonts"
    BASE assets/fonts
    FILES assets/fonts/Nunito.ttf
)

# Los QML viven en qml/, pero se registran en la raíz del módulo
set(MITIS_QML_FILES
    qml/Main.qml
    qml/BrowserTab.qml
    qml/BrowserProfile.qml
    qml/Downloads.qml
    qml/Theme.qml
    qml/TitleBar.qml
    qml/BottomBar.qml
    qml/AddressBar.qml
    qml/SiteInfoPopup.qml
    qml/Glass.qml
    qml/GlassBackdrop.qml
    qml/GlassAurora.qml
    qml/Surface.qml
    qml/SurfaceShape.qml
    qml/ScreenshotOverlay.qml
    qml/TabMenu.qml
    qml/OptionsPopup.qml
    qml/PopupBackground.qml
    qml/PopupAction.qml
    qml/IconButton.qml
    qml/Icon.qml
    qml/Tooltip.qml
    qml/TextButton.qml
    qml/FormField.qml
    qml/NewTabPage.qml
    qml/QuickLinkTile.qml
    qml/QuickLinkEditor.qml
    qml/NewsCard.qml
    qml/News.qml
    qml/MediaTab.qml
    qml/SideRail.qml
    qml/SidePanel.qml
    qml/MediaPlayerPopup.qml
    qml/FindBar.qml
    qml/ZoomIndicator.qml
    qml/SwipeIndicator.qml
    qml/PrintDialog.qml
    qml/LazyPopup.qml
    qml/DownloadPanel.qml
    qml/ProgressBar.qml
    qml/ProgressRing.qml
    qml/DownloadsPopup.qml
    qml/urls.js
    qml/SearchEngines.qml
    qml/SettingsPage.qml
    qml/ThemeBackground.qml
    qml/Toggle.qml
    qml/RadioMark.qml
    qml/CheckMark.qml
    qml/PageRow.qml
    qml/MemoryPanel.qml
    qml/Avatar.qml
    qml/PanelButton.qml
    qml/BookmarksPopup.qml
    qml/HistoryPopup.qml
    qml/ResizeHandles.qml
    qml/FullscreenHint.qml
    qml/Notice.qml
    qml/UpdateButton.qml
    qml/UpdatePopup.qml
    qml/ReleaseNotesPage.qml
    qml/DevToolsWindow.qml
    qml/ProtectedContentNotice.qml
    qml/PageDialog.qml
    qml/PermissionDialog.qml
    qml/CertificateDialog.qml
    qml/ExternalAppDialog.qml
    qml/ScreenShareDialog.qml
    qml/PasskeyDialog.qml
    qml/CredentialPopup.qml
    qml/SavePasswordPrompt.qml
    qml/PasswordManager.qml
    qml/JsDialog.qml
    qml/FilePicker.qml
    qml/ContextMenu.qml
)
set_source_files_properties(qml/Theme.qml qml/News.qml qml/BrowserProfile.qml qml/Downloads.qml qml/SearchEngines.qml PROPERTIES QT_QML_SINGLETON_TYPE TRUE)
foreach(qml_file IN LISTS MITIS_QML_FILES)
    get_filename_component(qml_name ${qml_file} NAME)
    set_source_files_properties(${qml_file} PROPERTIES QT_RESOURCE_ALIAS ${qml_name})
endforeach()

qt_add_qml_module(mitis
    URI Mitis
    VERSION 1.0
    QML_FILES ${MITIS_QML_FILES}
    IMPORTS Mitis.Core
)

target_compile_definitions(mitis PRIVATE
    MITIS_VERSION="${PROJECT_VERSION}"
    MITIS_SERVIDOR="${MITIS_SERVIDOR}"
    # Ruta a qml/ en el código fuente, usada por el modo desarrollo (--dev)
    MITIS_QML_DIR="${CMAKE_CURRENT_SOURCE_DIR}/qml"
    # Iconos desde el código fuente en modo desarrollo
    MITIS_ICONS_DIR="${CMAKE_CURRENT_SOURCE_DIR}/assets/icons"
)

target_link_libraries(mitis PRIVATE
    mitiscoreplugin
    Qt6::Quick
    Qt6::Network
    Qt6::WebEngineCore
    Qt6::WebEngineQuick
    Qt6::Svg
)

set_target_properties(mitis PROPERTIES
    OUTPUT_NAME "Mitis"
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin"
    WIN32_EXECUTABLE TRUE
    MACOSX_BUNDLE TRUE
    MACOSX_BUNDLE_BUNDLE_NAME "Mitis"
    MACOSX_BUNDLE_GUI_IDENTIFIER "app.mitis.browser"
    MACOSX_BUNDLE_BUNDLE_VERSION ${PROJECT_VERSION}
    MACOSX_BUNDLE_SHORT_VERSION_STRING ${PROJECT_VERSION}
    # Con http/https y HTML: se puede elegir como navegador predeterminado
    MACOSX_BUNDLE_INFO_PLIST "${CMAKE_CURRENT_SOURCE_DIR}/packaging/macos/Info.plist.in"
)

# Icono de macOS (.icns, en Mitis.app/Contents/Resources):
# assets/branding/mitis.icns (generado con iconutil desde mitis-icon.svg), u
# otro con -DMITIS_MACOS_ICNS=ruta/mitis.icns
if(APPLE)
    if(NOT MITIS_MACOS_ICNS AND EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/assets/branding/mitis.icns")
        set(MITIS_MACOS_ICNS "${CMAKE_CURRENT_SOURCE_DIR}/assets/branding/mitis.icns")
    endif()
    if(MITIS_MACOS_ICNS)
        set_source_files_properties("${MITIS_MACOS_ICNS}" PROPERTIES MACOSX_PACKAGE_LOCATION Resources)
        target_sources(mitis PRIVATE "${MITIS_MACOS_ICNS}")
        set_target_properties(mitis PROPERTIES MACOSX_BUNDLE_ICON_FILE mitis.icns)
    endif()
endif()

include(GNUInstallDirs)
# Diccionario del corrector (assets/dictionaries/es.bdic): el motor lo lee de
# un archivo, no de los recursos. main.cpp (setupDictionaries) lo busca en
# «qtwebengine_dictionaries»: junto al ejecutable (Windows y esta
# compilación), en Resources (Mitis.app) o en share/mitis (Linux instalado)
set(MITIS_DICTIONARY "${CMAKE_CURRENT_SOURCE_DIR}/assets/dictionaries/es.bdic")
if(APPLE)
    set_source_files_properties("${MITIS_DICTIONARY}" PROPERTIES MACOSX_PACKAGE_LOCATION Resources/qtwebengine_dictionaries)
    target_sources(mitis PRIVATE "${MITIS_DICTIONARY}")
else()
    configure_file("${MITIS_DICTIONARY}" "${CMAKE_BINARY_DIR}/bin/qtwebengine_dictionaries/es.bdic" COPYONLY)
endif()

install(TARGETS mitis
    BUNDLE DESTINATION .
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
)

# Linux: entrada de escritorio, icono y licencias (la de Mitis y las de
# terceros, en share/licenses/mitis)
if(UNIX AND NOT APPLE)
    install(FILES packaging/linux/mitis.desktop DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)
    install(FILES packaging/linux/mitis.svg DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/scalable/apps)
    install(FILES LICENSE DESTINATION ${CMAKE_INSTALL_DATAROOTDIR}/licenses/mitis)
    install(DIRECTORY licencias/ DESTINATION ${CMAKE_INSTALL_DATAROOTDIR}/licenses/mitis)
    install(FILES "${MITIS_DICTIONARY}" DESTINATION ${CMAKE_INSTALL_DATADIR}/mitis/qtwebengine_dictionaries)
endif()
