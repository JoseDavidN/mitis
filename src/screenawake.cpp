#include "screenawake.h"

#include <QCoreApplication>
#include <QQmlEngine>
#include <QtDebug>

#if defined(Q_OS_WIN)
#include <windows.h>
#elif defined(Q_OS_MACOS)
#include <IOKit/pwr_mgt/IOPMLib.h>
#elif defined(Q_OS_LINUX)
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#if defined(MITIS_WAYLAND_IDLE)
#include <QGuiApplication>
#include <QWindow>
#include <qpa/qplatformnativeinterface.h>
#include <cstring>
#include <wayland-client.h>
#include "idle-inhibit-unstable-v1-client-protocol.h"
#endif

namespace {
const QString Service = QStringLiteral("org.freedesktop.ScreenSaver");
const QString Path = QStringLiteral("/org/freedesktop/ScreenSaver");
const QString Interface = QStringLiteral("org.freedesktop.ScreenSaver");
}
#endif

ScreenAwake *ScreenAwake::instance()
{
    static ScreenAwake *awake = new ScreenAwake(QCoreApplication::instance());
    return awake;
}

ScreenAwake *ScreenAwake::create(QQmlEngine *, QJSEngine *)
{
    // Uno para toda la app (también entre recargas de --dev)
    ScreenAwake *awake = instance();
    QQmlEngine::setObjectOwnership(awake, QQmlEngine::CppOwnership);
    return awake;
}

ScreenAwake::ScreenAwake(QObject *parent)
    : QObject(parent)
{
}

ScreenAwake::~ScreenAwake()
{
    // Los inhibidores de Wayland no se sueltan aquí: al destruirse esto la
    // conexión de Qt con el compositor ya no existe, y se van con ella
    setSystem(false);
}

#if defined(MITIS_WAYLAND_IDLE)
namespace {
void registryGlobal(void *data, wl_registry *registry, uint32_t name, const char *interface, uint32_t)
{
    if (std::strcmp(interface, zwp_idle_inhibit_manager_v1_interface.name) == 0) {
        *static_cast<void **>(data) = wl_registry_bind(registry, name, &zwp_idle_inhibit_manager_v1_interface, 1);
    }
}
void registryGlobalRemove(void *, wl_registry *, uint32_t) {}
const wl_registry_listener RegistryListener = { registryGlobal, registryGlobalRemove };
}

// Busca el protocolo en la conexión Wayland de Qt, la primera vez que hace
// falta. Con una cola de eventos propia: la respuesta se espera aquí sin
// atender los eventos de Qt a destiempo
bool ScreenAwake::waylandAvailable()
{
    if (m_idleChecked)
        return m_idleManager != nullptr;
    m_idleChecked = true;
    auto *wayland = qGuiApp->nativeInterface<QNativeInterface::QWaylandApplication>();
    wl_display *display = wayland ? wayland->display() : nullptr;
    if (!display)
        return false;
    wl_event_queue *queue = wl_display_create_queue(display);
    auto *wrapper = static_cast<wl_display *>(wl_proxy_create_wrapper(display));
    wl_proxy_set_queue(reinterpret_cast<wl_proxy *>(wrapper), queue);
    wl_registry *registry = wl_display_get_registry(wrapper);
    wl_proxy_wrapper_destroy(wrapper);
    wl_registry_add_listener(registry, &RegistryListener, &m_idleManager);
    wl_display_roundtrip_queue(display, queue);
    wl_registry_destroy(registry);
    // El gestor no recibe eventos: puede quedarse en la cola de siempre
    if (m_idleManager)
        wl_proxy_set_queue(static_cast<wl_proxy *>(m_idleManager), nullptr);
    wl_event_queue_destroy(queue);
    if (!m_idleManager)
        qInfo("Pantalla encendida: el compositor no trae idle-inhibit; se pide por D-Bus");
    return m_idleManager != nullptr;
}

// Un inhibidor por ventana que lo pide ahora; los de las demás se quitan
void ScreenAwake::syncWayland()
{
    if (!m_idleManager)
        return;
    for (auto it = m_inhibitors.begin(); it != m_inhibitors.end();) {
        if (m_owners.contains(it.key())) {
            ++it;
        } else {
            zwp_idle_inhibitor_v1_destroy(static_cast<zwp_idle_inhibitor_v1 *>(it.value()));
            it = m_inhibitors.erase(it);
        }
    }
    for (const QPointer<QObject> &owner : std::as_const(m_owners)) {
        auto *window = qobject_cast<QWindow *>(owner.data());
        if (!window || m_inhibitors.contains(window))
            continue;
        auto *surface = static_cast<wl_surface *>(
            qGuiApp->platformNativeInterface()->nativeResourceForWindow(QByteArrayLiteral("surface"), window));
        if (!surface)
            continue;
        m_inhibitors.insert(window, zwp_idle_inhibit_manager_v1_create_inhibitor(
                                        static_cast<zwp_idle_inhibit_manager_v1 *>(m_idleManager), surface));
    }
}
#else
bool ScreenAwake::waylandAvailable() { return false; }
void ScreenAwake::syncWayland() {}
#endif

void ScreenAwake::hold(QObject *owner, bool on)
{
    if (!owner)
        return;
    const qsizetype at = m_owners.indexOf(owner);
    if (on && at < 0) {
        m_owners.append(owner);
        // Una ventana cerrada deja de pedirlo
        connect(owner, &QObject::destroyed, this, [this] { update(); });
    } else if (!on && at >= 0) {
        m_owners.removeAt(at);
    }
    update();
}

void ScreenAwake::update()
{
    m_owners.removeAll(nullptr);
    const bool wanted = !m_owners.isEmpty();
    // Wayland: va por ventana, así que se repasa aunque el total no cambie
    const bool wayland = waylandAvailable();
    if (wayland)
        syncWayland();
    if (wanted == m_active)
        return;
    m_active = wanted;
    if (!wayland)
        setSystem(wanted);
    emit activeChanged();
}

void ScreenAwake::setSystem(bool on)
{
#if defined(Q_OS_WIN)
    // Se queda hasta la próxima llamada desde este mismo hilo
    SetThreadExecutionState(on ? ES_CONTINUOUS | ES_DISPLAY_REQUIRED | ES_SYSTEM_REQUIRED : ES_CONTINUOUS);
#elif defined(Q_OS_MACOS)
    if (on && m_cookie == 0) {
        IOPMAssertionID id = 0;
        if (IOPMAssertionCreateWithName(kIOPMAssertionTypePreventUserIdleDisplaySleep, kIOPMAssertionLevelOn,
                                        CFSTR("Mitis: reproduciendo un video"), &id) == kIOReturnSuccess)
            m_cookie = id;
    } else if (!on && m_cookie != 0) {
        IOPMAssertionRelease(m_cookie);
        m_cookie = 0;
    }
#elif defined(Q_OS_LINUX)
    QDBusConnection bus = QDBusConnection::sessionBus();
    if (!bus.isConnected())
        return;
    if (on) {
        if (m_cookie != 0 || m_waiting)
            return;
        m_waiting = true;
        QDBusMessage call = QDBusMessage::createMethodCall(Service, Path, Interface, QStringLiteral("Inhibit"));
        call << QStringLiteral("Mitis") << QStringLiteral("Reproduciendo un vídeo");
        auto *watcher = new QDBusPendingCallWatcher(bus.asyncCall(call), this);
        connect(watcher, &QDBusPendingCallWatcher::finished, this, [this](QDBusPendingCallWatcher *w) {
            w->deleteLater();
            m_waiting = false;
            const QDBusPendingReply<quint32> reply = *w;
            if (reply.isError()) {
                // Sin servicio (escritorio sin salvapantallas): nada que impedir
                qInfo("Pantalla encendida: el escritorio no lo admite (%s)", qPrintable(reply.error().name()));
                return;
            }
            m_cookie = reply.value();
            // Ya no hacía falta cuando llegó la respuesta
            if (!m_active)
                setSystem(false);
        });
    } else if (m_cookie != 0) {
        QDBusMessage call = QDBusMessage::createMethodCall(Service, Path, Interface, QStringLiteral("UnInhibit"));
        call << m_cookie;
        bus.asyncCall(call);
        m_cookie = 0;
    }
#else
    Q_UNUSED(on);
#endif
}
