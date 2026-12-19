# Cambios en Mitis

Todos los cambios que notará quien usa Mitis, versión a versión.
Formato basado en [Keep a Changelog](https://keepachangelog.com/es-ES/1.1.0/); las versiones siguen el esquema de [docs/versiones.md](docs/versiones.md). La línea `> …` bajo una versión es el título de su pestaña de novedades.

## [Sin publicar]

## [0.29.0] - 2026-12-19

> Mitis, con tus contraseñas en todos tus equipos

### Añadido

- Contraseñas sincronizadas: entra con la misma cuenta en otro equipo y tendrás allí las mismas contraseñas. Está apagado hasta que lo actives en el gestor de contraseñas → Cuenta → Sincronizar, y para crear la cuenta hace falta una invitación. Todo se cifra en tu equipo antes de salir: en el servidor nadie puede leer tus contraseñas, ni tus usuarios, ni de qué sitios son.
- En esa misma página ves qué equipos usan tu cuenta y puedes cerrar la sesión de cualquiera, dejar de sincronizar o borrar tu cuenta del servidor. Sin conexión, el gestor sigue funcionando igual y se pone al día después.
- Código de recuperación (gestor de contraseñas → Cuenta): si olvidas la contraseña del gestor, con este código puedes poner otra sin perder nada. Se muestra una sola vez: guárdalo en un lugar seguro.

### Cambiado

- El gestor de contraseñas guarda sus datos de una forma nueva y más segura. Se actualiza solo la primera vez que lo abres, con tu contraseña de siempre; después, una versión anterior de Mitis ya no podrá abrirlo.

### Corregido

- Las contraseñas de un sitio seguro (https) ya no se ofrecen en su versión sin cifrar, donde alguien en la misma red podría hacerse pasar por él.
- En servicios donde cada persona tiene su propia página (como github.io), las contraseñas de una página ya no se ofrecen en las de otras personas.
- Si la página cambia justo cuando eliges una contraseña, Mitis ya no la escribe en la página nueva.

## [0.28.0] - 2026-12-10

> Mitis, con el panel que se aparta del camino

### Cambiado

- Ya no hay botón redondo arriba a la izquierda: muchas páginas tienen su menú en esa esquina y estorbaba. Con el panel recogido no queda nada encima de la página; para que vuelva, deja el ratón un momento en la esquina de arriba a la izquierda o pulsa Ctrl+Mayús+A (que también lo recoge).
- El aviso de micrófono y cámara sigue en esa esquina, pero solo mientras una página los está usando; al pulsarlo vuelve el panel. En la lista de pestañas, cada pestaña que los usa lleva también su icono.
- Una sola lista de pestañas: la del panel. Ya no se abre otra lista aparte al hacer clic derecho o con Ctrl+Mayús+A.
- Con el botón derecho sobre una pestaña (en el panel, en una esencial o en la columna del modo compacto) sale su menú: añadir o quitar de esenciales, fijar o soltar, silenciar, subir, bajar, reabrir la última pestaña cerrada y cerrarla.
- «Nueva pestaña» es ahora la primera fila de la lista de pestañas del panel.
- «Transparencia con desenfoque» (Configuración → Apariencia) ya no es una prueba: deja de llamarse experimental.
- Con la transparencia, la barra de dirección dentro del panel ya no lleva un segundo velo encima del del panel, y los botones ocultos no gastan nada en difuminar lo de detrás.
- Las actualizaciones se descargan ahora de mitis.startcode.com.co.

## [0.27.0] - 2026-12-02

> Mitis, con un panel lateral y el vidrio en toda la ventana

### Añadido

- Panel lateral: a la izquierda de la ventana, de arriba abajo, con atrás, adelante y recargar, los marcadores y las opciones; la barra de dirección; tus pestañas esenciales en tarjetas con su nombre; y la lista de pestañas abiertas con su título. Pulsa una para ir a ella; la ✕ de la derecha (o el botón central del ratón) la cierra, y el icono del altavoz la silencia. Al final, «Nueva pestaña», y abajo el historial y Configuración.
- Cuando no lo usas, el panel se recoge solo en un botón redondo arriba a la izquierda, con el símbolo de Mitis y cuántas pestañas tienes abiertas. Para que vuelva, púlsalo o deja el ratón encima un momento. En una pestaña nueva empieza recogido.
- Modo compacto: con el botón derecho del ratón sobre el panel (o en Configuración → Apariencia → «Panel compacto») pasa a ser una columna estrecha, solo con los iconos de las pestañas, que se queda siempre a la vista, y la barra de dirección vuelve abajo. Con el botón derecho sobre la columna, o con su último botón, vuelves al panel completo.

### Cambiado

- Ya no está la cápsula con el título de la página en el borde inferior: su lugar lo ocupa el botón redondo de arriba. El aviso de micrófono y cámara sale ahora en ese botón (en el modo compacto, arriba de la columna).
- Con «Transparencia con desenfoque» (Configuración → Apariencia), todo Mitis tiene un aspecto de vidrio más marcado: además de difuminar lo de detrás, cada panel, lista y botón lleva un brillo claro arriba y un borde claro alrededor.
- «Tamaño de los controles» (Configuración → Apariencia) cambia también el panel lateral y el botón redondo.

## [0.26.0] - 2026-11-28

> Mitis, con las pestañas a un lado

### Añadido

- Carril lateral: una cápsula a la izquierda de la ventana con tus pestañas esenciales arriba, el icono de cada pestaña abierta, el botón de nueva pestaña, atrás, adelante y recargar, y los marcadores y las opciones. Pulsa un icono para ir a esa pestaña; deja el ratón quieto encima y aparece una ✕ para cerrarla (o para quitarla de esenciales); con el botón central del ratón también se cierra. Con el botón derecho, o con Ctrl+Mayús+A, se abre la lista completa de pestañas, con el buscador y los botones de fijar y silenciar.

### Cambiado

- Abajo queda solo el campo de dirección, centrado. Los botones que lo acompañaban están ahora en el carril lateral, y los dos se ocultan y vuelven juntos, como antes: pulsando la pestaña del borde inferior.
- Las pestañas esenciales ya no tienen su propia pestaña en el borde izquierdo: están siempre a la vista, arriba en el carril.
- Las listas de marcadores, opciones, historial y descargas se abren a la derecha del carril.
- Todo lo que flota sobre la página tiene ahora el mismo aspecto que el carril: listas, menús, avisos, ventanas de permisos y de preguntas de las páginas, la búsqueda en la página y el indicador de zoom llevan esquinas más redondeadas y un borde fino que los separa de la página.
- Con los controles ocultos, la pestaña del borde inferior es ahora una cápsula pequeña con el título de la página, que flota como el campo de dirección. Se usa igual: al pulsarla, vuelven los controles.
- Los avisos de arriba (por ejemplo, el de un cierre inesperado) son una cápsula, y las ventanas de aviso llevan su icono dentro de un círculo.
- Las etiquetas de ayuda de los botones del carril salen a su derecha, sin tapar los demás botones.
- En Linux ya no aparece el reproductor del borde derecho: los controles de música y vídeo son los de tu escritorio, que Mitis ya alimentaba. En Windows y macOS sigue igual.

## [0.25.0] - 2026-11-16

> Mitis, con notificaciones que llegan y una interfaz más clara

### Añadido

- Aviso de micrófono y cámara en la pestaña del borde inferior (la que lleva el título de la página): un icono rojo mientras alguna página los usa, o apagado si están abiertos pero silenciados. En Linux con Wayland el aviso del icono de la ventana no se veía.

### Cambiado

- Mitis deja de ser una versión de prueba: ya no lleva la etiqueta «Beta» en la barra de título, en el nombre de la ventana ni en el instalador.
- El campo de dirección muestra ahora el nombre del sitio en el que estás (por ejemplo «es.wikipedia.org») en vez del título de la página. Así no te puede engañar una página que se ponga el título de otra, como el de tu banco. El título sigue en la pestaña del borde inferior.
- La pestaña del borde inferior, la que queda cuando se ocultan los controles, es un poco más grande y crece con el tamaño que elijas para los controles en Configuración → Apariencia.
- Los botones y el campo de dirección de abajo llevan un borde fino que los separa de la página, sobre todo en páginas claras.
- En la lista de pestañas, las pestañas nuevas y las páginas sin icono llevan uno propio para que la lista quede alineada, y los títulos se ven más largos: los botones que no se ven ya no les quitan sitio.
- El menú de opciones ya no corta sus textos: «Ventana con otro perfil» y «Ventana privada».
- En Configuración, la lista de secciones de la izquierda usa todo el alto y se ven todas a la vez si caben.
- En Configuración, cada opción se explica en una línea; si quieres saber más, pulsa «Más información» debajo.

### Corregido

- Las notificaciones de los sitios que las mandan desde su servidor (YouTube, correo, mensajería, redes sociales) no llegaban nunca en Mitis: solo salían las de las páginas que avisan mientras las tienes abiertas. Ahora llegan como notificaciones del sistema, también con la página cerrada, mientras Mitis siga abierto. En los sitios donde ya habías permitido las notificaciones, entra una vez para que vuelvan a activarse. En las ventanas privadas siguen sin existir.
- En Linux con Wayland, al pulsar una notificación Mitis pide pasar al frente con la pestaña del sitio (antes el escritorio lo ignoraba). Según cómo tengas configurado el escritorio, la ventana pasa delante o queda marcada para que la veas.
- En Linux con Wayland, lo mismo al abrir un enlace desde otra aplicación con Mitis ya abierto: Mitis pide pasar al frente con la página nueva.
- En Hyprland, Sway y otros escritorios parecidos, la pantalla ya no se apaga ni se bloquea mientras ves un vídeo: antes solo funcionaba en escritorios como GNOME o KDE. Vale mientras la ventana de Mitis esté a la vista; al pausar o cambiar de espacio, la pantalla vuelve a apagarse como siempre.
- En Linux, si usas «qt6ct» para dar tema a tus aplicaciones, al subir o guardar un archivo Mitis abría una ventana blanca distinta a las del resto del equipo. Ahora abre el selector de archivos de tu escritorio.

## [0.24.0] - 2026-11-13

> Mitis, con menos anuncios

### Añadido

- El bloqueador de anuncios quita también los anuncios de los vídeos de YouTube y los avisos de las páginas que te piden desactivarlo. Usa las mismas reglas que uBlock Origin y se pone al día varias veces al día, porque YouTube cambia a menudo. Si una página deja de funcionar bien, puedes permitir los anuncios en ese sitio desde el candado de la barra de direcciones.
- Nuevo atajo para recargar una página descargándola entera otra vez: Ctrl+Mayús+R (o Ctrl+F5). Sirve cuando una página se queda rara o enseña algo viejo.

### Cambiado

- Cuando el equipo va justo de memoria, Mitis duerme primero las pestañas que más ocupan (un vídeo, un chat con mucho contenido) en vez de la más antigua, así que libera mucha más memoria de una vez y tienes que recargar menos pestañas.
- En Configuración → Atajos de teclado, «Guardar en marcadores» e «Historial» pasan al grupo «Herramientas».

## [0.23.0] - 2026-11-12

> Mitis, con varios perfiles

### Añadido

- Perfiles: puedes tener varios Mitis abiertos a la vez, cada uno en su ventana y con sus propias pestañas, historial, marcadores, contraseñas y sesiones iniciadas. Lo que haces en uno no afecta a los demás (por ejemplo, una cuenta personal y otra del trabajo en la misma página). Para crear uno, abre Mitis otra vez cuando ya lo tengas abierto, pulsa Ctrl+N o elige «Nueva ventana con otro perfil» en Opciones. Tus perfiles salen en Opciones para abrirlos, y en Configuración → Perfiles puedes abrirlos o eliminarlos. Cada perfil tiene su nombre y color en Configuración → Perfil.
- Atajos para ir a tus pestañas: Ctrl+1 a Ctrl+8 te llevan a la pestaña de ese número en la lista (las fijadas cuentan, las esenciales no) y Ctrl+9, a la última. En Mac, con Cmd.

- Llaves de acceso con el móvil en Linux: cuando un sitio (Google, GitHub y muchos más) te pide tu llave de acceso, Mitis muestra un código QR. Escanéalo con la cámara del iPhone (o del Android), confirma en el móvil y listo, como en Chrome. Hace falta tener el Bluetooth encendido en el equipo y en el móvil; si está apagado, Mitis te ofrece encenderlo. También puedes elegir «Usar una llave de seguridad» para las llaves USB.

### Cambiado

- Las pestañas esenciales ahora se abren con Ctrl+Mayús+1 a Ctrl+Mayús+4 (antes, Ctrl+1 a Ctrl+4, que pasan a ser los de la lista).

### Corregido

- Las notificaciones de WhatsApp, el correo y páginas parecidas no llegaban después de abrir Mitis hasta que entrabas en su pestaña. Ahora, si una pestaña esencial o fijada tiene permiso para avisarte, Mitis la prepara sola al abrirse y te llegan sus avisos desde el principio.
- Las páginas que piden una llave de acceso o una llave de seguridad ya no se quedan esperando sin mostrar nada: Mitis te enseña su ventana para tocar la llave, escribir su PIN, elegir la cuenta o cancelar (y entonces el sitio te ofrece entrar de otra forma).

## [0.22.0] - 2026-11-10

> Mitis, sin reiniciar

### Añadido

- Nueva opción en Configuración → Rendimiento: «Vídeos de YouTube en un formato más ligero». YouTube manda sus vídeos en un formato que las tarjetas gráficas antiguas no saben leer, así que lo hace el procesador y todo el equipo se frena. Con la opción encendida, los vídeos se piden en un formato que casi cualquier tarjeta gráfica lee: en equipos antiguos van fluidos y las demás páginas no se paran. Como mucho, en 1080p.
- Las opciones que solo se pueden cambiar al abrir Mitis (reproducir vídeo con la tarjeta gráfica, cuántas páginas guarda «Atrás y adelante al instante») tienen un botón «Reiniciar ahora»: Mitis se cierra y se vuelve a abrir solo, con tus pestañas.

- Compartir pantalla en Linux (Hyprland, Sway y escritorios parecidos) con la ventana de Mitis: eliges una pantalla o una ventana, con su nombre, y se comparte al momento. Antes salía hasta tres veces seguidas la ventana del escritorio.

### Cambiado

- El proxy y el DNS cifrado (Configuración → Privacidad) se aplican al momento: ya no hace falta cerrar y volver a abrir Mitis.

### Corregido

- Mitis se cerraba de golpe al mover el ratón sobre una página que se había abierto desde otra (por ejemplo, la ventana que abre un botón de «Iniciar sesión» o «Compartir») después de cerrar la pestaña de la que salió.

## [0.21.0] - 2026-11-09

> Mitis, más cómodo en Linux

### Añadido

- Mitis para Linux (el archivo AppImage, que funciona en casi cualquier distribución) se publica con cada versión, igual que el de Windows y el de Mac, y se actualiza solo desde el propio Mitis.
- En Linux con Wayland, Mitis abre su propia ventana sin pasar por la capa de compatibilidad, así que se ve nítido con cualquier escala de pantalla.
- Compartir pantalla en Meet, Teams, Discord y otras páginas: antes no funcionaba y la página daba error. Ahora Mitis te deja elegir qué pantalla o ventana enseñar. En Linux con Wayland lo eliges en la ventana de tu escritorio, que puede aparecer varias veces seguidas.
- En Linux, los vídeos se reproducen con la tarjeta gráfica: gastan mucho menos procesador y batería. Si algún vídeo se ve mal, puedes apagarlo en Configuración → Rendimiento → Reproducir vídeo con la tarjeta gráfica.
- Mientras ves un vídeo, la pantalla ya no se apaga ni se bloquea por estar sin tocar el ratón ni el teclado.
- En Hyprland, Sway y escritorios parecidos, las ventanas para subir o guardar archivos son las de tu escritorio.

### Cambiado

- Con Hyprland, Sway, i3, niri o River (escritorios que colocan las ventanas en mosaico) Mitis ya no muestra la barra de título ni los bordes para cambiar el tamaño: de eso se encarga tu escritorio con el teclado. Lo mismo en la ventana de herramientas de desarrollo. Tu perfil sigue en Configuración → Perfil.

## [0.20.0] - 2026-11-09

> Mitis, tu navegador de siempre

### Añadido

- Ahora puedes hacer de Mitis tu navegador predeterminado desde Configuración → Navegador predeterminado (la opción solo aparece si aún no lo es): los enlaces de otras aplicaciones y las páginas web guardadas en tu equipo se abrirán en Mitis. En Windows se abre la Configuración del sistema, donde lo confirmas con un botón; en Mac, el sistema te pide confirmarlo; en Linux se aplica al momento.

### Quitado

- La opción «Compatibilidad gráfica» de Configuración → Rendimiento: al activarla, las páginas se quedaban en negro. Si la tenías activada, las páginas vuelven a cargar con normalidad.

### Corregido

- Si minimizabas Mitis con la ventana maximizada, al volver a abrirlo la ventana se salía de la pantalla hasta que hacías doble clic en la barra de título. Ahora vuelve maximizada y ajustada a la pantalla. Lo mismo al volver a Mitis desde un enlace o una notificación.

## [0.19.0] - 2026-11-03

> Tu gestor de contraseñas

### Añadido

- Gestor de contraseñas: Mitis guarda tus contraseñas, cifradas en tu equipo y protegidas con una contraseña que solo tú conoces. Ábrelo en Opciones → Contraseñas. La primera vez creas tu cuenta del gestor (un usuario y su contraseña); después, al abrir Mitis, se desbloquea con esa contraseña. Si la olvidas, las contraseñas guardadas no se pueden recuperar.
- Al iniciar sesión o registrarte en un sitio, Mitis pregunta si quieres guardar la contraseña (o actualizarla, si cambió). Puedes corregir el usuario antes de guardarla, dejarlo para otro momento o pedir que no vuelva a preguntar en ese sitio. En las ventanas privadas no pregunta.
- Autocompletar: al pulsar el campo de usuario o de contraseña de un sitio, aparecen debajo las que tienes guardadas para él; elige una (con el ratón o con las flechas e Intro) y se rellenan el usuario y la contraseña.
- Generador de contraseñas seguras, de 8 a 16 caracteres, con letras, números y símbolos. Al registrarte en un sitio, el campo de la contraseña te ofrece una; también está en el gestor.
- En el gestor puedes buscar, añadir, editar y eliminar contraseñas, copiar el usuario o la contraseña (que se borra del portapapeles a los 30 segundos), cambiar la contraseña del gestor y bloquearlo.
- Importar y exportar contraseñas en archivo CSV, el formato que usan Chrome, Edge, Firefox, Bitwarden y casi todos los gestores. Para exportar se pide otra vez la contraseña del gestor: el archivo no va cifrado, así que bórralo cuando ya no lo necesites.
- En Configuración → Contraseñas puedes apagar el autocompletado o la pregunta de guardar, y volver a preguntar en los sitios donde dijiste «Nunca aquí».

## [0.18.0] - 2026-11-03

> Proxy, enlaces a tus aplicaciones y páginas sin parpadeos

### Añadido

- Proxy SOCKS5: en Configuración → Privacidad puedes hacer que las páginas se conecten a través de un proxy, como el de Tor o un túnel SSH. Actívalo, escribe el servidor y el puerto (por ejemplo, 127.0.0.1:1080) y vuelve a abrir Mitis. Vale para todas las ventanas, también las privadas.

### Corregido

- Los enlaces que abren una aplicación de tu equipo (unirte a una reunión de Microsoft Teams o de Zoom, un enlace de correo…) no hacían nada cuando la página intentaba abrirlos sola. Ahora Mitis pregunta «¿Abrir Microsoft Teams?» (o la aplicación que sea) y, si aceptas, la abre.
- En Windows, algunas páginas animadas (con fondos en movimiento o vídeo) parpadeaban o se veían en negro a ratos, sobre todo con Mitis en segundo plano. Si te pasa, activa «Compatibilidad gráfica» en Configuración → Rendimiento y vuelve a abrir Mitis.

## [0.17.0] - 2026-10-30

> Tus pestañas esenciales, siempre a mano

### Añadido

- Pestañas esenciales: hasta 4 páginas que usas a diario, siempre a un clic. Para añadir una, pasa el ratón por ella en la lista de pestañas y pulsa el botón de los cuadritos (o, con el panel abierto, «Añadir esta pestaña a esenciales»). Salen de la lista de pestañas y quedan en una pestaña pequeña en el borde izquierdo: al pulsarla aparecen como botones con el icono de cada página. Ve a ellas al instante con Ctrl+1, Ctrl+2, Ctrl+3 y Ctrl+4 (en Mac, Cmd). Para quitar una, pasa el ratón por su botón y pulsa la ✕: vuelve a la lista. No se cierran por accidente, siguen ahí al volver a abrir Mitis y nunca se suspenden.

## [0.16.0] - 2026-10-30

> Ajustes por sitio, atrás al instante y tus búsquedas a mano

### Añadido

- El buscador de la página de nueva pestaña recuerda lo que buscaste: al pulsarlo aparecen tus búsquedas recientes y, mientras escribes, las que coinciden junto con páginas de tus marcadores y tu historial. Se eligen con el ratón o con las flechas y Intro. En la ventana privada solo aparecen al escribir.
- Atrás al instante: al volver con Atrás a la página anterior, aparece al momento, tal como la dejaste (sin volver a cargarse y con lo que hubieras escrito). Mitis la guarda durante 3 minutos. En Configuración → Rendimiento, «Atrás y adelante al instante», puedes guardar solo la anterior (de serie), las 3 anteriores o ninguna. Si al equipo le queda poca memoria, deja de guardarlas. Como hasta ahora, al cerrar Mitis no se guarda nada de esto.
- Ajustes por sitio, en Configuración: cada sitio con lo que Mitis recuerda de él (el zoom, los permisos que decidiste y si le permites los anuncios) en un solo sitio, para revisarlo y quitar lo que quieras. Desde el candado de la barra de búsqueda, «Ajustes del sitio» lleva directo al de la página.
- El zoom ahora se recuerda por sitio: si agrandas una página, el sitio se verá así cada vez que vuelvas, en cualquier pestaña. Ctrl+0 lo devuelve al de siempre. En la ventana privada no se recuerda.
- Puedes hacer más grandes los controles de abajo (atrás, adelante, la barra de búsqueda, pestañas, marcadores y opciones): en Configuración → Apariencia e idioma, «Tamaño de los controles de abajo», elige entre Normal (el de siempre), Grande o Más grande.

### Cambiado

- Los controles de abajo vuelven siempre al pulsar la pestaña del borde inferior. Ya no está la opción de que vuelvan solo con pasar el ratón por ella.

### Corregido

- Después de una descarga, el botón de descargas de abajo se quedaba para siempre. Ahora, como antes, desaparece solo unos segundos después de que terminen todas las descargas.
- En Opciones → Descargas, el botón «Limpiar» no borraba la lista. Ya funciona.

## [0.15.0] - 2026-10-28

> Un reproductor más ligero

### Añadido

- Puedes elegir cómo vuelven los controles de abajo (atrás, adelante, la barra de búsqueda…) cuando se esconden: al pulsar la pestaña del borde inferior o solo con pasar el ratón por ella. En Configuración → Apariencia e idioma, «Mostrar los controles de abajo».

### Cambiado

- La pestaña del reproductor del borde derecho ya no aparece cuando estás en la pestaña que está sonando (ahí ya tienes el reproductor de la propia página) ni con Configuración abierta.
- La pestaña del reproductor se ve mejor: ahora lleva los colores de Mitis (en el tema Nocturno, de violeta a rosa) en lugar del tono oscuro de los controles, que casi no se distinguía.
- El reproductor que se despliega es más ligero y compacto: arriba, una imagen pequeña de lo que suena con el título y el artista; abajo, el tiempo («1:23 / 3:34») y los botones. Ya no tiene barra de progreso.

### Corregido

- En algunos sitios de música, como Apple Music, el reproductor de Mitis funcionaba a ratos: después de pausar no volvía a reproducir, y el tiempo de la canción salía mal (unos pocos segundos). Ahora usa los controles y el tiempo del propio sitio, como las teclas de música del teclado.

## [0.14.0] - 2026-10-26

> El reproductor, arriba y más grande

### Añadido

- Al escribir en la barra de búsqueda, si lo que buscas ya está abierto en otra pestaña, aparece primero en las sugerencias con «Ir a la pestaña»: al elegirlo, Mitis te lleva a esa pestaña en vez de abrir la página otra vez. En la ventana privada solo salen sus propias pestañas.
- En Configuración → Rendimiento ya puedes elegir cuánto espacio del disco usa Mitis para guardar imágenes y archivos de las páginas que visitas (lo que hace que vuelvan a abrirse antes): 100, 250 o 500 MB, o que lo decida Mitis según el espacio libre. Viene en 250 MB. Ahí mismo ves cuánto ocupa ahora y puedes vaciarlo con un botón.
- Mitis cuida la memoria de tu equipo: si le queda poca (por ejemplo, con muchas pestañas abiertas en un portátil), descarga antes las pestañas que llevas más tiempo sin ver, una a una, hasta que se recupera; al volver a una, se carga de nuevo. Las fijadas, la que suena y las que tienen algo a medio escribir no se tocan. Viene activado y se puede apagar en Configuración → Rendimiento, «Liberar memoria cuando el equipo va justo».

### Cambiado

- El reproductor se muda al borde derecho: mientras algo suena en cualquier pestaña, asoma en el lado derecho de la ventana una pestaña pequeña y redonda con el icono del sitio que suena (más tenue si está en pausa). Al pulsarla se despliega un reproductor más grande, con la imagen de lo que suena (la portada del disco o la del vídeo), el título y el artista, una barra de progreso que puedes pulsar o arrastrar para ir a otro momento, y los botones de anterior, reproducir o pausar y siguiente. Pulsa el título para ir a la pestaña que suena.
- El botón de pestañas de abajo muestra ahora un icono de pestañas en lugar del número; cuántas tienes abiertas lo ves al pasar el ratón por encima.
- Los controles de abajo (atrás, adelante, la barra de búsqueda…) ya no aparecen solo con pasar el ratón por la pestaña del borde inferior: ahora hay que pulsarla, así no salen sin querer. Y se esconden antes cuando dejas de usarlos (en un segundo, antes dos).

### Corregido

- Con Configuración abierta, al pasar el ratón por encima podían asomar los avisos de los enlaces de la página que había debajo. Ya no.

## [0.13.0] - 2026-10-25

> Una ventana privada de verdad y DNS cifrado

### Añadido

- Nueva sección «Atajos de teclado» en Configuración: todas las combinaciones de teclas de Mitis, agrupadas en Pestañas, Navegar, Buscar y zoom, y Ventana y herramientas. Se ve un grupo cada vez; pasas de uno a otro con sus botones o con las flechas.
- DNS cifrado (Configuración → Privacidad): al abrir un sitio, Mitis pregunta su dirección de forma cifrada a un servidor que eliges (Cloudflare, Quad9, Mullvad o AdGuard), en lugar de hacerlo a la vista de tu proveedor de internet y de la red a la que estás conectado, por ejemplo una wifi pública. Viene en «Automático» con Cloudflare: si el servidor no responde, usa el de tu red como siempre. Con «Siempre» no vuelve nunca al de tu red, y con «Desactivado» se apaga. Los cambios se aplican al volver a abrir Mitis.

### Cambiado

- La ventana privada estrena aspecto: negro mate de arriba abajo (barra de arriba, botones, listas y nueva pestaña), para que sepas a simple vista que estás en ella.
- En la ventana privada, todas las protecciones están siempre activas, aunque las hayas apagado en Configuración: el bloqueo de anuncios y rastreadores, quitar el rastreo de los enlaces, pedir a los sitios que no te rastreen, bloquear las cookies de otros sitios, ocultar tu dirección de red local y usar conexiones seguras.
- Desde la ventana privada ya no se puede entrar en Configuración, en tu perfil ni en tu historial, ni cambiar el fondo o los accesos rápidos de la nueva pestaña. La nueva pestaña privada te recuerda que todo se borra al cerrarla.
- «Imprimir…» sale del menú de opciones para dejarlo más corto. Sigue a mano con Ctrl+P (Cmd+P en Mac) o con clic derecho sobre la página → «Imprimir…».
- El panel del sitio (el candado del campo de dirección) ya no tiene «Enviar por correo». Para compartir una página, usa «Copiar enlace».

### Corregido

- Si dabas permiso a un sitio para usar la cámara o el micrófono en una ventana privada, Mitis lo recordaba también fuera de ella. Ahora ese permiso se olvida al cerrar la ventana privada.
- «Restablecer la configuración» no refrescaba en pantalla el tema, el bloqueo de anuncios, quitar el rastreo de los enlaces, la suspensión de pestañas ni la precarga de páginas hasta volver a abrir Mitis.

## [0.12.0] - 2026-10-25

> Más ligero y más rápido al navegar

### Añadido

- Nueva opción «Precargar páginas» (Configuración → Rendimiento): cuando dejas el ratón un momento sobre un enlace, Mitis empieza a cargar esa página y, al pulsarlo, se abre mucho antes (en nuestras pruebas con una conexión lenta, en menos de la mitad de tiempo). Gasta algo más de datos y el sitio sabe sobre qué enlaces pasas el ratón, por eso viene apagada y nunca se usa en las ventanas privadas.

### Corregido

- Mitis podía cerrarse de golpe en la ventana de imprimir si cambiabas una opción (por ejemplo, la orientación de la hoja) mientras aún preparaba la vista previa de una página grande. Ya no ocurre.

### Cambiado

- Mitis arranca más rápido y gasta menos memoria: Configuración, las listas de abajo (pestañas, marcadores, historial, descargas…), el menú del clic derecho, la captura de pantalla y la ventana de imprimir ya no se preparan al abrir Mitis, sino cuando los abres, y se liberan al cerrarlos. Cada ventana privada también gasta mucho menos.
- En Mac, al deslizar para ir a la página anterior o a la siguiente, la flecha ya no es un círculo: ahora es un relieve largo y redondeado, con los colores de tu tema, que va saliendo del borde de la ventana mientras deslizas. Dentro aparece poco a poco una flecha gruesa y redondeada; cuando cambia de color, suelta y cambias de página.

## [0.11.0] - 2026-10-24

> Imprimir, corrector y gestos para ir atrás

### Añadido

- En Mac puedes ir a la página anterior o a la siguiente deslizando el dedo, como en Safari: con dos dedos en el panel táctil (o uno en el Magic Mouse) aparece una flecha en el borde; cuando se rellena de color, suelta y cambias de página. Si lo tienes configurado con tres dedos en Ajustes del Sistema, también funciona. Mitis respeta lo que hayas elegido allí («Deslizar entre páginas») y no cambia de página si lo que deslizas es algo de la propia página, como una galería de fotos o un mapa.
- En todos los sistemas, los botones laterales del ratón (los de atrás y adelante que traen muchos ratones) ya sirven para ir a la página anterior y a la siguiente.
- Si prefieres que los gestos y los botones del ratón no cambien de página, puedes apagarlos en Configuración → Contenido, «Atrás y adelante con gestos y botones del ratón».
- Corrector ortográfico en español: al escribir en una página (un correo, un formulario, un comentario), las palabras mal escritas se subrayan en rojo y, con clic derecho sobre una, Mitis te propone cómo escribirla bien. Se puede apagar en Configuración → Apariencia e idioma, «Revisar la ortografía».
- Ya puedes imprimir páginas o guardarlas como PDF (Ctrl+P, o Opciones → «Imprimir…», o clic derecho → «Imprimir…»). Se abre una ventana de Mitis con la vista previa de las hojas, donde eliges la impresora o «Guardar como PDF», el número de copias, color o blanco y negro, hoja vertical u horizontal, el tamaño del papel y si imprimir también los fondos de la página.
- En Windows y Mac, Mitis ya puede reproducir los formatos de vídeo y audio más usados en internet (como el MP4). Antes muchos vídeos no se veían y algunos servicios de música o películas no funcionaban; ahora sí.

## [0.10.1] - 2026-10-24

> Mitis, más estable

### Corregido

- Mitis aún podía cerrarse de golpe tras llevar un rato abierto, sobre todo en Mac. Pasaba al volver a una pestaña que se había dormido para ahorrar memoria (o a otra del mismo sitio). La corrección anterior no cubría ese caso; ahora sí.

## [0.10.0] - 2026-10-24

> Novedades a la vista y un Mitis de cristal

### Añadido

- Cada vez que Mitis se actualice, la primera vez que lo abras verás una pestaña como esta, con lo nuevo de la versión. Solo aparece esa vez; ciérrala con «Entendido».

### Cambiado

- El aspecto de cristal (Configuración → Apariencia, «Transparencia con desenfoque», en pruebas) llega a todo Mitis: además de los botones y la barra de arriba, ahora también los avisos, las ventanas que piden permiso o confirmación, el buscador, los accesos rápidos y las noticias de la nueva pestaña, y las tarjetas de Configuración. Los fondos ganan unos toques de color para que el efecto luzca. Sigue siendo opcional y viene apagado.
- La pestañita que queda abajo cuando los botones se esconden tiene ahora forma de relieve: sale del borde con curvas suaves, sin esquinas ni bordes marcados.
- Los botones, el buscador, el reproductor, los avisos, las listas y las tarjetas ya no tienen borde: se ven más limpios. Al escribir una dirección o buscar dentro de una página sigue apareciendo un contorno de color para que sepas dónde estás escribiendo; el buscador de la nueva pestaña va sin él.
- En Configuración, los ajustes de la derecha se desvanecen más suavemente arriba y abajo al desplazarlos, como si salieran del fondo.

### Corregido

- Si empezabas una descarga mientras otra seguía bajando, la anterior desaparecía del panel de descargas y no había forma de saber cuándo terminaba. Ahora el panel muestra todas a la vez, cada una con su avance; las que terminan se quedan en la lista como «Completada», con sus botones para abrir el archivo o la carpeta, y el círculo del botón de descargas muestra el avance de todas juntas.

## [0.9.1] - 2026-10-23

> Mitis, más estable

### Corregido

- Mitis podía cerrarse de golpe después de llevar un rato abierto, sobre todo en Mac, cuando tenías muchas pestañas abiertas. Ya no ocurre.

## [0.9.0] - 2026-10-23

### Añadido

- **Actualizaciones.** Mitis busca versiones nuevas al abrirse y cada 6 horas. Si hay una, aparece un botón animado después del de Opciones; al pulsarlo, «Actualizar ahora» con «Confirmar» y «Cancelar». Al confirmar, Mitis se cierra, se actualiza y vuelve a abrirse con tus pestañas: en Windows, Mitis descarga el instalador de la versión nueva y lo abre en su ventana; en macOS (si Mitis está en una carpeta donde puedes escribir, como Aplicaciones) y en Linux con el AppImage, descargando antes la versión nueva. También en Configuración → Acerca de Mitis («Buscar ahora»).
- **Informes de cierres inesperados.** Si Mitis se cierra de golpe, al volver a abrirlo avisa y guarda un informe (qué estaba pasando y, si fue una caída, dónde falló) que puedes copiar con un clic para enviarlo. También en Configuración → Desarrollo. Todo queda en tu equipo: no se envía nada.

### Cambiado

- La página de nueva pestaña muestra el logo completo de Mitis sobre el buscador.

### Corregido

- Windows: las notificaciones, el Administrador de tareas y el mezclador de volumen muestran «Mitis» en lugar de «Mitis.exe».
- Monitor de rendimiento en Windows: la memoria es ahora la que de verdad ocupan Mitis y sus procesos en RAM (la columna «Memoria» del Administrador de tareas). Antes contaba también la memoria reservada sin usar y salía mucho mayor que en macOS.

## [0.8.0] - 2026-10-23

### Añadido

- **Captura de pantalla**, como en Zen: Ctrl+Mayús+S o «Hacer captura de pantalla» en el panel del sitio. Al pasar el ratón, Mitis resalta la sección de la página que hay debajo y con un clic la eliges; también puedes arrastrar para marcar un área, o elegir la página visible o la página completa. La selección se ajusta con sus tiradores y, llevando el borde al de la ventana, crece hacia abajo (o hacia arriba) más allá de lo que se ve. Se copia al portapapeles o se guarda en la carpeta de descargas (y aparece en la lista de descargas).
- Transparencia con desenfoque (experimental): el velo pasa a ser morado, con tres tonos a elegir en Configuración → Apariencia (lavanda, violeta o profundo).
- Esquinas redondeadas de la ventana en Windows 11 y macOS, como las del sistema (rectas al maximizar o en pantalla completa).

### Cambiado

- La barra de título se oculta antes (1,5 s después de quitar el ratón) y los controles de abajo también (2 s después de dejar de usarlos).
- macOS: el nombre de Mitis va centrado en la barra de título, como en las ventanas del sistema.
- Configuración: la lista de sitios con anuncios permitidos y la de permisos guardados por sitio quedan plegadas en una fila («Sitios permitidos», «Sitios con permisos guardados») que dice cuántos hay y se despliega al pulsarla.
- macOS: la ventana del `.dmg` muestra el logo completo de Mitis y ya no se corta por abajo (se veía sin el logo de StartCode).

### Corregido

- Restablecer la configuración también vuelve a apagar la transparencia con desenfoque en la interfaz al momento.

## [0.7.0] - 2026-10-23

### Añadido

- Versión para macOS en cada compilación: un `.dmg` universal que funciona en los Mac con Apple Silicon y en los Intel. Al abrirlo, una ventana con el estilo del instalador de Windows indica arrastrar Mitis a Aplicaciones; Mitis tiene su icono en el Dock.
- En macOS, los botones de la ventana son los del sistema: los tres círculos de cerrar, minimizar y zoom, a la izquierda.

### Cambiado

- El monitor de rendimiento dice con qué dibuja Mitis (Metal, Direct3D, OpenGL…) aunque el uso de la GPU solo se mida en Linux; antes ponía «No disponible».
- Transparencia con desenfoque (experimental): ahora en toda la interfaz (barra de título, controles de abajo, listas, tooltips, mini reproductor…), con un velo gris neutro y bastante transparente (claro en el tema Claro). Sigue siendo opcional y viene apagada. La opción indica si Mitis se está dibujando con la tarjeta gráfica (y con cuál: Metal, Direct3D, OpenGL…) y, si no, no se puede activar. Corregido: en macOS decía que no había tarjeta gráfica.

### Corregido

- Configuración: la rueda del ratón sobre el índice de secciones ya no desplaza también los ajustes; cada columna se desplaza por su cuenta.
- Al descargar un archivo desde un enlace que se abre en otra pestaña, ya no queda una pestaña vacía: se cierra sola y vuelves a la página en la que estabas.

## [0.6.0] - 2026-10-22

### Corregido

- Las notificaciones de las páginas (WhatsApp Web, Gmail, chats…) no se mostraban. Ahora son notificaciones del sistema: en Windows, en Linux (cualquier escritorio) y en macOS. Al pulsarla, Mitis vuelve a la pestaña del sitio.
- Al cambiar el tamaño de la ventana, el campo de dirección ya no se queda atrás buscando su nuevo ancho.

### Cambiado

- Los controles de abajo se ocultan solos a los pocos segundos de dejar de usarlos, para no tapar lo que las páginas tienen abajo (avisos de cookies, reproductores…). Queda una pestaña pequeña con el título de la página: al pasar el ratón por ella, vuelven.
- La barra de título se oculta sola para dejar más espacio a la página: aparece al llevar el ratón al borde superior de la ventana y se queda unos segundos.
- La ventana se abre la primera vez con el 75 % del tamaño de la pantalla, centrada, y desde entonces recuerda cómo la dejaste: maximizada, o con su tamaño y posición. Si esa posición ya no está en ninguna pantalla, vuelve a lo de serie.
- Nuevo mini reproductor: negro, con botones que son solo el icono (relleno y redondeado); al pasar el ratón, el icono toma el degradado de Mitis y crece un poco. Ya no aparece si estás en la pestaña que está sonando, y las llamadas y reuniones (Meet, Zoom, Teams…) no lo usan: es solo para música, vídeos y plataformas de streaming.
- En la página de nueva pestaña, los controles de abajo (con el campo de búsqueda) ya no se ocultan.
- El instalador sabe si Mitis ya está instalado: entonces ofrece desinstalarlo (tu historial, marcadores y ajustes se conservan) o reinstalarlo/actualizarlo.
- Configuración: el índice de secciones ya no se corta. Ocupa como mucho el 40 % del alto, se desplaza solo para mostrar la sección en la que estás, y tanto el índice como los ajustes se desvanecen suavemente en los bordes al desplazarse.
- Toda la interfaz usa los tonos del fondo de Configuración: la barra de título (sin el rosa), los controles de abajo, los botones, el buscador de la nueva pestaña, los menús y los tooltips.
- El contador de pestañas es más pequeño, más grueso y está mejor centrado; lo que escribes en los buscadores se ve algo más grueso; el nombre de la barra de título y el icono de Configuración son algo más pequeños.

### Añadido

- Icono y logo de Mitis: la gota con sus ondas, en los colores de Mitis. En el ejecutable, la ventana y el instalador; el nombre, en la barra de título, y el logo completo, siempre visible al pie del índice de Configuración (versión clara u oscura según el tema). «Beta» en la barra de título mientras sea una versión de prueba.
- **Aviso de micrófono y cámara en el icono de Mitis** (barra de tareas en Windows y Linux, Dock en macOS): mientras una página usa el micrófono o la cámara, el icono lleva una marca roja que parpadea; si los silencias sin cerrarlos, la marca se queda fija, y al colgar desaparece. En la lista de pestañas, la que los usa lleva el mismo icono.
- **Monitor de rendimiento** (Configuración → Desarrollo, independiente de las herramientas de desarrollo): panel con el uso de CPU y de memoria de Mitis, con gráfica de los últimos 2 minutos, por tipo de proceso y por pestaña, y el de la gráfica donde el sistema lo permite (por ahora, Linux). Se oculta mientras Configuración está abierta. Shift+Esc lo muestra u oculta.
- Configuración → Apariencia: «Ocultar la barra de desplazamiento» de las páginas; se sigue pudiendo desplazar con la rueda, el teclado o el dedo.
- «by StartCode» al final de Configuración.
- **Perfil:** Opciones → Perfil (o tu avatar en la barra de título) abre Configuración → Perfil, donde pones tu nombre y una foto o un color. Tu avatar aparece en la barra de título y en el menú de opciones. Se guarda solo en tu equipo.
- **Panel del sitio**, como en Zen: el candado del campo de dirección abre un panel con lo importante de la página. Muestra si la conexión es segura y, al pulsarla, el certificado: quién lo verificó, para quién es y hasta cuándo vale. También si la protección contra rastreadores está activa en ese sitio, con un interruptor para quitarla solo ahí. Y acciones: añadir a marcadores, copiar el enlace, enviarlo por correo y los permisos del sitio.
- **Transparencia con desenfoque (experimental)**, en Configuración → Apariencia, apagada por defecto: el campo de dirección deja ver la página de detrás, difuminada, como el reproductor de Apple Music en la web. Necesita aceleración gráfica.

## [0.5.0] - 2026-10-22

### Añadido

- Mitis se puede elegir como navegador predeterminado en Windows, macOS y Linux: los enlaces de otras aplicaciones se abren en una pestaña nueva de la ventana que ya está abierta.
- **Suspensión de pestañas.** Las pestañas que no usas dejan de gastar memoria: se congelan a los 5 minutos ocultas y se descargan pasado el tiempo que elijas en Configuración → Rendimiento (15 min, 30 min, 1 h, 2 h o nunca). Al volver a una, se recupera sola. Nunca se suspenden las fijadas, las que suenan, las del mini reproductor, las que tienen un formulario a medio rellenar ni las que pueden avisarte con notificaciones (un chat, por ejemplo).
- La lista de pestañas muestra las suspendidas atenuadas y con una luna; al pasar el ratón dice si está congelada o descargada.
- **Bloqueador de anuncios y rastreadores**, integrado y sin extensiones: usa EasyList, EasyPrivacy, EasyList en español, HaGeZi Pro y las excepciones de uBlock Origin, que se descargan solas y se renuevan cada 4 días. Además quita de los enlaces los parámetros de rastreo (`utm_*`, `fbclid`, `gclid`…). En Configuración → Anuncios y rastreadores: activarlo, actualizar las listas y permitir anuncios en un sitio concreto. En páginas con mucha publicidad ahorra cientos de MB.
- **Temas Claro y Oscuro**, además del Nocturno de siempre, en Configuración → Apariencia e idioma. El cambio es inmediato; las páginas que tienen versión oscura siguen al tema desde el siguiente arranque.
- Panel de uso de memoria (Mayús+Esc u Opciones → Uso de memoria, con las herramientas de desarrollo activadas): memoria total de Mitis, reparto por tipo de proceso y lo que gasta cada pestaña.
- **Instalador para Windows**: un solo `.exe` que funciona sin conexión y sin permisos de administrador, crea accesos en el menú Inicio y el escritorio, aparece en «Aplicaciones instaladas» con su desinstalador (que conserva tus datos) y actualiza encima una versión ya instalada. Aún sin firma digital: Windows SmartScreen avisará al abrirlo.
- Paquete `.dmg` para macOS (sin firmar: Gatekeeper avisará al abrirlo).
- Cada versión publicada incluye el instalador de Windows y el `.dmg` de macOS, generados automáticamente.

### Cambiado

- Mitis hace menos cosas por su cuenta: sin peticiones de red en segundo plano, sin los avisos de rastreo al pulsar enlaces (`<a ping>`) y sin las funciones publicitarias de Chromium (Topics, Protected Audience y similares), que desaparecen de las páginas.
- Las pestañas restauradas al abrir Mitis ya no ocupan memoria hasta que las abres (antes cada una gastaba unos 18 MB).
- El perfil del navegador se crea de otra forma por dentro: Mitis arranca directamente con tus datos y la ventana privada se abre sin avisos. Se conservan cookies, sesiones y permisos.

### Corregido

- Ya se puede iniciar sesión en Google (Gmail, YouTube…): antes Google rechazaba a Mitis por «navegador no seguro».

- Un clic en la lista de pestañas llegaba también a la página de debajo (por ejemplo, abría una noticia de la nueva pestaña).
- Mover una pestaña en la lista por encima de la activa la cargaba o la despertaba sin necesidad.

## [0.4.0] - 2026-10-22

### Añadido

- **Configuración** propia (Opciones → Configuración): página con índice de secciones para el arranque, apariencia e idioma, búsqueda, privacidad, seguridad, permisos de sitios, contenido, descargas, desarrollo y «Acerca de Mitis».
- **Historial** (Ctrl+H u Opciones → Historial): lo visitado, con opción de quitar entradas, y «Reabrir la última pestaña cerrada». Nunca se guarda desde una ventana privada.
- Borrar datos de navegación: historial y descargas por periodo; cookies, caché y permisos de sitios.
- **Marcadores**: guardar la página (Ctrl+D), buscar, abrir y quitar. La estrella se ilumina si la página ya está guardada.
- Sugerencias en la barra de dirección a partir de los marcadores y el historial, elegibles con las flechas.
- **Ventana privada** (Ctrl+Mayús+N u Opciones → Nueva ventana privada): no guarda historial, sesión ni descargas, y lo olvida todo al cerrar la última.
- **Continuar donde lo dejaste**: al abrir, vuelven las pestañas de la última vez (sin cargarse hasta que las eliges). También se puede empezar con una pestaña nueva o con una página concreta.
- Ajustes de navegador: zoom predeterminado, modo oscuro forzado en las páginas, idiomas de las páginas, bloquear cookies de terceros, borrar cookies y caché al cerrar, «No rastrear», ocultar la IP local en WebRTC, conexiones seguras (https siempre que se pueda), bloquear ventanas emergentes, JavaScript, imágenes, reproducción automática y preguntar dónde guardar cada descarga.
- Permisos de sitios: bloquear por tipo sin preguntar (ubicación, cámara, micrófono, notificaciones, portapapeles, pantalla) y ver u olvidar lo decidido para cada sitio.
- Opción «Herramientas de desarrollo» (desactivada de serie): solo con ella aparecen «Inspeccionar» y F12.
- «Acerca de Mitis»: versión, versión de Chromium y si hay Widevine. Restablecer la configuración sin perder los datos.

### Cambiado

- El buscador se elige en Configuración → Búsqueda; desaparece del menú de opciones.

## [0.3.0] - 2026-10-21

### Añadido

- **Buscar en la página** (Ctrl+F), con anterior/siguiente (F3, Mayús+F3) y contador de coincidencias.
- **Zoom** por pestaña (Ctrl + +/−/0), con un indicador que se oculta solo.
- **Pantalla completa** para vídeos y para la ventana (F11), con aviso de cómo salir.
- **Menú contextual** propio (clic derecho) para enlaces, imágenes, vídeo y audio, texto, campos de texto y la página.
- **Descargas**: botón con el progreso mientras descargas, panel de la descarga actual y listado en Opciones → Descargas que se conserva entre sesiones.
- Diálogos propios para **permisos** de los sitios (cámara, micrófono, ubicación, notificaciones), recordando lo que respondes.
- Diálogos propios para los avisos de las páginas (alert, confirm, prompt, salir con cambios sin guardar) y selector de archivos del sistema.
- Aviso de **certificado no válido** antes de entrar en una página, con la opción segura de volver.
- **Herramientas de desarrollo** (F12) en ventana aparte, con tema oscuro.
- **Motor de búsqueda** a elegir: DuckDuckGo (de serie), Google, Bing, Brave Search, Ecosia, Startpage o uno personalizado.
- **Contenido protegido** (Netflix, Spotify, Disney+, Prime Video…): Mitis usa el módulo Widevine que hayan instalado Chrome, Chromium o Firefox. Si falta, lo explica en la propia página.

### Corregido

- Ctrl+Mayús+Tab no cambiaba a la pestaña anterior.
- Una descarga cortada por el servidor aparecía como «cancelada por el usuario».
- Al cerrar la ventana, Mitis seguía funcionando en segundo plano.

## [0.2.0] - 2026-10-21

### Añadido

- Interfaz propia: barra de título con minimizar, maximizar y cerrar, y controles flotantes abajo (atrás, adelante, recargar, dirección, pestañas, marcadores y opciones). La ventana se mueve desde la barra de título y se redimensiona por los bordes.
- Tema **Nocturno** (violeta y rosa), iconos propios, letra Nunito y tooltips con el atajo de cada botón.
- Barra de dirección que distingue direcciones de búsquedas, con el progreso de carga dentro.
- **Pestañas**: abrir, cerrar, cambiar, reordenar arrastrando, fijar, filtrar escribiendo y manejar la lista con el teclado.
- Reabrir pestaña cerrada (Ctrl+Mayús+T), hasta las últimas 20.
- Abrir enlaces en otra pestaña con clic central o Ctrl+clic.
- Indicador de pestaña con sonido y silenciarla desde la lista.
- **Mini reproductor** sobre la barra de dirección: lo que suena, anterior, reproducir/pausa y siguiente.
- **Página de nueva pestaña** propia: buscador, accesos rápidos, noticias de tecnología y fondo del tema o imagen propia.
- Perfil persistente: cookies, sesiones y caché se conservan entre arranques.
- Compatibilidad con WhatsApp Web y otros sitios que rechazaban la identificación de navegador de Qt WebEngine.
- Atajos: Ctrl+T, Ctrl+W, Ctrl+L, Ctrl+Tab, Ctrl+Mayús+Tab, Ctrl+Mayús+A, Ctrl+R/F5, Alt+←/→.

## [0.1.0] - 2026-10-20

### Añadido

- Primer esqueleto del proyecto: una ventana que muestra páginas web con Qt WebEngine. Sin publicar.
