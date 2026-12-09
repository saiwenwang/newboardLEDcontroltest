#include "widget.h"
#include "./ui_widget.h"
#include <QMessageBox>
#include <QNetworkProxy>
#include <QSettings>
#include <QCheckBox>
#include <QCloseEvent>
#include <QDateTime>
#include "control.h"

Widget::Widget(QWidget *parent)
    : QWidget(parent)
    , ui(new Ui::Widget)
{
    ui->setupUi(this);
    // 调用初始化函数
    //串口网口对象初始化
    serialPort = new QSerialPort(this);
    tcpSocket = new QTcpSocket(this);

    for (int i = 1; i <= 10; ++i) {
        QLineEdit *tMax = this->findChild<QLineEdit*>(QString("le_widget_maxled_%1").arg(i));
        if (tMax) tMax->setReadOnly(true);

    }
    //启动子线程
    initWorkerContext();
    this->setWindowTitle("LED光源控制系统-未连接");
    //发生改变 当组件中的比例
    ChangeNum();
    loadSavedData();

    //串口 网口接受
    connect(serialPort, &QSerialPort::readyRead, this, &Widget::handleSerialRead);
    connect(tcpSocket, &QTcpSocket::readyRead, this, &Widget::handleTcpRead);
    connect(tcpSocket, &QTcpSocket::connected, this, [this](){
        m_connectTimeoutTimer->stop(); // 连接成功，停止超时定时器
        qDebug() << "====== TCP连接成功，开始初始化电机 ======";
        ui->pb_widget_connect->setEnabled(true);
        ui->pb_widget_connect->setText("已连接");
        this->setWindowTitle("LED光源控制系统-已连接");
        ui->tl_widget_status->setText("位置校准");
        ui->tl_widget_led->setText("初始化中");
        status = 0;
        m_currentState = WorkState::Init;
        // 清空残留缓冲/队列/发送锁，避免上次会话脏数据导致回包错位
        tcpRecvBuffer.clear();
        m_commandQueue.clear();
        m_sendQueue.clear();
        m_isWaitingReply = false;
        m_isTimeoutPending = false;
        m_initRetryCount = 0;
        m_lastSendMs = 0;
        if (m_timeoutTimer) m_timeoutTimer->stop();
        if (m_commTimeoutTimer) m_commTimeoutTimer->stop();
        // 延迟200ms再初始化，给设备一点准备时间
        QTimer::singleShot(200, this, &Widget::Motorinin);
    });
    // 连接失败处理
    connect(tcpSocket, QOverload<QAbstractSocket::SocketError>::of(&QAbstractSocket::errorOccurred),
        this, [this](QAbstractSocket::SocketError){
        m_connectTimeoutTimer->stop(); // 连接失败，停止超时定时器
        qDebug() << "TCP连接失败:" << tcpSocket->errorString();
        ui->pb_widget_connect->setEnabled(true);
        ui->pb_widget_connect->setText("连接");
        QMessageBox::warning(this, "连接异常", "无法连接到设备,请检查网络!" );
    });
    // 断开连接处理
    connect(tcpSocket, &QTcpSocket::disconnected, this, [this](){
        qDebug() << "====== TCP连接断开 ======";
        ui->pb_widget_connect->setEnabled(true);
        ui->pb_widget_connect->setText("连接");
        this->setWindowTitle("LED光源控制系统");
        if (m_timer) m_timer->stop();
    });

    // m_timeoutTimer 已在 initWorkerContext() 中创建（含重试与 m_isWaitingReply 解锁）
    // 不可再次 new 覆盖，否则超时后发送锁无法释放。

    // 连接超时定时器
    m_connectTimeoutTimer = new QTimer(this);
    m_connectTimeoutTimer->setSingleShot(true);
    connect(m_connectTimeoutTimer, &QTimer::timeout, this, [this](){
        if (tcpSocket->state() == QAbstractSocket::ConnectingState) {
            qDebug() << "====== TCP连接超时，强制中断 ======";
            tcpSocket->abort();
            QMessageBox::warning(this, "连接超时", "连接设备超时，请检查网络后重试");
            ui->pb_widget_connect->setEnabled(true);
            ui->pb_widget_connect->setText("连接");
        }
    });

    //禁用连续模式ui
    initui();
    //样式修改
    uistyle();

    // 初始化开/关灯定时器
    m_blinkTimer = new QTimer(this);
    connect(m_blinkTimer, &QTimer::timeout, this, &Widget::onBlinkTimeout);

    // 剩余照射时间刷新（200ms足够秒级倒计时）
    m_remainTimer = new QTimer(this);
    connect(m_remainTimer, &QTimer::timeout, this, &Widget::updateRemainingTime);
    m_remainTimer->start(200);
    updateRemainingTime();


    for (int i = 1; i <= 10; ++i) {
        int index = i; // 捕获索引

        // 获取指针
        QLineEdit* edit = this->findChild<QLineEdit*>(QString("le_widget_minled_%1").arg(index));
        QSlider* slider = this->findChild<QSlider*>(QString("vs_widget_%1").arg(index));

        if (edit && slider) {
            // 情况 A：用户拖动了 Slider
            connect(slider, &QSlider::valueChanged, this, [this, index, slider](int val){
                processLedValueChange(index, val, slider);
            });

            // 情况 B：用户改了 LineEdit 并回车/失去焦点 (用 editingFinished 避免输入中途产生废指令)
            connect(edit, &QLineEdit::editingFinished, this, [this, index, edit](){
                int val = edit->text().toInt();
                processLedValueChange(index, val, edit);
            });
        }
    }

    m_throttleTimer = new QTimer(this);
    connect(m_throttleTimer, &QTimer::timeout, this, [this](){
        // 如果 index 不是 -1，说明这 50ms 内有新的数值产生
        if (m_latestChange.index != -1 && m_latestValue != m_lastSentValue) {
            // 1. 提取数值
            double currentVal = m_latestChange.value / 1000.0;
            // 2. 构造指令并入队发送（与 prepareCurrentCommand 相同：赋值 + "!" 生效）
            QString adjCmd = QString("LD1:LDADJCUR=%1\r").arg(currentVal, 0, 'f', 3);
            m_sendQueue.enqueue(adjCmd.toUtf8());
            m_sendQueue.enqueue("LD1:LDADJCUR!\r");
            // 3. 运行中联动开关灯：电流为0时主动关灯（0电流仍有微光），恢复后再开灯
            if (m_currentState == WorkState::Exposing) {
                if (m_latestChange.value == 0) {
                    if (!m_ledOffDueToZeroCurrent && m_isOnPhase) {
                        m_sendQueue.enqueue("LD1:LDSW=0\r");
                        m_ledOffDueToZeroCurrent = true;
                        qDebug() << ">>> 滑动电流为0，主动关灯避免微光";
                    }
                } else if (m_ledOffDueToZeroCurrent) {
                    m_sendQueue.enqueue("LD1:LDSW=1\r");
                    m_ledOffDueToZeroCurrent = false;
                    qDebug() << ">>> 滑动电流恢复为" << currentVal << "A，主动开灯";
                }
            }
            trySendNext();
            qDebug() << ">>> 滑动调节：LED" << m_latestChange.index << "电流设为" << currentVal << "A";
            // 更新"已发送"状态
            m_lastSentValue = m_latestValue;
        }
    });
    m_throttleTimer->start(100); // 每 50ms 检查一次

}

Widget::~Widget()
{
    if (workerThread->isRunning()) {
        workerThread->quit();        // 告诉线程的事件循环退出
        workerThread->wait();        // 等待线程真正结束（阻塞直到结束）
    }
    delete ui;
}

//网口连接转台下位机
void Widget::on_pb_widget_connect_clicked()
{
    if(tcpSocket->state() != QAbstractSocket::UnconnectedState)
    {
        QMessageBox::information(this, "提示", "当前已连接！");
        return;
    }
    status=0;
    tcpSocket->setProxy(QNetworkProxy::NoProxy);
    if (tcpSocket->state() != QAbstractSocket::UnconnectedState) tcpSocket->abort();

    QString ip = ui->le_widget_ip->text();
    if (ip.isEmpty()) return;

    // 禁用按钮防止重复点击
    ui->pb_widget_connect->setEnabled(false);
    ui->pb_widget_connect->setText("连接中...");

    // 异步连接，不阻塞UI
    tcpSocket->connectToHost(ip, 5000);

    // 启动5秒连接超时定时器
    m_connectTimeoutTimer->start(5000);

    if (serialPort->isOpen()) {
        serialPort->close(); // 如果已经打开，先关闭
    }


}

void Widget::on_pb_widget_disconnect_clicked()
{
    if (tcpSocket) {
        if (tcpSocket->state() != QAbstractSocket::UnconnectedState) {
            on_pb_widget_stop_clicked();
            m_connectTimeoutTimer->stop(); // 停止连接超时定时器
            tcpSocket->disconnectFromHost(); //优雅断开

            // 等待socket完全关闭，最多1秒
            if (tcpSocket->state() != QAbstractSocket::UnconnectedState) {
                tcpSocket->waitForDisconnected(1000);
            }

            qDebug() << "====== 网络连接已断开 ======";
            ui->pb_widget_connect->setText("连接");
            this->setWindowTitle("LED光源控制系统-已断开");
        }
    }
    if (serialPort) {
        if (serialPort->isOpen()) {
            serialPort->close();
            qDebug() << "串口已关闭。";
        }
    }
    ui->pb_widget_connect->setEnabled(true);   // 重新启用连接按钮
    ui->pb_widget_connect->setText("连接");    // 恢复文字
    qDebug() << "所有连接已尝试关闭。";
}

//上电旋转台先光电归零 1，设置速度 2，加速度 3，减速度 4，最大速度 5，初速度 6每次步长 6每转脉冲

//要哪个led要转到哪个led然后开灯

//其他逻辑
void Widget::on_pb_widget_setting_clicked()
{
    if (!m_settingWindow) {
        m_settingWindow = new setting(); // 建议加上 this: new setting(this)

        QSettings settings("MyCompany", "MyLedApp");

        // 1. 恢复 24 个 CheckBox 的勾选状态
        for (int i = 1; i <= 24; ++i) {
            QCheckBox *ck = m_settingWindow->findChild<QCheckBox*>(QString("cb_setting_%1").arg(i));
            if (ck) {
                ck->setChecked(settings.value(QString("Setting/CB_%1").arg(i)).toBool());
            }
        }

        // 2. 恢复 10 组显示 Label 和 输入 LineEdit
        for (int i = 1; i <= 10; ++i) {
            // 恢复输入框内容 (le_setting_led1 ~ 10)
            QLineEdit *le = m_settingWindow->findChild<QLineEdit*>(QString("le_setting_led%1").arg(i));
            if (le) {
                le->setText(settings.value(QString("Setting/LE_%1").arg(i)).toString());
            }

            // 恢复 Label 显示 (le1 ~ 10)，这里存的是带 "nm" 的字符串
            QLabel *lb = m_settingWindow->findChild<QLabel*>(QString("le%1").arg(i));
            if (lb) {
                lb->setText(settings.value(QString("Setting/LabelText_%1").arg(i)).toString());
            }
        }

        // 3. 建立信号槽：将数据传回主界面对应的 20 个 LineEdit
        connect(m_settingWindow, &setting::dataConfirmed, this, [this](QStringList waveOnlyList, QStringList maxList) {

            ui->cb_widget_startwave->clear();
            ui->cb_widget_endwave->clear();


            // --- 1. 更新 ComboBox (保留第一项) ---
            while (ui->cb_widget_wave->count() > 1) {
                ui->cb_widget_wave->removeItem(1);
            }

            for (int i = 0; i < waveOnlyList.size(); ++i) {
                // --- 2. 构造 ComboBox 格式: LED1_235nm ---
                QString comboStr = QString("LED%1_%2nm").arg(i + 1).arg(waveOnlyList[i]);
                ui->cb_widget_wave->addItem(comboStr);

                ui->cb_widget_startwave->addItem(comboStr);
                ui->cb_widget_endwave->addItem(comboStr);

                // --- 3. 更新主界面 Label: 235nm ---
                // 注意：这里 i 从 0 开始，所以控件名是 le1, le2 ... le10
                QLabel *lb = this->findChild<QLabel*>(QString("le%1").arg(i + 1));
                if (lb) {
                    lb->setText(waveOnlyList[i] + "nm");
                }

                // --- 4. 更新主界面 Max LineEdit ---
                QLineEdit *tMax = this->findChild<QLineEdit*>(QString("le_widget_maxled_%1").arg(i + 1));
                if (tMax) {
                    tMax->setText(maxList[i]);
                }
            }
        });
    }
    m_settingWindow->show();
}

void Widget::closeEvent(QCloseEvent *event)
{
    //创建一个 ini 配置文件
    QSettings settings("MyCompany", "MyLedApp");

    //ComboBox的所有项
    QStringList comboItems;
    for(int i = 0; i < ui->cb_widget_wave->count(); ++i) {
        comboItems << ui->cb_widget_wave->itemText(i);
    }
    settings.setValue("Widget/ComboWaves", comboItems);

    QStringList startcomboItems;
    for(int i = 0; i < ui->cb_widget_startwave->count(); ++i) {
        startcomboItems << ui->cb_widget_startwave->itemText(i);
    }
    settings.setValue("Widget/startComboWaves", startcomboItems);

    QStringList endcomboItems;
    for(int i = 0; i < ui->cb_widget_endwave->count(); ++i) {
        endcomboItems << ui->cb_widget_endwave->itemText(i);
    }
    settings.setValue("Widget/endComboWaves", endcomboItems);



    // --- 1. 保存主界面 (Widget) 的数据 ---
    for (int i = 1; i <= 10; ++i) {
        // 保存 10 个 Label (le1 - le10) 的内容 (如 "235nm")
        QLabel *lb = this->findChild<QLabel*>(QString("le%1").arg(i));
        // 保存 10 个 Max LineEdit 内容
        QLineEdit *tMax = this->findChild<QLineEdit*>(QString("le_widget_maxled_%1").arg(i));
        // 保存 10 个 Min LineEdit 内容 (如果你的主界面也有这些 LineEdit 的话)
        QLineEdit *tMin = this->findChild<QLineEdit*>(QString("le_widget_minled_%1").arg(i));

        if (lb)   settings.setValue(QString("Widget/Label_%1").arg(i), lb->text());
        if (tMax) settings.setValue(QString("Widget/Max_%1").arg(i), tMax->text());
        if (tMin) settings.setValue(QString("Widget/Min_%1").arg(i), tMin->text());
    }

    // --- 2. 保存设置页面 (Setting) 的状态 ---
    if (m_settingWindow) {
        for (int i = 1; i <= 24; ++i) {
            QCheckBox *ck = m_settingWindow->findChild<QCheckBox*>(QString("cb_setting_%1").arg(i));
            if (ck) settings.setValue(QString("Setting/CB_%1").arg(i), ck->isChecked());
        }
        for (int i = 1; i <= 10; ++i) {
            QLineEdit *le = m_settingWindow->findChild<QLineEdit*>(QString("le_setting_led%1").arg(i));
            if (le) settings.setValue(QString("Setting/LE_%1").arg(i), le->text());
        }
    }

    event->accept();
}

void Widget::loadSavedData()
{
    QSettings settings("MyCompany", "MyLedApp");


    //恢复ComboBox
    QStringList comboItems = settings.value("Widget/ComboWaves").toStringList();
    if (!comboItems.isEmpty()) {
        ui->cb_widget_wave->clear();
        ui->cb_widget_wave->addItems(comboItems);
    }

    QStringList startcomboItems = settings.value("Widget/startComboWaves").toStringList();
    if (!startcomboItems.isEmpty()) {
        ui->cb_widget_startwave->clear();
        ui->cb_widget_startwave->addItems(startcomboItems);
    }

    QStringList endcomboItems = settings.value("Widget/endComboWaves").toStringList();
    if (!endcomboItems.isEmpty()) {
        ui->cb_widget_endwave->clear();
        ui->cb_widget_endwave->addItems(endcomboItems);
    }

    //加载主界面数据
    for (int i = 1; i <= 10; ++i) {
        QLabel *lb = this->findChild<QLabel*>(QString("le%1").arg(i));
        QLineEdit *tMin = this->findChild<QLineEdit*>(QString("le_widget_minled_%1").arg(i));
        QLineEdit *tMax = this->findChild<QLineEdit*>(QString("le_widget_maxled_%1").arg(i));
        QSlider *slider = this->findChild<QSlider*>(QString("vs_widget_%1").arg(i));

        // 1. 先恢复文本
        if (lb) lb->setText(settings.value(QString("Widget/Label_%1").arg(i)).toString());

        QString strMax = settings.value(QString("Widget/Max_%1").arg(i)).toString();
        QString strMin = settings.value(QString("Widget/Min_%1").arg(i)).toString();

        if (tMax) tMax->setText(strMax);
        if (tMin) tMin->setText(strMin);

        // --- 【核心修复代码】 ---
        // 2. 立即强制同步 Slider 的物理状态
        if (slider && tMax && tMin) {
            int valMax = strMax.toInt();
            int valMin = strMin.toInt();

            // 必须先设范围，再设值！
            slider->blockSignals(true); // 防止初始化时触发不必要的信号
            slider->setRange(0, valMax > 0 ? valMax : 100);
            slider->setValue(valMin);
            slider->blockSignals(false);
        }
    }
}

void Widget::ChangeNum()
{
    for (int i = 1; i <= 10; ++i) {
        QSlider *slider = this->findChild<QSlider*>(QString("vs_widget_%1").arg(i));
        QLineEdit *leMin = this->findChild<QLineEdit*>(QString("le_widget_minled_%1").arg(i));
        QLineEdit *leMax = this->findChild<QLineEdit*>(QString("le_widget_maxled_%1").arg(i));

        if (!slider || !leMin || !leMax) continue;

        // --- 核心修改 1: 设置步长为 1 ---
        slider->setSingleStep(1);
        slider->setPageStep(1);

        // --- 核心修改 2: 动态匹配范围 ---
        // 初始设置一个范围，后续在 Max 改变时可以动态更新
        int maxValInt = leMax->text().toInt();
        slider->setRange(0, maxValInt > 0 ? maxValInt : 100);

        // --- 逻辑 A：拖动 Slider 改变 Min ---
        connect(slider, &QSlider::valueChanged, this, [slider, leMin](int value) {
            if (slider->hasFocus() || slider->isSliderDown()) {
                leMin->blockSignals(true);
                // 现在 1 个 value 就代表 1 个数值单位
                leMin->setText(QString::number(value));
                leMin->blockSignals(false);
            }
        });

        // --- 逻辑 B：Min 改变移动 Slider ---
        connect(leMin, &QLineEdit::textChanged, this, [slider](const QString &text) {
            int currentMin = text.toInt();
            if (!slider->isSliderDown()) {
                slider->blockSignals(true);
                slider->setValue(currentMin);
                slider->blockSignals(false);
            }
        });

        // --- 核心修改 3：当 Max 改变时，同步更新 Slider 的最大刻度 ---
        connect(leMax, &QLineEdit::textChanged, this, [slider](const QString &text) {
            int newMax = text.toInt();
            if (newMax > 0) {
                slider->setMaximum(newMax);
            }
        });
    }
}

//串口接收
void Widget::handleSerialRead()
{
    QByteArray data = serialPort->readAll();
    if (!data.isEmpty()) {
        //qDebug() << "串口 [RX] <<" << data.toHex(' ').toUpper();
        emit sig_newSerialData(data); // 触发信号，让 work 对象在子线程中执行 processSerialData
    }
}

//网口接收 - 直接在UI线程解析，避免跨线程信号延迟
void Widget::handleTcpRead()
{
    QByteArray data = tcpSocket->readAll();
    if (!data.isEmpty()) {
        // 直接在UI线程中解析Modbus响应，不做跨线程传递
        processTcpDataInUI(data);
    }
}

// CRC16-Modbus计算
uint16_t Widget::crc16_modbus(const uint8_t *data, int len)
{
    uint16_t crc = 0xFFFF;
    while (len--) {
        crc ^= *data++;
        for (int i = 0; i < 8; i++)
            crc = (crc & 1) ? (crc >> 1) ^ 0xA001 : (crc >> 1);
    }
    return crc;
}

// TCP数据在UI线程直接解析 (关键！避免跨线程信号延迟)
void Widget::processTcpDataInUI(const QByteArray &data)
{
    tcpRecvBuffer.append(data);

    qDebug() << "[RX] 收到" << data.size() << "字节, 缓冲区累计:" << tcpRecvBuffer.size() << "字节";

    while (true) {
        if (tcpRecvBuffer.size() < 5) break;

        const uint8_t *buf = reinterpret_cast<const uint8_t*>(tcpRecvBuffer.constData());
        uint8_t func = buf[1];

        int frameLen = 0;
        if (func == 0x03) {
            frameLen = buf[2] + 5;
        } else if (func == 0x06 || func == 0x10) {
            frameLen = 8;
        } else {
            qDebug() << "[RX] 未知功能码:" << QString::number(func, 16) << ", 跳过首字节";
            tcpRecvBuffer.remove(0, 1);
            continue;
        }

        if (frameLen > 256) {
            qDebug() << "[RX] 帧长度异常:" << frameLen << ", 跳过首字节";
            tcpRecvBuffer.remove(0, 1);
            continue;
        }

        if (tcpRecvBuffer.size() < frameLen) {
            qDebug() << "[RX] 数据不足, 需要:" << frameLen << "现有:" << tcpRecvBuffer.size();
            break;
        }

        QByteArray oneFrame = tcpRecvBuffer.left(frameLen);

        uint16_t calcCRC = crc16_modbus(reinterpret_cast<const uint8_t*>(oneFrame.constData()), frameLen - 2);
        uint8_t low  = static_cast<uint8_t>(oneFrame.at(frameLen - 2));
        uint8_t high = static_cast<uint8_t>(oneFrame.at(frameLen - 1));
        uint16_t recvCRC = low | (high << 8);

        qDebug() << "[RX] 提取帧: func=0x" << QString::number(func, 16)
                 << " len=" << frameLen
                 << " CRC计算=" << QString::number(calcCRC, 16)
                 << " CRC接收=" << QString::number(recvCRC, 16)
                 << (calcCRC == recvCRC ? "✓" : "✗");

        if (calcCRC == recvCRC) {
            // CRC校验通过 - 直接处理，不需要跨线程信号！
            if (func == 0x03 && static_cast<uint8_t>(oneFrame.at(2)) == 0x16) {
                // 解析位置信息
                uint8_t x_data[4];
                x_data[2] = oneFrame.at(6);
                x_data[3] = oneFrame.at(5);
                x_data[0] = oneFrame.at(4);
                x_data[1] = oneFrame.at(3);

                float x_pos = 0;
                memcpy(&x_pos, x_data, 4);

                uint8_t s_high = static_cast<uint8_t>(oneFrame.at(19));
                uint8_t s_low  = static_cast<uint8_t>(oneFrame.at(20));
                uint16_t x_status = (s_high << 8) | s_low;

                qDebug() << "[解析成功] 位置=" << x_pos << " 状态=" << x_status;

                // 直接调用处理逻辑，无跨线程延迟！
                handleStepInfoParsed(x_pos, (int)x_status);
            }
            else if (func == 0x10 || func == 0x06) {
                qDebug() << "[解析成功] 写确认包(0x" << QString::number(func, 16) << ")";
                // 写指令确认包
                handleStepInfoParsed(0.0f, -1);
            }
        } else {
            qDebug() << "CRC校验失败！预期:" << calcCRC << "实际:" << recvCRC;
            tcpRecvBuffer.remove(0, 1);
            continue;
        }

        tcpRecvBuffer.remove(0, frameLen);
    }
}

// 位置信息处理 (原sig_stepInfoParsed信号的槽函数逻辑，现在直接调用)
void Widget::handleStepInfoParsed(float xPos, int xStatus)
{
    qDebug() << "[处理] handleStepInfoParsed: x=" << xPos << " xStatus=" << xStatus
             << " m_isWaitingReply=" << m_isWaitingReply
             << " status=" << status
             << " m_currentState=" << (int)m_currentState;

    // 停止超时定时器，释放锁
    m_timeoutTimer->stop();
    m_commTimeoutTimer->stop();
    m_isWaitingReply = false;
    m_isTimeoutPending = false;  // 收到回复，清除超时延迟标志
    m_initRetryCount = 0;        // 收到回复，重置重试计数

    if (xStatus == -1) {
        // 写指令确认包不包含当前位置，不能用传入的 0.0 覆盖 m_realXPos。
        // 只有写确认(0x06/0x10)才能推进初始化队列，防止位置上报被误当成 ACK 造成错位。
        if (!m_commandQueue.isEmpty()) {
            m_commandQueue.removeFirst();
            m_initRetryCount = 0;
            if (m_commandQueue.isEmpty()) {
                onInitQueueEmpty();
            }
        }

        QTimer::singleShot(80, this, &Widget::trySendNext);
        return;
    }

    int currentPos = qRound(xPos);
    m_realXPos = xPos;  // 始终更新实际位置（包括0）

    if (m_currentState != WorkState::Init && currentPos == 0 && xStatus != 0) {
        // 忽略错误的0坐标
    } else {
        ui->tl_widget_positon->setText(QString::number(currentPos));
    }

    // 只在电机停止时更新LED显示和背景颜色
    if (xStatus == 0) {
        // 根据当前位置更新LED名称显示
        if (currentPos >= 0 && currentPos % 36 == 0 && currentPos <= 324) {
            int ledIndex = currentPos / 36;  // 0=LED1, 1=LED2, ...
            if (ledIndex < ui->cb_widget_wave->count() - 1) {
                // 从cb_widget_wave获取LED名称（第一项是"选择"，所以要+1）
                QString ledName = ui->cb_widget_wave->itemText(ledIndex + 1);
                ui->tl_widget_led->setText(ledName);
            } else {
                ui->tl_widget_led->setText(QString("LED%1").arg(ledIndex + 1));
            }
        }

        // 设置LED背景高亮
        int activeIndex = -1;
        if (currentPos >= 0 && currentPos % 36 == 0) {
            activeIndex = currentPos / 36 + 1;
        }

        for (int i = 1; i <= 10; ++i) {
            QLabel *lb = this->findChild<QLabel*>(QString("le%1").arg(i));
            if (lb) {
                bool isCurrent = (i == activeIndex);
                lb->setProperty("highlight", isCurrent);
                lb->style()->unpolish(lb);
                lb->style()->polish(lb);
                lb->update();
            }
        }
    }

    // 处理初始化队列
    // 位置/状态上报不能推进初始化队列——只有写确认(0x06/0x10)才算命令已送达。
    // 否则归零过程中的位置帧会误删仍在等待 ACK 的速度/加速度/减速度等关键指令。
    if (!m_commandQueue.isEmpty()) {
        // 仍在初始化下发中：只更新位置显示，不动队列
        QTimer::singleShot(80, this, &Widget::trySendNext);
        return;
    }
    // 处理运动停止后的逻辑
    else {
        ui->tl_widget_status->setText(xStatus == 0 ? "停止" : "运动中");

        if (xStatus == 0) {
            m_timer->stop();

            if (m_currentState == WorkState::Moving) {
                float targetPos = m_currentLEDIndex * 36.0f;
                float error = targetPos - xPos;

                if (qAbs(error) > 0.1f) {
                    if (m_positionAdjustCount < 3) {
                        m_positionAdjustCount++;
                        qDebug() << ">>> 运动停止但未对齐目标LED位置，补差" << error
                                 << "°（第" << m_positionAdjustCount << "次）";
                        sendRelativeMove(error);
                        return;
                    }
                    // fallthrough to fail below

                    m_currentState = WorkState::Idle;
                    m_positionAdjustCount = 0;
                    qDebug() << ">>> 位置补差失败，停止照射流程，当前位置" << xPos << "°，目标位置" << targetPos << "°";
                    QMessageBox::warning(this, "位置错误", "电机未能停到目标LED位置，已停止照射，请检查电机位置后重试。");
                    return;
                }

                m_positionAdjustCount = 0;
                qDebug() << ">>> 到达目标位置，进入照射流程";
                processArrival();
            }

            // 寻零后的处理 (归零完成)
            if (!status && m_currentState == WorkState::Init) {
                qDebug() << "====== 寻零完成，位置清零 ======";
                qDebug() << "  归零前: status=" << status << " m_currentState=" << (int)m_currentState << " xPos=" << xPos;
                status = 1;
                m_currentState = WorkState::Idle;
                SetXZero();                          // 发送清零命令给下位机
                ui->tl_widget_positon->setText("0"); // UI显示0
                m_realXPos = 0.0f;                   // 清零
                ui->tl_widget_led->setText("等待扫描"); // 归零完成，显示等待扫描
                qDebug() << "  归零后: status=" << status << " m_currentState=" << (int)m_currentState;
                on_cb_widget_wave_activated(ui->cb_widget_wave->currentIndex());
            } else {
                // 调试：为什么不进入归零处理
                static int debugCount = 0;
                if (debugCount < 5 && m_currentState == WorkState::Init) {
                    qDebug() << "[归零调试] 未进入归零: status=" << status << " m_currentState=" << (int)m_currentState;
                    debugCount++;
                }
            }
        }
    }

    // 处理完回复后再发下一条：灯控 ASCII 需保持 ≥80ms 间隔，避免电流未建立就开灯
    QTimer::singleShot(80, this, &Widget::trySendNext);
}

//网口发送
void Widget::sendTcpData(const QByteArray &data)
{
    // 检查 socket 指针且状态必须是已连接
    if (tcpSocket && tcpSocket->state() == QAbstractSocket::ConnectedState) {
        tcpSocket->write(data);
        tcpSocket->flush(); // 确保数据立刻写出
        //qDebug() << "网口 [TX] >>" << data.toHex(' ').toUpper();
    }
}

//串口发送
void Widget::sendSerialData(const QByteArray &data)
{
    // 检查串口对象且必须是打开状态
    if (serialPort && serialPort->isOpen()) {
        serialPort->write(data);
        serialPort->flush();
        //qDebug() << "串口 [TX] >>" << data.toHex(' ').toUpper();
    }
}

void Widget::initWorkerContext()
{
    // 1. 初始化子线程
    workerThread = new QThread(this);
    worker = new work();
    worker->moveToThread(workerThread);

    // 2. 连接数据通道 (串口保留，TCP已在UI线程直接处理)
    connect(this, &Widget::sig_newSerialData, worker, &work::processSerialData);
    // TCP数据不再通过Worker线程处理，避免跨线程信号延迟

    // 3. 超时定时器 A (针对初始化指令队列)
    m_timeoutTimer = new QTimer(this);
    m_timeoutTimer->setSingleShot(true);
    connect(m_timeoutTimer, &QTimer::timeout, this, [this](){
        if (!m_commandQueue.isEmpty()) {
            m_initRetryCount++;
            // 关键运动参数(速度/加速度/减速度等)多试几次，避免静默丢失
            const int maxRetry = 5;
            if (m_initRetryCount >= maxRetry) {
                const QByteArray failed = m_commandQueue.first();
                qWarning() << "--- 初始化指令重试" << maxRetry << "次仍无响应，跳过 ---"
                           << (isNoReplyCommand(failed)
                                   ? QString::fromLatin1(failed).trimmed()
                                   : QString::fromLatin1(failed.toHex(' ')).left(80));
                m_commandQueue.removeFirst();
                m_initRetryCount = 0;
                if (m_commandQueue.isEmpty()) {
                    onInitQueueEmpty();
                }
            } else {
                qDebug() << "--- 初始化指令超时，重试第" << m_initRetryCount << "次 ---";
            }
            m_isWaitingReply = false;
            processNextCommand(); // 重新发送当前命令（未移除）或发送下一条（已移除）
        }
    });

    // 4. 超时定时器 B (针对定时查询位置)
    m_commTimeoutTimer = new QTimer(this);
    m_commTimeoutTimer->setSingleShot(true);
    connect(m_commTimeoutTimer, &QTimer::timeout, this, [this](){
        qDebug() << "--- 定时查询超时! m_isWaitingReply=" << m_isWaitingReply
                 << " 缓冲区大小=" << tcpRecvBuffer.size();
        // 解锁后必须继续发送，否则电流/开灯命令会一直卡在队列里
        m_isWaitingReply = false;
        m_isTimeoutPending = false;
        QTimer::singleShot(10, this, &Widget::trySendNext);
    });

    // 5. 核心信号已移除 - 现在TCP数据直接在UI线程中解析 (processTcpDataInUI)
    //    不再需要跨线程的sig_stepInfoParsed信号

    // 6. 启动线程
    connect(workerThread, &QThread::finished, worker, &QObject::deleteLater);
    workerThread->start();

    // 7. 位置查询定时器
    m_timer = new QTimer(this);
    connect(m_timer, &QTimer::timeout, this, &Widget::onTimeout);
}
//统一组帧发送数据
void Widget::Motorinin()
{
    qDebug() << "====== 电机初始化：设置参数并归零 ======";
    m_timer->stop(); // 初始化时先停掉位置查询定时器
    m_isWaitingReply = false;
    m_isTimeoutPending = false;
    m_commandQueue.clear();
    m_sendQueue.clear();
    m_initRetryCount = 0;

    unsigned char buf[64];
    int len;

    //设置led默认属性 上下限 步进速度 等
    m_commandQueue.append("LD1:LDTEMPSRC=1\r");//设置温度来源
    m_commandQueue.append("LD1:LDTEMPSRC!\r");//保存温度来源
    m_commandQueue.append("LD1:LDRAMPSPEED=999\r");//设置电流限速大小 A\s
    m_commandQueue.append("LD1:LDRAMPSPEED!\r");//保存电流限速
    m_commandQueue.append("LD1:LDSTEPCUR=100\r");//设置步进电流
    m_commandQueue.append("LD1:LDOVPADJTHR=10\r");//设置过压保护阈值
    m_commandQueue.append("LD1:LDOVPADJTHR!\r");//保存过压保护阈值
    m_commandQueue.append("LD1:LDSTEPCUR!\r");//保存步进电流大小
    m_commandQueue.append("QS1:QSMAXPW=900000001\r");//设置最大脉宽
    m_commandQueue.append("QS1:QSMAXPW!\r"); //保存最大脉宽


    // 工作模式/触发源必须在连接初始化时下发：
    // 否则「连接后直接扫描」从未触发 currentIndexChanged，LDCMS/QSTS 不会设置，恒流源不出电流。
    {
        int workMode = ui->cb_widget_workmode->currentIndex(); // 0=连续 1=脉冲 2=重复
        m_commandQueue.append(workMode == 1 ? "LD1:LDCMS=2\r" : "LD1:LDCMS=1\r");
    }
    m_commandQueue.append("QS1:QSTS=0\r");//内部触发


// --- 1. 基础配置 (必须最先发送) ---
    len = XunitType(2, buf);         // 75 77 (类型)  单位类型 脉冲
    m_commandQueue.append(QByteArray((char*)buf, len));

    len = XTable_Type(1, buf);       // 75 82 (单位)  移动类型  旋转
    m_commandQueue.append(QByteArray((char*)buf, len));

    len = XAddr_Pluse(1600, buf);    // 75 7A (脉冲)
    m_commandQueue.append(QByteArray((char*)buf, len));

    // --- 2. 运动参数 (根据正确日志调大数值) ---
    len = XMax_Speed(15, buf);        // 75 AA (速度)
    m_commandQueue.append(QByteArray((char*)buf, len));

    len = XInitialV(0, buf);         // 75 B2 (初速度)
    m_commandQueue.append(QByteArray((char*)buf, len));

    len = XAcceleration(100, buf);     // 75 BA (加速度)
    m_commandQueue.append(QByteArray((char*)buf, len));

    len = XOriginvelocity(100, buf);   // 75 96 (减速度)
    m_commandQueue.append(QByteArray((char*)buf, len));

    // --- 3. 动作指令 ---
    len = XZeroBackReset(buf, 1);    // 75 61 (归零)
    m_commandQueue.append(QByteArray((char*)buf, len));

    // 全部入队后再统一串行发送，禁止在组包过程中调用 trySendNext，
    // 否则会把尚未入队的速度/加速度/减速度等关键帧和前面的灯控帧挤在一起发出。
    qDebug() << "电机初始化指令共" << m_commandQueue.size() << "条，开始串行下发";
    processNextCommand();
}

void Widget::processNextCommand()
{
    if (m_commandQueue.isEmpty()) {
        onInitQueueEmpty();
        return;
    }

    // 只要初始化队列不为空，我们就优先处理它
    // 注意：这里不需要直接写 sendTcpData，统一交给 trySendNext 调度
    trySendNext();
}

bool Widget::isNoReplyCommand(const QByteArray &frame) const
{
    // 灯控/同步 ASCII 指令不产生 Modbus 回包，写出后即可出队
    return frame.startsWith("LD") || frame.startsWith("QS") || frame.startsWith("SY");
}

void Widget::onInitQueueEmpty()
{
    m_timeoutTimer->stop();
    m_initRetryCount = 0;
    qDebug() << "====== 电机初始化完成，开始位置轮询 ======";
    qDebug() << "  当前状态: status=" << status << " m_currentState=" << (int)m_currentState;
    // 初始化完成后，开启定时器进行位置查询
    if (!m_timer->isActive()) {
        m_timer->start(100);
    }
}

void Widget::trySendNext()
{
    // 如果正在等待回复或处于超时延迟期，直接返回
    if (m_isWaitingReply || m_isTimeoutPending) return;

    // 链路不可用时不要出队，避免命令被丢掉且发送锁卡死
    if (!tcpSocket || tcpSocket->state() != QAbstractSocket::ConnectedState) {
        return;
    }

    // 限速：任意两次写出至少间隔 80ms，防止下位机串口/TCP缓冲被冲垮
    // （即使上层重复调度 trySendNext，也只会按节奏发一条）
    {
        const qint64 now = QDateTime::currentMSecsSinceEpoch();
        const qint64 elapsed = now - m_lastSendMs;
        if (m_lastSendMs > 0 && elapsed < 80) {
            QTimer::singleShot(static_cast<int>(80 - elapsed), this, &Widget::trySendNext);
            return;
        }
    }

    QByteArray frame;
    bool fromInitQueue = false;
    if (!m_commandQueue.isEmpty()) {
        frame = m_commandQueue.first(); // 初始化指令等回包后再移除
        fromInitQueue = true;
    } else if (!m_sendQueue.isEmpty()) {
        frame = m_sendQueue.head();     // 先窥视，写出成功再出队
    } else {
        return;
    }

    const qint64 written = tcpSocket->write(frame);
    if (written < 0) {
        // 写失败：命令仍在队头，解锁后重试
        QTimer::singleShot(100, this, &Widget::trySendNext);
        return;
    }
    tcpSocket->flush();
    m_lastSendMs = QDateTime::currentMSecsSinceEpoch();
    qDebug() << "[TX] (" << frame.size() << "B) <<"
             << (isNoReplyCommand(frame)
                     ? QString::fromLatin1(frame).trimmed()
                     : QString::fromLatin1(frame.toHex(' ')).left(80));

    const bool noReply = isNoReplyCommand(frame);

    if (fromInitQueue) {
        if (noReply) {
            // ASCII：无回包，发出即完成，立刻出队，避免堵在队头导致后续
            // 速度/加速度等关键帧的回包被错误地当成它的 ACK 而错位。
            m_commandQueue.removeFirst();
            m_initRetryCount = 0;
            m_isWaitingReply = false;
            if (m_commandQueue.isEmpty()) {
                onInitQueueEmpty();
            }
            QTimer::singleShot(80, this, &Widget::trySendNext);
        } else {
            // Modbus：必须等写确认（0x06/0x10）或超时后才能发下一条
            m_isWaitingReply = true;
            m_timeoutTimer->start(1000);
        }
    } else {
        m_sendQueue.dequeue();
        if (noReply) {
            m_isWaitingReply = false;
            QTimer::singleShot(80, this, &Widget::trySendNext);
        } else {
            m_isWaitingReply = true;
            m_commTimeoutTimer->start(1000);
        }
    }
}

//===== 开始按钮 =====
void Widget::on_pb_widget_start_clicked()
{
    // 防止重复启动
    if (m_currentState == WorkState::Moving || m_currentState == WorkState::Exposing) {
        QMessageBox::information(this, "提示", "当前正在运行中，请先停止！");
        return;
    }

    status = 1; // 确保不会触发寻零逻辑

    // ---- 1. 判断触发模式 ----
    m_isExternalTrigger = (ui->cb_widget_inmode->currentIndex() == 1);

    // 外部触发：不支持波长扫描
    if (m_isExternalTrigger && ui->cb_widget_wave->currentIndex() == 0) {
        QMessageBox::warning(this, "错误", "外部触发模式只支持单个LED，不支持波长扫描！");
        return;
    }

    // ---- 2. 解析工作模式参数 ----
    int workMode = ui->cb_widget_workmode->currentIndex(); // 0=连续 1=脉冲 2=重复
    m_isPulseMode = (workMode == 1);
    m_isRepeatMode = (workMode == 2);

    // 开/关灯时长 T
    if (workMode == 2) {
        // 重复模式：T 来自 le_widge_frequency
        m_delayMs = ui->le_widge_frequency->text().toInt() * 1000;
    } else {
        // 连续/脉冲模式：T 来自 le_widget_time
        m_delayMs = ui->le_widget_time->text().toInt() * 1000;
    }
    if (m_delayMs <= 0) m_delayMs = 2000; // 默认2秒

    // 重复次数 Y（脉冲模式不需要）
    if (!m_isPulseMode) {
        m_repeatTotal = ui->le_widget_dutycycle->text().toInt();
        if (m_repeatTotal <= 0) m_repeatTotal = 1;
    } else {
        m_repeatTotal = 1;
    }

    // ---- 3. 脉冲模式：设置频率和占空比到恒流源 ----
    // 连续/重复也要在每次启动时重申工作模式，避免设备侧模式残留导致不出电流
    {
        int modeIdx = ui->cb_widget_workmode->currentIndex();
        m_sendQueue.enqueue(modeIdx == 1 ? "LD1:LDCMS=2\r" : "LD1:LDCMS=1\r");
    }
    if (m_isPulseMode) {
        int frequency = ui->le_widge_frequency->text().toInt();
        int dutycycle = ui->le_widget_dutycycle->text().toInt();
        if (frequency <= 0) frequency = 1000;
        if (dutycycle <= 0) dutycycle = 50;

        // 计算脉宽(ns)
        long long pulseWidthNs = qRound64((1000000000.0 / frequency) * (dutycycle / 100.0));
        qDebug() << "====== 脉冲模式：频率" << frequency << "Hz，占空比" << dutycycle << "%，脉宽" << pulseWidthNs << "ns，照射" << m_delayMs/1000 << "秒 ======";

        m_sendQueue.enqueue("LD1:LDCMS=2\r");
        m_sendQueue.enqueue(QString::asprintf("QS1:QSADJFREQ=%d\r", frequency).toUtf8());
        m_sendQueue.enqueue(QString::asprintf("QS1:QSADJPW=%d\r", (int)pulseWidthNs).toUtf8());
        trySendNext();
    }

    // ---- 4. 确定目标LED和扫描范围 ----
    m_isScanning = (ui->cb_widget_wave->currentIndex() == 0); // 0=波长扫描
    m_loopCount = 0;
    m_repeatCount = 0;

    if (m_isScanning) {
        // 波长扫描：从 startIndex 到 endIndex
        int startIndex = ui->cb_widget_startwave->currentIndex();
        int endIndex = ui->cb_widget_endwave->currentIndex();

        if (startIndex < 0 || endIndex < 0) {
            QMessageBox::warning(this, "错误",
                                 "开始/结束波长未配置（列表为空）。\n请先打开「设置」配置LED波长并确认。");
            return;
        }

        if (endIndex < startIndex) {
            QMessageBox::warning(this, "错误", "结束位置不能小于开始位置");
            return;
        }

        m_startLEDIndex = startIndex;
        m_currentLEDIndex = startIndex;
        m_endLEDIndex = endIndex;

        QString startWave = ui->cb_widget_startwave->currentText();
        QString endWave = ui->cb_widget_endwave->currentText();
        int totalLEDs = endIndex - startIndex + 1;

        if (m_isRepeatMode) {
            qDebug() << "====== 重复模式波长扫描：" << startWave << "→" << endWave
                     << "，每个LED开/关" << m_delayMs/1000 << "秒×" << m_repeatTotal << "次 ======";
        } else if (m_isPulseMode) {
            qDebug() << "====== 脉冲模式波长扫描：" << startWave << "→" << endWave
                     << "，每个LED照射" << m_delayMs/1000 << "秒 ======";
        } else {
            qDebug() << "====== 连续模式波长扫描：" << startWave << "→" << endWave
                     << "，共" << totalLEDs << "个LED，每个开/关" << m_delayMs/1000 << "秒，循环" << m_repeatTotal << "遍 ======";
        }
    } else {
        // 单个LED
        int waveIndex = ui->cb_widget_wave->currentIndex();
        if (waveIndex < 1) {
            QMessageBox::warning(this, "错误",
                                 "未选择具体LED。\n请先打开「设置」配置LED波长，或在波长下拉框中选择一个LED。");
            return;
        }
        int index = waveIndex - 1;

        m_startLEDIndex = index;
        m_currentLEDIndex = index;
        m_endLEDIndex = index;

        QString ledName = ui->cb_widget_wave->currentText();
        if (m_isExternalTrigger) {
            qDebug() << "====== 外部触发：前往" << ledName << "，开灯（由外部控制） ======";
        } else if (m_isPulseMode) {
            qDebug() << "====== 脉冲模式：前往" << ledName << "，照射" << m_delayMs/1000 << "秒 ======";
        } else if (m_isRepeatMode) {
            qDebug() << "====== 重复模式：前往" << ledName << "，开/关" << m_delayMs/1000 << "秒×" << m_repeatTotal << "次 ======";
        } else {
            qDebug() << "====== 连续模式：前往" << ledName << "，开/关" << m_delayMs/1000 << "秒×" << m_repeatTotal << "次 ======";
        }
    }

    // ---- 5. 移动到目标LED位置 ----
    moveToLED(m_currentLEDIndex);
}

//位移发送函数
void Widget::sendRelativeMove(float distance)
{
    // 照射中禁止再清队列，否则会把尚未发出的 LDADJCUR/LDSW=1 清掉
    if (m_currentState == WorkState::Exposing) {
        qDebug() << ">>> 忽略位移：当前处于照射中，避免清掉电流/开灯指令";
        return;
    }

    qDebug() << ">>> 发送位移指令：移动" << distance << "°，先关灯再移动";
    m_timer->stop();
    m_sendQueue.clear();
    m_isWaitingReply = false;
    m_isTimeoutPending = false;

    //关灯指令
    m_sendQueue.enqueue("LD1:LDSW=0\r");

    //设置速度
    unsigned char buf_speed[32];
    int len_speed = XMax_Speed(15, buf_speed);
    m_sendQueue.enqueue(QByteArray(reinterpret_cast<const char*>(buf_speed), len_speed));

    //补差位移
    unsigned char buf[32];
    int len = XSet_Distance_Long(distance, buf); // 确保该函数接受 float 并正确转为脉冲
    m_sendQueue.enqueue(QByteArray(reinterpret_cast<const char*>(buf), len));

    //启动指令
    unsigned char buf_move[32];
    int len_move = X_Forward(buf_move, 1);
    m_sendQueue.enqueue(QByteArray(reinterpret_cast<const char*>(buf_move), len_move));

    //一次性顺序发出
    trySendNext();

    //延迟恢复位置查询，避开启动瞬间的电流干扰
    QTimer::singleShot(200, this, [this](){ m_timer->start(100); });
}

//===== 到达处理：设置电流 + 开始照射 =====
void Widget::processArrival()
{
    if (m_currentState == WorkState::Idle) return; // 已停止，忽略

    // 必须最先标记为照射中：
    // prepareCurrentCommand/trySendNext 若触发收包嵌套回调，状态若仍是 Moving，
    // sendRelativeMove() 会 clear() 掉刚入队的电流命令，导致只发出开灯。
    m_currentState = WorkState::Exposing;

    int ledIdx = m_currentLEDIndex + 1;
    QString ledName = "LED" + QString::number(ledIdx);
    if (ledIdx < ui->cb_widget_wave->count()) {
        ledName = ui->cb_widget_wave->itemText(ledIdx);
    }

    // 电流命令先入队（此处不要再 trySendNext，避免嵌套回调打乱顺序/清队列）
    if (!prepareCurrentCommand()) {
        m_currentState = WorkState::Idle;
        m_blinkTimer->stop();
        QMessageBox::warning(this, "电流设置失败",
                             QString("无法为 %1 设置电流（LED下标 %2），已停止开灯。\n请先在设置中配置LED波长列表。")
                                 .arg(ledName).arg(m_currentLEDIndex));
        return;
    }

    qDebug() << ">>> 到达" << ledName << "，电流已入队，准备开灯。队列长度=" << m_sendQueue.size()
             << " m_isWaitingReply=" << m_isWaitingReply;

    // 外部触发：只开灯，不自动关灯
    if (m_isExternalTrigger) {
        qDebug() << ">>> 外部触发：到达" << ledName << "，开灯（由外部控制关灯）";
        m_isOnPhase = true;
        m_onPhaseEndMs = 0; // 外部触发无软件定时，不倒计时
        enqueueLedSwitch(true);
        m_isWaitingReply = false;
        m_isTimeoutPending = false;
        trySendNext();
        QTimer::singleShot(50, this, &Widget::trySendNext);
        QTimer::singleShot(200, this, &Widget::trySendNext);
        return;
    }

    // 内部触发：开始开/关灯循环（电流命令已在队列前部，开灯命令随后入队）
    qDebug() << ">>> 到达" << ledName << "，开始照射，开/关时间" << m_delayMs/1000 << "秒，次数" << m_repeatTotal;
    m_repeatCount = 0;
    m_isOnPhase = false;
    startBlinkCycle();
}

//===== 开始一轮开/关灯 =====
void Widget::startBlinkCycle()
{
    // 先开灯（电流命令应在本命令之前入队）
    m_isOnPhase = true;
    markOnPhaseStart();
    enqueueLedSwitch(true);
    m_isWaitingReply = false;
    m_isTimeoutPending = false;
    trySendNext();
    // 看门狗：防止发送锁/嵌套导致队列卡住，确保「电流 + 开灯」最终都能发出
    QTimer::singleShot(50, this, &Widget::trySendNext);
    QTimer::singleShot(200, this, &Widget::trySendNext);
    QTimer::singleShot(500, this, &Widget::trySendNext);
    m_currentState = WorkState::Exposing;

    qDebug() << ">>> LED" << (m_currentLEDIndex + 1) << " 开灯指令已入队，持续" << m_delayMs/1000 << "秒（第" << (m_repeatCount + 1) << "/" << m_repeatTotal << "次）";
    m_blinkTimer->start(m_delayMs);
}

//===== 开/关灯定时器超时 =====
void Widget::onBlinkTimeout()
{
    if (m_isOnPhase) {
        // 开灯阶段结束 → 关灯
        m_isOnPhase = false;
        enqueueLedSwitch(false);
        trySendNext();
        qDebug() << ">>> LED" << (m_currentLEDIndex + 1) << " 关灯";

        // 脉冲模式：只开关一次，关灯后结束
        if (m_isPulseMode) {
            m_blinkTimer->stop();
            // 脉冲模式波长扫描：推进到下一个LED
            if (m_isScanning) {
                if (m_currentLEDIndex < m_endLEDIndex) {
                    m_currentLEDIndex++;
                    qDebug() << ">>> 脉冲扫描：移动到下一个LED" << (m_currentLEDIndex + 1);
                    moveToLED(m_currentLEDIndex);
                } else {
                    finishExposure();
                }
            } else {
                finishExposure();
            }
            return;
        }

        if (!m_isRepeatMode) {
            // 连续模式：照射时间结束后立即关灯并进入下一个动作，不再等待关灯时长。
            m_blinkTimer->stop();
            m_repeatCount++;

            int cyclesForThisLED = m_isScanning ? 1 : m_repeatTotal;
            if (m_repeatCount < cyclesForThisLED) {
                m_isOnPhase = true;
                markOnPhaseStart();
                enqueueLedSwitch(true);
                trySendNext();
                qDebug() << ">>> LED" << (m_currentLEDIndex + 1) << " 开灯，持续" << m_delayMs/1000 << "秒（第" << (m_repeatCount + 1) << "/" << cyclesForThisLED << "次）";
                m_blinkTimer->start(m_delayMs);
                return;
            }

            if (m_isScanning) {
                if (m_currentLEDIndex < m_endLEDIndex) {
                    m_currentLEDIndex++;
                    m_repeatCount = 0;
                    qDebug() << ">>> 连续扫描：移动到下一个LED" << (m_currentLEDIndex + 1);
                    moveToLED(m_currentLEDIndex);
                } else {
                    m_loopCount++;
                    if (m_loopCount < m_repeatTotal) {
                        qDebug() << ">>> 连续扫描：第" << m_loopCount << "遍完成，快速回起点重新开始";
                        m_currentLEDIndex = m_startLEDIndex;
                        m_repeatCount = 0;
                        moveToLED(m_startLEDIndex);
                    } else {
                        finishExposure();
                    }
                }
            } else {
                finishExposure();
            }
            return;
        }

        // 重复模式：关灯阶段也持续 m_delayMs
        m_blinkTimer->start(m_delayMs);
    } else {
        // 关灯阶段结束 → 一个完整周期完成
        m_repeatCount++;

        // 计算当前LED需要完成的次数
        // 连续模式波长扫描：每个LED每遍只做1次开/关
        // 重复模式波长扫描：每个LED独立做Y次开/关
        // 单个LED：做Y次开/关
        int cyclesForThisLED = (m_isScanning && !m_isRepeatMode) ? 1 : m_repeatTotal;

        if (m_repeatCount < cyclesForThisLED) {
            // 当前LED还没完成 → 再次开灯
            m_isOnPhase = true;
            markOnPhaseStart();
            enqueueLedSwitch(true);
            trySendNext();
            qDebug() << ">>> LED" << (m_currentLEDIndex + 1) << " 开灯，持续" << m_delayMs/1000 << "秒（第" << (m_repeatCount + 1) << "/" << cyclesForThisLED << "次）";
            m_blinkTimer->start(m_delayMs);
        } else {
            // 当前LED完成
            m_blinkTimer->stop();

            if (m_isScanning) {
                if (m_isRepeatMode) {
                    // 重复模式：每个LED独立完成Y次后，移动到下一个LED
                    if (m_currentLEDIndex < m_endLEDIndex) {
                        m_currentLEDIndex++;
                        m_repeatCount = 0;
                        qDebug() << ">>> 重复扫描：LED完成，移动到下一个LED" << (m_currentLEDIndex + 1);
                        moveToLED(m_currentLEDIndex);
                    } else {
                        finishExposure();
                    }
                } else {
                    // 连续模式：每个LED做1次，整个序列循环Y遍
                    if (m_currentLEDIndex < m_endLEDIndex) {
                        // 还有下一个LED
                        m_currentLEDIndex++;
                        m_repeatCount = 0;
                        qDebug() << ">>> 连续扫描：移动到下一个LED" << (m_currentLEDIndex + 1);
                        moveToLED(m_currentLEDIndex);
                    } else {
                        // 一遍跑完
                        m_loopCount++;
                        if (m_loopCount < m_repeatTotal) {
                            // 还有下一遍 → 快速回起点
                            qDebug() << ">>> 连续扫描：第" << m_loopCount << "遍完成，快速回起点重新开始";
                            m_currentLEDIndex = m_startLEDIndex;
                            m_repeatCount = 0;
                            moveToLED(m_startLEDIndex);
                        } else {
                            finishExposure();
                        }
                    }
                }
            } else {
                // 单个LED完成
                finishExposure();
            }
        }
    }
}

//===== 照射结束清理 =====
void Widget::finishExposure()
{
    m_blinkTimer->stop();
    m_isOnPhase = false;
    m_onPhaseEndMs = 0;
    m_ledOffDueToZeroCurrent = false;
    m_isScanning = false;
    m_isRepeatMode = false;
    m_isPulseMode = false;
    m_currentState = WorkState::Idle;
    m_startLEDIndex = 0;
    m_positionAdjustCount = 0;

    // 确保关灯
    m_sendQueue.enqueue("LD1:LDSW=0\r");
    trySendNext();

    qDebug() << "====== 照射任务全部完成 ======";
    QMessageBox::information(this, "完成", "照射任务完成");
}

//===== 移动到指定LED位置 (ledIndex: 0-based) =====
void Widget::moveToLED(int ledIndex)
{
    m_currentLEDIndex = ledIndex;
    m_positionAdjustCount = 0;
    float targetPos = ledIndex * 36.0f;
    float distance = targetPos - m_realXPos;
    qDebug() << ">>> 移动到LED" << (ledIndex + 1) << "，目标位置" << targetPos << "°，位移" << distance << "°";
    m_currentState = WorkState::Moving;  // 关键：标记为移动中，到达后才会触发 processArrival

    if (qAbs(distance) < 0.1f) {
        qDebug() << ">>> 当前已在LED" << (ledIndex + 1) << "目标位置，跳过移动，直接进入照射流程";
        // 与 sendRelativeMove 对齐：停位置轮询 + 解除发送锁，
        // 否则脉冲模式下 LDADJCUR/LDSW 会被位置查询挡住，看起来像“没发送电流/开灯命令”
        m_timer->stop();
        m_isWaitingReply = false;
        m_isTimeoutPending = false;
        processArrival();
        // processArrival 只入队，这里确保电流 + 开灯指令真正发出去
        trySendNext();
        QTimer::singleShot(50, this, &Widget::trySendNext);
        QTimer::singleShot(200, this, &Widget::trySendNext);
        QTimer::singleShot(500, this, &Widget::trySendNext);
        return;
    }

    sendRelativeMove(distance);
}

//===== 当前LED电流设定(mA) =====
int Widget::currentSetpointMa() const
{
    QLineEdit *edit = this->findChild<QLineEdit*>(QString("le_widget_minled_%1").arg(m_currentLEDIndex + 1));
    return edit ? edit->text().toInt() : 0;
}

//===== 记录开灯阶段截止时间（用于剩余照射时间倒计时）=====
void Widget::markOnPhaseStart()
{
    m_onPhaseEndMs = QDateTime::currentMSecsSinceEpoch() + m_delayMs;
    updateRemainingTime();
}

//===== 刷新剩余照射时间显示 =====
void Widget::updateRemainingTime()
{
    // 仅照射开灯阶段显示倒计时；移动/关灯/空闲均为0
    if (m_currentState == WorkState::Exposing && m_isOnPhase && m_onPhaseEndMs > 0) {
        qint64 remainMs = m_onPhaseEndMs - QDateTime::currentMSecsSinceEpoch();
        if (remainMs < 0) remainMs = 0;
        int remainSec = static_cast<int>((remainMs + 999) / 1000); // 向上取整到秒
        ui->tl_widget_time->setText(QString::number(remainSec));
    } else {
        ui->tl_widget_time->setText("0");
    }
}

//===== 开关灯：电流为0时禁止开灯（0电流仍可能有微光）=====
void Widget::enqueueLedSwitch(bool on)
{
    if (on) {
        if (currentSetpointMa() == 0) {
            m_ledOffDueToZeroCurrent = true;
            m_sendQueue.enqueue("LD1:LDSW=0\r");
            qDebug() << ">>> 电流为0，忽略开灯指令并保持关灯";
            return;
        }
        m_ledOffDueToZeroCurrent = false;
        m_sendQueue.enqueue("LD1:LDSW=1\r");
    } else {
        m_ledOffDueToZeroCurrent = false;
        m_sendQueue.enqueue("LD1:LDSW=0\r");
    }
}

//===== 根据当前LED设置恒流源电流 =====
bool Widget::prepareCurrentCommand()
{
    int ledIndex = m_currentLEDIndex + 1; // 1-based
    if (ledIndex < 1 || ledIndex > 10) {
        qDebug() << ">>> LED下标越界:" << m_currentLEDIndex << "，跳过电流设置";
        return false;
    }

    QString objectName = QString("le_widget_minled_%1").arg(ledIndex);
    QLineEdit *currentLedEdit = this->findChild<QLineEdit*>(objectName);

    if (currentLedEdit) {
        double rawValue = currentLedEdit->text().toDouble();
        double currentVal = rawValue / 1000.0;
        QString adjCmd = QString("LD1:LDADJCUR=%1\r").arg(currentVal, 0, 'f', 3);
        // 只入队、不 trySendNext：发送由 processArrival/startBlinkCycle 统一触发，
        // 避免嵌套收包回调在 Moving 状态下 clear() 掉本条电流命令。
        // 与 Motorini 中 LDTEMPSRC/LDRAMPSPEED 一致：赋值后必须发 "!" 才会生效。
        m_sendQueue.enqueue(adjCmd.toUtf8());
        m_sendQueue.enqueue("LD1:LDADJCUR!\r");
        qDebug() << ">>> 设置LED" << ledIndex << "电流：" << currentVal << "A 命令=" << adjCmd.trimmed() << " + LD1:LDADJCUR!";
        return true;
    }

    qDebug() << ">>> 未找到LED" << ledIndex << "电流输入框，跳过电流设置";
    return false;
}

//lineedit和qslider改变发送
void Widget::processLedValueChange(int index, int value, QObject* initiator)
{
    // 1. 找到对应的两个组件指针
    QLineEdit* edit = this->findChild<QLineEdit*>(QString("le_widget_minled_%1").arg(index));
    QSlider* slider = this->findChild<QSlider*>(QString("vs_widget_%1").arg(index));

    if(!edit || !slider) return;

    // 2. 同步 UI（关键：只有不是发起者的那个组件才需要更新，防止死循环）
    if (initiator != edit) {
        // 阻止信号暂避循环，虽然 setText 本身不触发，但这是好习惯
        edit->blockSignals(true);
        edit->setText(QString::number(value));
        edit->blockSignals(false);
    }
    if (initiator != slider) {
        slider->blockSignals(true);
        slider->setValue(value);
        slider->blockSignals(false);
    }

    m_latestChange.index = index;
    m_latestChange.value = value;
    m_latestValue = value;

}

//发送移动命令
void Widget::Distance(int num)
{   //数据帧 方向
    unsigned char buf[32];
    int len = X_Forward(buf,num);
    QByteArray data(reinterpret_cast<const char*>(buf), len);
    m_sendQueue.enqueue(data); // 进栈/入队
    trySendNext();             // 尝试下发
    m_timer->start(100);
}

//发送每次移动的距离
void Widget::DistanceLong()
{
    int index = ui->cb_widget_wave->currentIndex()-1;      //获取要移动的距离的下标
    int nnm=index*36-ui->tl_widget_positon->text().toInt(); //获取要移动的距离
    qDebug()<<index<<nnm;
    unsigned char buf[32];
    int len = XSet_Distance_Long(nnm,buf);
    QByteArray data(reinterpret_cast<const char*>(buf), len);
    m_sendQueue.enqueue(data); // 进栈/入队
    trySendNext();             // 尝试下发
}




//归零
void Widget::SetXZero()
{
    //上电归零
    unsigned char buf[32];
    int len = RestPosition(buf);
    QByteArray data(reinterpret_cast<const char*>(buf), len);

    m_sendQueue.enqueue(data); // 进栈/入队
    trySendNext();             // 尝试下发

}

//获取当前位置
void Widget::onTimeout()
{
    // 如果正在等待回复或处于超时延迟期，不要往队列里堆积命令
    if (m_isWaitingReply || m_isTimeoutPending) return;

    unsigned char buf[8];
    int len = GetStepPosition(buf);
    QByteArray data(reinterpret_cast<const char*>(buf), len);

    m_sendQueue.enqueue(data); // 进栈/入队
    trySendNext();             // 尝试下发
}


//停止
void Widget::on_pb_widget_stop_clicked()
{
    qDebug() << "====== 命令：停止，关闭LED，停止电机 ======";

    // 停止所有定时器
    if (m_blinkTimer) m_blinkTimer->stop();
    m_timer->stop();
    m_commTimeoutTimer->stop();

    // 重置状态
    m_currentState = WorkState::Idle;
    status = 1;
    m_isScanning = false;
    m_isRepeatMode = false;
    m_isPulseMode = false;
    m_isExternalTrigger = false;
    m_isOnPhase = false;
    m_onPhaseEndMs = 0;
    m_ledOffDueToZeroCurrent = false;
    m_repeatCount = 0;
    m_loopCount = 0;
    m_startLEDIndex = 0;
    m_positionAdjustCount = 0;

    // 清空发送队列
    m_sendQueue.clear();
    m_commandQueue.clear();
    m_isWaitingReply = false;
    m_isTimeoutPending = false;

    // 关灯
    m_sendQueue.enqueue("LD1:LDSW=0\r");
    // 电机停止
    unsigned char buf_stop[128];
    int len_stop = Axis_Stop(buf_stop);
    m_sendQueue.enqueue(QByteArray((char*)buf_stop, len_stop));
    trySendNext();

    // 停止后重新查询当前位置，避免下一次扫描沿用运动中的旧位置。
    QTimer::singleShot(300, this, [this]() {
        if (m_currentState == WorkState::Idle) {
            m_timer->start(100);
        }
    });

    ui->tl_widget_status->setText("已停止");
    on_cb_widget_wave_activated(ui->cb_widget_wave->currentIndex());
}

//电源复位
void Widget::on_pb_widget_reset_clicked()
{
    qDebug() << "====== 命令：系统复位，停止电机，重启下位机 ======";
    // 两条都走初始化队列：Modbus 等 ACK 后再发复位，避免复位命令抢跑
    unsigned char buf[128];
    int len = Axis_Stop(buf);
    m_commandQueue.append(QByteArray((char*)buf, len));
    m_commandQueue.append("SYS:RESET=1\r");
    trySendNext();
}


//波长选择
void Widget::on_cb_widget_wave_activated(int index)
{
    QString selectedWave = ui->cb_widget_wave->currentText();
    if (index > 0) {
        qDebug() << "选择LED：" << selectedWave;
    } else {
        qDebug() << "选择模式：波长扫描";
    }
    //处理开始/结束波长下拉框的使能逻辑
    bool isScanningMode = (index <= 0); //代表波长扫描模式
    ui->cb_widget_startwave->setEnabled(isScanningMode);
    ui->cb_widget_endwave->setEnabled(isScanningMode);

    //确定哪些编号的 UI 应该被激活
    QSet<int> activeIndices;
    if (!isScanningMode) {
        // 具体 LED 模式：只激活当前选中的 index
        activeIndices.insert(index);
    } else {
        // 波长扫描模式：激活从 Start 到 End 范围内的所有 UI
        int start = ui->cb_widget_startwave->currentIndex() + 1;
        int end = ui->cb_widget_endwave->currentIndex() + 1;
        // 确保循环逻辑正确（防止 start > end 的情况）
        for (int i = qMin(start, end); i <= qMax(start, end); ++i) {
            activeIndices.insert(i);
        }
    }

    // 3. 遍历 1-10，统一管理所有控件的状态
    for (int i = 1; i <= 10; ++i) {
        bool shouldEnable = activeIndices.contains(i);

        // --- A. 查找并设置输入框和滑块的使能状态 (Enabled/Disabled) ---
        QLineEdit *leMin = this->findChild<QLineEdit*>(QString("le_widget_minled_%1").arg(i));
        QLineEdit *leMax = this->findChild<QLineEdit*>(QString("le_widget_maxled_%1").arg(i));
        QSlider *vs = this->findChild<QSlider*>(QString("vs_widget_%1").arg(i));

        if (leMin && status==1) leMin->setEnabled(shouldEnable);
        if (leMax && status==1) leMax->setEnabled(shouldEnable);
        if (vs && status==1) vs->setEnabled(shouldEnable);

        // --- B. 查找并处理 Label 的高亮样式 (保持你原有的逻辑) ---
        QLabel *lb = this->findChild<QLabel*>(QString("le%1").arg(i));
        if (lb) {
            // 在扫描模式下，通常不全亮，或者根据你的需求决定是否高亮
            // 这里逻辑改为：如果是当前选中的(单选)或者在扫描范围内，则高亮
            lb->setProperty("highlight", shouldEnable);
            lb->style()->unpolish(lb);
            lb->style()->polish(lb);
            lb->update();
        }
    }
}

//樣式設置
void Widget::uistyle()
{
    // 使用 R"(...)" 原始字符串
    QString style = R"(
        /* 1. 通用输入框基础样式 */
        QLineEdit {
            border: 2px solid #dcdfe6;
            border-radius: 5px;
            padding: 4px;
            background: #ffffff;
        }
        QLineEdit:focus {
            border-color: #414688;
        }

        /* 2. 精准定位：可用状态下的输入框 */
        QLineEdit[objectName^="le_widget_minled_"]:enabled,
        QLineEdit[objectName^="le_widget_maxled_"]:enabled {
            background-color: #f0f2f5;
            border: 2px solid #d0cdcd;
            color: #303133;
            font-weight: bold;
        }

        /* 3. 禁用状态下的输入框 */
        QLineEdit[objectName^="le_widget_minled_"]:disabled,
        QLineEdit[objectName^="le_widget_maxled_"]:disabled {
            background-color: rgba(240, 240, 240, 0.3);
            border: 1px solid #eeeeee;
            color: #c0c4cc;
        }

        /* 4. 垂直滑动条整体美化 */
        QSlider::groove:vertical {
            background: qlineargradient(x1:0, y1:0, x2:1, y2:0, stop:0 #d3d3d3, stop:1 #f0f0f0);
            width: 10px;
            border-radius: 5px;
            border: 1px solid #bcbcbc;
        }

        QSlider::handle:vertical {
            background: qlineargradient(x1:0, y1:0, x2:1, y2:1, stop:0 #42a5f5, stop:1 #1976d2);
            border: 1px solid #1565c0;
            height: 22px;
            margin: 0 -7px;
            border-radius: 11px;
        }

        /* 5. 滑块进度显色 */
        QSlider::add-page:vertical {
            background: #2196f3;
            border-radius: 5px;
        }
        QSlider::sub-page:vertical {
            background: #e0e0e0;
            border-radius: 5px;
        }

        /* 6. QLabel 状态高亮 (这里替换成了你刚才要求的增强样式) */
        QLabel[highlight="true"] {
            color: #ffffff;             /* 文字改白色 */
            background: #1565c0;        /* 深蓝色背景 */
            font-size: 16pt;
            font-weight: bold;
            border: 2px solid #0d47a1;  /* 深蓝边框 */
            border-radius: 6px;
            padding: 2px;
        }

        QLabel[highlight="false"] {
            color: #909399;
            background: #f5f7fa;        /* 浅灰色底 */
            font-size: 15pt;
            font-weight: normal;
            border: 1px solid #dcdfe6;
            border-radius: 6px;
            padding: 2px;
        }
    )";

    this->setStyleSheet(style);
}

void Widget::initui()
{
    ui->cb_widget_startwave->setEnabled(true);
    ui->cb_widget_endwave->setEnabled(true);
    ui->le_widge_frequency->setEnabled(false);
    ui->tl_widget_mode->setText("连续模式");
    ui->tl_widget_time->setText("0");
    ui->tl_widget_status->setText("等待连接");
    ui->tl_widget_actualtrigger->setText("内部触发");
    ui->tl_widget_work->setText(" ");
    ui->tl_widget_Frequency->setText(" ");
    ui->tl_widget_led->setText("等待连接");
    ui->tl_widget_Frequency->setText("无");
    ui->tl_widget_work->setText("无");
    ui->le_widget_time->setText("5");
    ui->le_widget_dutycycle->setText("1");

}



void Widget::on_cb_widget_workmode_currentIndexChanged(int index)
{
    QString mode = ui->cb_widget_workmode->currentText();
    qDebug() << "切换工作模式：" << mode;
    ui->tl_widget_mode->setText(mode);

    ui->le_widge_frequency->setEnabled(false);
    if (index == 0) {
        // ===== 连续模式 =====
        m_sendQueue.enqueue("LD1:LDCMS=1\r");
        trySendNext();

        // label: 重复时间 / 重复次数
        ui->label_17->setText("重复时间");
        ui->label_40->setText("s");
        ui->label_18->setText("重复次数");
        ui->label_41->setText("次");

        // 控件使能
        ui->le_widget_time->setEnabled(true);
        ui->le_widge_frequency->setEnabled(true);
        ui->le_widget_dutycycle->setEnabled(true);
        ui->le_widge_frequency->setEnabled(false);
        ui->le_widget_time->setEnabled(true);

        // 同步：le_widge_frequency = le_widget_time
        if (!ui->le_widget_time->text().isEmpty()) {
            ui->le_widge_frequency->setText(ui->le_widget_time->text());
        }

        // 默认值
        if (ui->le_widget_time->text().isEmpty()) ui->le_widget_time->setText("5");
        if (ui->le_widget_dutycycle->text().isEmpty()) ui->le_widget_dutycycle->setText("1");

        // 预览标签
        ui->tl_widget_Frequency->setText(ui->le_widget_time->text());
        ui->tl_widget_work->setText(ui->le_widget_dutycycle->text());
    }
    else if (index == 1) {
        // ===== 脉冲模式 =====
        m_sendQueue.enqueue("LD1:LDCMS=2\r");
        trySendNext();

        // label: 脉冲频率 / 占空比
        ui->label_17->setText("脉冲频率");
        ui->label_40->setText("Hz");
        ui->label_18->setText("占空比");
        ui->label_41->setText("%");

        // 控件使能
        ui->le_widget_time->setEnabled(true);
        ui->le_widge_frequency->setEnabled(true);
        ui->le_widget_dutycycle->setEnabled(true);

        // 默认值
        if (ui->le_widge_frequency->text().isEmpty()) ui->le_widge_frequency->setText("350");
        if (ui->le_widget_dutycycle->text().isEmpty()) ui->le_widget_dutycycle->setText("50");

        // 预览标签
        ui->tl_widget_Frequency->setText(ui->le_widge_frequency->text());
        on_le_widge_frequency_editingFinished();
    }
    else if (index == 2) {
        // ===== 重复模式 =====
        m_sendQueue.enqueue("LD1:LDCMS=1\r");
        trySendNext();

        // label: 重复时间 / 重复次数
        ui->label_17->setText("重复时间");
        ui->label_40->setText("s");
        ui->label_18->setText("重复次数");
        ui->label_41->setText("次");


        // 控件使能
        ui->le_widget_time->setEnabled(true);
        ui->le_widge_frequency->setEnabled(true);
        ui->le_widget_dutycycle->setEnabled(true);
        ui->le_widge_frequency->setEnabled(true);
        ui->le_widget_time->setEnabled(false);

        // 同步：le_widget_time = le_widge_frequency
        if (!ui->le_widge_frequency->text().isEmpty()) {
            ui->le_widget_time->setText(ui->le_widge_frequency->text());
        }

        // 默认值
        if (ui->le_widge_frequency->text().isEmpty()) ui->le_widge_frequency->setText("1");
        if (ui->le_widget_dutycycle->text().isEmpty()) ui->le_widget_dutycycle->setText("10");

        // 预览标签
        ui->tl_widget_work->setText("无");
        ui->tl_widget_Frequency->setText("无");
    }
}


//脉宽等于   占空比*10九次方除频率   tw=(D*10**9)/f


//结束led
void Widget::on_cb_widget_endwave_activated(int index)
{

    if(index<ui->cb_widget_startwave->currentIndex())
    {
        QMessageBox::warning(this,"选择错误","结束波长不能小于开始波长");
        return;
    }
    on_cb_widget_wave_activated(ui->cb_widget_wave->currentIndex());
}

//开始led
void Widget::on_cb_widget_startwave_activated(int index)
{
    on_cb_widget_wave_activated(ui->cb_widget_wave->currentIndex());
}


void Widget::on_le_widget_time_editingFinished()
{
    QString str = ui->le_widget_time->text();
    updateRemainingTime();

    // 连续模式：le_widge_frequency 同步到 le_widget_time
    if (ui->cb_widget_workmode->currentIndex() == 0) {
        ui->le_widge_frequency->setText(str);
        ui->tl_widget_Frequency->setText(str);
    }
}

//触发模式
void Widget::on_cb_widget_inmode_activated(int index)
{
    QString triggerMode = ui->cb_widget_inmode->currentText();
    qDebug() << "切换触发模式：" << triggerMode;
    ui->tl_widget_actualtrigger->setText(triggerMode);

    if (index) {
        // ===== 外部触发 =====
        // 全外部触发
        m_sendQueue.enqueue("QS1:QSTS=2\r");
        trySendNext();
        ui->le_widget_time->setEnabled(false);
        ui->le_widge_frequency->setEnabled(false);
        ui->le_widget_dutycycle->setEnabled(false);
    } else {
        // ===== 内部触发 =====
        // 切换到内部触发时，关闭LED
        qDebug() << ">>> 切换到内部触发，关闭LED";
        m_sendQueue.enqueue("LD1:LDSW=0\r");
        m_sendQueue.enqueue("QS1:QSTS=0\r");    // 内部触发
        trySendNext();

        // 恢复控件使能（根据当前工作模式）
        int workMode = ui->cb_widget_workmode->currentIndex();
        ui->le_widget_time->setEnabled(true);
        ui->le_widge_frequency->setEnabled(true);
        ui->le_widget_dutycycle->setEnabled(true);
        Q_UNUSED(workMode);
    }
}


void Widget::on_le_widge_frequency_editingFinished()
{
    int workMode = ui->cb_widget_workmode->currentIndex();

    if (workMode == 1) {
        // ===== 脉冲模式：频率设置 =====
        int x = ui->le_widge_frequency->text().toInt();
        if (x > 10000) {
            QMessageBox::warning(this, "输入错误", "频率设置范围为1-10KHz！");
            ui->le_widge_frequency->setText("10000");
        } else if (x < 1) {
            QMessageBox::warning(this, "输入错误", "频率设置范围为1-10KHz！");
            ui->le_widge_frequency->setText("1");
        }

        int frequency = ui->le_widge_frequency->text().toInt();
        int dutycycle = ui->le_widget_dutycycle->text().toInt();

        // 计算脉宽(ns): tw = (D * 10^9) / f
        long long pulsewidth = qRound64((1000000000.0 / frequency) * (dutycycle / 100.0));

        ui->tl_widget_Frequency->setText(QString::number(frequency));
        ui->tl_widget_work->setText(QString::number(pulsewidth));

        m_sendQueue.enqueue(QString::asprintf("QS1:QSADJFREQ=%d\r", frequency).toUtf8());
        m_sendQueue.enqueue(QString::asprintf("QS1:QSADJPW=%d\r", (int)pulsewidth).toUtf8());
        trySendNext();
        qDebug() << "脉冲参数：频率" << frequency << "Hz，脉宽" << pulsewidth << "ns";
    }
    else if (workMode == 2) {
        // ===== 重复模式：le_widget_time 同步到 le_widge_frequency =====
        ui->le_widget_time->setText(ui->le_widge_frequency->text());
        updateRemainingTime();
        ui->tl_widget_Frequency->setText(ui->le_widge_frequency->text());
    }
    else {
        // ===== 连续模式：le_widge_frequency 同步到 le_widget_time =====
        ui->tl_widget_Frequency->setText(ui->le_widge_frequency->text());
    }
}


void Widget::on_le_widget_dutycycle_editingFinished()
{
    int workMode = ui->cb_widget_workmode->currentIndex();

    if (workMode == 1) {
        // ===== 脉冲模式：占空比设置 =====
        int x = ui->le_widget_dutycycle->text().toInt();
        if (x > 90) {
            QMessageBox::warning(this, "输入错误", "占空比的范围为10%~90%！");
            ui->le_widget_dutycycle->setText("90");
        } else if (x < 10) {
            QMessageBox::warning(this, "输入错误", "占空比的范围为10%~90%！");
            ui->le_widget_dutycycle->setText("10");
        }

        int dutycycle = ui->le_widget_dutycycle->text().toInt();
        int frequency = ui->le_widge_frequency->text().toInt();
        if (frequency <= 0) frequency = 1000;

        // 计算脉宽(ns): tw = (D * 10^9) / f
        long long pulsewidth = qRound64((1000000000.0 / frequency) * (dutycycle / 100.0));

        ui->tl_widget_work->setText(QString::number(pulsewidth));
        m_sendQueue.enqueue(QString::asprintf("QS1:QSADJPW=%d\r", (int)pulsewidth).toUtf8());
        trySendNext();
        qDebug() << "占空比" << dutycycle << "%，脉宽" << pulsewidth << "ns";
    }
    else {
        // ===== 连续/重复模式：重复次数 =====
        int count = ui->le_widget_dutycycle->text().toInt();
        if (count <= 0) {
            ui->le_widget_dutycycle->setText("1");
            count = 1;
        }
        ui->tl_widget_work->setText(QString::number(count));
    }
}
