// Páginas maliciosas contra assets/scripts/passwords.js, en el motor de verdad
// e inyectado como lo hace BrowserProfile.qml
#include <QFile>
#include <QSignalSpy>
#include <QTest>
#include <QWebEnginePage>
#include <QWebEngineProfile>
#include <QWebEngineScript>
#include <QWebEngineScriptCollection>

namespace {
const QString Prefix = QStringLiteral("mitis:pw:clave-secreta ");

class Page : public QWebEnginePage
{
public:
    using QWebEnginePage::QWebEnginePage;
    QStringList events;  // avisos con la clave buena
    QStringList console; // todo lo demás

protected:
    void javaScriptConsoleMessage(JavaScriptConsoleMessageLevel, const QString &message, int, const QString &) override
    {
        (message.startsWith(Prefix) ? events : console) << message;
    }
};
}

class PagesTest : public QObject
{
    Q_OBJECT

    QWebEngineProfile m_profile; // sin disco

    static QVariant eval(QWebEnginePage &page, const QString &code, quint32 world = QWebEngineScript::MainWorld)
    {
        QVariant result;
        bool done = false;
        page.runJavaScript(code, world, [&](const QVariant &value) { result = value; done = true; });
        [&] { QTRY_VERIFY_WITH_TIMEOUT(done, 10000); }();
        return result;
    }
    static void load(Page &page, const QString &html, const QString &url = "https://banco.com/entrar")
    {
        QSignalSpy spy(&page, &QWebEnginePage::loadFinished);
        page.setHtml(html, QUrl(url));
        QVERIFY(spy.wait(20000));
    }
    static QVariant fill(Page &page, const QString &address)
    {
        return eval(page, "window.__mitisPasswords.fill('ana', 'SECRETA', '" + address + "')", QWebEngineScript::ApplicationWorld);
    }

    // Sin ventana, el motor cambia el foco pero no lo avisa: el aviso lo da la prueba
    static void focus(QWebEnginePage &page, const QString &root = "document")
    {
        eval(page, "{ const p = " + root + ".getElementById('p'); p.focus();"
                   " p.dispatchEvent(new FocusEvent('focusin', { bubbles: true })); }");
    }

private slots:
    void initTestCase()
    {
        QWebEngineScript token;
        token.setName("token");
        token.setSourceCode("window.__mitisPwToken = \"clave-secreta\";");
        token.setInjectionPoint(QWebEngineScript::DocumentCreation);
        token.setWorldId(QWebEngineScript::ApplicationWorld);
        m_profile.scripts()->insert(token);
        QFile file(MITIS_SCRIPTS "/passwords.js");
        QVERIFY(file.open(QIODevice::ReadOnly));
        QWebEngineScript script;
        script.setName("passwords");
        script.setSourceCode(QString::fromUtf8(file.readAll()));
        script.setInjectionPoint(QWebEngineScript::DocumentReady);
        script.setWorldId(QWebEngineScript::ApplicationWorld);
        m_profile.scripts()->insert(script);
    }

    void fillsItsOwnPage()
    {
        Page page(&m_profile);
        load(page, "<form><input name=user><input type=password id=p></form>");
        focus(page);
        QTRY_VERIFY(!page.events.isEmpty());
        QCOMPARE(fill(page, "https://banco.com/otra?x=1").toBool(), true);
        QCOMPARE(eval(page, "document.getElementById('p').value").toString(), "SECRETA");
    }

    // La página cambió entre elegir la contraseña y rellenarla
    void doesNotFillAnotherPage()
    {
        Page page(&m_profile);
        load(page, "<form><input name=user><input type=password id=p></form>", "https://malo.net/");
        focus(page);
        QTRY_VERIFY(!page.events.isEmpty());
        for (const char *address : { "https://banco.com/", "http://malo.net/", "https://malo.net:444/", "https://malo.net.co/", "", "x" })
            QCOMPARE(fill(page, address).toBool(), false);
        QCOMPARE(eval(page, "document.getElementById('p').value + document.forms[0].user.value").toString(), "");
    }

    // La página no ve la clave de los avisos ni las funciones de Mitis
    void pageSeesNothing()
    {
        Page page(&m_profile);
        load(page, R"(<script>
            const original = console.debug;
            window.caught = [];
            for (const name of ["log", "debug", "info"])
                console[name] = (...args) => { window.caught.push(args.join(" ")); };
            JSON.stringify = value => { window.caught.push(String(value)); return "{}"; };
        </script><form><input name=user><input type=password id=p></form>)");
        focus(page);
        QTRY_VERIFY(!page.events.isEmpty());
        QCOMPARE(eval(page, "typeof window.__mitisPwToken + typeof window.__mitisPasswords").toString(), "undefinedundefined");
        QCOMPARE(eval(page, "window.caught.length").toInt(), 0);
    }

    // Avisos inventados: sin la clave no son de Mitis
    void forgedNotices()
    {
        Page page(&m_profile);
        load(page, R"(<script>
            window.__mitisPwToken = "inventada";
            console.debug('mitis:pw:inventada submit {"username":"x","password":"y"}');
            console.debug('mitis:pw: submit {"username":"x","password":"y"}');
            console.debug('mitis:pw:undefined focus {"kind":"password"}');
        </script>)");
        QTRY_COMPARE(page.console.size(), 3);
        QVERIFY(page.events.isEmpty());
        QCOMPARE(eval(page, "window.__mitisPwToken", QWebEngineScript::ApplicationWorld).toString(), "clave-secreta");
    }

    // Elementos con los nombres de Mitis («DOM clobbering»): no dan nada a la página
    void clobbering()
    {
        Page page(&m_profile);
        load(page, "<form id=__mitisPasswords><input name=fill></form><a id=__mitisPwToken href=x></a>"
                   "<form><input name=user><input type=password id=p></form>");
        QCOMPARE(eval(page, "window.__mitisPwToken", QWebEngineScript::ApplicationWorld).toString(), "clave-secreta");
        focus(page);
        QTest::qWait(200);
        for (const QString &text : std::as_const(page.console))
            QVERIFY(!text.contains("clave-secreta"));
    }

    // Un marco de otro sitio (anuncio) no avisa ni recibe nada
    void foreignFrames()
    {
        Page page(&m_profile);
        load(page, "<iframe id=f srcdoc=\"<form><input name=user><input type=password id=p autofocus></form>\"></iframe>");
        QTRY_VERIFY(eval(page, "!!document.getElementById('f').contentDocument.getElementById('p')").toBool());
        focus(page, "document.getElementById('f').contentDocument");
        QTest::qWait(300);
        QVERIFY(page.events.isEmpty());
        QCOMPARE(fill(page, "https://banco.com/").toBool(), false);
        QCOMPARE(eval(page, "document.getElementById('f').contentDocument.getElementById('p').value").toString(), "");
    }
};

QTEST_MAIN(PagesTest)
#include "tst_pages.moc"
