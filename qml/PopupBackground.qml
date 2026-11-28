import QtQuick
import Mitis.Core

// Fondo común de las listas desplegables y los diálogos: redondeado, con el
// borde fino de todo lo que flota sobre la página (como el carril), sin sombra.
Surface {
    radius: Theme.radius
    fill: Colors.surfacePopup
    border.width: 1
    border.color: Colors.hairline
}
