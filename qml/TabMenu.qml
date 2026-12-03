pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic
import Mitis.Core

// Menú de una pestaña (clic derecho sobre ella en el panel lateral o en el
// carril): esenciales, fijar, silenciar, moverla dentro de su grupo, reabrir
// la última cerrada y cerrarla. Es la única lista de pestañas aparte del
// panel: lo que hacía la antigua lista desplegable vive aquí. Quien lo usa
// ejecuta la acción elegida (actionSelected) y lo coloca en el cursor.
Popup {
    id: root

    // Pestaña (fila del modelo `tabs` de Main) y su estado
    property int index: -1
    property bool essential: false
    property bool pinned: false
    property bool muted: false
    property bool special: false
    // Para saber qué se puede hacer
    property bool essentialsFull: false
    property bool canMoveUp: false
    property bool canMoveDown: false
    property int closedCount: 0

    // "essential", "pin", "mute", "up", "down", "reopen" o "close"
    signal actionSelected(string action)

    readonly property var entries: [
        { action: "essential", visible: !special,
          label: essential ? "Quitar de esenciales" : essentialsFull ? "Ya hay " + Theme.essentialsMax + " esenciales" : "Añadir a esenciales",
          icon: essential ? "essentials" : "essential-add", enabled: essential || !essentialsFull },
        { action: "pin", visible: !essential && !special, label: pinned ? "Soltar" : "Fijar",
          icon: pinned ? "unpin" : "pin", enabled: true },
        { action: "mute", visible: true, label: muted ? "Activar el sonido" : "Silenciar",
          icon: muted ? "sound" : "muted", enabled: true },
        { action: "up", visible: true, label: "Subir", icon: "find-previous", enabled: canMoveUp },
        { action: "down", visible: true, label: "Bajar", icon: "find-next", enabled: canMoveDown },
        { action: "reopen", visible: closedCount > 0, label: "Reabrir la última cerrada", icon: "reopen", enabled: true },
        // Las fijadas y las esenciales no se cierran (las esenciales se quitan)
        { action: "close", visible: !pinned && !essential, label: "Cerrar pestaña", icon: "close", enabled: true }
    ].filter(entry => entry.visible)

    width: Theme.optionsWidth
    padding: Theme.spacing
    focus: true
    closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutside

    background: PopupBackground {}

    enter: Transition {
        NumberAnimation { property: "opacity"; from: 0; to: 1; duration: Theme.durationFast }
    }
    exit: Transition {
        NumberAnimation { property: "opacity"; to: 0; duration: Theme.durationFast }
    }

    contentItem: Column {
        Repeater {
            model: root.entries

            PopupAction {
                required property var modelData
                width: root.availableWidth
                icon: modelData.icon
                text: modelData.label
                enabled: modelData.enabled
                onTriggered: {
                    root.close()
                    root.actionSelected(modelData.action)
                }
            }
        }
    }
}
