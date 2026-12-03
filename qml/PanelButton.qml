import QtQuick
import Mitis.Core

// Botón circular de arriba a la izquierda en el que se recoge solo el panel
// lateral (SidePanel; no en compacto, donde el carril está siempre a la
// vista): el símbolo de Mitis en `ink` (sin el color de la marca, para que
// contraste con el fondo) y, en una insignia, cuántas pestañas hay abiertas.
// Mientras una página usa el micrófono o la cámara, su aviso en lugar del
// símbolo (en Wayland es el único aviso que se ve). Al pulsarlo, o con el
// ratón `panelButtonHoverDelay` encima, vuelve el panel.
Item {
    id: root

    readonly property real sizeScale: Theme.controlsScales[Settings.controlsSize] ?? 1
    readonly property int _iconSize: Math.round(Theme.iconSize * sizeScale)

    property int tabCount: 0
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
        visible: root.capturing
        name: root.microphone > 0 && root.camera > 0 ? "camera-microphone"
            : root.camera > 0 ? "camera" : "microphone"
        size: root._iconSize
        color: root.microphone === 2 || root.camera === 2 ? Colors.dangerStrong : Colors.inkMuted
    }
    Icon {
        anchors.centerIn: parent
        visible: !root.capturing
        name: "mitis"
        size: Math.round(Theme.panelButtonIconSize * root.sizeScale)
        color: Colors.ink
    }

    // Pestañas abiertas
    Rectangle {
        x: parent.width - width + Theme.spacing / 2
        y: parent.height - height + Theme.spacing / 2
        width: Math.max(height, count.implicitWidth + Theme.spacing)
        height: Math.round(Theme.panelBadgeSize * root.sizeScale)
        radius: height / 2
        gradient: Gradient {
            orientation: Gradient.Horizontal
            GradientStop { position: 0.0; color: Colors.brand1 }
            GradientStop { position: 1.0; color: Colors.brand2 }
        }
        Text {
            id: count
            anchors.centerIn: parent
            text: root.tabCount
            color: Colors.onBrand
            font.pixelSize: Math.round(Theme.fontSizeIcon * root.sizeScale) - 2
            font.weight: Font.Bold
        }
    }

    HoverHandler {
        id: hover
        cursorShape: Qt.PointingHandCursor
    }
    TapHandler {
        gesturePolicy: TapHandler.ReleaseWithinBounds
        onTapped: root.activated()
    }
    // Sin pulsar: basta con dejar el ratón encima un momento (pasar de largo
    // no lo abre)
    Timer {
        interval: Theme.panelButtonHoverDelay
        running: root.hovered && root.visible
        onTriggered: root.activated()
    }
}
