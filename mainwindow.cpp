#include "mainwindow.h"
#include <QVBoxLayout>
#include <QHostAddress>

// НАСТРОЙКИ
static const char* DEFAULT_HOST = "0.0.0.0";
static const quint16 DEFAULT_PORT = 5055;
static const char* LOADING_GIF_PATH = "./obez.gif";

MainWindow::MainWindow(QWidget *parent) : QMainWindow(parent) {
    // 1. Настройка UI (только видео)
    videoLabel = new QLabel(this);
    videoLabel->setAlignment(Qt::AlignCenter);
    videoLabel->setMinimumSize(640, 360);
    videoLabel->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    videoLabel->setStyleSheet("background:black; color: white;"); // color:white чтобы текст ошибки был виден

    auto mainLayout = new QVBoxLayout;
    mainLayout->setContentsMargins(0, 0, 0, 0);
    mainLayout->addWidget(videoLabel);

    auto central = new QWidget(this);
    central->setLayout(mainLayout);
    setCentralWidget(central);
    resize(900, 600);

    // 2. Создаем лейбл для GIF
    gifLabel = new QLabel(this);
    gifMovie = new QMovie(LOADING_GIF_PATH);

    if (gifMovie->isValid()) {
        gifLabel->setMovie(gifMovie);
        gifMovie->start();
    } else {
        gifLabel->setText("GIF Error");
    }

    // Настраиваем: прозрачный фон, клики сквозь
    gifLabel->setScaledContents(true);
    gifLabel->setFixedSize(600, 600);
    gifLabel->setAttribute(Qt::WA_TranslucentBackground);
    gifLabel->setAttribute(Qt::WA_TransparentForMouseEvents);
    gifLabel->raise();

    // 3. Инициализация TCP
    sock = new QTcpSocket(this);
    connect(sock, &QTcpSocket::readyRead, this, &MainWindow::onReadyRead);
    connect(sock, &QTcpSocket::errorOccurred, this, &MainWindow::onSocketError);

    // Обработка отключения сервера (чтобы тоже перезапускать)
    connect(sock, &QTcpSocket::disconnected, this, [this](){
        onSocketError(QAbstractSocket::RemoteHostClosedError);
    });

    // --- ТАЙМЕР ПЕРЕПОДКЛЮЧЕНИЯ ---
    reconnectTimer = new QTimer(this);
    reconnectTimer->setInterval(2000); // 2 секунды
    reconnectTimer->setSingleShot(true); // Один раз (перезапускаем вручную при ошибке)
    connect(reconnectTimer, &QTimer::timeout, this, &MainWindow::connectTcp);

    // 4. Запуск
    isConnected = false;
    updateGifState();
    connectTcp();
}

MainWindow::~MainWindow() {
    if (sock->isOpen()) {
        sock->disconnectFromHost();
    }
}

// Управление видимостью гифки
void MainWindow::updateGifState() {
    if (!isConnected) {
        // Нет связи -> Показываем гифку
        gifLabel->show();
        if (gifMovie->state() != QMovie::Running) gifMovie->start();

        // Центрируем
        int x = (width() - gifLabel->width()) / 2;
        int y = (height() - gifLabel->height()) / 2;
        gifLabel->move(x, y);

        // Текст на videoLabel ставим в connectTcp/onSocketError
    } else {
        // Есть связь -> Скрываем
        gifLabel->hide();
        gifMovie->stop();
    }
}

void MainWindow::connectTcp() {
    reconnectTimer->stop(); // Останавливаем таймер, так как сейчас пробуем

    isConnected = false;
    updateGifState();

    pendingSize = 0;
    frameBuf.clear();

    sock->abort(); // Сброс
    sock->connectToHost(QHostAddress(DEFAULT_HOST), DEFAULT_PORT);

    videoLabel->clear();
    videoLabel->setText("Попытка подключения...");
}

void MainWindow::onSocketError(QAbstractSocket::SocketError) {
    isConnected = false;
    updateGifState();

    QString err = sock->errorString();
    videoLabel->setText(QString("Ошибка: %1\nПовтор через 2 сек...").arg(err));

    // Запускаем таймер, если еще не тикает
    if (!reconnectTimer->isActive()) {
        reconnectTimer->start();
    }
}

void MainWindow::onReadyRead() {
    while (true) {
        if (pendingSize == 0) {
            if (sock->bytesAvailable() < 4) return;
            QByteArray lenBuf = sock->read(4);
            const uchar *p = reinterpret_cast<const uchar*>(lenBuf.constData());
            pendingSize = (quint32(p[0]) << 24) | (quint32(p[1]) << 16) | (quint32(p[2]) << 8) | quint32(p[3]);
            frameBuf.clear();
            frameBuf.reserve(int(pendingSize));
        }

        if (sock->bytesAvailable() < pendingSize) return;

        QByteArray chunk = sock->read(pendingSize);
        renderJpeg(chunk);

        pendingSize = 0;
        frameBuf.clear();
    }
}

void MainWindow::renderJpeg(const QByteArray &jpeg) {
    // Если пришел первый кадр - значит связь есть
    if (!isConnected) {
        isConnected = true;
        updateGifState();
    }

    QImage img;
    img.loadFromData(reinterpret_cast<const uchar*>(jpeg.constData()), jpeg.size(), "JPG");

    if (img.isNull()) {
        QBuffer buf(const_cast<QByteArray*>(&jpeg));
        buf.open(QIODevice::ReadOnly);
        QImageReader reader(&buf, "JPG");
        img = reader.read();
    }

    if (!img.isNull()) {
        QPixmap px = QPixmap::fromImage(img);
        px = px.scaled(videoLabel->size(), Qt::KeepAspectRatio, Qt::SmoothTransformation);
        videoLabel->setPixmap(px);
    }
}

void MainWindow::resizeEvent(QResizeEvent *event) {
    QMainWindow::resizeEvent(event);

    // Центрируем гифку при изменении размера окна
    if (gifLabel && !isConnected) {
        int x = (width() - gifLabel->width()) / 2;
        int y = (height() - gifLabel->height()) / 2;
        gifLabel->move(x, y);
    }
}
