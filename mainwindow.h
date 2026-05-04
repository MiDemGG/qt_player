#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QMainWindow>
#include <QLabel>
#include <QTcpSocket>
#include <QImageReader>
#include <QBuffer>
#include <QMovie>
#include <QResizeEvent>
#include <QTimer> // Важно для переподключения

class MainWindow : public QMainWindow {
    Q_OBJECT

public:
    explicit MainWindow(QWidget *parent = nullptr);
    ~MainWindow();

protected:
    void resizeEvent(QResizeEvent *event) override;

private slots:
    void onReadyRead();
    void onSocketError(QAbstractSocket::SocketError);
    void connectTcp(); // Теперь это слот (для таймера)

private:
    // UI
    QLabel *videoLabel;

    // TCP
    QTcpSocket *sock;
    quint32 pendingSize = 0;
    QByteArray frameBuf;

    // Переподключение
    QTimer *reconnectTimer;

    // Вспомогательные методы
    void renderJpeg(const QByteArray &jpeg);

    // Логика GIF
    void updateGifState();
    bool isConnected = false;

    QLabel *gifLabel;
    QMovie *gifMovie;
};

#endif // MAINWINDOW_H
