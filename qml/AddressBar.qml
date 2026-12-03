pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic
import Mitis.Core

import "urls.js" as Urls

// Campo de dirección y búsqueda. Si lo escrito no parece una URL,
// se busca en el buscador elegido (SearchEngines).
// Dos modos: al escribir (con foco) muestra la dirección y ocupa todo el
// ancho; en reposo muestra el título corto de la página y se encoge a su
// tamaño (compactWidth). Quien lo coloca decide el ancho (ver BottomBar).
// Al escribir, encima aparecen sugerencias de los marcadores y el historial.
TextField {
    id: root

    // Dirección y título de la página actual
    property url currentUrl
    property string pageTitle: ""
    property bool loading: false
    property int loadProgress: 0

    // Relleno: tramo del degradado compartido de los controles (ver BottomBar)
    property color fillStart: Colors.surfaceFloat
    property color fillEnd: Colors.surfaceFloat

    readonly property bool editing: activeFocus

    // Sugerencias debajo del campo (en el panel lateral, arriba de la
    // ventana) en lugar de encima, y su ancho si ha de ser mayor que el campo
    property bool suggestionsBelow: false
    property real suggestionsWidth: width
    // Alineación del dominio en reposo (centrado abajo; a la izquierda en el panel)
    property int restAlignment: Text.AlignHCenter

    // Tamaño de los controles de abajo (BottomBar.sizeScale): alto, letra,
    // iconos y botón del sitio crecen con él
    property real sizeScale: 1
    readonly property int siteButtonSize: Math.round(Theme.buttonSizeSmall * sizeScale)
    readonly property int smallIconSize: Math.round(Theme.iconSizeSmall * sizeScale)

    // Estado de la conexión de la página: "secure" (https), "insecure"
    // (http), "overridden" (certificado no válido aceptado) o "" (páginas
    // propias, archivos): sin botón del sitio
    property string security: ""
    readonly property bool siteButtonShown: !editing && security !== ""

    // Texto del modo reposo: el dominio de la página («es.wikipedia.org»),
    // nunca su título, que lo elige el sitio (una página falsa podría
    // llamarse como un banco). El título ya va en la pestaña del borde
    // inferior. Sin dominio (nueva pestaña, Configuración, archivos), el
    // título corto: sin lo que va tras un guion separador
    readonly property string shortTitle: {
        const domain = Urls.host(currentUrl.toString())
        if (domain !== "")
            return domain
        return pageTitle.split(/\s+[-–—]\s+/)[0].trim()
    }

    // Ancho del modo reposo: el título más un margen a cada lado (y el botón
    // del sitio, si lo hay)
    readonly property real compactWidth: Math.ceil(titleMetrics.advanceWidth)
                                         + 2 * (Theme.margin + Theme.spacing)
                                         + (security !== "" ? root.siteButtonSize : 0)

    signal navigate(url target)
    // Pulsaron el botón del sitio (candado): panel del sitio
    signal siteInfoRequested()
    // Se eligió «Ir a la pestaña»: la de índice `index` (con dirección `url`,
    // por si entretanto cambió el orden)
    signal tabRequested(int index, string url)

    function focusAndSelect() {
        forceActiveFocus()
        selectAll()
    }

    // ── Sugerencias ──────────────────────────────────────────────────
    // [{ url, title, bookmark, tab }]: primero las pestañas abiertas que
    // coinciden («Ir a la pestaña»: `tab` es su índice; -1 en las demás),
    // luego marcadores y luego historial. Una dirección sale una sola vez
    property var suggestions: []
    // Pestañas de esta ventana (el modelo de Main: roles url, title, special)
    // y la actual, que no se sugiere. Solo las de esta ventana: una privada
    // no ve las de la normal ni al revés
    property var openTabs: null
    property int currentTabIndex: -1
    readonly property int openTabSuggestionsMax: 3
    // La elegida con las flechas; -1 = lo escrito
    property int suggestionIndex: -1
    readonly property int suggestionsMax: 6

    function updateSuggestions() {
        suggestionIndex = -1
        const query = text.trim()
        if (!editing || query === "") {
            suggestions = []
            return
        }
        const list = []
        const seen = {}
        const key = fold(query)
        for (let i = 0; openTabs && i < openTabs.count && list.length < openTabSuggestionsMax; i++) {
            const tab = openTabs.get(i)
            const address = String(tab.url)
            if (i === currentTabIndex || tab.special !== "" || address === "" || seen[address])
                continue
            if (fold(tab.title + "\n" + address).includes(key)) {
                seen[address] = true
                list.push({ url: address, title: tab.title, bookmark: false, tab: i })
            }
        }
        const take = (items, bookmark) => {
            for (const item of items) {
                if (list.length >= suggestionsMax)
                    return
                if (seen[item.url])
                    continue
                seen[item.url] = true
                list.push({ url: item.url, title: item.title, bookmark: bookmark, tab: -1 })
            }
        }
        take(Bookmarks.search(query, 3), true)
        take(History.suggest(query, suggestionsMax), false)
        suggestions = list
    }

    // Sin acentos ni mayúsculas, como el buscador de la lista de pestañas
    function fold(value) {
        return value.normalize("NFD").replace(/[\u0300-\u036f]/g, "").toLowerCase()
    }

    // Abre una sugerencia: cambia a la pestaña o navega a su dirección
    function openSuggestion(item) {
        focus = false
        if (item.tab >= 0)
            tabRequested(item.tab, item.url)
        else
            navigate(item.url)
    }

    function moveSuggestion(step) {
        if (suggestions.length === 0)
            return
        suggestionIndex = Math.max(-1, Math.min(suggestions.length - 1, suggestionIndex + step))
    }


    implicitHeight: Math.round(Theme.controlHeight * sizeScale)
    leftPadding: Theme.margin + root.smallIconSize + Theme.spacing
    rightPadding: Theme.margin + Theme.spacing / 2
    verticalAlignment: TextInput.AlignVCenter
    color: Colors.ink
    // Solo al escribir: en reposo el hueco lo ocupa el título
    placeholderText: editing ? "Buscar o escribir una dirección" : ""
    placeholderTextColor: Colors.inkMuted
    selectionColor: Colors.selection
    selectedTextColor: Colors.ink
    font.pixelSize: Math.round(Theme.fontSize * sizeScale)
    font.weight: Theme.fontWeightInput
    selectByMouse: true

    // Botón del sitio, a la izquierda en reposo: candado si la conexión es
    // segura, aviso si no. Abre el panel del sitio (SiteInfoPopup). Es hijo
    // del campo y no de su fondo: el fondo va detrás del campo (z -1) y el
    // campo se quedaría con el clic para empezar a escribir
    Item {
        id: siteButton
        anchors.left: parent.left
        anchors.leftMargin: Theme.spacing / 2
        anchors.verticalCenter: parent.verticalCenter
        width: root.siteButtonSize
        height: root.siteButtonSize
        visible: opacity > 0
        opacity: root.siteButtonShown ? 1 : 0
        Behavior on opacity { NumberAnimation { duration: Theme.durationFast } }

        Rectangle {
            anchors.fill: parent
            radius: width / 2
            color: siteHover.hovered ? Colors.tintActive : "transparent"
            Behavior on color { ColorAnimation { duration: Theme.durationFast } }
        }
        Icon {
            anchors.centerIn: parent
            name: root.security === "secure" ? "site-secure" : "site-insecure"
            size: root.smallIconSize
            color: root.security === "secure" ? (siteHover.hovered ? Colors.ink : Colors.inkSoft)
                 : root.security === "insecure" ? Colors.warn : Colors.danger
        }
        HoverHandler {
            id: siteHover
            cursorShape: Qt.PointingHandCursor
        }
        TapHandler {
            enabled: root.siteButtonShown
            gesturePolicy: TapHandler.ReleaseWithinBounds
            onTapped: root.siteInfoRequested()
        }
        Tooltip {
            text: root.security === "secure" ? "Conexión segura · Información del sitio"
                : root.security === "insecure" ? "Conexión no segura · Información del sitio"
                : "Certificado no válido · Información del sitio"
            visible: siteHover.hovered && root.siteButtonShown
        }
    }

    TextMetrics {
        id: titleMetrics
        font: root.font
        text: root.shortTitle || "Buscar"
    }

    // Fondo: el relleno del tema o, con el vidrio activo, la página
    // difuminada con su velo gris (Glass, debajo)
    background: Item {
        Surface {
            id: field
            anchors.fill: parent
            radius: height / 2
            // Borde fino `hairline` (flota sobre la página, sin sombra);
            // mientras se escribe, el anillo de foco
            border.width: 1
            border.color: root.editing ? Colors.focusRing : Colors.hairline
            fillStart: root.fillStart
            fillEnd: root.fillEnd

            // Realce al pasar por encima
            Rectangle {
                anchors.fill: parent
                radius: parent.radius
                color: fieldHover.hovered && !root.editing ? Colors.tintHover : "transparent"
                Behavior on color { ColorAnimation { duration: Theme.durationFast } }
            }

            // Icono de búsqueda: solo al escribir
            Icon {
                anchors.left: parent.left
                anchors.leftMargin: Theme.margin
                anchors.verticalCenter: parent.verticalCenter
                name: "search"
                size: root.smallIconSize
                color: Colors.brandLight1
                opacity: root.editing ? 1 : 0
                Behavior on opacity { NumberAnimation { duration: Theme.durationFast } }
            }

            // Dominio (o título corto, sin dominio): solo en reposo
            Text {
                anchors.fill: parent
                anchors.leftMargin: Theme.margin + Theme.spacing + (root.security !== "" ? root.siteButtonSize : 0)
                anchors.rightMargin: Theme.margin + Theme.spacing
                text: root.shortTitle || "Buscar"
                color: root.shortTitle ? Colors.inkStrong : Colors.inkMuted
                font: root.font
                elide: Text.ElideRight
                horizontalAlignment: root.restAlignment
                verticalAlignment: Text.AlignVCenter
                opacity: root.editing ? 0 : 1
                Behavior on opacity { NumberAnimation { duration: Theme.durationFast } }
            }

            // Progreso de carga, a lo largo del borde inferior del campo
            Rectangle {
                anchors.left: parent.left
                anchors.leftMargin: field.radius
                anchors.bottom: parent.bottom
                anchors.bottomMargin: Theme.progressHeight
                height: Theme.progressHeight
                radius: height / 2
                width: (parent.width - 2 * field.radius) * root.loadProgress / 100
                opacity: root.loading ? 1 : 0
                gradient: Gradient {
                    orientation: Gradient.Horizontal
                    GradientStop { position: 0.0; color: Colors.brand1 }
                    GradientStop { position: 1.0; color: Colors.brand2 }
                }
                Behavior on width { NumberAnimation { duration: Theme.durationBase } }
                Behavior on opacity { NumberAnimation { duration: Theme.durationBase } }
            }
        }
    }

    HoverHandler {
        id: fieldHover
        cursorShape: root.editing ? Qt.IBeamCursor : Qt.PointingHandCursor
    }

    // En reposo el campo va vacío: el título lo pinta el Text del fondo
    Binding on text {
        when: !root.editing
        value: ""
        restoreMode: Binding.RestoreNone
    }

    // Al empezar a escribir se recupera la dirección, seleccionada
    onEditingChanged: {
        if (editing) {
            text = currentUrl.toString()
            selectAll()
        } else {
            suggestions = []
        }
    }
    onTextEdited: updateSuggestions()

    onAccepted: {
        if (suggestionIndex >= 0) {
            openSuggestion(suggestions[suggestionIndex])
            return
        }
        const target = SearchEngines.resolve(text)
        if (target !== "") {
            focus = false
            navigate(target)
        }
    }

    Keys.onUpPressed: moveSuggestion(-1)
    Keys.onDownPressed: moveSuggestion(1)
    // Con sugerencias, Esc las cierra; sin ellas, deja de escribir
    Keys.onEscapePressed: {
        if (suggestions.length > 0)
            suggestions = []
        else
            focus = false
    }

    // Se abren hacia arriba (o debajo, `suggestionsBelow`), con el ancho del
    // campo o `suggestionsWidth`. No se quedan el foco: se sigue escribiendo
    // en el campo.
    Popup {
        id: suggestionList
        visible: root.editing && root.suggestions.length > 0
        y: root.suggestionsBelow ? root.height + Theme.floatingMargin : -height - Theme.floatingMargin
        width: Math.max(root.width, root.suggestionsWidth)
        padding: Theme.spacing / 2
        focus: false
        closePolicy: Popup.NoAutoClose

        background: PopupBackground {}

        contentItem: Column {
            Repeater {
                model: root.suggestions

                delegate: Item {
                    id: suggestion

                    required property var modelData
                    required property int index
                    readonly property bool selected: index === root.suggestionIndex

                    width: suggestionList.availableWidth
                    height: Theme.popupRowHeight

                    Rectangle {
                        anchors.fill: parent
                        radius: Theme.radiusSmall
                        color: suggestion.selected ? Colors.tintActive
                                                   : (suggestionHover.hovered ? Colors.tintHover : "transparent")
                        Behavior on color { ColorAnimation { duration: Theme.durationFast } }
                    }

                    Icon {
                        id: suggestionIcon
                        anchors.left: parent.left
                        anchors.leftMargin: Theme.margin
                        anchors.verticalCenter: parent.verticalCenter
                        name: suggestion.modelData.tab >= 0 ? "switch-tab"
                            : (suggestion.modelData.bookmark ? "bookmark" : "history")
                        color: suggestion.selected ? Colors.brandLight1 : Colors.inkMuted
                    }

                    Text {
                        id: suggestionTitle
                        anchors.left: suggestionIcon.right
                        anchors.leftMargin: Theme.spacing
                        anchors.verticalCenter: parent.verticalCenter
                        width: Math.min(implicitWidth, (parent.width - x - Theme.margin) * 0.6)
                        text: suggestion.modelData.title || Urls.host(suggestion.modelData.url)
                        color: Colors.ink
                        font.pixelSize: Theme.fontSize
                        font.weight: suggestion.selected ? Font.DemiBold : Font.Normal
                        elide: Text.ElideRight
                    }

                    Text {
                        anchors.left: suggestionTitle.right
                        anchors.leftMargin: Theme.spacing
                        anchors.right: parent.right
                        anchors.rightMargin: Theme.margin
                        anchors.verticalCenter: parent.verticalCenter
                        // Pestaña abierta: lo que hará al elegirla, alineado a la derecha
                        horizontalAlignment: suggestion.modelData.tab >= 0 ? Text.AlignRight : Text.AlignLeft
                        text: suggestion.modelData.tab >= 0 ? "Ir a la pestaña"
                              : suggestion.modelData.url.replace(/^https?:\/\/(www\.)?/, "")
                        color: suggestion.modelData.tab >= 0 ? Colors.brandLight1 : Colors.inkMuted
                        font.pixelSize: Theme.fontSizeSmall
                        elide: Text.ElideRight
                    }

                    HoverHandler {
                        id: suggestionHover
                        cursorShape: Qt.PointingHandCursor
                    }
                    TapHandler {
                        gesturePolicy: TapHandler.ReleaseWithinBounds
                        onTapped: root.openSuggestion(suggestion.modelData)
                    }
                }
            }
        }
    }
}
