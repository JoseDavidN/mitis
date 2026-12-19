#include "vault.h"

#include "monocypher.h"

#include <QDateTime>
#include <QJsonArray>
#include <QJsonDocument>
#include <QRandomGenerator>
#include <algorithm>
#include <cstdlib>

namespace {

constexpr int NonceSize = 24;
constexpr int MacSize = 16;
constexpr int PadSize = 16 * 1024;
constexpr int RecoverySize = 20;
// Las marcas de borrado se olvidan al año
constexpr qint64 DeletedLifeMs = 365LL * 24 * 3600 * 1000;
// Crockford: sin I, L, O ni U
const char Base32[] = "0123456789ABCDEFGHJKMNPQRSTVWXYZ";

const uint8_t *in(const QByteArray &bytes) { return reinterpret_cast<const uint8_t *>(bytes.constData()); }
uint8_t *out(QByteArray &bytes) { return reinterpret_cast<uint8_t *>(bytes.data()); }

QByteArray subkey(const QByteArray &key, const char *purpose)
{
    if (key.isEmpty())
        return {};
    QByteArray result(Vault::KeySize, Qt::Uninitialized);
    const QByteArray label(purpose);
    crypto_blake2b_keyed(out(result), size_t(result.size()), in(key), size_t(key.size()),
                         in(label), size_t(label.size()));
    return result;
}

QByteArray compact(const Vault::Entry &entry)
{
    Vault::Data one;
    one.entries << entry;
    return QJsonDocument(Vault::toJson(one)).toJson(QJsonDocument::Compact);
}

// ¿`a` gana a `b`? Con la misma hora decide el contenido, igual en todos los equipos
bool newer(const Vault::Entry &a, const Vault::Entry &b)
{
    return a.updated != b.updated ? a.updated > b.updated : compact(a) > compact(b);
}

} // namespace

namespace Vault {

bool Kdf::valid() const
{
    return salt.size() == SaltSize && blocks >= MinBlocks && blocks <= MaxBlocks
        && passes >= MinPasses && passes <= MaxPasses;
}

Kdf Kdf::fresh()
{
    Kdf kdf;
    kdf.salt = randomBytes(SaltSize);
    return kdf;
}

int Data::indexOf(const QString &id) const
{
    for (int i = 0; i < entries.size(); ++i) {
        if (entries.at(i).id == id)
            return i;
    }
    return -1;
}

void Data::wipe()
{
    for (Entry &entry : entries) {
        Vault::wipe(entry.password);
        Vault::wipe(entry.notes);
        Vault::wipe(entry.username);
    }
    entries.clear();
    deleted.clear();
}

QByteArray randomBytes(int size)
{
    QByteArray bytes(size, Qt::Uninitialized);
    // Del generador del sistema, de 4 en 4 bytes
    QList<quint32> words((size + 3) / 4);
    QRandomGenerator::system()->fillRange(words.data(), words.size());
    memcpy(bytes.data(), words.constData(), size_t(size));
    crypto_wipe(words.data(), size_t(words.size()) * sizeof(quint32));
    return bytes;
}

void wipe(QByteArray &bytes)
{
    if (!bytes.isEmpty())
        crypto_wipe(bytes.data(), size_t(bytes.size()));
    bytes.clear();
}

void wipe(QString &text)
{
    if (!text.isEmpty())
        crypto_wipe(text.data(), size_t(text.size()) * sizeof(QChar));
    text.clear();
}

bool sameKey(const QByteArray &a, const QByteArray &b)
{
    return a.size() == KeySize && b.size() == KeySize && crypto_verify32(in(a), in(b)) == 0;
}

QByteArray deriveRoot(const QByteArray &password, const Kdf &kdf)
{
    if (!kdf.valid() || password.isEmpty())
        return {};
    void *work = std::malloc(size_t(kdf.blocks) * 1024);
    if (!work)
        return {};
    QByteArray root(KeySize, Qt::Uninitialized);
    crypto_argon2_config config{ CRYPTO_ARGON2_ID, uint32_t(kdf.blocks), uint32_t(kdf.passes), 1 };
    crypto_argon2_inputs inputs{ in(password), in(kdf.salt), uint32_t(password.size()), uint32_t(kdf.salt.size()) };
    crypto_argon2(out(root), KeySize, work, config, inputs, crypto_argon2_no_extras);
    crypto_wipe(work, size_t(kdf.blocks) * 1024);
    std::free(work);
    return root;
}

QByteArray wrapKey(const QByteArray &root) { return subkey(root, "mitis-boveda-2 envolver"); }
QByteArray accessKey(const QByteArray &root) { return subkey(root, "mitis-boveda-2 acceso"); }

QByteArray seal(const QByteArray &key, const QByteArray &plain, const QByteArray &context)
{
    if (key.size() != KeySize)
        return {};
    QByteArray sealed = randomBytes(NonceSize);
    sealed.resize(NonceSize + MacSize + plain.size());
    uint8_t *data = out(sealed);
    crypto_aead_lock(data + NonceSize + MacSize, data + NonceSize, in(key), data,
                     in(context), size_t(context.size()), in(plain), size_t(plain.size()));
    return sealed;
}

bool open(const QByteArray &key, const QByteArray &sealed, const QByteArray &context, QByteArray *plain)
{
    if (key.size() != KeySize || sealed.size() < NonceSize + MacSize)
        return false;
    const uint8_t *data = in(sealed);
    const qsizetype size = sealed.size() - NonceSize - MacSize;
    QByteArray text(size, Qt::Uninitialized);
    if (crypto_aead_unlock(out(text), data + NonceSize, in(key), data, in(context), size_t(context.size()),
                           data + NonceSize + MacSize, size_t(size)) != 0)
        return false;
    *plain = text;
    return true;
}

QString normalizedUser(const QString &user)
{
    return user.normalized(QString::NormalizationForm_KC).trimmed().toLower();
}

QByteArray keyContext(const QString &user) { return "mitis-boveda-2 clave\n" + normalizedUser(user).toUtf8(); }
QByteArray recoveryContext(const QString &user) { return "mitis-boveda-2 recuperar\n" + normalizedUser(user).toUtf8(); }
QByteArray localContext(const QString &user) { return "mitis-boveda-2 equipo\n" + normalizedUser(user).toUtf8(); }
QByteArray deviceContext(const QString &user) { return "mitis-boveda-2 nombre\n" + normalizedUser(user).toUtf8(); }
QByteArray cloudContext(const QString &user, qint64 revision)
{
    return "mitis-boveda-2 nube\n" + QByteArray::number(revision) + '\n' + normalizedUser(user).toUtf8();
}

QString newRecoveryCode()
{
    QByteArray bytes = randomBytes(RecoverySize);
    QString code;
    quint32 buffer = 0;
    int bits = 0;
    for (const char c : std::as_const(bytes)) {
        buffer = (buffer << 8) | quint8(c);
        bits += 8;
        while (bits >= 5) {
            bits -= 5;
            if (code.size() % 5 == 4)
                code += u'-';
            code += QLatin1Char(Base32[(buffer >> bits) & 31]);
        }
    }
    wipe(bytes);
    return code;
}

QByteArray parseRecoveryCode(const QString &code)
{
    QByteArray bytes;
    quint32 buffer = 0;
    int bits = 0;
    for (QChar c : code.toUpper()) {
        if (c == u'-' || c.isSpace())
            continue;
        if (c == u'O')
            c = u'0';
        else if (c == u'I' || c == u'L')
            c = u'1';
        const char *digit = c.unicode() < 128 && c != QChar(0) ? strchr(Base32, char(c.unicode())) : nullptr;
        if (!digit)
            return {};
        buffer = (buffer << 5) | quint32(digit - Base32);
        bits += 5;
        if (bits >= 8) {
            bits -= 8;
            bytes += char((buffer >> bits) & 255);
        }
        if (bytes.size() > RecoverySize)
            return {};
    }
    return bytes.size() == RecoverySize && bits == 0 ? bytes : QByteArray();
}

// Sin Argon2id: el código ya son 160 bits al azar, no se puede adivinar
QByteArray recoveryWrapKey(const QByteArray &code) { return subkey(code, "mitis-boveda-2 recuperar envolver"); }
QByteArray recoveryAccessKey(const QByteArray &code) { return subkey(code, "mitis-boveda-2 recuperar acceso"); }

QJsonObject toJson(const Data &data)
{
    QList<Entry> sorted = data.entries;
    std::sort(sorted.begin(), sorted.end(), [](const Entry &a, const Entry &b) { return a.id < b.id; });
    QJsonArray entries;
    for (const Entry &entry : std::as_const(sorted)) {
        entries.append(QJsonObject{
            { QStringLiteral("id"), entry.id },
            { QStringLiteral("title"), entry.title },
            { QStringLiteral("url"), entry.url },
            { QStringLiteral("host"), entry.host },
            { QStringLiteral("username"), entry.username },
            { QStringLiteral("password"), entry.password },
            { QStringLiteral("notes"), entry.notes },
            { QStringLiteral("created"), entry.created },
            { QStringLiteral("updated"), entry.updated },
        });
    }
    QJsonObject deleted;
    for (auto it = data.deleted.cbegin(); it != data.deleted.cend(); ++it)
        deleted.insert(it.key(), it.value());
    return { { QStringLiteral("entries"), entries }, { QStringLiteral("deleted"), deleted } };
}

Data fromJson(const QJsonObject &json)
{
    Data data;
    const QJsonArray entries = json.value(u"entries").toArray();
    for (const QJsonValue &value : entries) {
        const QJsonObject object = value.toObject();
        Entry entry;
        entry.id = object.value(u"id").toString();
        if (entry.id.isEmpty() || data.indexOf(entry.id) >= 0)
            continue;
        entry.title = object.value(u"title").toString();
        entry.url = object.value(u"url").toString();
        entry.host = object.value(u"host").toString();
        entry.username = object.value(u"username").toString();
        entry.password = object.value(u"password").toString();
        entry.notes = object.value(u"notes").toString();
        entry.created = object.value(u"created").toInteger();
        entry.updated = object.value(u"updated").toInteger();
        data.entries << entry;
    }
    const QJsonObject deleted = json.value(u"deleted").toObject();
    for (auto it = deleted.begin(); it != deleted.end(); ++it)
        data.deleted.insert(it.key(), it.value().toInteger());
    return data;
}

QByteArray sealCloud(const QByteArray &key, const Data &data, const QString &user, qint64 revision)
{
    QByteArray plain = QJsonDocument(toJson(data)).toJson(QJsonDocument::Compact);
    // JSON admite espacios al final: el relleno no estorba al leerlo
    plain.append((PadSize - plain.size() % PadSize) % PadSize, ' ');
    const QByteArray sealed = seal(key, plain, cloudContext(user, revision));
    wipe(plain);
    return sealed;
}

bool openCloud(const QByteArray &key, const QByteArray &sealed, const QString &user, qint64 revision, Data *data)
{
    if (sealed.size() > MaxBlobSize)
        return false;
    QByteArray plain;
    if (!open(key, sealed, cloudContext(user, revision), &plain))
        return false;
    const QJsonDocument json = QJsonDocument::fromJson(plain);
    wipe(plain);
    if (!json.isObject())
        return false;
    *data = fromJson(json.object());
    return true;
}

Data merge(const Data &a, const Data &b)
{
    Data result;
    const qint64 oldest = QDateTime::currentMSecsSinceEpoch() - DeletedLifeMs;
    for (const Data *side : { &a, &b }) {
        for (auto it = side->deleted.cbegin(); it != side->deleted.cend(); ++it) {
            if (it.value() > oldest)
                result.deleted[it.key()] = std::max(result.deleted.value(it.key()), it.value());
        }
    }
    QHash<QString, Entry> best;
    for (const Data *side : { &a, &b }) {
        for (const Entry &entry : side->entries) {
            const auto found = best.constFind(entry.id);
            if (found == best.cend() || newer(entry, *found))
                best.insert(entry.id, entry);
        }
    }
    QList<Entry> sorted = best.values();
    std::sort(sorted.begin(), sorted.end(), newer);
    for (const Entry &entry : std::as_const(sorted)) {
        const auto deleted = result.deleted.constFind(entry.id);
        if (deleted != result.deleted.cend() && deleted.value() >= entry.updated)
            continue;
        // La misma cuenta guardada por separado en dos equipos: se queda la
        // más reciente. Sin usuario no se sabe si son la misma, salvo que
        // coincida la contraseña
        const bool repeated = std::any_of(result.entries.cbegin(), result.entries.cend(), [&entry](const Entry &kept) {
            return kept.host == entry.host && kept.username == entry.username
                && (!entry.username.isEmpty() || kept.password == entry.password);
        });
        if (repeated) {
            result.deleted[entry.id] = std::max(result.deleted.value(entry.id), entry.updated);
            continue;
        }
        // Se volvió a guardar después de borrarla
        result.deleted.remove(entry.id);
        result.entries << entry;
    }
    return result;
}

qint64 nextTime(qint64 previous)
{
    return std::max(QDateTime::currentMSecsSinceEpoch(), previous + 1);
}

} // namespace Vault
