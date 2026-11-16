#include "links.h"

#include <QCoreApplication>
#include <QCryptographicHash>
#include <QDir>
#include <QFileOpenEvent>
#include <QLocalServer>
#include <QLocalSocket>
#include <QQmlEngine>
#include <QStandardPaths>
#include <QUrl>

namespace {
// Tiempo máximo para hablar con el Mitis abierto
constexpr int TimeoutMs = 2000;
// Permiso de activación de Wayland con el que se lanzó este proceso
QByteArray g_activationToken;
const QString TokenSuffix = QStringLiteral("-activar");
}

void Links::keepActivationToken()
{
    g_activationToken = qgetenv("XDG_ACTIVATION_TOKEN");
}

Links::Links(QObject *parent)
    : QObject(parent)
{
    // macOS no pasa los enlaces como argumentos: llegan como FileOpen
    if (QCoreApplication::instance())
        QCoreApplication::instance()->installEventFilter(this);
}

Links *Links::instance()
{
    static Links *links = new Links(QCoreApplication::instance());
    return links;
}

Links *Links::create(QQmlEngine *, QJSEngine *)
{
    Links *links = instance();
    // Es de la app, no del motor QML (en --dev hay uno nuevo en cada recarga)
    QQmlEngine::setObjectOwnership(links, QQmlEngine::CppOwnership);
    return links;
}

QString Links::serverNameFor(const QString &dataDir)
{
    // Uno por usuario y carpeta de datos (= perfil de Mitis)
    return QStringLiteral("mitis-")
        + QString::fromLatin1(QCryptographicHash::hash(dataDir.toUtf8(), QCryptographicHash::Sha1).toHex().left(16));
}

QString Links::serverName()
{
    return serverNameFor(QStandardPaths::writableLocation(QStandardPaths::AppDataLocation));
}

bool Links::isRunning(const QString &serverName)
{
    QLocalSocket socket;
    socket.connectToServer(serverName);
    if (!socket.waitForConnected(TimeoutMs))
        return false;
    // Se cierra sin escribir nada: el otro no hace nada (ver listen)
    socket.abort();
    return true;
}

QStringList Links::fromArguments(const QStringList &arguments)
{
    QStringList urls;
    // El primero es el propio ejecutable; las opciones empiezan por «-»
    for (qsizetype i = 1; i < arguments.size(); ++i) {
        const QString &argument = arguments.at(i);
        // --perfil <id> (main.cpp, Profiles): su valor no es un enlace
        if (argument == QLatin1String("--perfil")) {
            ++i;
            continue;
        }
        if (argument.isEmpty() || argument.startsWith(QLatin1Char('-')))
            continue;
        const QUrl url = QUrl::fromUserInput(argument, QDir::currentPath(), QUrl::AssumeLocalFile);
        if (url.isValid())
            urls.append(url.toString(QUrl::FullyEncoded));
    }
    return urls;
}

bool Links::forwardToRunning(const QStringList &urls)
{
    QLocalSocket socket;
    socket.connectToServer(serverName());
    if (!socket.waitForConnected(TimeoutMs))
        return false;
    // Wayland: antes, el permiso para ponerse delante (solo vale una vez y lo
    // gasta el que ya está abierto, en su requestActivate())
    if (!g_activationToken.isEmpty()) {
        QLocalSocket tokenSocket;
        tokenSocket.connectToServer(serverName() + TokenSuffix);
        if (tokenSocket.waitForConnected(TimeoutMs)) {
            tokenSocket.write(g_activationToken);
            tokenSocket.waitForBytesWritten(TimeoutMs);
            tokenSocket.disconnectFromServer();
            if (tokenSocket.state() != QLocalSocket::UnconnectedState)
                tokenSocket.waitForDisconnected(TimeoutMs);
        }
    }
    // Una dirección por línea; nada = solo mostrar la ventana
    socket.write(urls.join(QLatin1Char('\n')).toUtf8() + '\n');
    socket.waitForBytesWritten(TimeoutMs);
    socket.disconnectFromServer();
    if (socket.state() != QLocalSocket::UnconnectedState)
        socket.waitForDisconnected(TimeoutMs);
    return true;
}

void Links::stopListening()
{
    if (!m_server)
        return;
    m_server->close();
    delete m_server;
    m_server = nullptr;
    delete m_tokenServer;
    m_tokenServer = nullptr;
}

void Links::listen()
{
    if (m_server)
        return;
    m_server = new QLocalServer(this);
    // Solo el propio usuario puede mandarle enlaces
    m_server->setSocketOptions(QLocalServer::UserAccessOption);
    // Un canal que quedó de un Mitis que se cerró mal (Linux, macOS)
    QLocalServer::removeServer(serverName());
    if (!m_server->listen(serverName())) {
        qWarning("[Mitis] No se pudo escuchar los enlaces de otros Mitis: %s", qPrintable(m_server->errorString()));
        return;
    }
    connect(m_server, &QLocalServer::newConnection, this, [this] {
        while (QLocalSocket *socket = m_server->nextPendingConnection()) {
            connect(socket, &QLocalSocket::disconnected, socket, &QObject::deleteLater);
            // Se lee todo al desconectarse el otro Mitis (el mensaje es corto)
            connect(socket, &QLocalSocket::readChannelFinished, this, [this, socket] {
                const QByteArray message = socket->readAll();
                // Sin nada: solo comprobaba si este perfil está abierto (isRunning)
                if (message.isEmpty())
                    return;
                QStringList urls;
                for (const QByteArray &line : message.split('\n')) {
                    if (!line.trimmed().isEmpty())
                        urls.append(QString::fromUtf8(line.trimmed()));
                }
                add(urls);
            });
        }
    });

    // El permiso de activación de Wayland del Mitis que manda los enlaces:
    // llega antes que ellos y Qt lo gasta en el siguiente requestActivate()
    m_tokenServer = new QLocalServer(this);
    m_tokenServer->setSocketOptions(QLocalServer::UserAccessOption);
    QLocalServer::removeServer(serverName() + TokenSuffix);
    if (!m_tokenServer->listen(serverName() + TokenSuffix))
        return;
    connect(m_tokenServer, &QLocalServer::newConnection, this, [this] {
        while (QLocalSocket *socket = m_tokenServer->nextPendingConnection()) {
            connect(socket, &QLocalSocket::disconnected, socket, &QObject::deleteLater);
            const auto take = [socket] {
                const QByteArray token = socket->readAll().trimmed();
                if (!token.isEmpty() && token.size() < 512)
                    qputenv("XDG_ACTIVATION_TOKEN", token);
            };
            connect(socket, &QLocalSocket::readyRead, this, take);
            // Ya llegó entero antes de atender la conexión
            if (socket->bytesAvailable() > 0)
                take();
        }
    });
}

void Links::add(const QStringList &urls)
{
    m_pending += urls;
    emit received();
}

QStringList Links::takePending()
{
    QStringList urls;
    urls.swap(m_pending);
    return urls;
}

bool Links::eventFilter(QObject *watched, QEvent *event)
{
    if (event->type() == QEvent::FileOpen) {
        const QUrl url = static_cast<QFileOpenEvent *>(event)->url();
        if (url.isValid()) {
            add({ url.toString(QUrl::FullyEncoded) });
            return true;
        }
    }
    return QObject::eventFilter(watched, event);
}
