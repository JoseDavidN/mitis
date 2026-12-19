// La bóveda: cifrado, límites y unión de copias (src/vault.*)
#include "vault.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QRandomGenerator>
#include <QTest>

using namespace Vault;

namespace {
constexpr qint64 T0 = 1700000000000;

Entry make(const QString &id, qint64 updated, const QString &user = QStringLiteral("ana"), const QString &pass = QStringLiteral("p"))
{
    return { id, id + ".com", "https://" + id + ".com", id + ".com", user, pass, "", T0, updated };
}
QByteArray text(const Data &data) { return QJsonDocument(toJson(data)).toJson(QJsonDocument::Compact); }
}

class VaultTest : public QObject
{
    Q_OBJECT

private slots:
    // Servidor malicioso o archivo cambiado: ni claves fáciles ni memoria sin fin
    void argonLimits()
    {
        Kdf kdf = Kdf::fresh();
        QVERIFY(kdf.valid());
        for (int blocks : { -1, 0, 8, 1024, MinBlocks - 1, MaxBlocks + 1, INT_MAX }) {
            Kdf bad = kdf;
            bad.blocks = blocks;
            QVERIFY(deriveRoot("maestra", bad).isEmpty());
        }
        for (int passes : { -1, 0, 1, MinPasses - 1, MaxPasses + 1, INT_MAX }) {
            Kdf bad = kdf;
            bad.passes = passes;
            QVERIFY(deriveRoot("maestra", bad).isEmpty());
        }
        for (int size : { 0, 1, 15, 17, 1000 }) {
            Kdf bad = kdf;
            bad.salt = QByteArray(size, 's');
            QVERIFY(deriveRoot("maestra", bad).isEmpty());
        }
        QVERIFY(deriveRoot("", kdf).isEmpty());
    }

    void keysAreSeparate()
    {
        Kdf kdf{ QByteArray(16, 's'), MinBlocks, MinPasses };
        const QByteArray root = deriveRoot("maestra", kdf);
        QCOMPARE(root.size(), 32);
        QCOMPARE(deriveRoot("maestra", kdf), root);
        QVERIFY(deriveRoot("maestrA", kdf) != root);
        QVERIFY(wrapKey(root) != accessKey(root));
        QVERIFY(wrapKey(root) != root && accessKey(root) != root);
        // Lo que ve el servidor no abre la clave de la bóveda
        const QByteArray sealed = seal(wrapKey(root), randomBytes(32), keyContext("ana"));
        QByteArray plain;
        QVERIFY(!open(accessKey(root), sealed, keyContext("ana"), &plain));
        QVERIFY(!open(root, sealed, keyContext("ana"), &plain));
        QVERIFY(open(wrapKey(root), sealed, keyContext(" ANA "), &plain));
        QVERIFY(!open(wrapKey(root), sealed, keyContext("beto"), &plain));
        QVERIFY(!open(wrapKey(root), sealed, recoveryContext("ana"), &plain));
    }

    void everyChangedByteIsDetected()
    {
        const QByteArray key = randomBytes(32);
        const QByteArray sealed = seal(key, "contenido secreto", "uso");
        QVERIFY(!sealed.contains("secreto"));
        QByteArray plain;
        for (qsizetype i = 0; i < sealed.size(); ++i) {
            QByteArray changed = sealed;
            changed[i] = char(changed[i] ^ (1 << (i % 8)));
            QVERIFY(!open(key, changed, "uso", &plain));
            QVERIFY(!open(key, sealed.left(i), "uso", &plain));
        }
        QVERIFY(!open(key, sealed + 'x', "uso", &plain));
        QVERIFY(!open(key, sealed, "usO", &plain));
        QVERIFY(plain.isEmpty());
        QVERIFY(open(key, sealed, "uso", &plain));
        // Nunca el mismo cifrado dos veces
        QVERIFY(seal(key, "contenido secreto", "uso") != sealed);
    }

    // Ni otra cuenta, ni otra revisión, ni otra clave
    void cloudIsBoundToAccountAndRevision()
    {
        const QByteArray key = randomBytes(32);
        Data data;
        data.entries << make("uno", T0);
        const QByteArray blob = sealCloud(key, data, "ana", 7);
        Data out;
        QVERIFY(openCloud(key, blob, "ana", 7, &out));
        QCOMPARE(text(out), text(data));
        QVERIFY(!openCloud(key, blob, "ana", 8, &out));
        QVERIFY(!openCloud(key, blob, "ana", 6, &out));
        QVERIFY(!openCloud(key, blob, "beto", 7, &out));
        QVERIFY(!openCloud(randomBytes(32), blob, "ana", 7, &out));
        QVERIFY(!openCloud(key, QByteArray(MaxBlobSize + 1, 'x'), "ana", 7, &out));
    }

    void sizeDoesNotTellHowMany()
    {
        const QByteArray key = randomBytes(32);
        Data one, many;
        one.entries << make("uno", T0);
        for (int i = 0; i < 40; ++i)
            many.entries << make("sitio" + QString::number(i), T0);
        QCOMPARE(sealCloud(key, one, "ana", 1).size(), sealCloud(key, many, "ana", 1).size());
    }

    void recoveryCodes()
    {
        QSet<QString> seen;
        for (int i = 0; i < 500; ++i) {
            const QString code = newRecoveryCode();
            QVERIFY(!seen.contains(code));
            seen << code;
            QCOMPARE(code.size(), 39); // 32 y 7 guiones
            QCOMPARE(parseRecoveryCode(code).size(), 20);
            QCOMPARE(parseRecoveryCode(" " + code.toLower().replace('-', ' ')), parseRecoveryCode(code));
        }
        const QString code = newRecoveryCode();
        for (const QString &bad : { QString(), QStringLiteral("ABC"), code + "0", code.chopped(1), code.chopped(1) + "U",
                                    code.chopped(1) + QChar(0), code.chopped(1) + QChar(0x130), QString(100000, '0') })
            QVERIFY(parseRecoveryCode(bad).isEmpty());
        QVERIFY(recoveryWrapKey(parseRecoveryCode(code)) != recoveryAccessKey(parseRecoveryCode(code)));
    }

    void mergeKeepsNewestAndDeletions()
    {
        const qint64 now = QDateTime::currentMSecsSinceEpoch();
        Data a, b;
        a.entries << make("x", now - 10, "ana", "vieja") << make("solo-a", now);
        b.entries << make("x", now - 5, "ana", "nueva") << make("borrada", now - 9);
        a.deleted.insert("borrada", now - 3);
        const Data merged = merge(a, b);
        QCOMPARE(merged.entries.size(), 2);
        QCOMPARE(merged.entries.at(merged.indexOf("x")).password, "nueva");
        QVERIFY(merged.indexOf("borrada") < 0);
        // Guardada otra vez después de borrarla
        Data again;
        again.entries << make("borrada", now);
        QVERIFY(merge(merged, again).indexOf("borrada") >= 0);
        // La misma cuenta creada en dos equipos: una. Sin usuario y con otra
        // contraseña no se pierde ninguna
        Data c, d;
        Entry first = make("c", now - 2), second = make("d", now - 1, "ana", "q");
        second.host = first.host;
        c.entries << first;
        d.entries << second;
        QCOMPARE(merge(c, d).entries.size(), 1);
        QCOMPARE(merge(c, d).entries.first().password, "q");
        c.entries.first().username = d.entries.first().username = QString();
        QCOMPARE(merge(c, d).entries.size(), 2);
    }

    // Todos los equipos llegan a lo mismo, en cualquier orden
    void mergeConverges()
    {
        QRandomGenerator random(42);
        const qint64 now = QDateTime::currentMSecsSinceEpoch();
        const auto some = [&] {
            Data data;
            for (int i = 0; i < 6; ++i) {
                const QString id = QString::number(random.bounded(8));
                if (data.indexOf(id) >= 0)
                    continue;
                if (random.bounded(4) == 0)
                    data.deleted.insert(id, now - random.bounded(6));
                else
                    data.entries << make(id, now - random.bounded(6), "ana", QString::number(random.bounded(5)));
            }
            return data;
        };
        for (int i = 0; i < 3000; ++i) {
            const Data a = some(), b = some(), c = some();
            QCOMPARE(text(merge(a, b)), text(merge(b, a)));
            QCOMPARE(text(merge(merge(a, b), c)), text(merge(a, merge(b, c))));
            const Data ab = merge(a, b);
            QCOMPARE(text(merge(ab, ab)), text(ab));
            QCOMPARE(text(merge(ab, b)), text(ab));
        }
    }

    // Basura y JSON con tipos cambiados (con ASan y UBSan)
    void fuzz()
    {
        QRandomGenerator random(1);
        const QByteArray key = randomBytes(32);
        Data data;
        data.entries << make("uno", T0) << make("dos", T0);
        data.deleted.insert("tres", T0);
        const QByteArray json = text(data);
        Data out;
        for (int i = 0; i < 30000; ++i) {
            QByteArray mutated = json;
            for (int n = random.bounded(1, 8); n > 0; --n) {
                const int at = random.bounded(int(mutated.size()));
                if (random.bounded(2))
                    mutated[at] = char(random.bounded(256));
                else
                    mutated.remove(at, random.bounded(1, 12));
                if (mutated.isEmpty())
                    mutated = "{";
            }
            merge(fromJson(QJsonDocument::fromJson(mutated).object()), data);
            if (i % 10 == 0) {
                openCloud(key, seal(key, mutated, cloudContext("ana", 1)), "ana", 1, &out);
                openCloud(key, mutated, "ana", 1, &out);
                parseRecoveryCode(QString::fromUtf8(mutated));
            }
        }
    }
};

QTEST_GUILESS_MAIN(VaultTest)
#include "tst_vault.moc"
