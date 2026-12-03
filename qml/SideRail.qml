pragma ComponentBehavior: Bound
import QtQuick
import Mitis.Core

import "urls.js" as Urls

// Carril lateral: una cápsula vertical que flota en el borde izquierdo, sobre
// la página. De arriba abajo: las esenciales, las pestañas (solo su icono; si
// no caben, se desplazan) con el botón de nueva pestaña, la navegación y los
// botones de marcadores y opciones (y, cuando tocan, descargas y actualizar)
// y el de volver al panel completo (también con clic derecho en su fondo).
// Es el modo compacto del panel lateral (SidePanel; Settings.compactPanel):
// siempre a la vista. Arriba, mientras una página usa el micrófono o la
// cámara, su aviso (en Wayland es el único que se ve).
// Clic en un icono: ir a la pestaña; clic central: cerrarla; clic derecho: su
// menú (TabMenu). Con el ratón quieto sobre un icono sale una ✕
// en su esquina (cerrar la pestaña o quitar la esencial).
Item {
    id: root

    // Modelo de pestañas de Main (roles: title, icon, url, pinned, lifecycle…):
    // las esenciales son las primeras `essentialCount` filas
    required property var tabs
    property int essentialCount: 0
    property int currentIndex: -1
    // Alto máximo: lo que no cabe se desplaza dentro de la lista de pestañas
    property real maxHeight: 600

    property bool canGoBack: false
    property bool canGoForward: false
    property bool loading: false
    // La página actual está en marcadores: la estrella se ilumina
    property bool bookmarked: false
    // Descargas: el botón solo se ve con `downloadsShown`. Con el panel
    // cerrado y la descarga en curso (`download`, roles de Downloads), un
    // anillo alrededor del botón muestra el progreso
    property bool downloadsShown: false
    property var download: null
    property bool downloadPanelOpen: false
    // Hay una versión nueva de Mitis: botón de actualizar tras Opciones
    property bool updateAvailable: false
    // Micrófono y cámara en uso (CaptureIndicator: 0 no, 1 silenciado, 2 sí)
    property int microphone: 0
    property int camera: 0
    readonly property bool capturing: microphone > 0 || camera > 0

    // Tamaño elegido (Configuración → Apariencia), como los controles de abajo
    readonly property real sizeScale: Theme.controlsScales[Settings.controlsSize] ?? 1
    readonly property int buttonSize: Math.round(Theme.buttonSize * sizeScale)
    readonly property int iconSize: Math.round(Theme.iconSize * sizeScale)

    // Botones para anclar las listas desplegables
    readonly property Item downloadsButton: downloadsButton
    readonly property Item bookmarksButton: bookmarksButton
    readonly property Item optionsButton: optionsButton
    readonly property Item updateButton: updateButton

    signal tabSelected(int index)
    signal tabCloseRequested(int index)
    signal essentialRemoved(int index)
    signal newTabRequested()
    // Clic derecho en una pestaña: su menú, en (x, y) de la ventana
    signal tabMenuRequested(int index, real x, real y)
    signal backRequested()
    signal forwardRequested()
    signal reloadRequested()
    signal stopRequested()
    signal downloadsRequested()
    signal bookmarksRequested()
    signal optionsRequested()
    signal updateRequested()
    // Volver al panel completo (SidePanel)
    signal fullRequested()

    // Icono bajo el ratón y el que ya enseña su ✕ (tras `railCloseDelay`
    // quieto encima: al pasar o al pulsar deprisa no se cierra nada sin querer)
    property int hoverIndex: -1
    property int armedIndex: -1
    onHoverIndexChanged: {
        armedIndex = -1
        if (hoverIndex >= 0)
            arm.restart()
        else
            arm.stop()
    }
    Timer {
        id: arm
        interval: Theme.railCloseDelay
        onTriggered: root.armedIndex = root.hoverIndex
    }

    // Alto de lo que no es la lista de pestañas, para saber cuánto le queda
    readonly property int fixedButtons: essentialCount + 7 + (downloadsShown ? 1 : 0) + (updateAvailable ? 1 : 0)
                                        + (capturing ? 1 : 0)
    readonly property int separators: 2 + (essentialCount > 0 ? 1 : 0)
    readonly property real fixedHeight: fixedButtons * buttonSize + separators
                                        + (fixedButtons + separators) * Theme.railSpacing + 2 * Theme.railPadding
    readonly property int listCount: Math.max(0, tabs.count - essentialCount)

    width: buttonSize + 2 * Theme.railPadding
    height: column.height + 2 * Theme.railPadding

    // Clic derecho en el fondo (no en una pestaña): panel completo
    TapHandler {
        acceptedButtons: Qt.RightButton
        gesturePolicy: TapHandler.ReleaseWithinBounds
        onTapped: root.fullRequested()
    }

    Surface {
        anchors.fill: parent
        radius: width / 2
        fillStart: Colors.controlsStart
        fillEnd: Colors.controlsEnd
        border.width: 1
        border.color: Colors.hairline
    }

    // Icono de una pestaña. Lo usan la columna de las esenciales (Repeater) y
    // la lista de las demás (ListView), las dos sobre el mismo modelo: cada
    // una enseña solo las suyas
    Component {
        id: tabDelegate

        Item {
            id: tab

            required property int index
            required property string title
            required property url icon
            required property url url
            required property bool pinned
            required property string lifecycle

            readonly property bool inList: ListView.view !== null
            readonly property bool essential: index < root.essentialCount
            readonly property bool shown: essential !== inList
            readonly property bool current: index === root.currentIndex
            readonly property bool hovered: hover.hovered || closeButton.hovered
            // Las fijadas no se cierran
            readonly property bool closable: essential || !pinned

            onHoveredChanged: {
                if (hovered)
                    root.hoverIndex = index
                else if (root.hoverIndex === index)
                    root.hoverIndex = -1
            }

            visible: shown
            width: root.buttonSize
            // En la lista, cada icono lleva debajo la separación (sin `spacing`:
            // las filas ocultas de las esenciales también lo sumarían)
            height: shown ? root.buttonSize + (inList ? Theme.railSpacing : 0) : 0

            Rectangle {
                width: root.buttonSize
                height: root.buttonSize
                radius: tab.essential ? Theme.radiusSmall : width / 2
                color: tab.current ? Colors.tintActive
                                   : hover.hovered ? Colors.tintHover
                                   : tab.essential ? Colors.tintSunken : "transparent"
                border.width: tab.essential && tab.current ? 1 : 0
                border.color: Colors.brandLight1
                Behavior on color { ColorAnimation { duration: Theme.durationFast } }

                Image {
                    id: favicon
                    anchors.centerIn: parent
                    width: root.iconSize
                    height: root.iconSize
                    sourceSize: Qt.size(2 * root.iconSize, 2 * root.iconSize)
                    source: tab.icon
                    smooth: true
                    mipmap: true
                    visible: status === Image.Ready
                    opacity: tab.lifecycle !== "active" ? Theme.suspendedOpacity : 1
                }
                // Sin icono (aún sin cargar): la inicial del sitio
                Text {
                    anchors.centerIn: parent
                    visible: !favicon.visible
                    text: (Urls.host(tab.url.toString()).replace(/^www\./, "") || tab.title || "+")
                          .charAt(0).toUpperCase()
                    color: Colors.inkSecondary
                    font.pixelSize: Math.round(Theme.fontSize * root.sizeScale)
                    font.bold: true
                }
            }

            HoverHandler {
                id: hover
                cursorShape: Qt.PointingHandCursor
            }
            TapHandler {
                gesturePolicy: TapHandler.ReleaseWithinBounds
                onTapped: root.tabSelected(tab.index)
            }
            TapHandler {
                acceptedButtons: Qt.MiddleButton
                gesturePolicy: TapHandler.ReleaseWithinBounds
                onTapped: if (!tab.essential && !tab.pinned) root.tabCloseRequested(tab.index)
            }
            TapHandler {
                acceptedButtons: Qt.RightButton
                gesturePolicy: TapHandler.ReleaseWithinBounds
                onTapped: eventPoint => {
                    const point = tab.mapToItem(null, eventPoint.position)
                    root.tabMenuRequested(tab.index, point.x, point.y)
                }
            }
            Tooltip {
                beside: true
                y: (root.buttonSize - height) / 2
                text: tab.title || tab.url.toString() || "Nueva pestaña"
                shortcut: tab.essential ? "Ctrl+Shift+" + (tab.index + 1) : ""
                visible: tab.shown && hover.hovered && !closeButton.hovered
            }

            // Dentro del icono (la lista recorta lo que se sale de ella)
            IconButton {
                id: closeButton
                x: root.buttonSize - width
                width: Theme.railCloseSize
                height: Theme.railCloseSize
                icon: "close"
                iconSize: Theme.railCloseIconSize
                danger: true
                tooltip: tab.essential ? "Quitar de esenciales" : "Cerrar pestaña"
                visible: tab.closable && root.armedIndex === tab.index
                onClicked: tab.essential ? root.essentialRemoved(tab.index) : root.tabCloseRequested(tab.index)
            }
        }
    }

    component Separator: Rectangle {
        anchors.horizontalCenter: parent ? parent.horizontalCenter : undefined
        width: Theme.railSeparatorWidth
        height: 1
        color: Colors.hairlineSoft
    }

    Column {
        id: column
        x: Theme.railPadding
        y: Theme.railPadding
        width: root.buttonSize
        spacing: Theme.railSpacing

        Item {
            visible: root.capturing
            width: root.buttonSize
            height: root.buttonSize
            Icon {
                anchors.centerIn: parent
                name: root.microphone > 0 && root.camera > 0 ? "camera-microphone"
                    : root.camera > 0 ? "camera" : "microphone"
                size: root.iconSize
                color: root.microphone === 2 || root.camera === 2 ? Colors.dangerStrong : Colors.inkMuted
            }
        }
        Repeater {
            model: root.tabs
            delegate: tabDelegate
        }
        Separator { visible: root.essentialCount > 0 }

        ListView {
            id: list
            width: root.buttonSize
            height: Math.max(root.buttonSize,
                             Math.min(root.listCount * (root.buttonSize + Theme.railSpacing) - Theme.railSpacing,
                                      root.maxHeight - root.fixedHeight))
            model: root.tabs
            delegate: tabDelegate
            clip: true
            boundsBehavior: Flickable.StopAtBounds
            interactive: contentHeight > height
            // La pestaña que se ve queda siempre a la vista
            currentIndex: root.currentIndex
            highlightMoveDuration: Theme.durationBase
        }
        IconButton {
            width: root.buttonSize
            height: root.buttonSize
            iconSize: root.iconSize
            flat: true
            tooltipBeside: true
            icon: "new-tab"
            tooltip: "Nueva pestaña"
            shortcut: "Ctrl+T"
            onClicked: root.newTabRequested()
        }

        Separator {}

        IconButton {
            width: root.buttonSize
            height: root.buttonSize
            iconSize: root.iconSize
            flat: true
            tooltipBeside: true
            icon: "back"
            tooltip: "Atrás"
            shortcut: "Alt+←"
            enabled: root.canGoBack
            onClicked: root.backRequested()
        }
        IconButton {
            width: root.buttonSize
            height: root.buttonSize
            iconSize: root.iconSize
            flat: true
            tooltipBeside: true
            icon: "forward"
            tooltip: "Adelante"
            shortcut: "Alt+→"
            enabled: root.canGoForward
            onClicked: root.forwardRequested()
        }
        IconButton {
            width: root.buttonSize
            height: root.buttonSize
            iconSize: root.iconSize
            flat: true
            tooltipBeside: true
            icon: root.loading ? "close" : "reload"
            tooltip: root.loading ? "Detener" : "Recargar"
            shortcut: root.loading ? "" : "Ctrl+R"
            onClicked: root.loading ? root.stopRequested() : root.reloadRequested()
        }

        Separator {}

        // Solo mientras hay descargas de ahora (DownloadPanel)
        Item {
            id: downloadsSlot
            visible: root.downloadsShown
            width: root.buttonSize
            height: root.buttonSize

            readonly property var download: root.download
            readonly property bool downloading: download !== null
                                                && (download.state === "progress" || download.state === "paused")

            IconButton {
                id: downloadsButton
                anchors.fill: parent
                iconSize: root.iconSize
                flat: true
                tooltipBeside: true
                icon: "downloads"
                tooltip: "Descargas"
                onClicked: root.downloadsRequested()
            }
            // Progreso con el panel cerrado, sobre el borde del botón
            ProgressRing {
                anchors.fill: parent
                visible: opacity > 0
                opacity: downloadsSlot.downloading && !root.downloadPanelOpen ? 1 : 0
                Behavior on opacity { NumberAnimation { duration: Theme.durationBase } }
                value: downloadsSlot.download && downloadsSlot.download.total > 0
                       ? downloadsSlot.download.received / downloadsSlot.download.total : 0
                indeterminate: downloadsSlot.downloading && downloadsSlot.download.state === "progress"
                               && !(downloadsSlot.download.total > 0)
                color: downloadsSlot.downloading && downloadsSlot.download.state === "paused"
                       ? Colors.inkMuted : Colors.brandLight1
            }
        }
        IconButton {
            id: bookmarksButton
            width: root.buttonSize
            height: root.buttonSize
            iconSize: root.iconSize
            flat: true
            tooltipBeside: true
            icon: "bookmarks"
            highlighted: root.bookmarked
            tooltip: "Marcadores"
            onClicked: root.bookmarksRequested()
        }
        IconButton {
            id: optionsButton
            width: root.buttonSize
            height: root.buttonSize
            iconSize: root.iconSize
            flat: true
            tooltipBeside: true
            icon: "options"
            tooltip: "Opciones"
            onClicked: root.optionsRequested()
        }
        UpdateButton {
            id: updateButton
            width: root.buttonSize
            height: root.buttonSize
            iconSize: root.iconSize
            visible: root.updateAvailable
            onClicked: root.updateRequested()
        }
        IconButton {
            width: root.buttonSize
            height: root.buttonSize
            iconSize: root.iconSize
            flat: true
            tooltipBeside: true
            icon: "panel-full"
            tooltip: "Panel completo"
            onClicked: root.fullRequested()
        }
    }
}
