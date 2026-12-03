import QtQuick
import Mitis.Core

// Aviso de micrófono y cámara con el panel lateral recogido: un círculo
// arriba a la izquierda, solo mientras una página los usa (en Wayland es el
// único aviso que se ve; en compacto lo lleva el carril). Al pulsarlo vuelve
// el panel. El panel en sí no deja nada a la vista al recogerse: vuelve con
// el ratón un momento en esa esquina o con Ctrl+Mayús+A.
Item {
    id: root

    readonly property real sizeScale: Theme.controlsScales[Settings.controlsSize] ?? 1
    readonly property int _iconSize: Math.round(Theme.iconSize * sizeScale)

    // CaptureIndicator: 0 no, 1 abierto pero silenciado, 2 en uso
    property int microphone: 0
    property int camera: 0
    readonly property bool capturing: microphone > 0 || camera > 0
    readonly property bool hovered: hover.hovered

    signal activated()

    implicitWidth: Math.round(Theme.panelButtonSize * sizeScale)
    implicitHeight: implicitWidth

    Surface {
        anchors.fill: parent
        radius: width / 2
        fillStart: Colors.controlsStart
        fillEnd: Colors.controlsEnd
        border.width: 1
        border.color: root.hovered ? Colors.hairlineHover : Colors.hairline
    }

    Icon {
        anchors.centerIn: parent
        name: root.microphone > 0 && root.camera > 0 ? "camera-microphone"
            : root.camera > 0 ? "camera" : "microphone"
        size: root._iconSize
        color: root.microphone === 2 || root.camera === 2 ? Colors.dangerStrong : Colors.inkMuted
    }

    HoverHandler {
        id: hover
        cursorShape: Qt.PointingHandCursor
    }
    TapHandler {
        gesturePolicy: TapHandler.ReleaseWithinBounds
        onTapped: root.activated()
    }
    Tooltip {
        below: true
        text: root.microphone === 2 && root.camera === 2 ? "Usando el micrófono y la cámara"
            : root.camera === 2 ? "Usando la cámara" : root.microphone === 2 ? "Usando el micrófono"
            : "Micrófono o cámara silenciados"
        visible: root.hovered
    }
}
