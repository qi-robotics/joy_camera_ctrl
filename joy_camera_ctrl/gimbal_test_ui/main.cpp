#include <QApplication>
#include <QMainWindow>
#include <QWidget>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QFormLayout>
#include <QGroupBox>
#include <QLabel>
#include <QSpinBox>
#include <QDoubleSpinBox>
#include <QPushButton>
#include <QLineEdit>
#include <QTextEdit>
#include <QNetworkAccessManager>
#include <QNetworkRequest>
#include <QNetworkReply>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTimer>
#include <QMessageBox>
#include <QSplitter>
#include <QTcpServer>
#include <QTcpSocket>
#include <QPixmap>

class GimbalTestWindow : public QMainWindow {
    Q_OBJECT

public:
    GimbalTestWindow(QWidget *parent = nullptr) : QMainWindow(parent) {
        setWindowTitle("云台姿态控制测试工具");
        resize(640, 800);

        auto *central = new QWidget(this);
        auto *mainLayout = new QVBoxLayout(central);
        setCentralWidget(central);

        // --- 服务器配置 ---
        auto *serverGroup = new QGroupBox("服务器配置");
        auto *serverLayout = new QFormLayout();
        hostEdit_ = new QLineEdit("192.168.80.1");
        portSpin_ = new QSpinBox();
        portSpin_->setRange(1, 65535);
        portSpin_->setValue(8080);
        serverLayout->addRow("主机:", hostEdit_);
        serverLayout->addRow("端口:", portSpin_);
        serverGroup->setLayout(serverLayout);
        mainLayout->addWidget(serverGroup);

        // --- 姿态角度控制 ---
        auto *angleGroup = new QGroupBox("调整位姿 (POST /gimbal/move)");
        auto *angleLayout = new QVBoxLayout();

        auto *inputRow = new QHBoxLayout();
        auto *yawLabel = new QLabel("Yaw (°):");
        yawSpin_ = new QDoubleSpinBox();
        yawSpin_->setRange(-360.0, 360.0);
        yawSpin_->setDecimals(2);
        yawSpin_->setSingleStep(5.0);
        yawSpin_->setValue(0.0);

        auto *pitchLabel = new QLabel("Pitch (°):");
        pitchSpin_ = new QDoubleSpinBox();
        pitchSpin_->setRange(-360.0, 360.0);
        pitchSpin_->setDecimals(2);
        pitchSpin_->setSingleStep(5.0);
        pitchSpin_->setValue(0.0);

        auto *focalLabel = new QLabel("Focal:");
        focalSpin_ = new QSpinBox();
        focalSpin_->setRange(0, 255);
        focalSpin_->setValue(1);
        focalSpin_->setSuffix("x");

        inputRow->addWidget(yawLabel);
        inputRow->addWidget(yawSpin_);
        inputRow->addWidget(pitchLabel);
        inputRow->addWidget(pitchSpin_);
        inputRow->addWidget(focalLabel);
        inputRow->addWidget(focalSpin_);
        angleLayout->addLayout(inputRow);

        // 快捷按钮行
        auto *quickRow = new QHBoxLayout();
        auto *btnYawLeft = new QPushButton("Yaw -30°");
        auto *btnYawRight = new QPushButton("Yaw +30°");
        auto *btnPitchUp = new QPushButton("Pitch +30°");
        auto *btnPitchDown = new QPushButton("Pitch -30°");
        auto *btnYawOnly = new QPushButton("仅发 Yaw");
        auto *btnPitchOnly = new QPushButton("仅发 Pitch");

        connect(btnYawLeft, &QPushButton::clicked, [this]() {
            yawSpin_->setValue(yawSpin_->value() - 30.0);
            sendAngle(false, true);
        });
        connect(btnYawRight, &QPushButton::clicked, [this]() {
            yawSpin_->setValue(yawSpin_->value() + 30.0);
            sendAngle(false, true);
        });
        connect(btnPitchUp, &QPushButton::clicked, [this]() {
            pitchSpin_->setValue(pitchSpin_->value() + 30.0);
            sendAngle(true, false);
        });
        connect(btnPitchDown, &QPushButton::clicked, [this]() {
            pitchSpin_->setValue(pitchSpin_->value() - 30.0);
            sendAngle(true, false);
        });
        connect(btnYawOnly, &QPushButton::clicked, [this]() {
            sendAngle(false, true);
        });
        connect(btnPitchOnly, &QPushButton::clicked, [this]() {
            sendAngle(true, false);
        });

        quickRow->addWidget(btnYawLeft);
        quickRow->addWidget(btnYawRight);
        quickRow->addWidget(btnPitchUp);
        quickRow->addWidget(btnPitchDown);
        quickRow->addWidget(btnYawOnly);
        quickRow->addWidget(btnPitchOnly);
        angleLayout->addLayout(quickRow);

        auto *sendAngleBtn = new QPushButton("发送姿态角度");
        sendAngleBtn->setStyleSheet("QPushButton { background-color: #4CAF50; color: white; font-size: 14px; padding: 8px; }");
        connect(sendAngleBtn, &QPushButton::clicked, [this]() { sendAngle(false, false); });
        angleLayout->addWidget(sendAngleBtn);

        angleGroup->setLayout(angleLayout);
        mainLayout->addWidget(angleGroup);

        // --- 快捷操作 ---
        auto *actionGroup = new QGroupBox("快捷操作");
        auto *actionLayout = new QHBoxLayout();

        auto *centerBtn = new QPushButton("回中");
        centerBtn->setStyleSheet("QPushButton { background-color: #2196F3; color: white; font-size: 13px; padding: 6px; }");
        auto *visCaptureBtn = new QPushButton("可见光截帧");
        visCaptureBtn->setStyleSheet("QPushButton { background-color: #E91E63; color: white; font-size: 13px; padding: 6px; }");
        auto *irCaptureBtn = new QPushButton("热成像截帧");
        irCaptureBtn->setStyleSheet("QPushButton { background-color: #9C27B0; color: white; font-size: 13px; padding: 6px; }");
        auto *poseBtn = new QPushButton("获取位姿");
        poseBtn->setStyleSheet("QPushButton { background-color: #009688; color: white; font-size: 13px; padding: 6px; }");

        connect(centerBtn, &QPushButton::clicked, this, &GimbalTestWindow::sendCenter);
        connect(visCaptureBtn, &QPushButton::clicked, this, [this]() { sendCapture("visible"); });
        connect(irCaptureBtn, &QPushButton::clicked, this, [this]() { sendCapture("infrared"); });
        connect(poseBtn, &QPushButton::clicked, this, &GimbalTestWindow::sendGetPose);

        actionLayout->addWidget(centerBtn);
        actionLayout->addWidget(visCaptureBtn);
        actionLayout->addWidget(irCaptureBtn);
        actionLayout->addWidget(poseBtn);
        actionGroup->setLayout(actionLayout);
        mainLayout->addWidget(actionGroup);

        // --- 实时位姿显示 ---
        auto *attitudeGroup = new QGroupBox("实时位姿 (接收 HTTP POST)");
        auto *attitudeLayout = new QFormLayout();

        listenPortSpin_ = new QSpinBox();
        listenPortSpin_->setRange(1, 65535);
        listenPortSpin_->setValue(9000);

        auto *startListenBtn = new QPushButton("开始监听");
        startListenBtn->setStyleSheet("QPushButton { background-color: #9C27B0; color: white; padding: 4px; }");
        connect(startListenBtn, &QPushButton::clicked, this, &GimbalTestWindow::startAttitudeListener);

        auto *listenRow = new QHBoxLayout();
        auto *listenLabel = new QLabel("监听端口:");
        listenRow->addWidget(listenLabel);
        listenRow->addWidget(listenPortSpin_);
        listenRow->addWidget(startListenBtn);
        attitudeLayout->addRow(listenRow);

        attitudeYawLabel_ = new QLabel("--");
        attitudeYawLabel_->setStyleSheet("QLabel { font-size: 16px; font-weight: bold; color: #1565C0; }");
        attitudePitchLabel_ = new QLabel("--");
        attitudePitchLabel_->setStyleSheet("QLabel { font-size: 16px; font-weight: bold; color: #2E7D32; }");
        attitudeRollLabel_ = new QLabel("--");
        attitudeRollLabel_->setStyleSheet("QLabel { font-size: 16px; font-weight: bold; color: #E65100; }");
        focalLengthLabel_ = new QLabel("--");
        focalLengthLabel_->setStyleSheet("QLabel { font-size: 16px; font-weight: bold; color: #7B1FA2; }");
        attitudeTimeLabel_ = new QLabel("--");
        attitudeTimeLabel_->setStyleSheet("QLabel { font-size: 12px; color: #666; }");

        attitudeLayout->addRow("Yaw:", attitudeYawLabel_);
        attitudeLayout->addRow("Pitch:", attitudePitchLabel_);
        attitudeLayout->addRow("Roll:", attitudeRollLabel_);
        attitudeLayout->addRow("Focal Length:", focalLengthLabel_);
        attitudeLayout->addRow("更新时间:", attitudeTimeLabel_);

        attitudeGroup->setLayout(attitudeLayout);
        mainLayout->addWidget(attitudeGroup);

        // --- 截帧图片显示 ---
        auto *imageGroup = new QGroupBox("截帧图片 (监听端口 9001)");
        auto *imageLayout = new QVBoxLayout();
        captureImageLabel_ = new QLabel("暂无图片");
        captureImageLabel_->setAlignment(Qt::AlignCenter);
        captureImageLabel_->setMinimumHeight(200);
        captureImageLabel_->setStyleSheet("QLabel { background-color: #222; color: #999; font-size: 14px; border: 1px solid #555; }");
        captureInfoLabel_ = new QLabel("");
        captureInfoLabel_->setStyleSheet("QLabel { font-size: 11px; color: #666; }");
        captureInfoLabel_->setWordWrap(true);
        imageLayout->addWidget(captureImageLabel_, 1);
        imageLayout->addWidget(captureInfoLabel_);
        imageGroup->setLayout(imageLayout);
        mainLayout->addWidget(imageGroup, 1);

        // --- 日志输出 ---
        auto *logGroup = new QGroupBox("日志");
        auto *logLayout = new QVBoxLayout();
        logEdit_ = new QTextEdit();
        logEdit_->setReadOnly(true);
        logEdit_->setStyleSheet("QTextEdit { font-family: monospace; font-size: 12px; }");
        auto *clearLogBtn = new QPushButton("清空日志");
        connect(clearLogBtn, &QPushButton::clicked, logEdit_, &QTextEdit::clear);
        logLayout->addWidget(logEdit_);
        logLayout->addWidget(clearLogBtn);
        logGroup->setLayout(logLayout);
        mainLayout->addWidget(logGroup, 1);

        // Network manager
        netMgr_ = new QNetworkAccessManager(this);

        // 启动截帧通知监听 (端口9001)
        startCaptureListener();

        log("就绪。请确认服务器地址和端口后开始测试。");
    }

private:
    QLineEdit *hostEdit_;
    QSpinBox *portSpin_;
    QDoubleSpinBox *yawSpin_;
    QDoubleSpinBox *pitchSpin_;
    QSpinBox *focalSpin_;
    QTextEdit *logEdit_;
    QNetworkAccessManager *netMgr_;

    // 位姿接收
    QSpinBox *listenPortSpin_;
    QLabel *attitudeYawLabel_;
    QLabel *attitudePitchLabel_;
    QLabel *attitudeRollLabel_;
    QLabel *focalLengthLabel_;
    QLabel *attitudeTimeLabel_;
    QTcpServer *attitudeServer_ = nullptr;

    // 截帧图片
    QLabel *captureImageLabel_;
    QLabel *captureInfoLabel_;
    QTcpServer *captureServer_ = nullptr;

    void log(const QString &msg) {
        QString timestamp = QTime::currentTime().toString("HH:mm:ss.zzz");
        logEdit_->append(QString("[%1] %2").arg(timestamp, msg));
    }

    QUrl baseUrl() const {
        return QUrl(QString("http://%1:%2").arg(hostEdit_->text()).arg(portSpin_->value()));
    }

    void sendAngle(bool yawOnly, bool pitchOnly) {
        QJsonObject pose;
        if (!yawOnly) pose["yaw"] = yawSpin_->value();
        if (!pitchOnly) pose["pitch"] = pitchSpin_->value();
        pose["roll"] = 0.0;
        pose["focal_length"] = focalSpin_->value();

        QJsonObject json;
        json["pose"] = pose;

        QJsonDocument doc(json);
        QByteArray data = doc.toJson(QJsonDocument::Compact);

        QUrl url = baseUrl().resolved(QUrl("/gimbal/move"));
        QNetworkRequest req(url);
        req.setHeader(QNetworkRequest::ContentTypeHeader, "application/json");

        log(QString("POST %1  body: %2").arg(url.toString(), QString::fromUtf8(data)));

        auto *reply = netMgr_->post(req, data);
        connect(reply, &QNetworkReply::finished, [this, reply]() {
            reply->deleteLater();
            if (reply->error() != QNetworkReply::NoError) {
                log(QString("错误: %1").arg(reply->errorString()));
                return;
            }
            QByteArray resp = reply->readAll();
            log(QString("响应: %1").arg(QString::fromUtf8(resp)));
        });
    }

    void sendCenter() {
        QUrl url = baseUrl().resolved(QUrl("/gimbal/center"));
        QNetworkRequest req(url);
        req.setHeader(QNetworkRequest::ContentTypeHeader, "application/json");

        log(QString("POST %1").arg(url.toString()));

        auto *reply = netMgr_->post(req, QByteArray());
        connect(reply, &QNetworkReply::finished, [this, reply]() {
            reply->deleteLater();
            if (reply->error() != QNetworkReply::NoError) {
                log(QString("错误: %1").arg(reply->errorString()));
                return;
            }
            QByteArray resp = reply->readAll();
            log(QString("响应: %1").arg(QString::fromUtf8(resp)));
            // 回中后重置UI上的角度
            yawSpin_->setValue(0.0);
            pitchSpin_->setValue(0.0);
        });
    }

    void sendCapture(const QString &cameraType) {
        QUrl url = baseUrl().resolved(QUrl("/gimbal/capture"));
        QNetworkRequest req(url);
        req.setHeader(QNetworkRequest::ContentTypeHeader, "application/json");

        QJsonObject json;
        json["camera_type"] = cameraType;
        QByteArray data = QJsonDocument(json).toJson(QJsonDocument::Compact);

        QString typeLabel = (cameraType == "infrared") ? "热成像" : "可见光";
        log(QString("POST %1  body: %2").arg(url.toString(), QString::fromUtf8(data)));

        captureImageLabel_->setText(QString("%1截帧中...").arg(typeLabel));
        captureInfoLabel_->setText("");

        auto *reply = netMgr_->post(req, data);
        connect(reply, &QNetworkReply::finished, [this, reply]() {
            reply->deleteLater();
            if (reply->error() != QNetworkReply::NoError) {
                log(QString("错误: %1").arg(reply->errorString()));
                captureImageLabel_->setText("截帧失败");
                return;
            }
            QByteArray resp = reply->readAll();
            log(QString("响应: %1").arg(QString::fromUtf8(resp)));

            QJsonParseError err;
            QJsonDocument doc = QJsonDocument::fromJson(resp, &err);
            if (doc.isNull()) {
                captureImageLabel_->setText("解析响应失败");
                return;
            }

            QJsonObject obj = doc.object();
            bool success = obj.value("success").toBool(false);
            if (!success) {
                captureImageLabel_->setText("截帧失败");
                captureInfoLabel_->setText(obj.value("error").toString("unknown"));
                return;
            }

            QString imageUrl = obj.value("image_url").toString();
            QString imagePath = obj.value("image_path").toString();
            QString timestamp = obj.value("timestamp").toString();

            if (imageUrl.isEmpty()) {
                captureImageLabel_->setText("无图片URL");
                return;
            }

            QString captureType = obj.value("camera_type").toString("visible");

            // 下载图片并显示
            QUrl imgUrl(imageUrl);
            QNetworkRequest imgReq(imgUrl);
            auto *imgReply = netMgr_->get(imgReq);
            connect(imgReply, &QNetworkReply::finished, [this, imgReply, imagePath, timestamp, captureType]() {
                imgReply->deleteLater();
                if (imgReply->error() != QNetworkReply::NoError) {
                    captureImageLabel_->setText("下载图片失败");
                    return;
                }
                QByteArray imgData = imgReply->readAll();
                QPixmap pixmap;
                if (!pixmap.loadFromData(imgData)) {
                    captureImageLabel_->setText("图片加载失败");
                    return;
                }
                // 缩放显示
                QPixmap scaled = pixmap.scaled(captureImageLabel_->size(), Qt::KeepAspectRatio, Qt::SmoothTransformation);
                captureImageLabel_->setPixmap(scaled);
                QString ctLabel = (captureType == "infrared") ? "热成像" : "可见光";
                captureInfoLabel_->setText(QString("[%1] 时间: %2  路径: %3").arg(ctLabel, timestamp, imagePath));
            });
        });
    }

    void sendGetPose() {
        QUrl url = baseUrl().resolved(QUrl("/gimbal/pose"));
        QNetworkRequest req(url);

        log(QString("GET %1").arg(url.toString()));

        auto *reply = netMgr_->get(req);
        connect(reply, &QNetworkReply::finished, [this, reply]() {
            reply->deleteLater();
            if (reply->error() != QNetworkReply::NoError) {
                log(QString("错误: %1").arg(reply->errorString()));
                return;
            }
            QByteArray resp = reply->readAll();
            log(QString("响应: %1").arg(QString::fromUtf8(resp)));

            QJsonParseError err;
            QJsonDocument doc = QJsonDocument::fromJson(resp, &err);
            if (doc.isNull()) return;

            QJsonObject obj = doc.object();
            bool success = obj.value("success").toBool(false);
            if (success) {
                QJsonObject pose = obj.value("pose").toObject();
                double yaw = pose.value("yaw").toDouble(9999);
                double pitch = pose.value("pitch").toDouble(9999);
                double roll = pose.value("roll").toDouble(9999);
                int focalLength = pose.value("focal_length").toInt(0);
                attitudeYawLabel_->setText(QString::number(yaw, 'f', 2) + QString::fromUtf8("°"));
                attitudePitchLabel_->setText(QString::number(pitch, 'f', 2) + QString::fromUtf8("°"));
                attitudeRollLabel_->setText(QString::number(roll, 'f', 2) + QString::fromUtf8("°"));
                focalLengthLabel_->setText(QString::number(focalLength) + "x");
                attitudeTimeLabel_->setText(QTime::currentTime().toString("HH:mm:ss.zzz"));
            } else {
                log(QString("获取位姿失败: %1").arg(obj.value("error").toString("unknown")));
            }
        });
    }

    void startCaptureListener() {
        captureServer_ = new QTcpServer(this);
        if (!captureServer_->listen(QHostAddress::Any, 9001)) {
            log(QString("截帧监听启动失败: %1").arg(captureServer_->errorString()));
            delete captureServer_;
            captureServer_ = nullptr;
            return;
        }
        log("截帧通知监听已启动，端口: 9001");

        connect(captureServer_, &QTcpServer::newConnection, this, [this]() {
            QTcpSocket *sock = captureServer_->nextPendingConnection();
            connect(sock, &QTcpSocket::readyRead, this, [this, sock]() {
                QByteArray data = sock->readAll();
                // 发送 HTTP 200 响应
                sock->write("HTTP/1.1 200 OK\r\nContent-Length: 0\r\n\r\n");
                sock->disconnectFromHost();

                // 解析 HTTP POST body
                int bodyStart = data.indexOf("\r\n\r\n");
                if (bodyStart < 0) return;
                QByteArray body = data.mid(bodyStart + 4);

                QJsonParseError err;
                QJsonDocument doc = QJsonDocument::fromJson(body, &err);
                if (doc.isNull()) return;

                QJsonObject obj = doc.object();
                bool success = obj.value("success").toBool(false);
                if (!success) {
                    log(QString("截帧通知: 失败 - %1").arg(obj.value("error").toString("unknown")));
                    return;
                }

                QString imageUrl = obj.value("image_url").toString();
                QString imagePath = obj.value("image_path").toString();
                QString timestamp = obj.value("timestamp").toString();
                QString type = obj.value("type").toString("visible");

                log(QString("截帧通知: type=%1 url=%2").arg(type, imageUrl));

                // 下载图片并显示
                QUrl imgUrl(imageUrl);
                QNetworkRequest imgReq(imgUrl);
                auto *imgReply = netMgr_->get(imgReq);
                connect(imgReply, &QNetworkReply::finished, [this, imgReply, imagePath, timestamp, type]() {
                    imgReply->deleteLater();
                    if (imgReply->error() != QNetworkReply::NoError) {
                        captureImageLabel_->setText("下载图片失败");
                        return;
                    }
                    QByteArray imgData = imgReply->readAll();
                    QPixmap pixmap;
                    if (!pixmap.loadFromData(imgData)) {
                        captureImageLabel_->setText("图片加载失败");
                        return;
                    }
                    QPixmap scaled = pixmap.scaled(captureImageLabel_->size(), Qt::KeepAspectRatio, Qt::SmoothTransformation);
                    captureImageLabel_->setPixmap(scaled);
                    QString typeStr = (type == "ir") ? "热成像" : "可见光";
                    captureInfoLabel_->setText(QString("[%1] 时间: %2  路径: %3").arg(typeStr, timestamp, imagePath));
                });
            });
        });
    }

    void startAttitudeListener() {
        if (attitudeServer_) {
            attitudeServer_->close();
            delete attitudeServer_;
            attitudeServer_ = nullptr;
            log("位姿监听已停止");
        }

        attitudeServer_ = new QTcpServer(this);
        quint16 port = static_cast<quint16>(listenPortSpin_->value());

        if (!attitudeServer_->listen(QHostAddress::Any, port)) {
            log(QString("位姿监听启动失败: %1").arg(attitudeServer_->errorString()));
            delete attitudeServer_;
            attitudeServer_ = nullptr;
            return;
        }

        log(QString("位姿监听已启动，端口: %1").arg(port));

        connect(attitudeServer_, &QTcpServer::newConnection, this, [this]() {
            QTcpSocket *sock = attitudeServer_->nextPendingConnection();
            connect(sock, &QTcpSocket::readyRead, this, [this, sock]() {
                QByteArray data = sock->readAll();
                // 简单解析 HTTP POST body (最后一个空行之后的内容)
                int bodyStart = data.indexOf("\r\n\r\n");
                if (bodyStart < 0) return;
                QByteArray body = data.mid(bodyStart + 4);

                QJsonParseError err;
                QJsonDocument doc = QJsonDocument::fromJson(body, &err);
                if (doc.isNull()) return;

                QJsonObject obj = doc.object();
                double yaw = obj.value("yaw").toDouble(9999);
                double pitch = obj.value("pitch").toDouble(9999);
                double roll = obj.value("roll").toDouble(9999);

                // 发送 HTTP 200 响应
                sock->write("HTTP/1.1 200 OK\r\nContent-Length: 0\r\n\r\n");
                sock->disconnectFromHost();

                // 更新显示
                attitudeYawLabel_->setText(QString::number(yaw, 'f', 2) + QString::fromUtf8("°"));
                attitudePitchLabel_->setText(QString::number(pitch, 'f', 2) + QString::fromUtf8("°"));
                attitudeRollLabel_->setText(QString::number(roll, 'f', 2) + QString::fromUtf8("°"));
                attitudeTimeLabel_->setText(QTime::currentTime().toString("HH:mm:ss.zzz"));

                log(QString("收到位姿: yaw=%1° pitch=%2° roll=%3°")
                    .arg(yaw, 0, 'f', 2).arg(pitch, 0, 'f', 2).arg(roll, 0, 'f', 2));
            });
        });
    }
};

int main(int argc, char *argv[]) {
    QApplication app(argc, argv);
    GimbalTestWindow w;
    w.show();
    return app.exec();
}

#include "main.moc"
