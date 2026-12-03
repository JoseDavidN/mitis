pragma ComponentBehavior: Bound
import QtQuick
import Mitis.Core

import "urls.js" as Urls

// Panel lateral: el diseño normal de Mitis. Flota en el borde izquierdo, de
// arriba abajo, sobre la página. De arriba abajo: navegación, marcadores y
// opciones; el campo de dirección; las esenciales en tarjetas; «Nueva
// pestaña» y la lista de pestañas con su título (se desplaza si no cabe); y abajo
// descargas (mientras las hay), historial, Configuración y actualizar. Lo
// muestra Main y se recoge solo en el botón circular de arriba a la izquierda
// (PanelButton). Clic derecho en el fondo del panel: modo compacto (el
// carril, SideRail; también en Configuración). Clic en una fila: ir a la
// pestaña; clic central: cerrarla; clic derecho: su menú (TabMenu: esenciales,
// fijar, silenciar, mover…).
Item {
    id: root

    // Modelo de pestañas de Main (roles: title, icon, url, pinned, audible,
    // muted, lifecycle…): las esenciales son las primeras `essentialCount` filas
    required property var tabs
    property int essentialCount: 0
    property int currentIndex: -1

    property bool canGoBack: false
    property bool canGoForward: false
    property bool loading: false
    property bool bookmarked: false
    // Descargas: como en el carril (SideRail)
    property bool downloadsShown: false
    property var download: null
    property bool downloadPanelOpen: false
    property bool updateAvailable: false
    // Ventana privada: sin Configuración
    property bool privateMode: false

    // Campo de dirección (ver AddressBar)
    property url currentUrl
    property string pageTitle: ""
    property int loadProgress: 0
    property string security: ""

    // Tamaño elegido (Configuración → Apariencia), como el carril
    readonly property real sizeScale: Theme.controlsScales[Settings.controlsSize] ?? 1
    readonly property int buttonSize: Math.round(Theme.buttonSize * sizeScale)
    readonly property int iconSize: Math.round(Theme.iconSize * sizeScale)
    readonly property int smallIconSize: Math.round(Theme.iconSizeSmall * sizeScale)
    readonly property int rowHeight: Math.round(Theme.panelRowHeight * sizeScale)
    readonly property int fontSize: Math.round(Theme.fontSize * sizeScale)
    readonly property int padding: Theme.panelPadding
    readonly property real innerWidth: width - 2 * padding

    // Botones y campo para anclar las listas desplegables y el panel del sitio
    readonly property Item downloadsButton: downloadsButton
    readonly property Item bookmarksButton: bookmarksButton
    readonly property Item optionsButton: optionsButton
    readonly property Item updateButton: updateButton
    readonly property Item historyButton: historyButton
    readonly property Item addressField: address
    readonly property bool editing: address.editing

    signal tabSelected(int index)
    signal tabCloseRequested(int index)
    signal essentialRemoved(int index)
    signal tabMuteToggled(int index)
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
    signal historyRequested()
    signal settingsRequested()
    signal updateRequested()
    signal compactRequested()
    // Del campo de dirección
    signal navigateRequested(url target)
    signal tabRequested(int index, string url)
    signal siteInfoRequested()

    function focusAddress() {
        address.focusAndSelect()
    }

    width: Math.round(Theme.panelWidth * sizeScale)

    // Clic derecho en el fondo (no en una pestaña): modo compacto
    TapHandler {
        acceptedButtons: Qt.RightButton
        gesturePolicy: TapHandler.ReleaseWithinBounds
        onTapped: root.compactRequested()
    }

    Surface {
        anchors.fill: parent
        radius: Theme.panelRadius
        fillStart: Colors.controlsStart
        fillEnd: Colors.controlsEnd
        border.width: 1
        border.color: Colors.hairline
    }

    // Icono de una pestaña (o su inicial, si aún no lo hay)
    component Favicon: Item {
        id: favicon
        required property url source
        required property string address
        required property string title
        property bool suspended: false
        width: root.iconSize
        height: root.iconSize
        Image {
            id: image
            anchors.fill: parent
            sourceSize: Qt.size(2 * root.iconSize, 2 * root.iconSize)
            source: favicon.source
            smooth: true
            mipmap: true
            visible: status === Image.Ready
            opacity: favicon.suspended ? Theme.suspendedOpacity : 1
        }
        Text {
            anchors.centerIn: parent
            visible: !image.visible
            text: (Urls.host(favicon.address).replace(/^www\./, "") || favicon.title || "+").charAt(0).toUpperCase()
            color: Colors.inkSecondary
            font.pixelSize: root.fontSize
            font.bold: true
        }
    }

    // ── Arriba: navegación, dirección, esenciales ─────────────────────
    Column {
        id: headerBlock
        x: root.padding
        y: root.padding
        width: root.innerWidth
        spacing: Theme.panelSpacing

        Item {
            width: parent.width
            height: root.buttonSize

            Row {
                spacing: Theme.railSpacing / 2
                IconButton {
                    width: root.buttonSize
                    height: root.buttonSize
                    iconSize: root.iconSize
                    flat: true
                    tooltipBelow: true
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
                    tooltipBelow: true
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
                    tooltipBelow: true
                    icon: root.loading ? "close" : "reload"
                    tooltip: root.loading ? "Detener" : "Recargar"
                    shortcut: root.loading ? "" : "Ctrl+R"
                    onClicked: root.loading ? root.stopRequested() : root.reloadRequested()
                }
            }
            Row {
                anchors.right: parent.right
                spacing: Theme.railSpacing / 2
                IconButton {
                    id: bookmarksButton
                    width: root.buttonSize
                    height: root.buttonSize
                    iconSize: root.iconSize
                    flat: true
                    tooltipBelow: true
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
                    tooltipBelow: true
                    icon: "options"
                    tooltip: "Opciones"
                    onClicked: root.optionsRequested()
                }
            }
        }

        AddressBar {
            id: address
            width: parent.width
            sizeScale: root.sizeScale
            fillStart: Colors.tintSunken
            fillEnd: Colors.tintSunken
            restAlignment: Text.AlignLeft
            suggestionsBelow: true
            suggestionsWidth: Math.round(Theme.panelSuggestionsWidth * root.sizeScale)
            currentUrl: root.currentUrl
            pageTitle: root.pageTitle
            loading: root.loading
            loadProgress: root.loadProgress
            security: root.security
            openTabs: root.tabs
            currentTabIndex: root.currentIndex
            onNavigate: target => root.navigateRequested(target)
            onSiteInfoRequested: root.siteInfoRequested()
            onTabRequested: (index, url) => root.tabRequested(index, url)
        }

        // Esenciales: tarjetas de dos en dos (el Grid salta las filas ocultas)
        Grid {
            visible: root.essentialCount > 0
            columns: 2
            spacing: Theme.panelSpacing

            Repeater {
                model: root.tabs

                Rectangle {
                    id: tile

                    required property int index
                    required property string title
                    required property url icon
                    required property url url
                    required property string lifecycle

                    readonly property bool current: index === root.currentIndex
                    readonly property bool hovered: tileHover.hovered

                    visible: index < root.essentialCount
                    width: (root.innerWidth - Theme.panelSpacing) / 2
                    height: Math.round(Theme.panelTileHeight * root.sizeScale)
                    radius: Theme.radiusSmall
                    color: current ? Colors.tintActive : hovered ? Colors.tintHover : Colors.tintSunken
                    border.width: 1
                    border.color: current ? Colors.brandLight1 : Colors.line
                    Behavior on color { ColorAnimation { duration: Theme.durationFast } }

                    Favicon {
                        id: tileIcon
                        x: Theme.margin
                        anchors.verticalCenter: parent.verticalCenter
                        source: tile.icon
                        address: tile.url.toString()
                        title: tile.title
                        suspended: tile.lifecycle !== "active"
                    }
                    Text {
                        anchors.left: tileIcon.right
                        anchors.leftMargin: Theme.spacing
                        anchors.right: tileClose.visible ? tileClose.left : parent.right
                        anchors.rightMargin: Theme.spacing
                        anchors.verticalCenter: parent.verticalCenter
                        text: tile.title || Urls.host(tile.url.toString()) || "Nueva pestaña"
                        color: tile.current ? Colors.ink : Colors.inkSoft
                        font.pixelSize: root.fontSize
                        elide: Text.ElideRight
                    }
                    HoverHandler {
                        id: tileHover
                        cursorShape: Qt.PointingHandCursor
                    }
                    TapHandler {
                        gesturePolicy: TapHandler.ReleaseWithinBounds
                        onTapped: root.tabSelected(tile.index)
                    }
                    TapHandler {
                        acceptedButtons: Qt.RightButton
                        gesturePolicy: TapHandler.ReleaseWithinBounds
                        onTapped: eventPoint => {
                            const point = tile.mapToItem(null, eventPoint.position)
                            root.tabMenuRequested(tile.index, point.x, point.y)
                        }
                    }
                    Tooltip {
                        below: true
                        text: tile.title || tile.url.toString()
                        shortcut: "Ctrl+Shift+" + (tile.index + 1)
                        visible: tile.hovered && !tileClose.hovered
                    }
                    IconButton {
                        id: tileClose
                        anchors.right: parent.right
                        anchors.rightMargin: Theme.spacing
                        anchors.verticalCenter: parent.verticalCenter
                        width: Theme.railCloseSize
                        height: Theme.railCloseSize
                        icon: "close"
                        iconSize: Theme.railCloseIconSize
                        flat: true
                        danger: true
                        tooltip: "Quitar de esenciales"
                        visible: tile.hovered
                        onClicked: root.essentialRemoved(tile.index)
                    }
                }
            }
        }

        Text {
            leftPadding: Theme.spacing
            topPadding: Theme.spacing / 2
            text: "PESTAÑAS"
            color: Colors.inkMuted
            font.pixelSize: Math.round(Theme.fontSizeSmall * root.sizeScale) - 1
            font.weight: Font.Bold
            font.letterSpacing: 1.5
        }
    }

    // ── Lista de pestañas ────────────────────────────────────────────
    ListView {
        id: list
        x: root.padding
        anchors.top: headerBlock.bottom
        anchors.topMargin: Theme.spacing
        anchors.bottom: footerBlock.top
        anchors.bottomMargin: Theme.spacing
        width: root.innerWidth
        model: root.tabs
        clip: true
        boundsBehavior: Flickable.StopAtBounds
        // La pestaña que se ve queda siempre a la vista
        currentIndex: root.currentIndex
        highlightMoveDuration: Theme.durationBase

        delegate: Item {
            id: row

            required property int index
            required property string title
            required property url icon
            required property url url
            required property bool pinned
            required property bool audible
            required property bool muted
            required property int microphone
            required property int camera
            required property string lifecycle

            readonly property bool essential: index < root.essentialCount
            readonly property bool current: index === root.currentIndex
            readonly property bool hovered: rowHover.hovered

            // Las esenciales van arriba, en tarjetas: aquí sin alto (sin
            // `spacing`, que también lo sumarían)
            visible: !essential
            width: ListView.view.width
            height: essential ? 0 : root.rowHeight + Theme.panelRowGap

            Rectangle {
                width: parent.width
                height: root.rowHeight
                radius: Theme.radiusSmall
                color: row.current ? Colors.tintActive : row.hovered ? Colors.tintHover : "transparent"
                border.width: row.current ? 1 : 0
                border.color: Colors.hairlineSoft
                Behavior on color { ColorAnimation { duration: Theme.durationFast } }

                Favicon {
                    id: rowIcon
                    x: Theme.spacing + Theme.spacing / 2
                    anchors.verticalCenter: parent.verticalCenter
                    source: row.icon
                    address: row.url.toString()
                    title: row.title
                    suspended: row.lifecycle !== "active"
                }
                Text {
                    id: rowTitle
                    anchors.left: rowIcon.right
                    anchors.leftMargin: Theme.spacing + Theme.spacing / 2
                    anchors.right: rowActions.left
                    anchors.rightMargin: Theme.spacing / 2
                    anchors.verticalCenter: parent.verticalCenter
                    text: row.title || Urls.host(row.url.toString()) || "Nueva pestaña"
                    color: row.current ? Colors.ink : Colors.inkSoft
                    font.pixelSize: root.fontSize
                    font.weight: row.current ? Font.DemiBold : Font.Normal
                    elide: Text.ElideRight
                    opacity: row.lifecycle !== "active" ? 0.7 : 1
                }

                Row {
                    id: rowActions
                    anchors.right: parent.right
                    anchors.rightMargin: Theme.spacing / 2
                    anchors.verticalCenter: parent.verticalCenter
                    spacing: 0

                    // Usa el micrófono o la cámara (rojo) o los tiene silenciados
                    Item {
                        visible: row.microphone > 0 || row.camera > 0
                        width: root.rowHeight - Theme.spacing
                        height: width
                        Icon {
                            anchors.centerIn: parent
                            name: row.microphone > 0 && row.camera > 0 ? "camera-microphone"
                                : row.camera > 0 ? "camera" : "microphone"
                            size: root.smallIconSize
                            color: row.microphone === 2 || row.camera === 2 ? Colors.dangerStrong : Colors.inkMuted
                        }
                    }
                    // Suena o está silenciada: clic para silenciar o no
                    IconButton {
                        visible: row.audible || row.muted
                        width: root.rowHeight - Theme.spacing
                        height: width
                        flat: true
                        icon: row.muted ? "muted" : "sound"
                        iconSize: root.smallIconSize
                        tooltip: row.muted ? "Activar sonido" : "Silenciar"
                        onClicked: root.tabMuteToggled(row.index)
                    }
                    Item {
                        visible: row.pinned
                        width: root.rowHeight - Theme.spacing
                        height: width
                        Icon {
                            anchors.centerIn: parent
                            name: "pin"
                            size: root.smallIconSize
                            color: Colors.inkMuted
                        }
                    }
                    // Las fijadas no se cierran
                    IconButton {
                        visible: !row.pinned && (row.hovered || row.current)
                        width: root.rowHeight - Theme.spacing
                        height: width
                        flat: true
                        danger: true
                        icon: "close"
                        iconSize: root.smallIconSize
                        tooltip: "Cerrar pestaña"
                        shortcut: row.current ? "Ctrl+W" : ""
                        onClicked: root.tabCloseRequested(row.index)
                    }
                }
            }

            HoverHandler {
                id: rowHover
                cursorShape: Qt.PointingHandCursor
            }
            TapHandler {
                gesturePolicy: TapHandler.ReleaseWithinBounds
                onTapped: root.tabSelected(row.index)
            }
            TapHandler {
                acceptedButtons: Qt.MiddleButton
                gesturePolicy: TapHandler.ReleaseWithinBounds
                onTapped: if (!row.pinned) root.tabCloseRequested(row.index)
            }
            TapHandler {
                acceptedButtons: Qt.RightButton
                gesturePolicy: TapHandler.ReleaseWithinBounds
                onTapped: eventPoint => {
                    const point = row.mapToItem(null, eventPoint.position)
                    root.tabMenuRequested(row.index, point.x, point.y)
                }
            }
            // El título entero, si no cabe
            Tooltip {
                beside: true
                y: (root.rowHeight - height) / 2
                text: row.title
                visible: !row.essential && row.hovered && rowTitle.truncated
            }
        }

        // «Nueva pestaña», siempre la primera
        header: Item {
            width: ListView.view ? ListView.view.width : 0
            height: root.rowHeight

            Rectangle {
                anchors.fill: parent
                radius: Theme.radiusSmall
                color: newTabHover.hovered ? Colors.tintHover : "transparent"
                Behavior on color { ColorAnimation { duration: Theme.durationFast } }
            }
            Icon {
                id: newTabIcon
                x: Theme.spacing + Theme.spacing / 2
                anchors.verticalCenter: parent.verticalCenter
                name: "add"
                size: root.iconSize
                color: newTabHover.hovered ? Colors.ink : Colors.inkMuted
            }
            Text {
                anchors.left: newTabIcon.right
                anchors.leftMargin: Theme.spacing + Theme.spacing / 2
                anchors.verticalCenter: parent.verticalCenter
                text: "Nueva pestaña"
                color: newTabHover.hovered ? Colors.ink : Colors.inkMuted
                font.pixelSize: root.fontSize
            }
            HoverHandler {
                id: newTabHover
                cursorShape: Qt.PointingHandCursor
            }
            TapHandler {
                gesturePolicy: TapHandler.ReleaseWithinBounds
                onTapped: root.newTabRequested()
            }
            Tooltip {
                beside: true
                text: "Nueva pestaña"
                shortcut: "Ctrl+T"
                visible: newTabHover.hovered
            }
        }
    }

    // ── Abajo: descargas, historial, Configuración, actualizar, compacto ─
    Item {
        id: footerBlock
        x: root.padding
        anchors.bottom: parent.bottom
        anchors.bottomMargin: root.padding
        width: root.innerWidth
        height: root.buttonSize

        Rectangle {
            y: -Theme.spacing
            width: parent.width
            height: 1
            color: Colors.line
        }

        Row {
            spacing: Theme.railSpacing / 2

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
                    icon: "downloads"
                    tooltip: "Descargas"
                    onClicked: root.downloadsRequested()
                }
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
                id: historyButton
                width: root.buttonSize
                height: root.buttonSize
                iconSize: root.iconSize
                flat: true
                icon: "history"
                tooltip: "Historial"
                onClicked: root.historyRequested()
            }
            IconButton {
                visible: !root.privateMode
                width: root.buttonSize
                height: root.buttonSize
                iconSize: root.iconSize
                flat: true
                icon: "settings"
                tooltip: "Configuración"
                onClicked: root.settingsRequested()
            }
        }
        Row {
            anchors.right: parent.right
            spacing: Theme.railSpacing / 2

            UpdateButton {
                id: updateButton
                width: root.buttonSize
                height: root.buttonSize
                iconSize: root.iconSize
                visible: root.updateAvailable
                onClicked: root.updateRequested()
            }
        }
    }
}
