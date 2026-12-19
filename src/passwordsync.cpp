#include "passwordsync.h"

#include "passwords.h"

#include <QCoreApplication>
#include <QDateTime>
#include <QHostAddress>
#include <QJsonArray>
#include <QJsonDocument>
#include <QNetworkProxy>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QQmlEngine>
#include <QSysInfo>

namespace {

constexpr int TimeoutMs = 30000;
// Un bloque del máximo, en base64, y lo que lo acompaña
constexpr qint64 MaxReplySize = 2LL * Vault::MaxBlobSize;
constexpr int Attempts = 5;

QString base64(const QByteArray &bytes) { return QString::fromLatin1(bytes.toBase64()); }
QByteArray bytesOf(const QJsonObject &json, QStringView name)
{
    return QByteArray::fromBase64(json.value(name).toString().toLatin1());
}

void addMaster(QJsonObject *body, const Vault::Kdf &kdf, const QByteArray &root)
{
    body->insert(QStringLiteral("sal"), base64(kdf.salt));
    body->insert(QStringLiteral("bloques"), kdf.blocks);
    body->insert(QStringLiteral("pasadas"), kdf.passes);
    body->insert(QStringLiteral("acceso"), base64(Vault::accessKey(root)));
}

} // namespace

PasswordSync *PasswordSync::instance()
{
    // MITIS_BOVEDA en el entorno sustituye al de la compilación (pruebas)
    static PasswordSync *sync = new PasswordSync(
        Passwords::instance(), qEnvironmentVariable("MITIS_BOVEDA", QStringLiteral(MITIS_BOVEDA)),
        QCoreApplication::instance());
    return sync;
}

PasswordSync *PasswordSync::create(QQmlEngine *, QJSEngine *)
{
    PasswordSync *sync = instance();
    // Es de la app, no del motor QML (en --dev hay uno nuevo en cada recarga)
    QQmlEngine::setObjectOwnership(sync, QQmlEngine::CppOwnership);
    return sync;
}

PasswordSync::PasswordSync(Passwords *passwords, const QString &server, QObject *parent)
    : QObject(parent)
    , m_passwords(passwords)
    , m_server(server)
{
    // Como toda la red de la interfaz: el proxy es solo de las páginas
    m_network.setProxy(QNetworkProxy::NoProxy);
    m_editDelay.setSingleShot(true);
    m_editDelay.setInterval(2000);
    m_periodic.setInterval(5 * 60 * 1000);
    connect(&m_editDelay, &QTimer::timeout, this, &PasswordSync::sync);
    connect(&m_periodic, &QTimer::timeout, this, &PasswordSync::sync);
    connect(m_passwords, &Passwords::locked, this, &PasswordSync::cancelAll);
    connect(m_passwords, &Passwords::edited, this, [this] {
        ++m_edits;
        if (enabled())
            m_editDelay.start();
    });
    connect(m_passwords, &Passwords::unlockFinished, this, [this](bool ok) {
        if (ok && enabled())
            sync();
        else
            emit changed();
    });
    if (m_passwords->unlocked() && enabled())
        QTimer::singleShot(0, this, &PasswordSync::sync);
}

bool PasswordSync::enabled() const { return !m_passwords->m_sync.isEmpty(); }
QByteArray PasswordSync::token() const { return m_passwords->m_sync.value(u"token").toString().toLatin1(); }
qint64 PasswordSync::revision() const { return m_passwords->m_sync.value(u"revision").toInteger(); }

// Solo https; http únicamente a este mismo equipo (pruebas)
bool PasswordSync::acceptableServer(const QUrl &url)
{
    if (!url.isValid() || url.host().isEmpty() || !url.userInfo().isEmpty())
        return false;
    if (url.scheme() == QLatin1String("https"))
        return true;
    return url.scheme() == QLatin1String("http") && QHostAddress(url.host()).isLoopback();
}

QString PasswordSync::errorText(int status, const QString &action)
{
    switch (status) {
    case 0:
        return QStringLiteral("No se pudo conectar con el servidor. Revisa tu conexión e inténtalo otra vez.");
    case 401:
        return action == QLatin1String("recover") ? QStringLiteral("El usuario o el código no son correctos.")
                                                  : QStringLiteral("El usuario o la contraseña no son correctos.");
    case 403:
        return QStringLiteral("La invitación no vale o ya se usó.");
    case 409:
        return action == QLatin1String("activate") ? QStringLiteral("Ese nombre de usuario ya está en uso: elige otro.")
                                                   : QStringLiteral("Otro equipo está cambiando la cuenta. Inténtalo otra vez.");
    case 413:
        return QStringLiteral("Hay demasiadas contraseñas guardadas para sincronizarlas.");
    case 429:
        return QStringLiteral("Demasiados intentos. Espera unos minutos.");
    default:
        return QStringLiteral("El servidor no pudo atender la petición. Inténtalo más tarde.");
    }
}

void PasswordSync::request(const QByteArray &verb, const QString &path, const QJsonObject &body,
                           const QByteArray &token, Reply done)
{
    if (!acceptableServer(m_server)) {
        QTimer::singleShot(0, this, [done] { done(0, {}); });
        return;
    }
    QUrl url = m_server;
    url.setPath(m_server.path() + path);
    QNetworkRequest request(url);
    request.setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("application/json"));
    // Una redirección se llevaría la sesión a otro sitio
    request.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::ManualRedirectPolicy);
    request.setAttribute(QNetworkRequest::CacheLoadControlAttribute, QNetworkRequest::AlwaysNetwork);
    request.setAttribute(QNetworkRequest::CacheSaveControlAttribute, false);
    request.setAttribute(QNetworkRequest::CookieLoadControlAttribute, QNetworkRequest::Manual);
    request.setAttribute(QNetworkRequest::CookieSaveControlAttribute, QNetworkRequest::Manual);
    request.setTransferTimeout(TimeoutMs);
    if (!token.isEmpty())
        request.setRawHeader("Authorization", "Bearer " + token);
    QNetworkReply *reply = m_network.sendCustomRequest(
        request, verb, body.isEmpty() ? QByteArray() : QJsonDocument(body).toJson(QJsonDocument::Compact));
    connect(reply, &QNetworkReply::downloadProgress, reply, [reply](qint64 received) {
        if (received > MaxReplySize)
            reply->abort();
    });
    connect(reply, &QNetworkReply::finished, this, [this, reply, done, epoch = m_epoch] {
        reply->deleteLater();
        if (epoch != m_epoch)
            return;
        int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        QJsonObject json;
        if (status == 200) {
            const QJsonDocument document = QJsonDocument::fromJson(reply->readAll());
            // Cortada o de otro programa (la página de entrada de una wifi pública)
            if (reply->error() != QNetworkReply::NoError || !document.isObject())
                status = 0;
            json = document.object();
        } else if (status >= 200 && status < 400) {
            status = 0;
        }
        done(status, json);
    });
}

bool PasswordSync::begin(const QString &action)
{
    if (m_busy || m_passwords->busy())
        return false;
    // Lo que pide el usuario va antes: la sincronización en marcha se deja y se
    // repite al terminar
    if (m_syncing) {
        ++m_epoch;
        m_syncing = false;
    }
    m_action = action;
    m_busy = true;
    emit busyChanged();
    return true;
}

void PasswordSync::end(const QString &error)
{
    if (!m_busy)
        return;
    const QString action = m_action;
    m_action.clear();
    m_busy = false;
    emit busyChanged();
    emit changed();
    emit finished(action, error);
    if (enabled() && (m_passwords->m_sync.value(u"dirty").toBool() || m_state == QLatin1String("syncing")))
        m_editDelay.start();
}

void PasswordSync::setState(const QString &state, const QString &problem)
{
    if (state == QLatin1String("ok"))
        m_lastSync = QDateTime::currentMSecsSinceEpoch();
    m_state = state;
    m_problem = problem;
    emit changed();
}

void PasswordSync::cancelAll()
{
    ++m_epoch;
    m_editDelay.stop();
    m_periodic.stop();
    m_syncing = false;
    m_devices.clear();
    m_lastSync = 0;
    emit devicesChanged();
    setState(QStringLiteral("off"));
    end(QStringLiteral("Se bloqueó el gestor."));
}

// ── Sincronizar ──────────────────────────────────────────────────

void PasswordSync::sync()
{
    if (!m_passwords->unlocked() || !enabled() || m_syncing || m_busy)
        return;
    m_editDelay.stop();
    m_periodic.start();
    m_syncing = true;
    setState(QStringLiteral("syncing"));
    push(Attempts);
}

// Baja lo que haya y lo une; luego, si hay algo propio que subir, lo sube
void PasswordSync::push(int attempts)
{
    pull([this, attempts](bool ok) {
        if (!ok) {
            m_syncing = false;
            return;
        }
        if (!m_passwords->m_sync.value(u"dirty").toBool()) {
            m_syncing = false;
            setState(QStringLiteral("ok"));
            return;
        }
        const qint64 base = revision();
        const QByteArray blob = Vault::sealCloud(m_passwords->m_key, m_passwords->m_data, m_passwords->m_user, base + 1);
        if (blob.size() > Vault::MaxBlobSize) {
            m_syncing = false;
            setState(QStringLiteral("error"), errorText(413, QString()));
            return;
        }
        request("PUT", QStringLiteral("/v1/boveda"),
                { { QStringLiteral("revision"), base }, { QStringLiteral("bloque"), base64(blob) } }, token(),
                [this, attempts, base, edits = m_edits](int status, const QJsonObject &) {
            if (status == 409 && attempts > 1) {
                push(attempts - 1);
                return;
            }
            m_syncing = false;
            if (status == 200) {
                m_passwords->m_sync[QStringLiteral("revision")] = base + 1;
                m_passwords->m_sync[QStringLiteral("dirty")] = edits != m_edits;
                m_passwords->write();
                setState(QStringLiteral("ok"));
                if (edits != m_edits)
                    m_editDelay.start();
            } else if (status == 401) {
                setState(QStringLiteral("signin"));
            } else if (status == 0) {
                setState(QStringLiteral("offline"));
            } else {
                setState(QStringLiteral("error"), errorText(status, QString()));
            }
        });
    });
}

void PasswordSync::pull(std::function<void(bool)> then)
{
    request("GET", QStringLiteral("/v1/boveda"), {}, token(), [this, then](int status, const QJsonObject &json) {
        bool needsPush = false;
        if (status == 200 && takeVault(json, &needsPush)) {
            then(true);
            return;
        }
        if (status == 401)
            setState(QStringLiteral("signin"));
        else if (status == 0)
            setState(QStringLiteral("offline"));
        else if (status != 200)
            setState(QStringLiteral("error"), errorText(status, QString()));
        then(false);
    });
}

// La respuesta de /v1/boveda: { revision, bloque }
bool PasswordSync::takeVault(const QJsonObject &json, bool *needsPush)
{
    const qint64 theirs = json.value(u"revision").toInteger();
    if (theirs < revision()) {
        setState(QStringLiteral("error"),
                 QStringLiteral("El servidor tiene una copia más antigua que la de este equipo. Tus contraseñas de aquí "
                                "no han cambiado. Si sigue pasando, deja de sincronizar y vuelve a entrar en la cuenta."));
        return false;
    }
    if (theirs == revision())
        return true;
    Vault::Data remote;
    if (!Vault::openCloud(m_passwords->m_key, bytesOf(json, u"bloque"), m_passwords->m_user, theirs, &remote)) {
        setState(QStringLiteral("error"),
                 QStringLiteral("Los datos del servidor están dañados o alguien los cambió. Tus contraseñas de aquí no han cambiado."));
        return false;
    }
    const Vault::Data merged = Vault::merge(m_passwords->m_data, remote);
    *needsPush = Vault::toJson(merged) != Vault::toJson(remote);
    m_passwords->m_data = merged;
    m_passwords->m_sync[QStringLiteral("revision")] = theirs;
    m_passwords->m_sync[QStringLiteral("dirty")] = *needsPush;
    m_passwords->write();
    emit m_passwords->itemsChanged();
    return true;
}

void PasswordSync::startSession(const QByteArray &token, qint64 revision, bool dirty)
{
    m_passwords->m_sync = {
        { QStringLiteral("token"), QString::fromLatin1(token) },
        { QStringLiteral("revision"), revision },
        { QStringLiteral("dirty"), dirty },
    };
    // Sin cifrar: para saber, con el gestor bloqueado, si el código de
    // recuperación hay que usarlo con el servidor
    m_passwords->m_header[QStringLiteral("cloud")] = true;
    m_passwords->write();
    sendDeviceName();
    m_periodic.start();
    setState(QStringLiteral("ok"));
}

// El nombre del equipo también va cifrado: el servidor solo sabe cuántos hay
void PasswordSync::sendDeviceName()
{
    QString name = QSysInfo::machineHostName();
    if (name.isEmpty())
        name = QSysInfo::prettyProductName();
    const QByteArray sealed = Vault::seal(m_passwords->m_key, name.left(60).toUtf8(), Vault::deviceContext(m_passwords->m_user));
    request("PUT", QStringLiteral("/v1/equipo"), { { QStringLiteral("nombre"), base64(sealed) } }, token(),
            [](int, const QJsonObject &) {});
}

// ── Cuenta ───────────────────────────────────────────────────────

void PasswordSync::activate(const QString &user, const QString &password, const QString &invitation)
{
    if (!m_passwords->unlocked() || enabled() || !begin(QStringLiteral("activate")))
        return;
    if (password.size() < Vault::MinSyncPassword) {
        end(QStringLiteral("Para sincronizar, la contraseña del gestor debe tener al menos %1 caracteres. Cámbiala antes.")
                .arg(Vault::MinSyncPassword));
        return;
    }
    m_passwords->derive(password, m_passwords->kdf(), [this, user, password, invitation](QByteArray root) {
        if (!m_busy)
            return;
        if (!m_passwords->isCurrentRoot(root)) {
            end(QStringLiteral("La contraseña del gestor no es correcta."));
            return;
        }
        // Sal nueva y los parámetros actuales, aunque la cuenta sea antigua
        const Vault::Kdf kdf = Vault::Kdf::fresh();
        m_passwords->derive(password, kdf, [this, user, invitation, kdf](QByteArray root) {
            if (!m_busy)
                return;
            if (root.isEmpty()) {
                end(errorText(-1, QString()));
                return;
            }
            const QByteArray blob = Vault::sealCloud(m_passwords->m_key, m_passwords->m_data, user, 1);
            if (blob.size() > Vault::MaxBlobSize) {
                end(errorText(413, QString()));
                return;
            }
            QJsonObject body{
                { QStringLiteral("usuario"), Vault::normalizedUser(user) },
                { QStringLiteral("invitacion"), invitation.trimmed() },
                { QStringLiteral("clave"),
                  base64(Vault::seal(Vault::wrapKey(root), m_passwords->m_key, Vault::keyContext(user))) },
                { QStringLiteral("bloque"), base64(blob) },
            };
            addMaster(&body, kdf, root);
            request("POST", QStringLiteral("/v1/registrar"), body, {},
                    [this, user, kdf, root, edits = m_edits](int status, const QJsonObject &json) mutable {
                if (status == 200) {
                    const QByteArray key = m_passwords->m_key;
                    m_passwords->setMaster(user, kdf, root, key);
                    startSession(json.value(u"ficha").toString().toLatin1(), 1, edits != m_edits);
                    emit m_passwords->stateChanged();
                }
                Vault::wipe(root);
                end(status == 200 ? QString() : errorText(status, QStringLiteral("activate")));
            });
        });
    });
}

void PasswordSync::signIn(const QString &user, const QString &password)
{
    // Con un gestor bloqueado no se puede unir lo de aquí
    if ((m_passwords->exists() && !m_passwords->unlocked()) || !begin(QStringLiteral("signIn")))
        return;
    request("POST", QStringLiteral("/v1/parametros"), { { QStringLiteral("usuario"), Vault::normalizedUser(user) } }, {},
            [this, user, password](int status, const QJsonObject &json) {
        const Vault::Kdf kdf{ bytesOf(json, u"sal"), json.value(u"bloques").toInt(), json.value(u"pasadas").toInt() };
        if (status != 200 || !kdf.valid()) {
            end(errorText(status == 200 ? -1 : status, QStringLiteral("signIn")));
            return;
        }
        m_passwords->derive(password, kdf, [this, user, kdf](QByteArray root) {
            if (!m_busy)
                return;
            if (root.isEmpty()) {
                end(errorText(-1, QString()));
                return;
            }
            request("POST", QStringLiteral("/v1/entrar"),
                    { { QStringLiteral("usuario"), Vault::normalizedUser(user) },
                      { QStringLiteral("acceso"), base64(Vault::accessKey(root)) } }, {},
                    [this, user, kdf, root](int status, const QJsonObject &json) mutable {
                if (status != 200) {
                    Vault::wipe(root);
                    end(errorText(status, QStringLiteral("signIn")));
                    return;
                }
                const qint64 theirs = json.value(u"revision").toInteger();
                QByteArray key;
                Vault::Data remote;
                if (!Vault::open(Vault::wrapKey(root), bytesOf(json, u"clave"), Vault::keyContext(user), &key)
                    || key.size() != Vault::KeySize
                    || !Vault::openCloud(key, bytesOf(json, u"bloque"), user, theirs, &remote)) {
                    Vault::wipe(root);
                    end(QStringLiteral("Los datos del servidor están dañados o alguien los cambió. En este equipo no ha cambiado nada."));
                    return;
                }
                const Vault::Data merged = Vault::merge(m_passwords->m_data, remote);
                m_passwords->m_data = merged;
                m_passwords->setMaster(user, kdf, root, key);
                const QByteArray recovery = bytesOf(json, u"recuperacion");
                if (!recovery.isEmpty())
                    m_passwords->m_header[QStringLiteral("recovery")] = base64(recovery);
                startSession(json.value(u"ficha").toString().toLatin1(), theirs,
                             Vault::toJson(merged) != Vault::toJson(remote));
                Vault::wipe(root);
                Vault::wipe(key);
                emit m_passwords->stateChanged();
                emit m_passwords->itemsChanged();
                end();
            });
        });
    });
}

void PasswordSync::changeMaster(const QString &current, const QString &password)
{
    if (!m_passwords->unlocked() || !enabled() || !begin(QStringLiteral("changeMaster")))
        return;
    if (password.size() < Vault::MinSyncPassword) {
        end(QStringLiteral("Al sincronizar, la contraseña del gestor debe tener al menos %1 caracteres.").arg(Vault::MinSyncPassword));
        return;
    }
    m_passwords->derive(current, m_passwords->kdf(), [this, password](QByteArray root) {
        if (!m_busy)
            return;
        if (!m_passwords->isCurrentRoot(root)) {
            end(QStringLiteral("La contraseña actual no es correcta."));
            return;
        }
        applyMaster(m_passwords->m_user, password, Vault::accessKey(root), token(), Attempts);
    });
}

// Baja lo último, lo vuelve a cifrar todo con claves nuevas y lo cambia en el
// servidor de una vez: las demás sesiones se cierran
void PasswordSync::applyMaster(const QString &user, const QString &password, const QByteArray &proof,
                               const QByteArray &token, int attempts)
{
    pull([this, user, password, proof, token, attempts](bool ok) {
        if (!ok) {
            end(m_state == QLatin1String("error") ? m_problem
                : errorText(m_state == QLatin1String("signin") ? 401 : 0, m_action));
            return;
        }
        const Vault::Kdf kdf = Vault::Kdf::fresh();
        m_passwords->derive(password, kdf, [this, user, password, proof, token, attempts, kdf](QByteArray root) {
            if (!m_busy)
                return;
            if (root.isEmpty()) {
                end(errorText(-1, QString()));
                return;
            }
            const qint64 base = revision();
            const QByteArray key = Vault::randomBytes(Vault::KeySize);
            QJsonObject body{
                { QStringLiteral("prueba"), base64(proof) },
                { QStringLiteral("revision"), base },
                { QStringLiteral("clave"), base64(Vault::seal(Vault::wrapKey(root), key, Vault::keyContext(user))) },
                { QStringLiteral("bloque"), base64(Vault::sealCloud(key, m_passwords->m_data, user, base + 1)) },
            };
            addMaster(&body, kdf, root);
            request("POST", QStringLiteral("/v1/cambiar"), body, token,
                    [=, edits = m_edits](int status, const QJsonObject &json) {
                if (status == 409 && attempts > 1) {
                    applyMaster(user, password, proof, token, attempts - 1);
                    return;
                }
                if (status == 200) {
                    m_passwords->setMaster(user, kdf, root, key);
                    startSession(json.value(u"ficha").toString().toLatin1(), base + 1, edits != m_edits);
                    emit m_passwords->stateChanged();
                    emit m_passwords->itemsChanged();
                }
                end(status == 200 ? QString() : errorText(status, m_action));
            });
        });
    });
}

void PasswordSync::createRecovery(const QString &password)
{
    if (!m_passwords->unlocked() || !begin(QStringLiteral("createRecovery")))
        return;
    m_passwords->derive(password, m_passwords->kdf(), [this](QByteArray root) {
        if (!m_busy)
            return;
        if (!m_passwords->isCurrentRoot(root)) {
            end(QStringLiteral("La contraseña del gestor no es correcta."));
            return;
        }
        const QString code = Vault::newRecoveryCode();
        const QByteArray bytes = Vault::parseRecoveryCode(code);
        const QByteArray sealed = Vault::seal(Vault::recoveryWrapKey(bytes), m_passwords->m_key,
                                              Vault::recoveryContext(m_passwords->m_user));
        const auto save = [this, code, sealed] {
            m_passwords->m_header[QStringLiteral("recovery")] = base64(sealed);
            const bool ok = m_passwords->write();
            emit m_passwords->stateChanged();
            if (ok)
                emit recoveryCode(code);
            end(ok ? QString() : QStringLiteral("No se pudo guardar el código."));
        };
        if (!enabled()) {
            save();
            return;
        }
        request("PUT", QStringLiteral("/v1/recuperacion"),
                { { QStringLiteral("prueba"), base64(Vault::accessKey(root)) },
                  { QStringLiteral("acceso"), base64(Vault::recoveryAccessKey(bytes)) },
                  { QStringLiteral("clave"), base64(sealed) } }, token(),
                [this, save](int status, const QJsonObject &) {
            if (status == 200)
                save();
            else
                end(errorText(status, m_action));
        });
    });
}

void PasswordSync::recover(const QString &user, const QString &code, const QString &password)
{
    if (m_passwords->unlocked() || !begin(QStringLiteral("recover")))
        return;
    const bool exists = m_passwords->exists();
    const bool cloud = !exists || m_passwords->m_header.contains(QStringLiteral("cloud"));
    const QString account = exists ? m_passwords->m_user : user.trimmed();
    const QByteArray bytes = Vault::parseRecoveryCode(code);
    const int minimum = cloud ? Vault::MinSyncPassword : 8;
    if (bytes.isEmpty() || password.size() < minimum) {
        end(bytes.isEmpty() ? QStringLiteral("El código no es correcto.")
                            : QStringLiteral("La contraseña nueva debe tener al menos %1 caracteres.").arg(minimum));
        return;
    }
    // Lo de este equipo, para no perder lo que no se llegó a subir
    QByteArray localKey;
    Vault::Data local;
    QJsonObject sync;
    const bool opened = exists
        && Vault::open(Vault::recoveryWrapKey(bytes),
                       QByteArray::fromBase64(m_passwords->m_header.value(QStringLiteral("recovery")).toByteArray()),
                       Vault::recoveryContext(account), &localKey)
        && m_passwords->readEntries(localKey, &local, &sync);
    if (!cloud) {
        if (!opened) {
            end(QStringLiteral("El código no es correcto."));
            return;
        }
        const Vault::Kdf kdf = Vault::Kdf::fresh();
        m_passwords->derive(password, kdf, [this, account, kdf, local](QByteArray root) {
            if (!m_busy || root.isEmpty()) {
                end(errorText(-1, QString()));
                return;
            }
            m_passwords->m_data = local;
            m_passwords->setMaster(account, kdf, root, Vault::randomBytes(Vault::KeySize));
            const bool ok = m_passwords->write();
            emit m_passwords->stateChanged();
            emit m_passwords->itemsChanged();
            end(ok ? QString() : QStringLiteral("No se pudo guardar el gestor."));
        });
        return;
    }
    request("POST", QStringLiteral("/v1/recuperar"),
            { { QStringLiteral("usuario"), Vault::normalizedUser(account) },
              { QStringLiteral("acceso"), base64(Vault::recoveryAccessKey(bytes)) } }, {},
            [this, account, bytes, password, local](int status, const QJsonObject &json) {
        if (status != 200) {
            end(errorText(status, m_action));
            return;
        }
        const qint64 theirs = json.value(u"revision").toInteger();
        QByteArray key;
        Vault::Data remote;
        if (!Vault::open(Vault::recoveryWrapKey(bytes), bytesOf(json, u"recuperacion"), Vault::recoveryContext(account), &key)
            || key.size() != Vault::KeySize
            || !Vault::openCloud(key, bytesOf(json, u"bloque"), account, theirs, &remote)) {
            end(QStringLiteral("Los datos del servidor están dañados o alguien los cambió."));
            return;
        }
        // Cifra con claves nuevas antes de dar nada por abierto
        const Vault::Data merged = Vault::merge(local, remote);
        const Vault::Kdf kdf = Vault::Kdf::fresh();
        const QByteArray token = json.value(u"ficha").toString().toLatin1();
        m_passwords->derive(password, kdf, [=](QByteArray root) {
            if (!m_busy)
                return;
            if (root.isEmpty()) {
                end(errorText(-1, QString()));
                return;
            }
            const QByteArray fresh = Vault::randomBytes(Vault::KeySize);
            QJsonObject body{
                { QStringLiteral("prueba"), base64(Vault::recoveryAccessKey(bytes)) },
                { QStringLiteral("revision"), theirs },
                { QStringLiteral("clave"), base64(Vault::seal(Vault::wrapKey(root), fresh, Vault::keyContext(account))) },
                { QStringLiteral("bloque"), base64(Vault::sealCloud(fresh, merged, account, theirs + 1)) },
            };
            addMaster(&body, kdf, root);
            request("POST", QStringLiteral("/v1/cambiar"), body, token, [=](int status, const QJsonObject &json) {
                if (status == 200) {
                    m_passwords->m_data = merged;
                    m_passwords->setMaster(account, kdf, root, fresh);
                    startSession(json.value(u"ficha").toString().toLatin1(), theirs + 1, false);
                    emit m_passwords->stateChanged();
                    emit m_passwords->itemsChanged();
                }
                end(status == 200 ? QString() : errorText(status, m_action));
            });
        });
    });
}

void PasswordSync::disconnectDevice()
{
    if (!m_passwords->unlocked() || !enabled() || m_busy)
        return;
    const QByteArray old = token();
    // Lo que estuviera en marcha ya no cuenta
    ++m_epoch;
    m_syncing = false;
    m_editDelay.stop();
    m_periodic.stop();
    request("DELETE", QStringLiteral("/v1/sesion"), {}, old, [](int, const QJsonObject &) {});
    m_passwords->m_sync = {};
    m_passwords->m_header.remove(QStringLiteral("cloud"));
    m_passwords->write();
    m_devices.clear();
    emit devicesChanged();
    setState(QStringLiteral("off"));
}

void PasswordSync::deleteAccount(const QString &password)
{
    if (!m_passwords->unlocked() || !enabled() || !begin(QStringLiteral("deleteAccount")))
        return;
    m_passwords->derive(password, m_passwords->kdf(), [this](QByteArray root) {
        if (!m_busy)
            return;
        if (!m_passwords->isCurrentRoot(root)) {
            end(QStringLiteral("La contraseña del gestor no es correcta."));
            return;
        }
        request("POST", QStringLiteral("/v1/borrar"), { { QStringLiteral("prueba"), base64(Vault::accessKey(root)) } }, token(),
                [this](int status, const QJsonObject &) {
            if (status == 200) {
                m_periodic.stop();
                m_passwords->m_sync = {};
                m_passwords->m_header.remove(QStringLiteral("cloud"));
                m_passwords->write();
                m_devices.clear();
                emit devicesChanged();
                setState(QStringLiteral("off"));
            }
            end(status == 200 ? QString() : errorText(status, m_action));
        });
    });
}

void PasswordSync::refreshDevices()
{
    if (!m_passwords->unlocked() || !enabled())
        return;
    request("GET", QStringLiteral("/v1/sesiones"), {}, token(), [this](int status, const QJsonObject &json) {
        if (status != 200)
            return;
        m_devices.clear();
        const QJsonArray sessions = json.value(u"sesiones").toArray();
        for (const QJsonValue &value : sessions) {
            QByteArray name;
            Vault::open(m_passwords->m_key, bytesOf(value.toObject(), u"nombre"), Vault::deviceContext(m_passwords->m_user), &name);
            m_devices << QVariantMap{
                { QStringLiteral("id"), value[u"id"].toString() },
                { QStringLiteral("name"), name.isEmpty() ? QStringLiteral("Equipo sin nombre") : QString::fromUtf8(name) },
                { QStringLiteral("used"), value[u"usada"].toInteger() },
                { QStringLiteral("current"), value[u"actual"].toBool() },
            };
        }
        emit devicesChanged();
    });
}

void PasswordSync::revokeDevice(const QString &id)
{
    if (!m_passwords->unlocked() || !enabled())
        return;
    request("DELETE", QStringLiteral("/v1/sesiones/") + QString::fromLatin1(QUrl::toPercentEncoding(id)), {}, token(),
            [this](int, const QJsonObject &) { refreshDevices(); });
}
