#pragma once

#include "vault.h"

#include <QByteArray>
#include <QJsonObject>
#include <QObject>
#include <QString>
#include <QUrl>
#include <QVariantList>
#include <QVariantMap>
#include <QtQml/qqmlregistration.h>
#include <functional>

class QQmlEngine;
class QJSEngine;
class QThread;
class PasswordSync;

// Gestor de contraseñas: una cuenta (usuario y contraseña maestra) protege las
// credenciales guardadas, cifradas en un solo archivo (contrasenas.mitis, en
// la carpeta de datos). La contraseña maestra no se guarda: de ella sale
// (Argon2id, en un hilo: tarda un momento y usa 64 MB que se sueltan al
// terminar) la que abre la clave de la bóveda, y esta cifra todo, sitios y
// usuarios incluidos (src/vault.*).
//
// Formato 1 (hasta la 0.28): la maestra cifraba las contraseñas directamente;
// se convierte al desbloquearlo. Sincronizar es cosa de PasswordSync.
//
// Bloqueado (al abrir Mitis, o al pulsar «Bloquear») no hay nada descifrado en
// memoria; desbloqueado, las credenciales están en memoria hasta bloquearlo o
// cerrar Mitis. Cada cambio vuelve a escribir el archivo entero (son pocas).
//
// En QML es el singleton `Passwords` del módulo Mitis.Core; hay uno para toda
// la app (también entre recargas de --dev).
class Passwords : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON

    // Hay una cuenta creada (aunque esté bloqueada)
    Q_PROPERTY(bool exists READ exists NOTIFY stateChanged)
    Q_PROPERTY(bool unlocked READ unlocked NOTIFY stateChanged)
    // Calculando la clave (crear, desbloquear, cambiar la maestra, exportar)
    Q_PROPERTY(bool busy READ busy NOTIFY busyChanged)
    // Nombre de usuario de la cuenta (no es secreto: se ve al desbloquear)
    Q_PROPERTY(QString user READ user NOTIFY stateChanged)
    // Las guardadas, sin la contraseña, por sitio: [{ id, title, url, host, username, updated }]
    Q_PROPERTY(QVariantList items READ items NOTIFY itemsChanged)
    // Hay un código de recuperación para abrir la bóveda sin la maestra
    Q_PROPERTY(bool hasRecovery READ hasRecovery NOTIFY stateChanged)

public:
    static Passwords *instance();
    static Passwords *create(QQmlEngine *, QJSEngine *);
    ~Passwords() override;

    bool exists() const { return !m_header.isEmpty(); }
    bool unlocked() const { return !m_key.isEmpty(); }
    bool busy() const { return m_thread != nullptr; }
    QString user() const { return m_user; }
    QVariantList items() const;
    bool hasRecovery() const { return m_header.contains(QStringLiteral("recovery")); }

    // Crea la cuenta (sustituye a la que hubiera); termina con unlockFinished
    Q_INVOKABLE void createAccount(const QString &user, const QString &password);
    // Termina con unlockFinished(ok)
    Q_INVOKABLE void unlock(const QString &password);
    Q_INVOKABLE void lock();
    // Termina con changeFinished(ok); false si `current` no es la maestra. El
    // código de recuperación anterior deja de servir. Con la cuenta
    // sincronizada, el cambio lo hace PasswordSync
    Q_INVOKABLE void changeMaster(const QString &current, const QString &password);
    // Borra la cuenta y todo lo guardado (contraseña maestra olvidada)
    Q_INVOKABLE void reset();

    // Una entera, con contraseña y notas: { id, title, url, host, username, password, notes }
    Q_INVOKABLE QVariantMap entry(const QString &id) const;
    // Guarda una nueva (id vacío) o cambia la de `id`. Si es nueva y ya hay
    // una del mismo sitio y usuario, se actualiza esa. Devuelve su id
    Q_INVOKABLE QString save(const QString &id, const QString &url, const QString &username,
                             const QString &password, const QString &notes = QString());
    Q_INVOKABLE void remove(const QString &id);
    // Las de una página para autocompletar: las del mismo host primero y luego
    // las de su sitio (`site`, BrowserProfile.siteOf). [{ id, username, title }]
    Q_INVOKABLE QVariantList matches(const QUrl &url, const QString &site) const;
    // Qué pasa si se guarda esta: "new", "update" (otra contraseña) o "same"
    Q_INVOKABLE QString stateFor(const QUrl &url, const QString &username, const QString &password) const;

    // Contraseña segura al azar (generador del sistema), de 8 a 16 caracteres,
    // con minúsculas, mayúsculas, números y símbolos
    Q_INVOKABLE static QString generate(int length);
    // Copia al portapapeles; si es una contraseña, se borra a los 30 s (si
    // sigue siendo lo copiado)
    Q_INVOKABLE void copy(const QString &text, bool secret);

    // Importa un CSV de Chrome, Edge, Firefox, Bitwarden, 1Password… (lee las
    // columnas por su nombre). Devuelve cuántas se añadieron o cambiaron; -1
    // si no se pudo leer o no es una lista de contraseñas
    Q_INVOKABLE int importCsv(const QUrl &file);
    // Exporta en el CSV de Chrome (name,url,username,password,note), el que
    // aceptan todos. Pide otra vez la maestra; termina con exportFinished
    Q_INVOKABLE void exportCsv(const QUrl &file, const QString &password);

signals:
    void stateChanged();
    void busyChanged();
    void itemsChanged();
    void unlockFinished(bool ok);
    void changeFinished(bool ok);
    // `error` vacío si se exportó
    void exportFinished(const QString &error);
    // Para PasswordSync: se bloqueó o se borró; el usuario cambió algo guardado
    void locked();
    void edited();

private:
    friend class PasswordSync;
    friend class PasswordsTest;
    friend class SyncTest;
    using Entry = Vault::Entry;

    // `path`: el archivo de la bóveda (otro en las pruebas)
    explicit Passwords(const QString &path, QObject *parent = nullptr);
    void readHeader();
    // Abre el archivo con la raíz de la maestra (formatos 1 y 2)
    bool unlockWithRoot(const QByteArray &root);
    bool readEntries(const QByteArray &vaultKey, Vault::Data *data, QJsonObject *sync) const;
    void upgrade();
    bool write();
    // Tras cambiar algo guardado: lo escribe y avisa
    void saveEdit();
    // Calcula la raíz en un hilo y llama a `done` en este (con la raíz o vacía)
    void derive(const QString &password, const Vault::Kdf &kdf, std::function<void(QByteArray)> done);
    Vault::Kdf kdf() const;
    // ¿Es la raíz de la maestra actual?
    bool isCurrentRoot(const QByteArray &root) const;
    // Pone la maestra de `root` (con `kdf`) y una clave de bóveda; el código de
    // recuperación anterior se pierde
    void setMaster(const QString &user, const Vault::Kdf &kdf, const QByteArray &root, const QByteArray &vaultKey);
    static bool isSharedSuffix(const QString &host);
    int indexOf(const QString &id) const;
    int indexOf(const QString &host, const QString &username) const;
    static QString hostOf(const QUrl &url);
    static QString normalizedUrl(const QString &url);

    QString m_path;
    QString m_user;
    // Cabecera del archivo (cuenta, sal); vacía si no hay cuenta
    QVariantMap m_header;
    // Clave de la bóveda; vacía si está bloqueado
    QByteArray m_key;
    Vault::Data m_data;
    // Estado de la sincronización (servidor, sesión, revisión): va cifrado en
    // el archivo, pero no se sube. Vacío si no se sincroniza
    QJsonObject m_sync;
    QThread *m_thread = nullptr;
    QString m_copied;
};
