import QtQuick
import Mitis.Core

// Controles inferiores: solo el campo de dirección, centrado y flotando sobre
// la página, sin barra de fondo (lo que queda a sus lados deja pasar los
// clics a la página). Pestañas, navegación y lo demás van en el carril
// lateral (SideRail).
Item {
    id: root

    // Estado de la pestaña activa
    property url currentUrl
    // Pestañas de la ventana y la actual, para las sugerencias de la dirección
    property var openTabs: null
    property int currentTabIndex: -1
    property string pageTitle: ""
    property bool loading: false
    property int loadProgress: 0
    // Conexión de la página (ver AddressBar.security)
    property string security: ""
    // Hueco a cada lado que el campo no ocupa ni al escribir (el carril lateral)
    property real sideInset: 0

    // Tamaño elegido (Configuración → Apariencia): factor sobre las medidas de Theme
    readonly property real sizeScale: Theme.controlsScales[Settings.controlsSize] ?? 1
    readonly property int controlHeight: Math.round(Theme.controlHeight * sizeScale)

    // Para anclar el panel del sitio
    readonly property Item addressField: address
    // Se está escribiendo en el campo de dirección
    readonly property bool editing: address.editing

    signal navigateRequested(url target)
    // «Ir a la pestaña» en las sugerencias de la dirección
    signal tabRequested(int index, string url)
    signal siteInfoRequested()

    function focusAddress() {
        address.focusAndSelect()
    }

    implicitHeight: root.controlHeight + 2 * Theme.floatingMargin

    // Espacio máximo que puede ocupar el campo
    readonly property real maxWidth: Math.min(width - 2 * (Theme.floatingMargin + sideInset), Theme.bottomBarMaxWidth)

    // Ocupa todo el espacio al escribir; en reposo se encoge al nombre del sitio
    AddressBar {
        id: address
        sizeScale: root.sizeScale
        anchors.centerIn: parent
        width: editing ? root.maxWidth : Math.min(compactWidth, root.maxWidth)
        fillStart: Colors.controlsStart
        fillEnd: Colors.controlsEnd
        currentUrl: root.currentUrl
        pageTitle: root.pageTitle
        loading: root.loading
        loadProgress: root.loadProgress
        security: root.security
        onNavigate: target => root.navigateRequested(target)
        onSiteInfoRequested: root.siteInfoRequested()
        openTabs: root.openTabs
        currentTabIndex: root.currentTabIndex
        onTabRequested: (index, url) => root.tabRequested(index, url)

        // Se anima solo al empezar o dejar de escribir. Su ancho depende
        // también del de la ventana: animarlo al redimensionar lo hacía ir
        // siempre por detrás, buscando acomodarse.
        property bool animateWidth: false
        onEditingChanged: {
            animateWidth = true
            widthAnimationEnd.restart()
        }
        Timer {
            id: widthAnimationEnd
            interval: Theme.durationBase
            onTriggered: address.animateWidth = false
        }

        Behavior on width {
            enabled: address.animateWidth
            NumberAnimation {
                duration: Theme.durationBase
                easing.type: Easing.BezierSpline
                easing.bezierCurve: Theme.easeOut
            }
        }
    }
}
