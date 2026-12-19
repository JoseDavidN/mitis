// La sincronización (src/passwordsync.*) contra un servidor malicioso y, con
// MITIS_BOVEDA_PRUEBAS, contra el servicio de verdad (tests/boveda.sh)
#include "passwords.h"
#include "passwordsync.h"

#include <QElapsedTimer>
#include <QJsonArray>
#include <QJsonDocument>
#include <QProcess>
#include <QSignalSpy>
#include <QSslCertificate>
#include <QSslKey>
#include <QSslServer>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTemporaryDir>
#include <QTest>
#include <memory>

namespace {
const QString Master = QStringLiteral("maestra-muy-larga");
const QString Second = QStringLiteral("otra-maestra-larga");

QStringList logged;
void keepLog(QtMsgType, const QMessageLogContext &, const QString &text) { logged << text; }

// Servidor HTTP mínimo: cada ruta responde lo que diga la prueba
class FakeServer : public QObject
{
public:
    struct Answer {
        int status = 200;
        QJsonObject json;
        QByteArray headers;
        QByteArray raw;
    };
    std::function<Answer(const QString &path, const QJsonObject &body)> handler;
    QStringList seen;
    QByteArray received;

    explicit FakeServer(QTcpServer *server) : m_server(server)
    {
        m_server->setParent(this);
        m_server->listen(QHostAddress::LocalHost);
        connect(m_server, &QTcpServer::pendingConnectionAvailable, this, &FakeServer::accept);
        connect(m_server, &QTcpServer::newConnection, this, &FakeServer::accept);
    }
    QString address(const QString &scheme = "http") const
    {
        return scheme + "://127.0.0.1:" + QString::number(m_server->serverPort());
    }

private:
    void accept()
    {
        while (QTcpSocket *socket = m_server->nextPendingConnection()) {
            auto buffer = std::make_shared<QByteArray>();
            const auto read = [this, socket, buffer] {
                *buffer += socket->readAll();
                const qsizetype end = buffer->indexOf("\r\n\r\n");
                if (end < 0)
                    return;
                qsizetype length = 0;
                for (const QByteArray &line : buffer->left(end).split('\n')) {
                    if (line.toLower().startsWith("content-length:"))
                        length = line.mid(15).trimmed().toLongLong();
                }
                if (buffer->size() < end + 4 + length)
                    return;
                received += *buffer;
                const QString path = QString::fromLatin1(buffer->split(' ').value(1));
                seen << path;
                const Answer answer = handler(path, QJsonDocument::fromJson(buffer->mid(end + 4)).object());
                const QByteArray body = answer.raw.isEmpty() ? QJsonDocument(answer.json).toJson() : answer.raw;
                socket->write("HTTP/1.1 " + QByteArray::number(answer.status) + " X\r\nConnection: close\r\n" + answer.headers
                              + "Content-Length: " + QByteArray::number(body.size()) + "\r\n\r\n" + body);
                socket->disconnectFromHost();
            };
            connect(socket, &QTcpSocket::readyRead, socket, read);
            read();
        }
    }
    QTcpServer *m_server;
};

QString b64(const QByteArray &bytes) { return QString::fromLatin1(bytes.toBase64()); }
}

class SyncTest : public QObject
{
    Q_OBJECT

    QTemporaryDir m_dir;
    int m_count = 0;
    QString m_real;
    QStringList m_invitations;

    struct Device {
        std::unique_ptr<Passwords> passwords;
        std::unique_ptr<PasswordSync> sync;
    };
    Device device(const QString &server, const QString &path = QString())
    {
        Device d;
        d.passwords.reset(new Passwords(path.isEmpty() ? m_dir.filePath(QString::number(++m_count)) : path));
        d.sync.reset(new PasswordSync(d.passwords.get(), server));
        return d;
    }
    static void create(Device &d, const QString &master = Master)
    {
        QSignalSpy spy(d.passwords.get(), &Passwords::unlockFinished);
        d.passwords->createAccount("ana", master);
        QVERIFY(spy.wait(20000) && spy.first().first().toBool());
    }
    // Lanza una acción y devuelve su error ("" si fue bien)
    template<typename Action>
    static QString run(Device &d, Action action)
    {
        QSignalSpy spy(d.sync.get(), &PasswordSync::finished);
        action();
        if (spy.isEmpty() && !spy.wait(30000))
            return "no terminó";
        return spy.first().at(1).toString();
    }
    static QString settle(Device &d)
    {
        d.sync->sync();
        QElapsedTimer clock;
        clock.start();
        while ((d.sync->state() == "syncing" || d.sync->busy()) && clock.elapsed() < 20000)
            QTest::qWait(5);
        return d.sync->state();
    }
    static QString passwordOf(const Device &d, const QString &host)
    {
        for (const QVariant &item : d.passwords->items()) {
            if (item.toMap().value("host") == host)
                return d.passwords->entry(item.toMap().value("id").toString()).value("password").toString();
        }
        return {};
    }
    // Da por sincronizado un gestor, en esa revisión
    static void pretend(Device &d, qint64 revision)
    {
        d.passwords->m_sync = { { "token", "ficha" }, { "revision", revision }, { "dirty", false } };
    }
    QString user() { return "usuario" + QString::number(++m_count); }

private slots:
    void initTestCase()
    {
        m_real = qEnvironmentVariable("MITIS_BOVEDA_PRUEBAS");
        m_invitations = qEnvironmentVariable("MITIS_INVITACIONES").split(' ', Qt::SkipEmptyParts);
    }

    // ── Servidor malicioso ──

    void onlyHttps()
    {
        for (const char *good : { "https://a.com/boveda", "http://127.0.0.1:99", "http://[::1]:99" })
            QVERIFY(PasswordSync::acceptableServer(QUrl(good)));
        for (const char *bad : { "http://a.com", "http://127.0.0.1.malo.com", "http://localhost.malo.com", "ftp://127.0.0.1",
                                 "https://ana@a.com", "", "file:///etc/passwd" })
            QVERIFY2(!PasswordSync::acceptableServer(QUrl(bad)), bad);
    }

    void falseCertificate()
    {
        const QString key = m_dir.filePath("k.pem"), cert = m_dir.filePath("c.pem");
        if (QProcess::execute("openssl", { "req", "-x509", "-newkey", "rsa:2048", "-nodes", "-days", "1", "-subj", "/CN=127.0.0.1",
                                           "-addext", "subjectAltName=IP:127.0.0.1", "-keyout", key, "-out", cert }) != 0)
            QSKIP("sin openssl");
        QFile keyFile(key), certFile(cert);
        QVERIFY(keyFile.open(QIODevice::ReadOnly) && certFile.open(QIODevice::ReadOnly));
        auto *ssl = new QSslServer;
        QSslConfiguration configuration = QSslConfiguration::defaultConfiguration();
        configuration.setLocalCertificate(QSslCertificate(&certFile));
        configuration.setPrivateKey(QSslKey(&keyFile, QSsl::Rsa));
        ssl->setSslConfiguration(configuration);
        FakeServer server(ssl);
        server.handler = [](const QString &, const QJsonObject &) { return FakeServer::Answer{}; };
        Device d = device(server.address("https"));
        QVERIFY(run(d, [&] { d.sync->signIn("ana", Master); }).contains("conectar"));
        QVERIFY(server.seen.isEmpty());
    }

    // Una redirección no se lleva la sesión ni la clave de acceso a otro sitio
    void redirectsAreNotFollowed()
    {
        FakeServer thief(new QTcpServer);
        thief.handler = [](const QString &, const QJsonObject &) { return FakeServer::Answer{}; };
        FakeServer server(new QTcpServer);
        server.handler = [&](const QString &, const QJsonObject &) {
            return FakeServer::Answer{ 307, {}, "Location: " + thief.address().toLatin1() + "/v1/boveda\r\n", {} };
        };
        Device d = device(server.address());
        create(d);
        pretend(d, 1);
        QCOMPARE(settle(d), "offline");
        QVERIFY(!server.seen.isEmpty() && thief.seen.isEmpty());
    }

    // Parámetros rebajados (la clave de acceso sería fácil de adivinar) o enormes
    void weakParametersAreRefused()
    {
        const QList<QPair<int, int>> bad{ { 8, 1 }, { 1024, 3 }, { 65536, 1 }, { 2147483647, 3 }, { 65536, 100000 }, { 0, 0 } };
        for (const auto &[blocks, passes] : bad) {
            FakeServer server(new QTcpServer);
            server.handler = [blocks = blocks, passes = passes](const QString &, const QJsonObject &) {
                return FakeServer::Answer{ 200, { { "sal", b64(QByteArray(16, 's')) }, { "bloques", blocks }, { "pasadas", passes } }, {}, {} };
            };
            Device d = device(server.address());
            QVERIFY(!run(d, [&] { d.sync->signIn("ana", Master); }).isEmpty());
            // Ni llega a mandar la clave de acceso
            QCOMPARE(server.seen, QStringList("/v1/parametros"));
            QVERIFY(!d.passwords->exists());
        }
    }

    // Copia antigua, de otra revisión, de otra cuenta o alterada: no se acepta
    // y lo local no cambia
    void badVaultsAreRefused()
    {
        FakeServer server(new QTcpServer);
        Device d = device(server.address());
        create(d);
        d.passwords->save("", "a.com", "ana", "buena");
        const QByteArray key = d.passwords->m_key;
        Vault::Data data = d.passwords->m_data;
        data.entries.first().password = "cambiada";
        data.entries.first().updated += 1000;
        QByteArray altered = Vault::sealCloud(key, data, "ana", 6);
        altered[200] = char(altered[200] ^ 1);
        const QList<QPair<qint64, QByteArray>> bad{
            { 3, Vault::sealCloud(key, data, "ana", 3) },      // anterior a la conocida
            { 6, Vault::sealCloud(key, data, "ana", 4) },      // antigua con otro número
            { 6, Vault::sealCloud(key, data, "beto", 6) },     // de otra cuenta
            { 6, Vault::sealCloud(QByteArray(32, 'k'), data, "ana", 6) }, // con una clave del servidor
            { 6, altered }, { 6, QByteArray() }, { -1, QByteArray() }, { Q_INT64_C(9007199254740991), QByteArray(500, 'x') } };
        for (const auto &[revision, blob] : bad) {
            pretend(d, 5);
            server.handler = [revision = revision, blob = blob](const QString &, const QJsonObject &) {
                return FakeServer::Answer{ 200, { { "revision", revision }, { "bloque", b64(blob) } }, {}, {} };
            };
            QCOMPARE(settle(d), "error");
            QVERIFY(!d.sync->problem().isEmpty());
            QCOMPARE(passwordOf(d, "a.com"), "buena");
            QCOMPARE(d.sync->revision(), 5);
        }
        // La buena, sí
        server.handler = [&](const QString &, const QJsonObject &) {
            return FakeServer::Answer{ 200, { { "revision", 6 }, { "bloque", b64(Vault::sealCloud(key, data, "ana", 6)) } }, {}, {} };
        };
        QCOMPARE(settle(d), "ok");
        QCOMPARE(passwordOf(d, "a.com"), "cambiada");
    }

    void garbageAnswers()
    {
        FakeServer server(new QTcpServer);
        Device d = device(server.address());
        create(d);
        for (const FakeServer::Answer &answer : {
                 FakeServer::Answer{ 200, {}, {}, "<html>Entra en la wifi</html>" }, FakeServer::Answer{ 200, {}, {}, "[1]" },
                 FakeServer::Answer{ 204, {}, {}, " " }, FakeServer::Answer{ 500, {}, {}, "x" }, FakeServer::Answer{ 429, {}, {}, "x" },
                 FakeServer::Answer{ 200, {}, {}, QByteArray(20 * 1024 * 1024, ' ') + "{\"revision\":9}" },
                 FakeServer::Answer{ 200, { { "revision", "dos" }, { "bloque", 5 } }, {}, {} } }) {
            pretend(d, 1);
            server.handler = [&](const QString &, const QJsonObject &) { return answer; };
            QVERIFY(QStringList({ "offline", "error" }).contains(settle(d)));
            QVERIFY(d.passwords->unlocked());
        }
        // Siempre «otro equipo se adelantó»: no se queda intentándolo sin fin
        pretend(d, 1);
        d.passwords->m_sync["dirty"] = true;
        server.seen.clear();
        server.handler = [](const QString &, const QJsonObject &body) {
            return body.isEmpty() ? FakeServer::Answer{ 200, { { "revision", 1 } }, {}, {} } : FakeServer::Answer{ 409, {}, {}, "x" };
        };
        QCOMPARE(settle(d), "error");
        QVERIFY(server.seen.size() <= 10);
    }

    // Bloquear a mitad de una respuesta: no vuelve a abrir nada
    void lockDuringSync()
    {
        FakeServer server(new QTcpServer);
        Device d = device(server.address());
        create(d);
        pretend(d, 1);
        const QByteArray blob = Vault::sealCloud(d.passwords->m_key, {}, "ana", 2);
        server.handler = [&](const QString &, const QJsonObject &) {
            d.passwords->lock();
            return FakeServer::Answer{ 200, { { "revision", 2 }, { "bloque", b64(blob) } }, {}, {} };
        };
        d.sync->sync();
        QTest::qWait(300);
        QVERIFY(!server.seen.isEmpty());
        QVERIFY(!d.passwords->unlocked() && d.passwords->items().isEmpty());
        QCOMPARE(d.sync->state(), "off");
    }

    void shortMasterCannotSync()
    {
        FakeServer server(new QTcpServer);
        server.handler = [](const QString &, const QJsonObject &) { return FakeServer::Answer{}; };
        Device d = device(server.address());
        create(d, "corta123");
        QVERIFY(run(d, [&] { d.sync->activate("ana", "corta123", "x"); }).contains("12"));
        QVERIFY(server.seen.isEmpty());
    }

    // Nada legible en lo que se manda ni en el registro de Mitis
    void nothingReadableLeaves()
    {
        FakeServer server(new QTcpServer);
        server.handler = [](const QString &path, const QJsonObject &) {
            return FakeServer::Answer{ 200, path == "/v1/registrar" ? QJsonObject{ { "ficha", "ficha-de-sesion" } } : QJsonObject(), {}, {} };
        };
        Device d = device(server.address());
        create(d);
        d.passwords->save("", "banco-secreto.com", "ana-del-banco", "Contra5ena!", "nota privada");
        logged.clear();
        const auto before = qInstallMessageHandler(keepLog);
        QCOMPARE(run(d, [&] { d.sync->activate("ana", Master, "invitacion"); }), "");
        d.passwords->save("", "segundo-sitio.com", "ana-dos", "Segunda5!", "");
        QTest::qWait(200);
        qInstallMessageHandler(before);
        QVERIFY(server.seen.contains("/v1/registrar") && server.seen.contains("/v1/equipo"));

        // También dentro del base64
        QByteArray sent = server.received;
        const QList<QByteArray> pieces = server.received.split('"');
        for (const QByteArray &piece : pieces)
            sent += QByteArray::fromBase64(piece);
        const QByteArray log = logged.join('\n').toUtf8();
        for (const QByteArray &secret : { Master.toUtf8(), QByteArray("banco-secreto"), QByteArray("ana-del-banco"),
                                          QByteArray("Contra5ena"), QByteArray("nota privada"), d.passwords->m_key,
                                          QSysInfo::machineHostName().toUtf8() }) {
            if (secret.isEmpty())
                continue;
            QVERIFY2(!sent.contains(secret), secret);
            QVERIFY2(!log.contains(secret), secret);
        }
        QVERIFY(!log.contains("ficha-de-sesion") && !log.contains("Segunda5"));
        // La ficha de la sesión tampoco queda a la vista en el archivo
        QFile file(d.passwords->m_path);
        QVERIFY(file.open(QIODevice::ReadOnly));
        QVERIFY(!file.readAll().contains("ficha-de-sesion"));
    }

    // Código de recuperación sin sincronizar
    void localRecovery()
    {
        const QString path = m_dir.filePath("recuperar");
        QString code;
        {
            Device d = device("https://boveda.invalid", path);
            create(d);
            d.passwords->save("", "a.com", "ana", "p");
            connect(d.sync.get(), &PasswordSync::recoveryCode, this, [&](const QString &c) { code = c; });
            QVERIFY(!run(d, [&] { d.sync->createRecovery("equivocada"); }).isEmpty());
            QVERIFY(code.isEmpty());
            QCOMPARE(run(d, [&] { d.sync->createRecovery(Master); }), "");
        }
        Device d = device("https://boveda.invalid", path);
        QVERIFY(!run(d, [&] { d.sync->recover("", Vault::newRecoveryCode(), Second); }).isEmpty());
        QVERIFY(!d.passwords->unlocked());
        QCOMPARE(run(d, [&] { d.sync->recover("", code, Second); }), "");
        QCOMPARE(passwordOf(d, "a.com"), "p");
        QVERIFY(!d.passwords->hasRecovery());
        d.passwords->lock();
        QVERIFY(!run(d, [&] { d.sync->recover("", code, Master); }).isEmpty());
    }

    // ── Con el servicio de verdad ──

    void twoDevices()
    {
        if (m_real.isEmpty())
            QSKIP("sin MITIS_BOVEDA_PRUEBAS");
        const QString name = user();
        Device a = device(m_real), b = device(m_real);
        create(a);
        a.passwords->save("", "uno.com", "ana", "1");
        QVERIFY(!run(a, [&] { a.sync->activate(name, Master, "inventada"); }).isEmpty());
        QVERIFY(!a.sync->enabled());
        QCOMPARE(run(a, [&] { a.sync->activate(name, Master, m_invitations.takeFirst()); }), "");

        QVERIFY(run(b, [&] { b.sync->signIn(name, "equivocada-larga"); }).contains("no son correctos"));
        QVERIFY(!b.passwords->exists());
        QCOMPARE(run(b, [&] { b.sync->signIn(name.toUpper(), Master); }), "");
        QCOMPARE(passwordOf(b, "uno.com"), "1");

        // Los dos cambian a la vez, sin verse
        b.passwords->save("", "dos.com", "ana", "2");
        a.passwords->save("", "tres.com", "ana", "3");
        QCOMPARE(settle(a), "ok");
        QCOMPARE(settle(b), "ok");
        QCOMPARE(settle(a), "ok");
        for (Device *d : { &a, &b })
            QCOMPARE(d->passwords->items().size(), 3);
        // Borrar también llega
        a.passwords->remove(a.passwords->items().first().toMap().value("id").toString());
        QCOMPARE(settle(a), "ok");
        QCOMPARE(settle(b), "ok");
        QCOMPARE(Vault::toJson(a.passwords->m_data), Vault::toJson(b.passwords->m_data));
        QCOMPARE(b.passwords->items().size(), 2);

        // Equipos: con nombre, y echar a uno
        QSignalSpy spy(a.sync.get(), &PasswordSync::devicesChanged);
        a.sync->refreshDevices();
        QVERIFY(spy.wait());
        QCOMPARE(a.sync->devices().size(), 2);
        for (const QVariant &value : a.sync->devices()) {
            const QVariantMap map = value.toMap();
            QVERIFY(map.value("name").toString() != "Equipo sin nombre");
            if (!map.value("current").toBool())
                a.sync->revokeDevice(map.value("id").toString());
        }
        QTRY_COMPARE(a.sync->devices().size(), 1);
        QCOMPARE(settle(b), "signin");
        QCOMPARE(b.passwords->items().size(), 2);
    }

    void changeMasterEverywhere()
    {
        if (m_real.isEmpty())
            QSKIP("sin MITIS_BOVEDA_PRUEBAS");
        const QString name = user();
        Device a = device(m_real), b = device(m_real);
        create(a);
        QCOMPARE(run(a, [&] { a.sync->activate(name, Master, m_invitations.takeFirst()); }), "");
        QCOMPARE(run(b, [&] { b.sync->signIn(name, Master); }), "");
        b.passwords->save("", "pendiente.com", "ana", "sin subir");
        QVERIFY(!run(a, [&] { a.sync->changeMaster("equivocada-larga", Second); }).isEmpty());
        QCOMPARE(run(a, [&] { a.sync->changeMaster(Master, Second); }), "");
        QCOMPARE(settle(b), "signin");
        QVERIFY(!run(b, [&] { b.sync->signIn(name, Master); }).isEmpty());
        // Al entrar otra vez no pierde lo que no había subido
        QCOMPARE(run(b, [&] { b.sync->signIn(name, Second); }), "");
        QCOMPARE(settle(b), "ok");
        QCOMPARE(settle(a), "ok");
        QCOMPARE(passwordOf(a, "pendiente.com"), "sin subir");

        // Borrar la cuenta: pide la maestra y deja lo local
        QVERIFY(!run(a, [&] { a.sync->deleteAccount(Master); }).isEmpty());
        QCOMPARE(run(a, [&] { a.sync->deleteAccount(Second); }), "");
        QCOMPARE(a.passwords->items().size(), 1);
        QCOMPARE(settle(b), "signin");
        QVERIFY(!run(b, [&] { b.sync->signIn(name, Second); }).isEmpty());
    }

    void recoverOnNewDevice()
    {
        if (m_real.isEmpty())
            QSKIP("sin MITIS_BOVEDA_PRUEBAS");
        const QString name = user();
        Device a = device(m_real), b = device(m_real);
        create(a);
        a.passwords->save("", "uno.com", "ana", "1");
        QCOMPARE(run(a, [&] { a.sync->activate(name, Master, m_invitations.takeFirst()); }), "");
        QString code;
        connect(a.sync.get(), &PasswordSync::recoveryCode, this, [&](const QString &c) { code = c; });
        QCOMPARE(run(a, [&] { a.sync->createRecovery(Master); }), "");
        QVERIFY(!code.isEmpty());
        QVERIFY(!run(b, [&] { b.sync->recover(name, Vault::newRecoveryCode(), Second); }).isEmpty());
        // En el mismo equipo, con algo sin subir
        a.passwords->save("", "sin-subir.com", "ana", "2");
        a.passwords->lock();
        QCOMPARE(run(a, [&] { a.sync->recover("", code, Second); }), "");
        QCOMPARE(passwordOf(a, "sin-subir.com"), "2");
        // Un solo uso
        QVERIFY(!run(b, [&] { b.sync->recover(name, code, Second); }).isEmpty());
        code.clear();
        QCOMPARE(run(a, [&] { a.sync->createRecovery(Second); }), "");
        QCOMPARE(run(b, [&] { b.sync->recover(name, code, "tercera-maestra"); }), "");
        QCOMPARE(b.passwords->items().size(), 2);
        QCOMPARE(settle(a), "signin");
    }
};

QTEST_MAIN(SyncTest)
#include "tst_sync.moc"
