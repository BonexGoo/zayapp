#pragma once
// bx261217. Qt6 POST with one allowlisted response header. The ordinary
// Platform::Utility::SendRequest callback exposes just the body and status.
#include <functional>
#include <string>

using ZayRevisionCallback = std::function<void(int, const std::string&, const std::string&)>;
#if defined(ZAY_TEST_REVISION)
void QaPostRevision(const char*, const char*, const char*, ZayRevisionCallback);
#elif defined(BOSS_PLATFORM_QT6) && !BOSS_WASM
#include <QtNetwork/QNetworkAccessManager>
#include <QtNetwork/QNetworkReply>
#include <QtCore/QTimer>
#endif

namespace ZayNodeSnapshot
{
    inline bool PostRevision(const std::string& url, const std::string& form,
        const std::string& proof, ZayRevisionCallback done)
    {
        if(url.compare(0, 8, "https://") != 0 || url.find_first_of("?#@\\\r\n\t ") != std::string::npos)
            return false;
#if defined(ZAY_TEST_REVISION)
        QaPostRevision(url.c_str(), form.c_str(), proof.c_str(), std::move(done));
        return true;
#elif defined(BOSS_PLATFORM_QT6) && !BOSS_WASM
        const QUrl target = QUrl::fromEncoded(QByteArray(url.c_str()), QUrl::StrictMode);
        if(!target.isValid() || target.host().isEmpty() || !target.userInfo().isEmpty()) return false;
        QNetworkRequest req(target);
        req.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::ManualRedirectPolicy);
        req.setAttribute(QNetworkRequest::CookieLoadControlAttribute, QNetworkRequest::Manual);
        req.setAttribute(QNetworkRequest::CookieSaveControlAttribute, QNetworkRequest::Manual);
        req.setRawHeader("Content-Type", "application/x-www-form-urlencoded; charset=UTF-8");
        req.setRawHeader("Message-Type", "application/json");
        req.setRawHeader("Cache-Control", "no-cache");
        req.setRawHeader("X-K1-Detail", QByteArray(proof.c_str()));
        auto* manager = new QNetworkAccessManager();
        auto* reply = manager->post(req, QByteArray(form.c_str()));
        constexpr qint64 limit = 4 * 1024 * 1024;
        QObject::connect(reply, &QIODevice::readyRead, reply, [reply] {
            if(reply->bytesAvailable() > limit && !reply->isFinished()) reply->abort();
        });
        QTimer::singleShot(10000, reply, [reply] { if(!reply->isFinished()) reply->abort(); });
        QObject::connect(reply, &QNetworkReply::finished, reply, [reply, manager, done] {
            const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
            const bool ok = status == 200 && reply->error() == QNetworkReply::NoError &&
                reply->bytesAvailable() <= limit;
            const auto data = ok ? reply->readAll() : QByteArray();
            const auto rev = reply->rawHeader("X-K1-Order-Revision").trimmed();
            manager->deleteLater();
            done(status, data.toStdString(), rev.toStdString());
        });
        return true;
#else
        (void) form; (void) proof; (void) done;
        return false;
#endif
    }
}
