import QtQuick
import Mitis.Core

// Con los controles ocultos: una cápsula pequeña que flota en el centro del
// borde inferior, con el título de la página. Al pulsarla, los controles
// vuelven (`clicked`, lo atiende Main). Crece con el tamaño elegido para los
// controles (Settings.controlsSize), con el mismo factor.
Item {
    id: root

    // Factor del tamaño de los controles (Theme.controlsScales), como BottomBar
    readonly property real sizeScale: Theme.controlsScales[Settings.controlsSize] ?? 1
    readonly property int _iconSize: Math.round(Theme.iconSizeSmall * sizeScale)

    property string title: ""
    // Micrófono y cámara de todo Mitis (CaptureIndicator): 0 sin uso, 1 abierto
    // pero silenciado, 2 en uso. En Wayland el icono de la ventana no existe,
    // así que el aviso va aquí, delante del título
    property int microphone: 0
    property int camera: 0
    readonly property bool capturing: microphone > 0 || camera > 0
    readonly property real _captureWidth: capturing ? _iconSize + Theme.spacing : 0
    readonly property bool hovered: hover.hovered

    signal clicked()

    implicitWidth: Math.min(Math.round(Theme.controlsTabMaxWidth * sizeScale),
                            label.implicitWidth + _captureWidth + 2 * Theme.margin)
    implicitHeight: Math.round(Theme.controlsTabHeight * sizeScale)

    // Como el campo de dirección, en pequeño: cápsula con el borde fino
    Surface {
        anchors.fill: parent
        radius: height / 2
        fillStart: Colors.controlsStart
        fillEnd: Colors.controlsEnd
        border.width: 1
        border.color: Colors.hairline
    }

    Row {
        anchors.centerIn: parent
        spacing: Theme.spacing

        // Como en la lista de pestañas: rojo en uso, apagado si está silenciado
        Icon {
            anchors.verticalCenter: parent.verticalCenter
            visible: root.capturing
            name: root.microphone > 0 && root.camera > 0 ? "camera-microphone"
                : root.camera > 0 ? "camera" : "microphone"
            size: root._iconSize
            color: root.microphone === 2 || root.camera === 2 ? Colors.dangerStrong : Colors.inkMuted
        }
        Text {
            id: label
            anchors.verticalCenter: parent.verticalCenter
            width: Math.min(implicitWidth,
                            root.width - root._captureWidth - 2 * Theme.margin)
            text: root.title !== "" ? root.title : "Mitis"
            color: root.hovered ? Colors.ink : Colors.inkSecondary
            font.pixelSize: Math.round(Theme.fontSize * root.sizeScale)
            elide: Text.ElideRight
        }
    }

    HoverHandler {
        id: hover
        cursorShape: Qt.PointingHandCursor
    }
    TapHandler {
        gesturePolicy: TapHandler.ReleaseWithinBounds
        onTapped: root.clicked()
    }
}
