#include "passwords.h"

#include <QClipboard>
#include <QCoreApplication>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QGuiApplication>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkCookie>
#include <QNetworkCookieJar>
#include <QQmlEngine>
#include <QRandomGenerator>
#include <QSaveFile>
#include <QStandardPaths>
#include <QThread>
#include <QTimer>
#include <QUuid>
#include <algorithm>

namespace {

constexpr int FormatVersion = 2;
constexpr int KeySize = Vault::KeySize;
using Vault::wipe;
// Lo que se copia como contraseña se borra del portapapeles a los 30 s
constexpr int ClipboardClearMs = 30000;

// Formato 1: nonce, código y datos por separado, cifrados con la raíz
bool openVersion1(const QByteArray &root, const QJsonObject &json, QByteArray *plain)
{
    const auto field = [&json](QStringView name) { return QByteArray::fromBase64(json.value(name).toString().toLatin1()); };
    const QByteArray nonce = field(u"nonce");
    const QByteArray mac = field(u"mac");
    if (nonce.size() != 24 || mac.size() != 16)
        return false;
    return Vault::open(root, nonce + mac + field(u"data"), "mitis-contrasenas-1" + json.value(u"user").toString().toUtf8(), plain);
}

// Quien diga si un dominio es un sufijo público («com.co», «github.io») según
// la lista que trae Qt, que solo se puede consultar a través de las cookies
class SuffixJar : public QNetworkCookieJar
{
public:
    bool isSuffix(const QString &host) const
    {
        QNetworkCookie cookie("a", "b");
        cookie.setDomain(u'.' + host);
        return !validateCookie(cookie, QUrl(QStringLiteral("https://x.") + host));
    }
};

// Separa un CSV (RFC 4180: comillas, comas y saltos de línea dentro de un campo)
QList<QStringList> parseCsv(const QString &text)
{
    QList<QStringList> rows;
    QStringList row;
    QString field;
    bool quoted = false;
    bool any = false;
    for (qsizetype i = 0; i < text.size(); ++i) {
        const QChar c = text.at(i);
        if (quoted) {
            if (c == u'"') {
                if (i + 1 < text.size() && text.at(i + 1) == u'"') {
                    field += u'"';
                    ++i;
                } else {
                    quoted = false;
                }
            } else {
                field += c;
            }
            continue;
        }
        if (c == u'"') {
            quoted = true;
            any = true;
        } else if (c == u',') {
            row << field;
            field.clear();
            any = true;
        } else if (c == u'\n' || c == u'\r') {
            if (c == u'\r' && i + 1 < text.size() && text.at(i + 1) == u'\n')
                ++i;
            if (any || !field.isEmpty()) {
                row << field;
                rows << row;
            }
            row.clear();
            field.clear();
            any = false;
        } else {
            field += c;
            any = true;
        }
    }
    if (any || !field.isEmpty()) {
        row << field;
        rows << row;
    }
    return rows;
}

QString csvField(const QString &value)
{
    if (!value.contains(u',') && !value.contains(u'"') && !value.contains(u'\n') && !value.contains(u'\r'))
        return value;
    QString quoted = value;
    quoted.replace(u'"', QStringLiteral("\"\""));
    return u'"' + quoted + u'"';
}

// Columna de `header` con alguno de esos nombres (sin mayúsculas), o -1
int column(const QStringList &header, std::initializer_list<const char *> names)
{
    for (const char *name : names) {
        const int index = header.indexOf(QLatin1String(name));
        if (index >= 0)
            return index;
    }
    return -1;
}

} // namespace

Passwords *Passwords::instance()
{
    static Passwords *passwords = [] {
        const QString dir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
        QDir().mkpath(dir);
        return new Passwords(dir + QStringLiteral("/contrasenas.mitis"), QCoreApplication::instance());
    }();
    return passwords;
}

Passwords *Passwords::create(QQmlEngine *, QJSEngine *)
{
    Passwords *passwords = instance();
    // Es de la app, no del motor QML (en --dev hay uno nuevo en cada recarga)
    QQmlEngine::setObjectOwnership(passwords, QQmlEngine::CppOwnership);
    return passwords;
}

Passwords::Passwords(const QString &path, QObject *parent)
    : QObject(parent)
    , m_path(path)
{
    readHeader();
}

Passwords::~Passwords()
{
    if (m_thread) {
        m_thread->wait();
        delete m_thread;
    }
    wipe(m_key);
    m_data.wipe();
}

// Solo la cabecera (usuario, sal): lo cifrado se lee al desbloquear
void Passwords::readHeader()
{
    m_header.clear();
    m_user.clear();
    QFile file(m_path);
    if (!file.open(QIODevice::ReadOnly))
        return;
    const QJsonObject json = QJsonDocument::fromJson(file.readAll()).object();
    const int version = json.value(u"version").toInt();
    if (version < 1 || version > FormatVersion || json.value(u"data").toString().isEmpty())
        return;
    m_header = json.toVariantMap();
    m_user = json.value(u"user").toString();
}

QVariantList Passwords::items() const
{
    QList<const Entry *> sorted;
    for (const Entry &entry : m_data.entries)
        sorted << &entry;
    std::sort(sorted.begin(), sorted.end(), [](const Entry *a, const Entry *b) {
        const int order = QString::localeAwareCompare(a->title.toLower(), b->title.toLower());
        return order != 0 ? order < 0 : a->username < b->username;
    });
    QVariantList list;
    for (const Entry *entry : sorted) {
        list << QVariantMap{
            { QStringLiteral("id"), entry->id },
            { QStringLiteral("title"), entry->title },
            { QStringLiteral("url"), entry->url },
            { QStringLiteral("host"), entry->host },
            { QStringLiteral("username"), entry->username },
            { QStringLiteral("updated"), entry->updated },
        };
    }
    return list;
}

Vault::Kdf Passwords::kdf() const
{
    return { QByteArray::fromBase64(m_header.value(QStringLiteral("salt")).toByteArray()),
             m_header.value(QStringLiteral("blocks")).toInt(), m_header.value(QStringLiteral("passes")).toInt() };
}

void Passwords::derive(const QString &password, const Vault::Kdf &kdf, std::function<void(QByteArray)> done)
{
    if (m_thread)
        return;
    auto *result = new QByteArray;
    m_thread = QThread::create([pass = password.toUtf8(), kdf, result]() mutable {
        *result = Vault::deriveRoot(pass, kdf);
        wipe(pass);
    });
    connect(m_thread, &QThread::finished, this, [this, result, done] {
        m_thread->deleteLater();
        m_thread = nullptr;
        QByteArray root = std::move(*result);
        delete result;
        emit busyChanged();
        done(root);
        wipe(root);
    });
    m_thread->start();
    emit busyChanged();
}

bool Passwords::isCurrentRoot(const QByteArray &root) const
{
    QByteArray key;
    const bool ok = unlocked()
        && Vault::open(Vault::wrapKey(root), QByteArray::fromBase64(m_header.value(QStringLiteral("key")).toByteArray()),
                       Vault::keyContext(m_user), &key)
        && Vault::sameKey(key, m_key);
    wipe(key);
    return ok;
}

void Passwords::setMaster(const QString &user, const Vault::Kdf &kdf, const QByteArray &root, const QByteArray &vaultKey)
{
    m_user = user.trimmed();
    m_header = {
        { QStringLiteral("version"), FormatVersion },
        { QStringLiteral("user"), m_user },
        { QStringLiteral("salt"), QString::fromLatin1(kdf.salt.toBase64()) },
        { QStringLiteral("blocks"), kdf.blocks },
        { QStringLiteral("passes"), kdf.passes },
        { QStringLiteral("key"),
          QString::fromLatin1(Vault::seal(Vault::wrapKey(root), vaultKey, Vault::keyContext(m_user)).toBase64()) },
    };
    m_key = vaultKey;
}

void Passwords::createAccount(const QString &user, const QString &password)
{
    if (m_thread || password.isEmpty())
        return;
    const Vault::Kdf kdf = Vault::Kdf::fresh();
    derive(password, kdf, [this, user, kdf](QByteArray root) {
        if (root.isEmpty()) {
            emit unlockFinished(false);
            return;
        }
        emit locked();
        m_data.wipe();
        m_sync = {};
        setMaster(user, kdf, root, Vault::randomBytes(KeySize));
        const bool ok = write();
        emit stateChanged();
        emit itemsChanged();
        emit unlockFinished(ok);
    });
}

void Passwords::unlock(const QString &password)
{
    if (m_thread || !exists())
        return;
    derive(password, kdf(), [this](QByteArray root) {
        const bool ok = !root.isEmpty() && unlockWithRoot(root);
        if (ok) {
            emit stateChanged();
            emit itemsChanged();
        }
        emit unlockFinished(ok);
    });
}

void Passwords::lock()
{
    if (!unlocked())
        return;
    emit locked();
    wipe(m_key);
    m_data.wipe();
    m_sync = {};
    emit stateChanged();
    emit itemsChanged();
}

void Passwords::changeMaster(const QString &current, const QString &password)
{
    if (m_thread || !unlocked() || password.isEmpty() || !m_sync.isEmpty())
        return;
    derive(current, kdf(), [this, password](QByteArray root) {
        if (!isCurrentRoot(root)) {
            emit changeFinished(false);
            return;
        }
        // Sal y clave de bóveda nuevas: lo anterior deja de servir aunque
        // alguien tuviera una copia del archivo y de la clave
        const Vault::Kdf fresh = Vault::Kdf::fresh();
        derive(password, fresh, [this, fresh](QByteArray root) {
            if (root.isEmpty() || !unlocked()) {
                emit changeFinished(false);
                return;
            }
            setMaster(m_user, fresh, root, Vault::randomBytes(KeySize));
            const bool ok = write();
            emit stateChanged();
            emit changeFinished(ok);
        });
    });
}

void Passwords::reset()
{
    if (m_thread)
        return;
    emit locked();
    QFile::remove(m_path);
    QFile::remove(m_path + QStringLiteral(".v1"));
    wipe(m_key);
    m_data.wipe();
    m_sync = {};
    m_header.clear();
    m_user.clear();
    emit stateChanged();
    emit itemsChanged();
}

bool Passwords::unlockWithRoot(const QByteArray &root)
{
    if (m_header.value(QStringLiteral("version")).toInt() == 1) {
        QByteArray plain;
        if (!openVersion1(root, QJsonObject::fromVariantMap(m_header), &plain))
            return false;
        m_data = Vault::fromJson(QJsonDocument::fromJson(plain).object());
        wipe(plain);
        const Vault::Kdf current = kdf();
        setMaster(m_user, current, root, Vault::randomBytes(KeySize));
        upgrade();
        return true;
    }
    QByteArray key;
    Vault::Data data;
    QJsonObject sync;
    if (!Vault::open(Vault::wrapKey(root), QByteArray::fromBase64(m_header.value(QStringLiteral("key")).toByteArray()),
                     Vault::keyContext(m_user), &key)
        || !readEntries(key, &data, &sync))
        return false;
    m_key = key;
    m_data = data;
    m_sync = sync;
    return true;
}

bool Passwords::readEntries(const QByteArray &vaultKey, Vault::Data *data, QJsonObject *sync) const
{
    QFile file(m_path);
    if (!file.open(QIODevice::ReadOnly))
        return false;
    const QJsonObject json = QJsonDocument::fromJson(file.readAll()).object();
    QByteArray plain;
    if (!Vault::open(vaultKey, QByteArray::fromBase64(json.value(u"data").toString().toLatin1()),
                     Vault::localContext(m_user), &plain))
        return false;
    const QJsonObject content = QJsonDocument::fromJson(plain).object();
    wipe(plain);
    *data = Vault::fromJson(content);
    *sync = content.value(u"sync").toObject();
    return true;
}

// Del formato 1 al 2: copia del archivo, escribir, volver a leer lo escrito y
// solo entonces borrar la copia. Si algo falla, queda el de antes, que se
// abre con la misma maestra
void Passwords::upgrade()
{
    const QString backup = m_path + QStringLiteral(".v1");
    QFile::remove(backup);
    if (!QFile::copy(m_path, backup))
        return;
    Vault::Data written;
    QJsonObject sync;
    if (write() && readEntries(m_key, &written, &sync) && Vault::toJson(written) == Vault::toJson(m_data)) {
        QFile::remove(backup);
        return;
    }
    QFile::remove(m_path);
    QFile::rename(backup, m_path);
}

bool Passwords::write()
{
    if (!unlocked())
        return false;
    QJsonObject content = Vault::toJson(m_data);
    if (!m_sync.isEmpty())
        content.insert(QStringLiteral("sync"), m_sync);
    QByteArray plain = QJsonDocument(content).toJson(QJsonDocument::Compact);
    QJsonObject json = QJsonObject::fromVariantMap(m_header);
    json[QStringLiteral("data")] =
        QString::fromLatin1(Vault::seal(m_key, plain, Vault::localContext(m_user)).toBase64());
    wipe(plain);

    QSaveFile file(m_path);
    if (!file.open(QIODevice::WriteOnly))
        return false;
    // Solo el usuario puede leerlo (en Windows no cambia nada)
    file.setPermissions(QFileDevice::ReadOwner | QFileDevice::WriteOwner);
    file.write(QJsonDocument(json).toJson(QJsonDocument::Indented));
    if (!file.commit())
        return false;
    m_header = json.toVariantMap();
    return true;
}

void Passwords::saveEdit()
{
    if (!m_sync.isEmpty())
        m_sync[QStringLiteral("dirty")] = true;
    write();
    emit itemsChanged();
    emit edited();
}

int Passwords::indexOf(const QString &id) const
{
    return m_data.indexOf(id);
}

int Passwords::indexOf(const QString &host, const QString &username) const
{
    for (int i = 0; i < m_data.entries.size(); ++i) {
        if (m_data.entries.at(i).host == host && m_data.entries.at(i).username == username)
            return i;
    }
    return -1;
}

// Host sin «www.», el que se compara al autocompletar
QString Passwords::hostOf(const QUrl &url)
{
    QString host = url.host().toLower();
    if (host.startsWith(QLatin1String("www.")))
        host = host.mid(4);
    return host;
}

// Dirección escrita a mano («github.com») → https://github.com
QString Passwords::normalizedUrl(const QString &url)
{
    const QString trimmed = url.trimmed();
    if (trimmed.isEmpty() || trimmed.contains(QLatin1String("://")))
        return trimmed;
    return QStringLiteral("https://") + trimmed;
}

QVariantMap Passwords::entry(const QString &id) const
{
    const int index = indexOf(id);
    if (index < 0)
        return {};
    const Entry &entry = m_data.entries.at(index);
    return {
        { QStringLiteral("id"), entry.id },
        { QStringLiteral("title"), entry.title },
        { QStringLiteral("url"), entry.url },
        { QStringLiteral("host"), entry.host },
        { QStringLiteral("username"), entry.username },
        { QStringLiteral("password"), entry.password },
        { QStringLiteral("notes"), entry.notes },
    };
}

QString Passwords::save(const QString &id, const QString &url, const QString &username,
                        const QString &password, const QString &notes)
{
    if (!unlocked())
        return {};
    const QString address = normalizedUrl(url);
    const QUrl parsed(address);
    const QString host = hostOf(parsed);
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    int index = id.isEmpty() ? indexOf(host, username) : indexOf(id);
    if (index < 0) {
        Entry entry;
        entry.id = QUuid::createUuid().toString(QUuid::WithoutBraces);
        entry.created = now;
        m_data.entries << entry;
        index = int(m_data.entries.size()) - 1;
    }
    Entry &entry = m_data.entries[index];
    // Se guarda el origen (sin ruta ni parámetros: pueden llevar datos de la sesión)
    entry.url = parsed.isValid() && !host.isEmpty()
        ? parsed.adjusted(QUrl::RemovePath | QUrl::RemoveQuery | QUrl::RemoveFragment | QUrl::RemoveUserInfo).toString()
        : address;
    entry.host = host.isEmpty() ? address : host;
    entry.title = entry.host;
    entry.username = username;
    entry.password = password;
    entry.notes = notes;
    entry.updated = Vault::nextTime(entry.updated);
    const QString saved = entry.id;
    saveEdit();
    return saved;
}

void Passwords::remove(const QString &id)
{
    const int index = indexOf(id);
    if (index < 0)
        return;
    Entry &entry = m_data.entries[index];
    m_data.deleted.insert(id, Vault::nextTime(entry.updated));
    wipe(entry.password);
    m_data.entries.removeAt(index);
    saveEdit();
}

QVariantList Passwords::matches(const QUrl &url, const QString &site) const
{
    const QString host = hostOf(url);
    if (host.isEmpty())
        return {};
    QString siteHost = site.toLower();
    if (siteHost.startsWith(QLatin1String("www.")))
        siteHost = siteHost.mid(4);
    // Alojamientos compartidos (github.io, vercel.app…): cada subdominio es de
    // alguien distinto y no debe ver lo de los demás
    if (isSharedSuffix(siteHost))
        siteHost.clear();
    const bool insecure = url.scheme() != QLatin1String("https");
    QList<const Entry *> exact, related;
    for (const Entry &entry : m_data.entries) {
        // Lo guardado en https no se ofrece en http: cualquiera en la red
        // puede hacerse pasar por el sitio sin cifrar
        if (insecure && entry.url.startsWith(QLatin1String("https:")))
            continue;
        if (entry.host == host)
            exact << &entry;
        else if (!siteHost.isEmpty() && (entry.host == siteHost || entry.host.endsWith(u'.' + siteHost)))
            related << &entry;
    }
    const auto newest = [](const Entry *a, const Entry *b) { return a->updated > b->updated; };
    std::sort(exact.begin(), exact.end(), newest);
    std::sort(related.begin(), related.end(), newest);
    QVariantList list;
    for (const Entry *entry : exact + related) {
        list << QVariantMap{
            { QStringLiteral("id"), entry->id },
            { QStringLiteral("username"), entry->username },
            { QStringLiteral("title"), entry->title },
        };
    }
    return list;
}

bool Passwords::isSharedSuffix(const QString &host)
{
    static const SuffixJar jar;
    return !host.isEmpty() && jar.isSuffix(host);
}

QString Passwords::stateFor(const QUrl &url, const QString &username, const QString &password) const
{
    const int index = indexOf(hostOf(url), username);
    if (index < 0)
        return QStringLiteral("new");
    return m_data.entries.at(index).password == password ? QStringLiteral("same") : QStringLiteral("update");
}

QString Passwords::generate(int length)
{
    length = std::clamp(length, 8, 16);
    // Sin los que se confunden al leerlos (0/O, 1/l/I) y con símbolos que
    // aceptan casi todos los sitios
    static const QString groups[] = {
        QStringLiteral("abcdefghijkmnopqrstuvwxyz"),
        QStringLiteral("ABCDEFGHJKLMNPQRSTUVWXYZ"),
        QStringLiteral("23456789"),
        QStringLiteral("!@#$%&*-_+=?"),
    };
    QRandomGenerator *random = QRandomGenerator::system();
    const QString all = groups[0] + groups[1] + groups[2] + groups[3];
    QString password;
    // Uno de cada grupo, el resto de cualquiera, y se baraja
    for (const QString &group : groups)
        password += group.at(random->bounded(int(group.size())));
    while (password.size() < length)
        password += all.at(random->bounded(int(all.size())));
    for (qsizetype i = password.size() - 1; i > 0; --i)
        std::swap(password[i], password[random->bounded(int(i + 1))]);
    return password;
}

void Passwords::copy(const QString &text, bool secret)
{
    QGuiApplication::clipboard()->setText(text);
    if (!secret)
        return;
    m_copied = text;
    QTimer::singleShot(ClipboardClearMs, this, [this, text] {
        QClipboard *clipboard = QGuiApplication::clipboard();
        if (m_copied == text && clipboard->text() == text)
            clipboard->clear();
        if (m_copied == text)
            m_copied.clear();
    });
}

int Passwords::importCsv(const QUrl &file)
{
    if (!unlocked())
        return -1;
    QFile source(file.isLocalFile() ? file.toLocalFile() : file.toString());
    if (!source.open(QIODevice::ReadOnly))
        return -1;
    QString text = QString::fromUtf8(source.readAll());
    if (text.startsWith(QChar(0xFEFF)))
        text.remove(0, 1);
    const QList<QStringList> rows = parseCsv(text);
    if (rows.size() < 1)
        return -1;
    QStringList header;
    for (const QString &name : rows.first())
        header << name.trimmed().toLower();
    // Chrome/Edge: name,url,username,password,note · Firefox: url,username,password,…
    // Bitwarden: …,name,notes,…,login_uri,login_username,login_password · 1Password: Title,Url,Username,Password,Notes
    // Proton Pass: type,name,url,email,username,password,note,…
    const int url = column(header, { "url", "login_uri", "website", "web site", "uri", "login url" });
    const int username = column(header, { "username", "login_username", "login", "user", "email", "user name" });
    const int password = column(header, { "password", "login_password" });
    const int notes = column(header, { "note", "notes", "extra", "comments" });
    const int type = column(header, { "type" });
    // Proton Pass trae usuario y correo aparte (a veces solo uno)
    const int email = column(header, { "email" });
    if (url < 0 || password < 0)
        return -1;

    int count = 0;
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    for (qsizetype r = 1; r < rows.size(); ++r) {
        const QStringList &row = rows.at(r);
        const auto at = [&row](int index) { return index >= 0 && index < row.size() ? row.at(index) : QString(); };
        // Bitwarden también exporta notas y tarjetas: solo los inicios de sesión
        if (type >= 0 && !at(type).isEmpty() && at(type).toLower() != QLatin1String("login"))
            continue;
        const QString address = normalizedUrl(at(url));
        const QString secret = at(password);
        if (address.isEmpty() || secret.isEmpty())
            continue;
        const QUrl parsed(address);
        const QString host = hostOf(parsed);
        if (host.isEmpty())
            continue;
        const QString user = at(username).isEmpty() ? at(email) : at(username);
        int index = indexOf(host, user);
        if (index >= 0 && m_data.entries.at(index).password == secret)
            continue;
        if (index < 0) {
            Entry entry;
            entry.id = QUuid::createUuid().toString(QUuid::WithoutBraces);
            entry.created = now;
            m_data.entries << entry;
            index = int(m_data.entries.size()) - 1;
        }
        Entry &entry = m_data.entries[index];
        entry.url = parsed.adjusted(QUrl::RemovePath | QUrl::RemoveQuery | QUrl::RemoveFragment | QUrl::RemoveUserInfo).toString();
        entry.host = host;
        entry.title = host;
        entry.username = user;
        entry.password = secret;
        if (!at(notes).isEmpty())
            entry.notes = at(notes);
        entry.updated = Vault::nextTime(entry.updated);
        ++count;
    }
    if (count > 0)
        saveEdit();
    return count;
}

void Passwords::exportCsv(const QUrl &file, const QString &password)
{
    if (m_thread || !unlocked())
        return;
    QString path = file.isLocalFile() ? file.toLocalFile() : file.toString();
    if (!path.endsWith(QLatin1String(".csv"), Qt::CaseInsensitive))
        path += QStringLiteral(".csv");
    derive(password, kdf(), [this, path](QByteArray root) {
        if (!isCurrentRoot(root)) {
            emit exportFinished(QStringLiteral("La contraseña no es correcta."));
            return;
        }
        QString text = QStringLiteral("name,url,username,password,note\n");
        for (const Entry &entry : std::as_const(m_data.entries)) {
            text += QStringList{ csvField(entry.title), csvField(entry.url), csvField(entry.username),
                                 csvField(entry.password), csvField(entry.notes) }
                        .join(u',')
                    + u'\n';
        }
        QSaveFile out(path);
        if (!out.open(QIODevice::WriteOnly)) {
            emit exportFinished(QStringLiteral("No se pudo escribir el archivo."));
            return;
        }
        out.setPermissions(QFileDevice::ReadOwner | QFileDevice::WriteOwner);
        QByteArray bytes = text.toUtf8();
        out.write(bytes);
        wipe(bytes);
        emit exportFinished(out.commit() ? QString() : QStringLiteral("No se pudo escribir el archivo."));
    });
}
