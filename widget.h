#ifndef WIDGET_H
#define WIDGET_H

#include <QWidget>
#include <QSerialPort>
#include <QSerialPortInfo>
#include <QTcpSocket>
#include "setting.h"
#include "work.h"
#include <QTimer>
#include <QQueue>
QT_BEGIN_NAMESPACE
namespace Ui {
class Widget;
}
QT_END_NAMESPACE

class Widget : public QWidget
{
    Q_OBJECT

public:
    Widget(QWidget *parent = nullptr);
    ~Widget();

public slots:


protected:
    void closeEvent(QCloseEvent *event) override;

private slots:
    void on_pb_widget_connect_clicked();

    void on_pb_widget_disconnect_clicked();

    void on_pb_widget_setting_clicked();

    void handleSerialRead();
    void handleTcpRead();

    void onTimeout();

    void on_pb_widget_start_clicked();

    void on_pb_widget_stop_clicked();

    void on_pb_widget_reset_clicked();

    void on_cb_widget_wave_activated(int index);

    void on_cb_widget_workmode_currentIndexChanged(int index);

    void on_cb_widget_endwave_activated(int index);

    void on_le_widget_time_editingFinished();

    void on_cb_widget_inmode_activated(int index);

    void on_le_widge_frequency_editingFinished();

    void on_le_widget_dutycycle_editingFinished();

    void on_cb_widget_startwave_activated(int index);


signals:
    // 定义发送给子线程的信号
    void sig_newSerialData(const QByteArray &data);
    void sig_newTcpData(const QByteArray &data);

private:
    Ui::Widget *ui;
    QTcpSocket *tcpSocket;
    QSerialPort *serialPort;

    setting *m_settingWindow = nullptr;
    void loadSavedData();
    void ChangeNum();

    //网口和串口发送
    void sendTcpData(const QByteArray &data);
    void sendSerialData(const QByteArray &data);

    QByteArray serialRecvBuffer; // 串口专用缓冲区
    void initWorkerContext(); // 初始化线程逻辑的私有函数
    QThread *workerThread; // 管理线程生命周期
    work *worker;

    //设置电机初始化数据
    void Motorinin();

    QList<QByteArray> m_commandQueue; // 指令队列
    void processNextCommand();        // 发送队列中的下一条
    bool isNoReplyCommand(const QByteArray &frame) const; // LD/QS/SY 灯控ASCII，无Modbus回包
    void onInitQueueEmpty();          // 初始化指令队列发完后开启位置轮询



    QTimer *m_timeoutTimer;
    QTimer *m_connectTimeoutTimer;    // 连接超时定时器
    int m_initRetryCount = 0;         // 初始化指令重试计数

    QQueue<QByteArray> m_sendQueue;    // 发送队列
    bool m_isWaitingReply = false;    // 是否正在等待应答
    bool m_isTimeoutPending = false;  // 超时延迟期间，阻止轮询发送新查询
    QTimer *m_commTimeoutTimer;       // 通信超时定时器
    void trySendNext();               // 核心发送函数
    qint64 m_lastSendMs = 0;          // 上次真正写出的时间戳，用于限速防粘包
    QTimer *m_timer;                    //定时器

    // TCP数据直接在UI线程解析 (避免跨线程信号延迟)
    void processTcpDataInUI(const QByteArray &data);
    void handleStepInfoParsed(float xPos, int xStatus);
    QByteArray tcpRecvBuffer;          // TCP接收缓冲区
    uint16_t crc16_modbus(const uint8_t *data, int len);


    //x坐标清零SetXZero
    void SetXZero();
    void Distance(int num);
    void DistanceLong();
    bool status=0;

    //樣式
    void uistyle();

    //初始化有些ui不可选
    void initui();

    void sendRelativeMove(float distance); //位移发送函数
    void processArrival();//提取出来的到达函数处理
    void updateWaveComboBox(int mode);//更新模式  不同模式不同脚

    //统一的开关灯循环定时器
    QTimer *m_blinkTimer = nullptr;  // 开/关灯定时器
    bool m_isOnPhase = false;        // true=开灯阶段, false=关灯阶段

    //运行参数
    int m_delayMs = 2000;            // 开/关灯时长(ms)
    int m_repeatTotal = 1;           // 单个LED重复次数 / 连续模式循环遍数
    int m_repeatCount = 0;           // 当前LED已完成的开关周期数
    int m_loopCount = 0;             // 连续模式当前遍数
    int m_startLEDIndex = 0;         // 开始LED下标(0-based)
    int m_currentLEDIndex = 0;       // 当前LED下标(0-based)
    int m_endLEDIndex = 0;           // 结束LED下标(0-based)
    int m_positionAdjustCount = 0;   // 到目标LED位置前的补差次数
    bool m_isScanning = false;       // 是否波长扫描
    bool m_isRepeatMode = false;     // 是否重复模式
    bool m_isPulseMode = false;      // 是否脉冲模式
    bool m_isExternalTrigger = false;// 是否外部触发

    bool prepareCurrentCommand();    // 根据当前LED设置电流
    int currentSetpointMa() const;   // current LED setpoint (mA)
    void enqueueLedSwitch(bool on);  // switch LED (block ON when current is 0)
    void startBlinkCycle();          // 开始一轮开/关灯
    void markOnPhaseStart();         // 记录开灯阶段截止时间
    void updateRemainingTime();      // 刷新剩余照射时间显示
    void onBlinkTimeout();           // 开/关灯定时器超时处理
    void finishExposure();           // 照射结束清理
    void moveToLED(int ledIndex);    // 移动到指定LED位置
    enum class WorkState {
        Init,      // 开机初始化
        Idle,      // 空闲/手动停止
        Moving,    // 正在运动中
        Exposing   // 曝光/照射中
    };
    WorkState m_currentState = WorkState::Idle;
    float m_realXPos = 0.0f;         // 实际位置信息

    void processLedValueChange(int index, int value, QObject* initiator);

    //滑动的时候50ms接收一次改变的值
    QTimer *m_throttleTimer; // 固定 50ms 触发一次
    struct {
        int index = -1;      // 记录哪个 LED 变了，-1 表示没有变化
        int value = 0;
        QObject* initiator = nullptr;
    } m_latestChange;

    int m_lastSentValue = -9999; // 记录上一次真正发给硬件的值
    int m_latestValue = 0;       // 记录界面上最新的值
    int m_currentIndex = -1;     // 当前正在操作哪个LED
    bool m_ledOffDueToZeroCurrent = false; // 运行中因电流为0被主动关灯
    QTimer *m_remainTimer = nullptr;      // 剩余时间刷新定时器
    qint64 m_onPhaseEndMs = 0;            // 当前开灯阶段截止时间戳(ms)


};
#endif // WIDGET_H
