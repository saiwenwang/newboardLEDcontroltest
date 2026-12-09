#include "work.h"

work::work(QObject *parent) : QObject(parent) {}

//串口接收的函数 解析
void work::processSerialData(const QByteArray &data)
{

}
//网口接受函数 解析
void work::processTcpData(const QByteArray &data)
{
    //将网口收到的新数据存入网口专用缓冲区
    tcpRecvBuffer.append(data);

    while (true) {
        //最小长度检查：[地址1B][功能1B][字节数1B][...数据...][CRC低1B][CRC高1B]
        // Modbus 回包最小长度通常为 5 字节
        if (tcpRecvBuffer.size() < 5) break;

        const uint8_t *buf = reinterpret_cast<const uint8_t*>(tcpRecvBuffer.constData());
        uint8_t func = buf[1];

        //根据功能码判断预期的总帧长
        int frameLen = 0;
        if (func == 0x03) {
            //读寄存器：头3字节 + 数据长度(buf[2]) + 2字节CRC
            frameLen = buf[2] + 5;
        } else if (func == 0x06 || func == 0x10) {
            //写寄存器确认：固定 8 字节
            frameLen = 8;
        } else {
            // 遇到未知功能码，可能是错位，移除首字节继续搜寻
            tcpRecvBuffer.remove(0, 1);
            continue;
        }

        //如果长度不合理，剔除脏数据
        if (frameLen > 256) {
            tcpRecvBuffer.remove(0, 1);
            continue;
        }

        if (tcpRecvBuffer.size() < frameLen) break;

        //提取完整的一帧
        QByteArray oneFrame = tcpRecvBuffer.left(frameLen);

        //CRC16校验逻辑  从开头到CRC之前的字节(frameLen-2)
        uint16_t calcCRC = crc16_modbus(reinterpret_cast<const uint8_t*>(oneFrame.constData()), frameLen - 2);

        // 提取包末尾的实际 CRC（Modbus 规定低位在前）
        uint8_t low  = static_cast<uint8_t>(oneFrame.at(frameLen - 2));
        uint8_t high = static_cast<uint8_t>(oneFrame.at(frameLen - 1));
        uint16_t recvCRC = low | (high << 8);

        // 7. 校验比对
        if (calcCRC == recvCRC) {
            // 校验通过，发送信号给 UI 或后续逻辑
            emit tcpCommandParsed(oneFrame.toHex(' ')); // 或者抛出整个 QByteArray
            //***********************************************************************************************
            if (func == 0x03 && static_cast<uint8_t>(oneFrame.at(2)) == 0x16) {

                // --- 解析 X 轴位置 (IEEE 754 浮点数) ---
                // Modbus 浮点数通常是大端序 (ABCD)，即 oneFrame[3] 是高字节
                uint8_t x_data[4];
                x_data[2] = oneFrame.at(6); // 低字节 D
                x_data[3] = oneFrame.at(5); // C
                x_data[0] = oneFrame.at(4); // B
                x_data[1] = oneFrame.at(3); // 高字节 A

                float x_pos = 0;
                memcpy(&x_pos, x_data, 4);

                // --- 解析 X 轴运动状态 (2字节) ---
                // 布局: X(4)+Y(4)+Z(4)+R(4) = 16 字节
                // 状态位紧随其后: 字节索引 3(头)+16(偏移) = 19
                uint8_t s_high = static_cast<uint8_t>(oneFrame.at(19));
                uint8_t s_low  = static_cast<uint8_t>(oneFrame.at(20));
                uint16_t x_status = (s_high << 8) | s_low;

                // 3. 发送结构化解析信号（需要在 work.h 声明这个信号）
                emit sig_stepInfoParsed(x_pos, (int)x_status);

                //qDebug() << QString("解析成功: X=%1, Status=%2").arg(x_pos).arg(x_status);
            }
            else if (func == 0x10 || func == 0x06) {
                // 关键：写指令确认包，也必须发信号解锁主线程！
                // 我们传一个状态 -1 表示这是个“确认包”而非“数据包”
                emit sig_stepInfoParsed(0.0f, -1);

            }
            //qDebug() << "网口 Modbus-CRC 校验成功:" << oneFrame.toHex(' ');
        } else {
            qDebug() << "网口 Modbus-CRC 校验失败！预期:" << calcCRC << "实际:" << recvCRC;
            // 校验失败移除首字节，重新对齐
            tcpRecvBuffer.remove(0, 1);
            continue;
        }

        //移除已处理的帧 准备下一次循环（处理可能的粘包）
        tcpRecvBuffer.remove(0, frameLen);
    }
}

uint16_t work::crc16_modbus(const uint8_t *data, int len)
{
    uint16_t crc = 0xFFFF;
    while (len--) {
        crc ^= *data++;
        for (int i = 0; i < 8; i++)
            crc = (crc & 1) ? (crc >> 1) ^ 0xA001 : (crc >> 1);
    }
    return crc;
}

