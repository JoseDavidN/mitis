import QtQuick
import Mitis.Core

// Aviso arriba en el centro, hasta cerrarlo: cápsula con el estilo de los
// controles (como el campo de dirección), icono, texto, botones propios (hijos) y la ✕. Lo usan el de
// cierre inesperado (CrashReports) y el de versión nueva (Updates).
Item {
    id: root

    property bool shown: false
    property string text: ""
    property string icon: "info"
    // Los botones del aviso (TextButton), entre el texto y la ✕
    default property alias actions: actionsRow.data

    signal closed()

    implicitWidth: row.implicitWidth + 2 * Theme.margin + Theme.spacing
    implicitHeight: row.implicitHeight + Theme.margin

    visible: opacity > 0
    opacity: shown ? 1 : 0
    Behavior on opacity { NumberAnimation { duration: Theme.durationBase } }

    Surface {
        anchors.fill: parent
        radius: height / 2
        border.width: 1
        border.color: Colors.hairline
        fillStart: Colors.controlsStart
        fillEnd: Colors.controlsEnd
    }

    Row {
        id: row
        anchors.centerIn: parent
        spacing: Theme.spacing

        Icon {
            anchors.verticalCenter: parent.verticalCenter
            name: root.icon
            color: Colors.brandLight1
        }
        Text {
            anchors.verticalCenter: parent.verticalCenter
            rightPadding: Theme.spacing
            text: root.text
            color: Colors.ink
            font.pixelSize: Theme.fontSize
        }
        Row {
            id: actionsRow
            anchors.verticalCenter: parent.verticalCenter
            spacing: Theme.spacing
        }
        IconButton {
            anchors.verticalCenter: parent.verticalCenter
            icon: "close"
            flat: true
            tooltip: "Cerrar"
            tooltipBelow: true
            onClicked: root.closed()
        }
    }
}
