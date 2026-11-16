#pragma once

#include <QObject>
#include <QStringList>
#include <QtQml/qqmlregistration.h>

class QLocalServer;
class QQmlEngine;
class QJSEngine;

// Enlaces que el sistema pide abrir en Mitis (navegador predeterminado):
// los argumentos al arrancar (`Mitis https://…`), los que manda otro Mitis
// lanzado después y, en macOS, los que llegan como evento FileOpen.
//
// Un solo Mitis por perfil: el que arranca con Mitis ya abierto le pasa sus
// enlaces por un QLocalServer y termina (dos procesos no pueden usar el
// mismo perfil del motor). El nombre del canal sale de la carpeta de datos:
// perfiles distintos (otra carpeta XDG) son Mitis independientes.
//
// En QML es el singleton `Links` del módulo Mitis.Core; hay uno para toda
// la app (también entre recargas de --dev).
class Links : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON

public:
    static Links *instance();
    static Links *create(QQmlEngine *, QJSEngine *);

    // Argumentos de la línea de órdenes → direcciones (las rutas de archivo,
    // relativas a la carpeta actual, pasan a file://)
    static QStringList fromArguments(const QStringList &arguments);

    // true si ya hay un Mitis abierto con este perfil: le pasa `urls` (o, sin
    // ninguna, solo que se muestre) y este proceso debe terminar
    bool forwardToRunning(const QStringList &urls);
    // Empieza a escuchar a los Mitis que se lancen después
    void listen();
    // Deja de escuchar (al reiniciar Mitis: el nuevo ya puede hacerlo)
    void stopListening();

    void add(const QStringList &urls);

    // Los enlaces pendientes (y los quita): los abre la ventana principal
    Q_INVOKABLE QStringList takePending();

signals:
    // Hay enlaces pendientes, o se pidió mostrar Mitis (pending puede estar vacío)
    void received();

protected:
    bool eventFilter(QObject *watched, QEvent *event) override;

public:
    // Wayland: el permiso para ponerse delante (XDG_ACTIVATION_TOKEN) que el
    // escritorio dio al Mitis recién lanzado. main.cpp lo guarda antes de
    // crear la aplicación y forwardToRunning se lo pasa al que ya está abierto
    static void keepActivationToken();

    // Canal del Mitis de la carpeta de datos `dataDir` (= un perfil)
    static QString serverNameFor(const QString &dataDir);
    // Hay un Mitis abierto en ese canal. Sin mandarle nada: no se entera
    static bool isRunning(const QString &serverName);
    // El de este proceso (perfil elegido en main.cpp)
    static QString serverName();

private:
    explicit Links(QObject *parent = nullptr);

    QStringList m_pending;
    QLocalServer *m_server = nullptr;
    // Canal aparte (nombre + «-activar») solo para el permiso de activación:
    // un Mitis anterior a esto no lo tiene y no recibe nada raro por el otro
    QLocalServer *m_tokenServer = nullptr;
};
