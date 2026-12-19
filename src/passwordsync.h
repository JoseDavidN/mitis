#pragma once

#include "vault.h"

#include <QJsonObject>
#include <QNetworkAccessManager>
#include <QObject>
#include <QTimer>
#include <QUrl>
#include <QVariantList>
#include <QtQml/qqmlregistration.h>
#include <functional>

class QQmlEngine;
class QJSEngine;
class Passwords;

// Sincroniza el gestor de contraseñas (Passwords) entre los equipos de una
// misma cuenta, a través del servicio de servidor/. Todo sale cifrado de aquí:
// el servidor recibe la clave de acceso (no sirve para abrir nada), la clave de
// la bóveda envuelta y un solo bloque cifrado. Ver docs/contrasenas.md.
//
// Sincroniza al desbloquear, a los 2 s del último cambio y cada 5 min. La
// subida dice de qué revisión parte; si otro equipo se adelantó, baja, une
// (Vault::merge) y lo intenta de nuevo. Sin conexión, todo sigue en local.
//
// No se fía del servidor: no acepta parámetros de Argon2id fuera de los
// límites, revisiones anteriores a la conocida ni bloques de otra cuenta o
// revisión (van en lo que se autentica).
//
// En QML es el singleton `PasswordSync` de Mitis.Core.
class PasswordSync : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON

    // Esta cuenta se sincroniza (se sabe con el gestor abierto)
    Q_PROPERTY(bool enabled READ enabled NOTIFY changed)
    // "off", "syncing", "ok", "offline" (se reintenta), "signin" (la cuenta
    // cambió de contraseña en otro equipo o se cerró esta sesión) o "error"
    Q_PROPERTY(QString state READ state NOTIFY changed)
    // Explicación de "error"
    Q_PROPERTY(QString problem READ problem NOTIFY changed)
    // Última vez que quedó al día (ms; 0 si ninguna desde que se abrió)
    Q_PROPERTY(qint64 lastSync READ lastSync NOTIFY changed)
    // Activar, entrar, cambiar la maestra…: en curso
    Q_PROPERTY(bool busy READ busy NOTIFY busyChanged)
    // Equipos con la sesión abierta: [{ id, name, used, current }]
    Q_PROPERTY(QVariantList devices READ devices NOTIFY devicesChanged)
    Q_PROPERTY(int minPassword READ minPassword CONSTANT)

public:
    static PasswordSync *instance();
    static PasswordSync *create(QQmlEngine *, QJSEngine *);

    bool enabled() const;
    QString state() const { return m_state; }
    QString problem() const { return m_problem; }
    qint64 lastSync() const { return m_lastSync; }
    bool busy() const { return m_busy; }
    QVariantList devices() const { return m_devices; }
    int minPassword() const { return Vault::MinSyncPassword; }

    // Todas terminan con finished(acción, error); `error` vacío si fue bien.
    // Sube el gestor abierto a una cuenta nueva
    Q_INVOKABLE void activate(const QString &user, const QString &password, const QString &invitation);
    // Entra en una cuenta que ya existe. Con el gestor abierto, une lo
    // guardado aquí; sin gestor, lo crea
    Q_INVOKABLE void signIn(const QString &user, const QString &password);
    Q_INVOKABLE void changeMaster(const QString &current, const QString &password);
    // Código para entrar sin la maestra: llega con recoveryCode(), una sola
    // vez. También sin sincronizar
    Q_INVOKABLE void createRecovery(const QString &password);
    // Maestra nueva con el código. En un equipo sin gestor, baja la cuenta
    Q_INVOKABLE void recover(const QString &user, const QString &code, const QString &password);
    // Deja de sincronizar aquí; lo guardado se queda
    Q_INVOKABLE void disconnectDevice();
    // Borra la cuenta y los datos del servidor; lo guardado aquí se queda
    Q_INVOKABLE void deleteAccount(const QString &password);

    Q_INVOKABLE void sync();
    Q_INVOKABLE void refreshDevices();
    Q_INVOKABLE void revokeDevice(const QString &id);

signals:
    void changed();
    void busyChanged();
    void devicesChanged();
    void finished(const QString &action, const QString &error);
    void recoveryCode(const QString &code);

private:
    friend class SyncTest;
    using Reply = std::function<void(int status, const QJsonObject &json)>;

    PasswordSync(Passwords *passwords, const QString &server, QObject *parent = nullptr);
    static bool acceptableServer(const QUrl &url);
    static QString errorText(int status, const QString &action);

    // status 0: sin conexión (o respuesta que no se entiende). Si entre medias
    // se bloquea el gestor, no se llama a `done`
    void request(const QByteArray &verb, const QString &path, const QJsonObject &body,
                 const QByteArray &token, Reply done);
    bool begin(const QString &action);
    void end(const QString &error = QString());
    void setState(const QString &state, const QString &problem = QString());
    void cancelAll();

    QByteArray token() const;
    qint64 revision() const;
    void pull(std::function<void(bool)> then);
    void push(int attempts);
    bool takeVault(const QJsonObject &json, bool *needsPush);
    void startSession(const QByteArray &token, qint64 revision, bool dirty);
    void sendDeviceName();
    void applyMaster(const QString &user, const QString &password, const QByteArray &proof,
                     const QByteArray &token, int attempts);

    Passwords *const m_passwords;
    const QUrl m_server;
    QNetworkAccessManager m_network;
    QTimer m_editDelay;
    QTimer m_periodic;
    QString m_state = QStringLiteral("off");
    QString m_problem;
    QString m_action;
    QVariantList m_devices;
    qint64 m_lastSync = 0;
    // Cambia al bloquear: las respuestas anteriores no se atienden
    int m_epoch = 0;
    // Cuántos cambios ha hecho el usuario: si cambia durante una subida,
    // queda otra pendiente
    int m_edits = 0;
    bool m_busy = false;
    bool m_syncing = false;
};
