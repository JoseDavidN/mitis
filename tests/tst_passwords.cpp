// El gestor (src/passwords.*): archivo, conversión del formato 1, bloqueo,
// a qué páginas se ofrece cada contraseña y CSV
#include "passwords.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QRandomGenerator>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>
#ifdef Q_OS_LINUX
#include <fcntl.h>
#include <unistd.h>
#endif

namespace {
const QString Master = QStringLiteral("maestra-muy-larga");
}

class PasswordsTest : public QObject
{
    Q_OBJECT

    QTemporaryDir m_dir;
    int m_count = 0;

    QString newPath() { return m_dir.filePath(QString::number(++m_count)); }
    static QByteArray contents(const QString &path)
    {
        QFile file(path);
        return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
    }
    static void put(const QString &path, const QByteArray &bytes)
    {
        QFile file(path);
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write(bytes);
    }
    static bool unlock(Passwords &passwords, const QString &master)
    {
        QSignalSpy spy(&passwords, &Passwords::unlockFinished);
        passwords.unlock(master);
        return spy.wait(20000) && spy.first().first().toBool();
    }
    static bool create(Passwords &passwords)
    {
        QSignalSpy spy(&passwords, &Passwords::unlockFinished);
        passwords.createAccount("ana", Master);
        return spy.wait(20000) && spy.first().first().toBool();
    }
    // Como lo escribía la 0.28
    static QByteArray version1(const QString &password)
    {
        const Vault::Kdf kdf{ QByteArray(16, 's'), 32768, 3 };
        const QByteArray plain = R"({"entries":[{"id":"1","title":"banco.com","url":"https://banco.com","host":"banco.com",)"
                                 R"("username":"ana","password":"clave-del-banco","notes":"pin 1234","created":5,"updated":6}]})";
        const QByteArray sealed = Vault::seal(Vault::deriveRoot(password.toUtf8(), kdf), plain, "mitis-contrasenas-1Ana");
        return QJsonDocument(QJsonObject{
            { "version", 1 }, { "user", "Ana" }, { "salt", QString::fromLatin1(kdf.salt.toBase64()) },
            { "blocks", 32768 }, { "passes", 3 },
            { "nonce", QString::fromLatin1(sealed.left(24).toBase64()) },
            { "mac", QString::fromLatin1(sealed.mid(24, 16).toBase64()) },
            { "data", QString::fromLatin1(sealed.mid(40).toBase64()) } }).toJson();
    }
    // Disfrazada, para que lo que se busca no se encuentre a sí mismo
    static QByteArray masked(const QByteArray &bytes)
    {
        QByteArray result = bytes;
        for (char &c : result)
            c = char(c ^ 0x5a);
        return result;
    }
#ifdef Q_OS_LINUX
    static int copiesInMemory(const QByteArray &hidden)
    {
        QFile maps("/proc/self/maps");
        const int memory = ::open("/proc/self/mem", O_RDONLY);
        if (memory < 0 || !maps.open(QIODevice::ReadOnly))
            return -1;
        int found = 0;
        QByteArray page(1 << 20, Qt::Uninitialized);
        for (const QByteArray &line : maps.readAll().split('\n')) {
            const QList<QByteArray> fields = line.simplified().split(' ');
            if (fields.size() < 5 || !fields.at(1).startsWith("rw") || fields.value(5).startsWith("/"))
                continue;
            const quint64 from = fields.at(0).split('-').at(0).toULongLong(nullptr, 16);
            const quint64 to = fields.at(0).split('-').at(1).toULongLong(nullptr, 16);
            // Las zonas enormes son la memoria sombra de ASan
            if (to - from > 512u * 1024 * 1024)
                continue;
            // Trozos que se solapan, para no partir una clave en dos
            for (quint64 at = from; at < to; at += quint64(page.size() - hidden.size())) {
                const ssize_t size = ::pread(memory, page.data(), size_t(std::min<quint64>(quint64(page.size()), to - at)), off_t(at));
                if (size <= 0)
                    break;
                for (qsizetype i = 0; i < size; ++i)
                    page[i] = char(page[i] ^ 0x5a);
                found += int(QByteArrayView(page.constData(), size).count(hidden));
                page.fill(0);
            }
        }
        ::close(memory);
        return found;
    }
#endif
    static QStringList offered(const Passwords &passwords, const QString &url, const QString &site)
    {
        QStringList users;
        for (const QVariant &match : passwords.matches(QUrl(url), site))
            users << match.toMap().value("username").toString();
        users.sort();
        return users;
    }

private slots:
    void upgradesVersion1()
    {
        const QString path = newPath();
        put(path, version1(Master));
        {
            Passwords passwords(path);
            QVERIFY(passwords.exists());
            QVERIFY(!unlock(passwords, "otra"));
            QVERIFY(contents(path).contains("\"version\": 1"));
            QVERIFY(unlock(passwords, Master));
            QCOMPARE(passwords.entry("1").value("password").toString(), "clave-del-banco");
        }
        QVERIFY(contents(path).contains("\"version\": 2"));
        QVERIFY(!QFile::exists(path + ".v1"));
        Passwords again(path);
        QVERIFY(unlock(again, Master));
        QCOMPARE(again.entry("1").value("notes").toString(), "pin 1234");
    }

    // Sin poder escribir no se pierde lo de antes
    void failedUpgradeKeepsFile()
    {
        QTemporaryDir dir;
        const QString path = dir.filePath("boveda");
        const QByteArray before = version1(Master);
        put(path, before);
        Passwords passwords(path);
        QFile::setPermissions(dir.path(), QFile::ReadOwner | QFile::ExeOwner);
        const bool ok = unlock(passwords, Master);
        QFile::setPermissions(dir.path(), QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);
        QVERIFY(ok);
        QCOMPARE(contents(path), before);
    }

    void fileHidesEverything()
    {
        const QString path = newPath();
        Passwords passwords(path);
        QVERIFY(create(passwords));
        passwords.save("", "banco-secreto.com", "ana@correo.com", "Contra5eña!", "nota privada");
        const QByteArray file = contents(path);
        QByteArray all = file;
        for (const QJsonValue &value : QJsonDocument::fromJson(file).object())
            all += QByteArray::fromBase64(value.toString().toLatin1());
        for (const QByteArray &secret : { QByteArray("banco-secreto"), QByteArray("ana@correo"), QByteArray("Contra5e"),
                                          QByteArray("nota privada"), Master.toUtf8(), passwords.m_key })
            QVERIFY2(!all.contains(secret), secret);
#ifdef Q_OS_UNIX
        QCOMPARE(QFile::permissions(path) & (QFile::ReadGroup | QFile::WriteGroup | QFile::ReadOther | QFile::WriteOther),
                 QFile::Permissions());
#endif
    }

    void changedFileDoesNotOpen()
    {
        const QString path = newPath();
        {
            Passwords passwords(path);
            QVERIFY(create(passwords));
            passwords.save("", "a.com", "ana", "p");
        }
        const QJsonObject good = QJsonDocument::fromJson(contents(path)).object();
        const QList<QPair<QString, QJsonValue>> changes{
            { "user", "beto" }, { "blocks", 1024 }, { "blocks", 2147483647 }, { "passes", 1 }, { "passes", -1 },
            { "salt", "" }, { "key", "AAAA" }, { "data", "AAAA" }, { "version", 1 }, { "version", 3 },
            { "data", good.value("key") }, { "key", good.value("data") } };
        for (const auto &[field, value] : changes) {
            QJsonObject bad = good;
            bad[field] = value;
            put(path, QJsonDocument(bad).toJson());
            Passwords passwords(path);
            if (!passwords.exists())
                continue;
            QVERIFY2(!unlock(passwords, Master), qPrintable(field));
            QVERIFY(!passwords.unlocked() && passwords.items().isEmpty());
        }
    }

    void lockForgetsKeys()
    {
        Passwords passwords(newPath());
        QVERIFY(create(passwords));
        passwords.save("", "a.com", "ana", "p");
        const QByteArray hidden = masked(passwords.m_key);
#ifdef Q_OS_LINUX
        // Control: abierto, la búsqueda sí la encuentra
        QVERIFY(copiesInMemory(hidden) > 0);
#endif
        passwords.lock();
        QVERIFY(passwords.m_key.isEmpty() && passwords.m_data.entries.isEmpty() && passwords.m_sync.isEmpty());
        QVERIFY(passwords.entry("").isEmpty());
        QCOMPARE(passwords.save("", "b.com", "ana", "p"), QString());
        QCOMPARE(passwords.importCsv(QUrl()), -1);
#ifdef Q_OS_LINUX
        // Ni rastro de la clave en la memoria del proceso
        QCOMPARE(copiesInMemory(hidden), 0);
#endif
    }

    void changeMasterReplacesKeys()
    {
        const QString path = newPath();
        Passwords passwords(path);
        QVERIFY(create(passwords));
        passwords.save("", "a.com", "ana", "p");
        const QByteArray oldKey = passwords.m_key;
        QSignalSpy spy(&passwords, &Passwords::changeFinished);
        passwords.changeMaster("equivocada", "nueva-maestra");
        QVERIFY(spy.wait(20000) && !spy.takeFirst().first().toBool());
        passwords.changeMaster(Master, "nueva-maestra");
        QVERIFY(spy.wait(20000) && spy.first().first().toBool());
        QVERIFY(passwords.m_key != oldKey);
        Passwords again(path);
        QVERIFY(!unlock(again, Master));
        QVERIFY(unlock(again, "nueva-maestra"));
        QCOMPARE(again.items().size(), 1);
    }

    void offersOnlyToTheSite()
    {
        Passwords passwords(newPath());
        QVERIFY(create(passwords));
        passwords.save("", "https://banco.com", "banco", "p");
        passwords.save("", "https://accounts.google.com", "google", "p");
        passwords.save("", "https://victima.github.io", "github", "p");
        passwords.save("", "http://router.casa", "router", "p");
        passwords.save("", "https://ejemplo.com.co", "colombia", "p");

        QCOMPARE(offered(passwords, "https://banco.com/entrar", "banco.com"), QStringList("banco"));
        QCOMPARE(offered(passwords, "https://www.banco.com", "banco.com"), QStringList("banco"));
        QCOMPARE(offered(passwords, "https://mail.google.com", "google.com"), QStringList("google"));
        QCOMPARE(offered(passwords, "http://router.casa", "router.casa"), QStringList("router"));
        // Parecidos, con el nombre dentro, en el usuario de la dirección, o punycode
        const QList<QPair<QString, QString>> fakes{
            { "https://banco.com.malo.net", "malo.net" }, { "https://xbanco.com", "xbanco.com" },
            { "https://banco.co", "banco.co" }, { "https://banco.com@malo.net", "malo.net" },
            { "https://malo.net/banco.com", "malo.net" }, { QString::fromUtf8("https://bаnco.com"), "xn--bnco-63d.com" },
            { "https://banco.com.", "banco.com." }, { "about:blank", "" }, { "data:text/html,x", "" },
            { "file:///banco.com", "" } };
        for (const auto &[url, site] : fakes)
            QVERIFY2(offered(passwords, url, site).isEmpty(), qPrintable(url));
        // Sin cifrar: cualquiera en la red puede ponerse en su lugar
        QCOMPARE(offered(passwords, "http://banco.com", "banco.com"), QStringList());
    }

    // Alojamientos compartidos y sufijos públicos: cada subdominio es de alguien
    void sharedHosting()
    {
        Passwords passwords(newPath());
        QVERIFY(create(passwords));
        passwords.save("", "https://victima.github.io", "github", "p");
        passwords.save("", "https://ejemplo.com.co", "colombia", "p");
        QCOMPARE(offered(passwords, "https://victima.github.io", "github.io"), QStringList("github"));
        QCOMPARE(offered(passwords, "https://malo.github.io", "github.io"), QStringList());
        QCOMPARE(offered(passwords, "https://otro.com.co", "com.co"), QStringList());
    }

    void localRecoveryHeaderSurvives()
    {
        const QString path = newPath();
        Passwords passwords(path);
        QVERIFY(create(passwords));
        QVERIFY(!passwords.hasRecovery());
        passwords.m_header["recovery"] = "AAAA";
        passwords.save("", "a.com", "ana", "p");
        Passwords again(path);
        QVERIFY(again.hasRecovery());
    }

    void csvFuzz()
    {
        Passwords passwords(newPath());
        QVERIFY(create(passwords));
        const QString csv = newPath();
        const QByteArray good = "name,url,username,password,note\n\"a, \"\"b\"\"\",https://a.com/x?t=1,ana,\"p\n1\",n\nx,b.com,beto,q,\n";
        put(csv, good);
        QCOMPARE(passwords.importCsv(QUrl::fromLocalFile(csv)), 2);
        QCOMPARE(passwords.importCsv(QUrl::fromLocalFile(csv)), 0);
        QRandomGenerator random(3);
        for (int i = 0; i < 1500; ++i) {
            QByteArray bad = good;
            for (int n = random.bounded(1, 6); n > 0; --n) {
                const int at = random.bounded(int(bad.size()));
                random.bounded(3) ? void(bad[at] = "\",\n\r\0\xff"[random.bounded(6)]) : void(bad.truncate(at + 1));
            }
            put(csv, bad);
            passwords.importCsv(QUrl::fromLocalFile(csv));
        }
        put(csv, QByteArray(2000000, '"'));
        QCOMPARE(passwords.importCsv(QUrl::fromLocalFile(csv)), -1);
    }

    void generatedPasswords()
    {
        QSet<QString> seen;
        for (int i = 0; i < 5000; ++i) {
            const QString password = Passwords::generate(16);
            QCOMPARE(password.size(), 16);
            QVERIFY(!seen.contains(password));
            seen << password;
        }
        QCOMPARE(Passwords::generate(-5).size(), 8);
        QCOMPARE(Passwords::generate(999).size(), 16);
    }
};

QTEST_MAIN(PasswordsTest)
#include "tst_passwords.moc"
