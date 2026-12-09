#ifndef WORK_H
#define WORK_H

#include <QObject>
#include <QDebug>
#include <QThread>


class work : public QObject
{
    Q_OBJECT
public:
    explicit work(QObject *parent = nullptr);

public slots:
    //处理从widget传来的数据
    void processSerialData(const QByteArray &data);
    void processTcpData(const QByteArray &data);

signals:
    // 分别返回处理后的结果给 Widget
    void serialFrameParsed(const QByteArray &frame);
    void tcpCommandParsed(const QString &cmd);
    void logMessage(const QString &msg);
    void sig_stepInfoParsed(float xPos, int xStatus);//x轴位置信息和状态
private:
    //接受缓冲区
    QByteArray serialRecvBuffer;
    QByteArray tcpRecvBuffer;

    uint16_t crc16_modbus(const uint8_t *data, int len);

};

#endif // WORK_H
