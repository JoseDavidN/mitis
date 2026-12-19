#pragma once

#include <QByteArray>
#include <QHash>
#include <QJsonObject>
#include <QList>
#include <QString>

// La bóveda del gestor de contraseñas: su cifrado y la unión de dos copias.
// Sin red, sin archivos y sin interfaz, para poder probarla sola (tests/).
//
//   contraseña maestra ──Argon2id──► raíz ──┬─► clave de envolver: cifra la clave de la bóveda
//                                           └─► clave de acceso: lo único que ve el servidor
//   clave de la bóveda (32 bytes al azar) ──► cifra las contraseñas (XChaCha20-Poly1305)
//
// Con la clave de acceso no se puede calcular la de envolver: el servidor
// reconoce la cuenta, pero no puede abrirla.
namespace Vault {

constexpr int KeySize = 32;
constexpr int SaltSize = 16;
// Argon2id, en bloques de 1 KB. Los parámetros vienen del archivo o del
// servidor: fuera de estos límites no se aceptan (por debajo, la clave sería
// fácil de adivinar; por encima, agotarían la memoria del equipo)
constexpr int MinBlocks = 32768;
constexpr int MaxBlocks = 262144;
constexpr int MinPasses = 3;
constexpr int MaxPasses = 10;
constexpr int DefaultBlocks = 65536;
constexpr int DefaultPasses = 3;
// Lo cifrado que se acepta del servidor o se le manda
constexpr int MaxBlobSize = 4 * 1024 * 1024;
// Mínimo de la maestra para sincronizar
constexpr int MinSyncPassword = 12;

struct Kdf {
    QByteArray salt;
    int blocks = DefaultBlocks;
    int passes = DefaultPasses;

    bool valid() const;
    static Kdf fresh();
};

struct Entry {
    QString id, title, url, host, username, password, notes;
    qint64 created = 0, updated = 0;
};

struct Data {
    QList<Entry> entries;
    // Borradas (id → cuándo): sin esto, otro equipo las volvería a traer
    QHash<QString, qint64> deleted;

    int indexOf(const QString &id) const;
    void wipe();
};

QByteArray randomBytes(int size);
void wipe(QByteArray &bytes);
void wipe(QString &text);
// Compara sin revelar por el tiempo en qué byte difieren
bool sameKey(const QByteArray &a, const QByteArray &b);

// 32 bytes, o vacío si los parámetros no valen o no hay memoria. Tarda: en un hilo
QByteArray deriveRoot(const QByteArray &password, const Kdf &kdf);
QByteArray wrapKey(const QByteArray &root);
QByteArray accessKey(const QByteArray &root);

// nonce + código de autenticación + cifrado. `context` no se cifra pero se
// comprueba: lo cifrado para un uso, cuenta o revisión no sirve en otro
QByteArray seal(const QByteArray &key, const QByteArray &plain, const QByteArray &context);
bool open(const QByteArray &key, const QByteArray &sealed, const QByteArray &context, QByteArray *plain);

// «Ana@Correo.com » y «ana@correo.com» son la misma cuenta
QString normalizedUser(const QString &user);
QByteArray keyContext(const QString &user);
QByteArray recoveryContext(const QString &user);
QByteArray localContext(const QString &user);
QByteArray deviceContext(const QString &user);
QByteArray cloudContext(const QString &user, qint64 revision);

// Código de recuperación: 160 bits al azar, sin letras que se confundan
QString newRecoveryCode();
// Los 20 bytes del código escrito (admite guiones, espacios y minúsculas); vacío si no vale
QByteArray parseRecoveryCode(const QString &code);
QByteArray recoveryWrapKey(const QByteArray &code);
QByteArray recoveryAccessKey(const QByteArray &code);

// En orden fijo: dos copias iguales dan el mismo JSON
QJsonObject toJson(const Data &data);
Data fromJson(const QJsonObject &json);
// Lo que se sube: relleno hasta un múltiplo de 16 KB, para que el tamaño no
// diga cuántas contraseñas hay
QByteArray sealCloud(const QByteArray &key, const Data &data, const QString &user, qint64 revision);
bool openCloud(const QByteArray &key, const QByteArray &sealed, const QString &user, qint64 revision, Data *data);

// Une dos copias, entrada a entrada: gana la más reciente. El resultado no
// depende del orden: todos los equipos llegan a lo mismo
Data merge(const Data &a, const Data &b);
// Ahora, pero siempre después de `previous` (relojes desajustados entre equipos)
qint64 nextTime(qint64 previous);

} // namespace Vault
