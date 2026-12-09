#include <string.h>
#include <QDebug>
#include "control.h"
//计算crc
uint16_t crc16_modbus(const uint8_t *data, int len)//校验
{
    uint16_t crc = 0xFFFF;
    while (len--) {
        crc ^= *data++;
        for (int i = 0; i < 8; i++)
            crc = (crc & 1) ? (crc >> 1) ^ 0xA001 : (crc >> 1);
    }
    return crc;
}

//设置移动距离------------------------------------------------------------------------------------------------------------------------------
int XSet_Distance_Long(float distance, unsigned char *buf)
{
    // // 把 float 转成字节数组
    union {
        float f;
        uint8_t b[4];
    } u;
    u.f = distance;
    // 拆高低 16 位
    // uint16_t low  =  distance        & 0xFFFF;
    // uint16_t high = (distance >> 16) & 0xFFFF;
    /* 组帧：01 10 75A1 0002 04 HIGH LOW CRC */
    buf[0] = 0x01;
    buf[1] = 0x10;
    buf[2] = 0x75;
    buf[3] = 0xA3;  // 30115 X距离
    buf[4] = 0x00;
    buf[5] = 0x02;
    buf[6] = 0x04;
    // buf[7] = (high >> 8) & 0xFF;
    // buf[8] =  high       & 0xFF;
    // buf[9] = (low  >> 8) & 0xFF;
    // buf[10]=  low        & 0xFF;

    buf[7]  = u.b[3]; // 高字节
    buf[8]  = u.b[2]; // 低字节
    buf[9]  = u.b[1]; // 高字节
    buf[10] = u.b[0]; // 低字节

    unsigned short crc = crc16_modbus(buf, 11);
    buf[11] =  crc & 0xFF;
    buf[12] = (crc >> 8) & 0xFF;

    return 13;  // 固定 13 字节

}

int YSet_Distance_Long(float distance, unsigned char *buf)
{
    union {
        float f;
        uint8_t b[4];
    } u;
    u.f = distance;

    /* 组帧：01 10 75A1 0002 04 HIGH LOW CRC */
    buf[0] = 0x01;
    buf[1] = 0x10;
    buf[2] = 0x75;
    buf[3] = 0xA5;  // 30117 Y距离
    buf[4] = 0x00;
    buf[5] = 0x02;
    buf[6] = 0x04;
    buf[7]  = u.b[3]; // 高字节
    buf[8]  = u.b[2]; // 低字节
    buf[9]  = u.b[1]; // 高字节
    buf[10] = u.b[0]; // 低字节

    unsigned short crc = crc16_modbus(buf, 11);
    buf[11] =  crc & 0xFF;
    buf[12] = (crc >> 8) & 0xFF;
    return 13;  // 固定 13 字节
}

int ZSet_Distance_Long(int distance, unsigned char *buf)
{
    // 拆高低 16 位
    uint16_t low  =  distance        & 0xFFFF;
    uint16_t high = (distance >> 16) & 0xFFFF;

    /* 组帧：01 10 75A1 0002 04 HIGH LOW CRC */
    buf[0] = 0x01;
    buf[1] = 0x10;
    buf[2] = 0x75;
    buf[3] = 0xA7;  // 30119 Z距离
    buf[4] = 0x00;
    buf[5] = 0x02;
    buf[6] = 0x04;
    buf[7] = (low  >> 8) & 0xFF;
    buf[8] =  low        & 0xFF;
    buf[9] = (high >> 8) & 0xFF;
    buf[10]=  high       & 0xFF;

    unsigned short crc = crc16_modbus(buf, 11);
    buf[11] =  crc & 0xFF;
    buf[12] = (crc >> 8) & 0xFF;

    return 13;  // 固定 13 字节
}

int RSet_Distance_Long(int distance, unsigned char *buf)
{
    // 拆高低 16 位
    uint16_t low  =  distance        & 0xFFFF;
    uint16_t high = (distance >> 16) & 0xFFFF;

    /* 组帧：01 10 75A1 0002 04 HIGH LOW CRC */
    buf[0] = 0x01;
    buf[1] = 0x10;
    buf[2] = 0x75;
    buf[3] = 0xA9;  // 30121 R距离
    buf[4] = 0x00;
    buf[5] = 0x02;
    buf[6] = 0x04;
    buf[7] = (low  >> 8) & 0xFF;
    buf[8] =  low        & 0xFF;
    buf[9] = (high >> 8) & 0xFF;
    buf[10]=  high       & 0xFF;

    unsigned short crc = crc16_modbus(buf, 11);
    buf[11] =  crc & 0xFF;
    buf[12] = (crc >> 8) & 0xFF;

    return 13;  // 固定 13 字节
}



//连续后退--------------------------------------------------------------------------------------------------------
int XContinue_Retreat(unsigned char *buf)
{
    //发送0110756100030600660031004ecrc
    buf[0] = 0x01;      //从机地址
    buf[1] = 0x10;      //功能码
    buf[2] = 0x75;      //起始寄存器地址
    buf[3] = 0x61;
    buf[4] = 0x00;      //寄存器数量
    buf[5] = 0x03;
    buf[6] = 0x06;      //写入的数据数
    buf[7] = 0x00;
    buf[8] = 0x66;      //写入的数据   （运动方案）
    buf[9] = 0x00;      //     轴号
    buf[10]= 0x01;
    buf[11]= 0x00;      //方向
    buf[12]= 0x50;
    unsigned short crc = crc16_modbus(buf, 13);
    buf[13] =  crc & 0xFF;
    buf[14] = (crc >> 8) & 0xFF;

    return 15;
}

int YContinue_Retreat(unsigned char *buf)
{
    //发送0110756100030600660031004ecrc
    buf[0] = 0x01;
    buf[1] = 0x10;
    buf[2] = 0x75;
    buf[3] = 0x61;
    buf[4] = 0x00;
    buf[5] = 0x03;
    buf[6] = 0x06;
    buf[7] = 0x00;
    buf[8] = 0x66;
    buf[9] = 0x00;
    buf[10]= 0x02;
    buf[11]= 0x00;
    buf[12]= 0x50;
    unsigned short crc = crc16_modbus(buf, 13);
    buf[13] =  crc & 0xFF;
    buf[14] = (crc >> 8) & 0xFF;

    return 15;
}

int ZContinue_Retreat(unsigned char *buf)
{
    //发送0110756100030600660031004ecrc
    buf[0] = 0x01;
    buf[1] = 0x10;
    buf[2] = 0x75;
    buf[3] = 0x61;
    buf[4] = 0x00;
    buf[5] = 0x03;
    buf[6] = 0x06;
    buf[7] = 0x00;
    buf[8] = 0x66;
    buf[9] = 0x00;
    buf[10]= 0x04;
    buf[11]= 0x00;
    buf[12]= 0x50;
    unsigned short crc = crc16_modbus(buf, 13);
    buf[13] =  crc & 0xFF;
    buf[14] = (crc >> 8) & 0xFF;

    return 15;
}

int RContinue_Retreat(unsigned char *buf)
{
    //发送0110756100030600660031004ecrc
    buf[0] = 0x01;
    buf[1] = 0x10;
    buf[2] = 0x75;
    buf[3] = 0x61;
    buf[4] = 0x00;
    buf[5] = 0x03;
    buf[6] = 0x06;
    buf[7] = 0x00;
    buf[8] = 0x66;
    buf[9] = 0x00;
    buf[10]= 0x08;
    buf[11]= 0x00;
    buf[12]= 0x50;
    unsigned short crc = crc16_modbus(buf, 13);
    buf[13] =  crc & 0xFF;
    buf[14] = (crc >> 8) & 0xFF;

    return 15;
}

//连续前进
int XContinue_Forward(unsigned char *buf)
{
    //发送01107561000306006600310050crc
    buf[0] = 0x01;
    buf[1] = 0x10;
    buf[2] = 0x75;
    buf[3] = 0x61;
    buf[4] = 0x00;
    buf[5] = 0x03;
    buf[6] = 0x06;
    buf[7] = 0x00;
    buf[8] = 0x66;
    buf[9] = 0x00;
    buf[10]= 0x01;
    buf[11]= 0x00;
    buf[12]= 0x60;
    unsigned short crc = crc16_modbus(buf, 13);
    buf[13] =  crc & 0xFF;
    buf[14] = (crc >> 8) & 0xFF;

    return 15;
}


int YContinue_Forward(unsigned char *buf)
{
    //发送01107561000306006600310050crc
    buf[0] = 0x01;
    buf[1] = 0x10;
    buf[2] = 0x75;
    buf[3] = 0x61;
    buf[4] = 0x00;
    buf[5] = 0x03;
    buf[6] = 0x06;
    buf[7] = 0x00;
    buf[8] = 0x66;
    buf[9] = 0x00;
    buf[10]= 0x02;
    buf[11]= 0x00;
    buf[12]= 0x60;
    unsigned short crc = crc16_modbus(buf, 13);
    buf[13] =  crc & 0xFF;
    buf[14] = (crc >> 8) & 0xFF;

    return 15;
}



int ZContinue_Forward(unsigned char *buf)
{
    //发送01107561000306006600310050crc
    buf[0] = 0x01;
    buf[1] = 0x10;
    buf[2] = 0x75;
    buf[3] = 0x61;
    buf[4] = 0x00;
    buf[5] = 0x03;
    buf[6] = 0x06;
    buf[7] = 0x00;
    buf[8] = 0x66;
    buf[9] = 0x00;
    buf[10]= 0x04;
    buf[11]= 0x00;
    buf[12]= 0x60;
    unsigned short crc = crc16_modbus(buf, 13);
    buf[13] =  crc & 0xFF;
    buf[14] = (crc >> 8) & 0xFF;

    return 15;
}

//连续前进
int RContinue_Forward(unsigned char *buf)
{
    //发送01107561000306006600310050crc
    buf[0] = 0x01;
    buf[1] = 0x10;
    buf[2] = 0x75;
    buf[3] = 0x61;
    buf[4] = 0x00;
    buf[5] = 0x03;
    buf[6] = 0x06;
    buf[7] = 0x00;
    buf[8] = 0x66;
    buf[9] = 0x00;
    buf[10]= 0x08;
    buf[11]= 0x00;
    buf[12]= 0x60;
    unsigned short crc = crc16_modbus(buf, 13);
    buf[13] =  crc & 0xFF;
    buf[14] = (crc >> 8) & 0xFF;

    return 15;
}

//一键停止
int Axis_Stop(unsigned char *buf)
{
    //发送0110756100020400680030crc
    buf[0] = 0x01;
    buf[1] = 0x10;
    buf[2] = 0x75;
    buf[3] = 0x61;
    buf[4] = 0x00;
    buf[5] = 0x02;
    buf[6] = 0x04;
    buf[7] = 0x00;
    buf[8] = 0x68;
    buf[9] = 0x00;
    buf[10]= 0x30;
    unsigned short crc = crc16_modbus(buf, 11);
    buf[11] =  crc & 0xFF;
    buf[12] = (crc >> 8) & 0xFF;

    return 13;
}




//x轴定长前移----------------------------------------------------------------------------------------------------------------
int X_Forward(unsigned char *buf,int numpn)
{
    //写入01107561000306006500310050crc
    buf[0] = 0x01;
    buf[1] = 0x10;
    buf[2] = 0x75;
    buf[3] = 0x61;
    buf[4] = 0x00;
    buf[5] = 0x03;
    buf[6] = 0x06;
    buf[7] = 0x00;
    buf[8] = 0x65;
    buf[9] = 0x00;
    buf[10]= 0x01;                                      //轴号
    buf[11] = 0x00;
    buf[12]= (numpn==1)?0x60:0x50;                      //方向
    unsigned short crc = crc16_modbus(buf, 13);
    buf[13] =  crc & 0xFF;
    buf[14] = (crc >> 8) & 0xFF;

    return 15;
}


int Y_Forward(unsigned char *buf,int numpn)
{
    //写入01107561000306006500310050crc
    buf[0] = 0x01;
    buf[1] = 0x10;
    buf[2] = 0x75;
    buf[3] = 0x61;
    buf[4] = 0x00;
    buf[5] = 0x03;
    buf[6] = 0x06;
    buf[7] = 0x00;
    buf[8] = 0x65;
    buf[9] = 0x00;
    buf[10]= 0x02;
    buf[11] = 0x00;
    buf[12]= (numpn==1)?0x60:0x50;
    unsigned short crc = crc16_modbus(buf, 13);
    buf[13] =  crc & 0xFF;
    buf[14] = (crc >> 8) & 0xFF;

    return 15;
}

int Z_Forward(unsigned char *buf,int numpn)
{
    //写入01107561000306006500310050crc
    buf[0] = 0x01;
    buf[1] = 0x10;
    buf[2] = 0x75;
    buf[3] = 0x61;
    buf[4] = 0x00;
    buf[5] = 0x03;
    buf[6] = 0x06;
    buf[7] = 0x00;
    buf[8] = 0x65;
    buf[9] = 0x00;
    buf[10]= 0x04;
    buf[11] = 0x00;
    buf[12]= (numpn==1)?0x50:0x60;
    unsigned short crc = crc16_modbus(buf, 13);
    buf[13] =  crc & 0xFF;
    buf[14] = (crc >> 8) & 0xFF;

    return 15;
}

int R_Forward(unsigned char *buf,int numpn)
{
    //写入01107561000306006500310050crc
    buf[0] = 0x01;
    buf[1] = 0x10;
    buf[2] = 0x75;
    buf[3] = 0x61;
    buf[4] = 0x00;
    buf[5] = 0x03;
    buf[6] = 0x06;
    buf[7] = 0x00;
    buf[8] = 0x65;
    buf[9] = 0x00;
    buf[10]= 0x08;
    buf[11] = 0x00;
    buf[12]= (numpn==1)?0x50:0x60;
    unsigned short crc = crc16_modbus(buf, 13);
    buf[13] =  crc & 0xFF;
    buf[14] = (crc >> 8) & 0xFF;

    return 15;
}





//x轴定长后移
int X_Backward(unsigned char *buf,int numpn)
{
    //写入01107561000306006500310050crc
    buf[0] = 0x01;
    buf[1] = 0x10;
    buf[2] = 0x75;
    buf[3] = 0x61;
    buf[4] = 0x00;
    buf[5] = 0x03;
    buf[6] = 0x06;
    buf[7] = 0x00;
    buf[8] = 0x65;
    buf[9] = 0x00;
    buf[10]= 0x01;
    buf[11] = 0x00;
    buf[12]= (numpn==1)?0x50:0x60;
    unsigned short crc = crc16_modbus(buf, 13);
    buf[13] =  crc & 0xFF;
    buf[14] = (crc >> 8) & 0xFF;

    return 15;
}

int Y_Backward(unsigned char *buf,int numpn)
{
    //写入01107561000306006500310050crc
    buf[0] = 0x01;
    buf[1] = 0x10;
    buf[2] = 0x75;
    buf[3] = 0x61;
    buf[4] = 0x00;
    buf[5] = 0x03;
    buf[6] = 0x06;
    buf[7] = 0x00;
    buf[8] = 0x65;
    buf[9] = 0x00;
    buf[10]= 0x02;
    buf[11] = 0x00;
    buf[12]= (numpn==1)?0x50:0x60;
    unsigned short crc = crc16_modbus(buf, 13);
    buf[13] =  crc & 0xFF;
    buf[14] = (crc >> 8) & 0xFF;

    return 15;
}


int Z_Backward(unsigned char *buf)
{
    //写入01107561000306006500310050crc
    buf[0] = 0x01;
    buf[1] = 0x10;
    buf[2] = 0x75;
    buf[3] = 0x61;
    buf[4] = 0x00;
    buf[5] = 0x03;
    buf[6] = 0x06;
    buf[7] = 0x00;
    buf[8] = 0x65;
    buf[9] = 0x00;
    buf[10]= 0x04;
    buf[11] = 0x00;
    buf[12]= 0x50;
    unsigned short crc = crc16_modbus(buf, 13);
    buf[13] =  crc & 0xFF;
    buf[14] = (crc >> 8) & 0xFF;

    return 15;
}


int R_Backward(unsigned char *buf)
{
    //写入01107561000306006500310050crc
    buf[0] = 0x01;
    buf[1] = 0x10;
    buf[2] = 0x75;
    buf[3] = 0x61;
    buf[4] = 0x00;
    buf[5] = 0x03;
    buf[6] = 0x06;
    buf[7] = 0x00;
    buf[8] = 0x65;
    buf[9] = 0x00;
    buf[10]= 0x08;
    buf[11] = 0x00;
    buf[12]= 0x50;
    unsigned short crc = crc16_modbus(buf, 13);
    buf[13] =  crc & 0xFF;
    buf[14] = (crc >> 8) & 0xFF;

    return 15;
}





//设置x轴最大速度
int XMax_Speed(float speed, unsigned char *buf)
{
    // 拆高低 16 位
    union { float f; uint8_t b[4]; } u;
    u.f = speed;
    buf[0] = 0x01;
    buf[1] = 0x10;
    buf[2] = 0x75;
    buf[3] = 0xB3;  // 30131 X速度
    buf[4] = 0x00;
    buf[5] = 0x02;
    buf[6] = 0x04;
    buf[7]=u.b[3];
    buf[8]=u.b[2];
    buf[9]=u.b[1];
    buf[10]=u.b[0];
    unsigned short crc = crc16_modbus(buf, 11);
    buf[11] =  crc & 0xFF;
    buf[12] = (crc >> 8) & 0xFF;

    return 13;  // 固定 13 字节
}



int YMax_Speed(float speed, unsigned char *buf)
{
    // 拆高低 16 位
    union { float f; uint8_t b[4]; } u;
    u.f = speed;
    buf[0] = 0x01;
    buf[1] = 0x10;
    buf[2] = 0x75;
    buf[3] = 0xB5;  // 30133 Y速度
    buf[4] = 0x00;
    buf[5] = 0x02;
    buf[6] = 0x04;
    buf[7]=u.b[3];
    buf[8]=u.b[2];
    buf[9]=u.b[1];
    buf[10]=u.b[0];
    unsigned short crc = crc16_modbus(buf, 11);
    buf[11] =  crc & 0xFF;
    buf[12] = (crc >> 8) & 0xFF;

    return 13;  // 固定 13 字节
}




int ZMax_Speed(float speed, unsigned char *buf)
{
    union { float f; uint8_t b[4]; } u;
    u.f = speed;
    buf[0] = 0x01;
    buf[1] = 0x10;
    buf[2] = 0x75;
    buf[3] = 0xB7;  // 30135 Z速度
    buf[4] = 0x00;
    buf[5] = 0x02;
    buf[6] = 0x04;
    buf[7]=u.b[3];
    buf[8]=u.b[2];
    buf[9]=u.b[1];
    buf[10]=u.b[0];
    unsigned short crc = crc16_modbus(buf, 11);
    buf[11] =  crc & 0xFF;
    buf[12] = (crc >> 8) & 0xFF;

    return 13;  // 固定 13 字节
}




int RMax_Speed(float speed, unsigned char *buf)
{
    union { float f; uint8_t b[4]; } u;
    u.f = speed;
    buf[0] = 0x01;
    buf[1] = 0x10;
    buf[2] = 0x75;
    buf[3] = 0xB9;  // 30137 R速度
    buf[4] = 0x00;
    buf[5] = 0x02;
    buf[6] = 0x04;
    buf[7]=u.b[3];
    buf[8]=u.b[2];
    buf[9]=u.b[1];
    buf[10]=u.b[0];
    unsigned short crc = crc16_modbus(buf, 11);
    buf[11] =  crc & 0xFF;
    buf[12] = (crc >> 8) & 0xFF;

    return 13;  // 固定 13 字节
}



//X轴加速度
int XAcceleration(float acc, unsigned char *buf)
{
    // 拆高低 16 位
    union { float f; uint8_t b[4]; } u;
    u.f = acc;
    buf[0] = 0x01;
    buf[1] = 0x10;
    buf[2] = 0x75;
    buf[3] = 0xBB;  // 30139 X加速度
    buf[4] = 0x00;
    buf[5] = 0x02;
    buf[6] = 0x04;
    buf[7]=u.b[3];
    buf[8]=u.b[2];
    buf[9]=u.b[1];
    buf[10]=u.b[0];

    unsigned short crc = crc16_modbus(buf, 11);
    buf[11] =  crc & 0xFF;
    buf[12] = (crc >> 8) & 0xFF;

    return 13;  // 固定 13 字节
}


int YAcceleration(float acc, unsigned char *buf)
{
    union { float f; uint8_t b[4]; } u;
    u.f = acc;
    buf[0] = 0x01;
    buf[1] = 0x10;
    buf[2] = 0x75;
    buf[3] = 0xBD;  // 30141 Y加速度
    buf[4] = 0x00;
    buf[5] = 0x02;
    buf[6] = 0x04;
    buf[7]=u.b[3];
    buf[8]=u.b[2];
    buf[9]=u.b[1];
    buf[10]=u.b[0];

    unsigned short crc = crc16_modbus(buf, 11);
    buf[11] =  crc & 0xFF;
    buf[12] = (crc >> 8) & 0xFF;

    return 13;  // 固定 13 字节
}


int ZAcceleration(float acc, unsigned char *buf)
{
    union { float f; uint8_t b[4]; } u;
    u.f = acc;
    buf[0] = 0x01;
    buf[1] = 0x10;
    buf[2] = 0x75;
    buf[3] = 0xBF;  // 30143 Z加速度
    buf[4] = 0x00;
    buf[5] = 0x02;
    buf[6] = 0x04;
    buf[7]=u.b[3];
    buf[8]=u.b[2];
    buf[9]=u.b[1];
    buf[10]=u.b[0];
    unsigned short crc = crc16_modbus(buf, 11);
    buf[11] =  crc & 0xFF;
    buf[12] = (crc >> 8) & 0xFF;

    return 13;  // 固定 13 字节
}


int RAcceleration(float acc, unsigned char *buf)
{
    union { float f; uint8_t b[4]; } u;
    u.f = acc;
    buf[0] = 0x01;
    buf[1] = 0x10;
    buf[2] = 0x75;
    buf[3] = 0xC1;  // 30145 R加速度
    buf[4] = 0x00;
    buf[5] = 0x02;
    buf[6] = 0x04;
    buf[7]=u.b[3];
    buf[8]=u.b[2];
    buf[9]=u.b[1];
    buf[10]=u.b[0];
    unsigned short crc = crc16_modbus(buf, 11);
    buf[11] =  crc & 0xFF;
    buf[12] = (crc >> 8) & 0xFF;

    return 13;  // 固定 13 字节
}



//x轴减速度
int XOriginvelocity(float ov, unsigned char *buf)
{
    union { float f; uint8_t b[4]; } u;
    u.f = ov;
    buf[0] = 0x01;
    buf[1] = 0x10;
    buf[2] = 0x75;
    buf[3] = 0x97;  // 30103 X减速度
    buf[4] = 0x00;
    buf[5] = 0x02;
    buf[6] = 0x04;
    buf[7]=u.b[3];
    buf[8]=u.b[2];
    buf[9]=u.b[1];
    buf[10]=u.b[0];
    unsigned short crc = crc16_modbus(buf, 11);
    buf[11] =  crc & 0xFF;
    buf[12] = (crc >> 8) & 0xFF;

    return 13;  // 固定 13 字节
}


int YOriginvelocity(float ov, unsigned char *buf)
{
    union { float f; uint8_t b[4]; } u;
    u.f = ov;
    buf[0] = 0x01;
    buf[1] = 0x10;
    buf[2] = 0x75;
    buf[3] = 0x99;  // 30105 Y减速度
    buf[4] = 0x00;
    buf[5] = 0x02;
    buf[6] = 0x04;
    buf[7]=u.b[3];
    buf[8]=u.b[2];
    buf[9]=u.b[1];
    buf[10]=u.b[0];

    unsigned short crc = crc16_modbus(buf, 11);
    buf[11] =  crc & 0xFF;
    buf[12] = (crc >> 8) & 0xFF;

    return 13;  // 固定 13 字节
}


int ZOriginvelocity(float ov, unsigned char *buf)
{
    union { float f; uint8_t b[4]; } u;
    u.f = ov;
    buf[0] = 0x01;
    buf[1] = 0x10;
    buf[2] = 0x75;
    buf[3] = 0x9B;  // 30107 Z减速度
    buf[4] = 0x00;
    buf[5] = 0x02;
    buf[6] = 0x04;
    buf[7]=u.b[3];
    buf[8]=u.b[2];
    buf[9]=u.b[1];
    buf[10]=u.b[0];
    unsigned short crc = crc16_modbus(buf, 11);
    buf[11] =  crc & 0xFF;
    buf[12] = (crc >> 8) & 0xFF;

    return 13;  // 固定 13 字节
}


int ROriginvelocity(float ov, unsigned char *buf)
{
    union { float f; uint8_t b[4]; } u;
    u.f = ov;
    buf[0] = 0x01;
    buf[1] = 0x10;
    buf[2] = 0x75;
    buf[3] = 0x9D;  // 30109 R减速度
    buf[4] = 0x00;
    buf[5] = 0x02;
    buf[6] = 0x04;
    buf[7]=u.b[3];
    buf[8]=u.b[2];
    buf[9]=u.b[1];
    buf[10]=u.b[0];
    unsigned short crc = crc16_modbus(buf, 11);
    buf[11] =  crc & 0xFF;
    buf[12] = (crc >> 8) & 0xFF;

    return 13;  // 固定 13 字节
}


//X轴初速度
int XInitialV(float velo,unsigned char *buf)
{
    union { float f; uint8_t b[4]; } u;
    u.f = velo;
    buf[0] = 0x01;
    buf[1] = 0x10;
    buf[2] = 0x75;
    buf[3] = 0xAB;  // 30123 X初速度
    buf[4] = 0x00;
    buf[5] = 0x02;
    buf[6] = 0x04;
    buf[7]=u.b[3];
    buf[8]=u.b[2];
    buf[9]=u.b[1];
    buf[10]=u.b[0];
    unsigned short crc = crc16_modbus(buf, 11);
    buf[11] =  crc & 0xFF;
    buf[12] = (crc >> 8) & 0xFF;
    return 13;
}


int YInitialV(float velo,unsigned char *buf)
{
    union { float f; uint8_t b[4]; } u;
    u.f = velo;
    buf[0] = 0x01;
    buf[1] = 0x10;
    buf[2] = 0x75;
    buf[3] = 0xAD;  // 30125 Y初速度
    buf[4] = 0x00;
    buf[5] = 0x02;
    buf[6] = 0x04;
    buf[7]=u.b[3];
    buf[8]=u.b[2];
    buf[9]=u.b[1];
    buf[10]=u.b[0];
    unsigned short crc = crc16_modbus(buf, 11);
    buf[11] =  crc & 0xFF;
    buf[12] = (crc >> 8) & 0xFF;
    return 13;
}


int ZInitialV(float velo,unsigned char *buf)
{
    union { float f; uint8_t b[4]; } u;
    u.f = velo;
    buf[0] = 0x01;
    buf[1] = 0x10;
    buf[2] = 0x75;
    buf[3] = 0xAF;  // 30127 Z初速度
    buf[4] = 0x00;
    buf[5] = 0x02;
    buf[6] = 0x04;
    buf[7]=u.b[3];
    buf[8]=u.b[2];
    buf[9]=u.b[1];
    buf[10]=u.b[0];
    unsigned short crc = crc16_modbus(buf, 11);
    buf[11] =  crc & 0xFF;
    buf[12] = (crc >> 8) & 0xFF;
    return 13;
}


int RInitialV(float velo,unsigned char *buf)
{
    union { float f; uint8_t b[4]; } u;
    u.f = velo;
    buf[0] = 0x01;
    buf[1] = 0x10;
    buf[2] = 0x75;
    buf[3] = 0xB1;  // 30129 R初速度
    buf[4] = 0x00;
    buf[5] = 0x02;
    buf[6] = 0x04;
    buf[7]=u.b[3];
    buf[8]=u.b[2];
    buf[9]=u.b[1];
    buf[10]=u.b[0];
    unsigned short crc = crc16_modbus(buf, 11);
    buf[11] =  crc & 0xFF;
    buf[12] = (crc >> 8) & 0xFF;
    return 13;
}


//X轴滑台类型
int XTable_Type(int type,unsigned char *buf)
{
    buf[0] = 0x01;
    buf[1] = 0x10;
    buf[2] = 0x75;
    buf[3] = 0x83;  // 30083 X滑台
    buf[4] = 0x00;
    buf[5] = 0x01;
    buf[6] = 0x02;
    buf[7] = 0x00;
    if(type == 0){
        buf[8] = 0x00; // 直线滑台
    }else{
        buf[8] = 0x01; // 旋转台
    }
    unsigned short crc = crc16_modbus(buf, 9);
    buf[9] =  crc & 0xFF;
    buf[10] = (crc >> 8) & 0xFF;

    return 11;  // 固定 13 字节
}


int YTable_Type(int type,unsigned char *buf)
{
    buf[0] = 0x01;
    buf[1] = 0x10;
    buf[2] = 0x75;
    buf[3] = 0x85;  // 30084 Y滑台
    buf[4] = 0x00;
    buf[5] = 0x01;
    buf[6] = 0x02;
    buf[7] = 0x00;
    if(type == 0){
        buf[8] = 0x00; // 直线滑台
    }else{
        buf[8] = 0x01; // 旋转台
    }
    unsigned short crc = crc16_modbus(buf, 9);
    buf[9] =  crc & 0xFF;
    buf[10] = (crc >> 8) & 0xFF;

    return 11;  // 固定 13 字节
}


int ZTable_Type(int type,unsigned char *buf)
{
    buf[0] = 0x01;
    buf[1] = 0x10;
    buf[2] = 0x75;
    buf[3] = 0x86;
    buf[4] = 0x00;
    buf[5] = 0x01;
    buf[6] = 0x02;
    buf[7] = 0x00;
    if(type == 0){
        buf[8] = 0x00; // 直线滑台
    }else{
        buf[8] = 0x01; // 旋转台
    }
    unsigned short crc = crc16_modbus(buf, 9);
    buf[9] =  crc & 0xFF;
    buf[10] = (crc >> 8) & 0xFF;

    return 11;  // 固定 13 字节
}


int RTable_Type(int type,unsigned char *buf)
{
    buf[0] = 0x01;
    buf[1] = 0x10;
    buf[2] = 0x75;
    buf[3] = 0x86;
    buf[4] = 0x00;
    buf[5] = 0x01;
    buf[6] = 0x02;
    buf[7] = 0x00;
    if(type == 0){
        buf[8] = 0x00; // 直线滑台
    }else{
        buf[8] = 0x01; // 旋转台
    }
    unsigned short crc = crc16_modbus(buf, 9);
    buf[9] =  crc & 0xFF;
    buf[10] = (crc >> 8) & 0xFF;

    return 11;  // 固定 13 字节
}


//设置每转脉冲数
int XAddr_Pluse(int plus,unsigned char *buf)
{
    uint16_t low  =  plus        & 0xFFFF;
    uint16_t high = (plus >> 16) & 0xFFFF;
    buf[0] = 0x01;
    buf[1] = 0x10;
    buf[2] = 0x75;
    buf[3] = 0x7B;  // 30075 X脉冲
    buf[4] = 0x00;
    buf[5] = 0x02;
    buf[6] = 0x04;
    buf[7] = (low  >> 8) & 0xFF;
    buf[8] =  low        & 0xFF;
    buf[9] = (high >> 8) & 0xFF;
    buf[10]=  high       & 0xFF;
    unsigned short crc = crc16_modbus(buf, 11);
    buf[11] =  crc & 0xFF;
    buf[12] = (crc >> 8) & 0xFF;

    return 13;  // 固定 13 字节

}

int YAddr_Pluse(int plus,unsigned char *buf)
{
    uint16_t low  =  plus        & 0xFFFF;
    uint16_t high = (plus >> 16) & 0xFFFF;
    buf[0] = 0x01;
    buf[1] = 0x10;
    buf[2] = 0x75;
    buf[3] = 0x7D;  // 30077 Y脉冲
    buf[4] = 0x00;
    buf[5] = 0x02;
    buf[6] = 0x04;
    buf[7] = (low  >> 8) & 0xFF;
    buf[8] =  low        & 0xFF;
    buf[9] = (high >> 8) & 0xFF;
    buf[10]=  high       & 0xFF;
    unsigned short crc = crc16_modbus(buf, 11);
    buf[11] =  crc & 0xFF;
    buf[12] = (crc >> 8) & 0xFF;

    return 13;  // 固定 13 字节

}

int ZAddr_Pluse(int plus,unsigned char *buf)
{
    uint16_t low  =  plus        & 0xFFFF;
    uint16_t high = (plus >> 16) & 0xFFFF;
    buf[0] = 0x01;
    buf[1] = 0x10;
    buf[2] = 0x75;
    buf[3] = 0x7F;  // 30079 Z脉冲
    buf[4] = 0x00;
    buf[5] = 0x02;
    buf[6] = 0x04;
    buf[7] = (low  >> 8) & 0xFF;
    buf[8] =  low        & 0xFF;
    buf[9] = (high >> 8) & 0xFF;
    buf[10]=  high       & 0xFF;
    unsigned short crc = crc16_modbus(buf, 11);
    buf[11] =  crc & 0xFF;
    buf[12] = (crc >> 8) & 0xFF;

    return 13;  // 固定 13 字节

}

int RAddr_Pluse(int plus,unsigned char *buf)
{
    uint16_t low  =  plus        & 0xFFFF;
    uint16_t high = (plus >> 16) & 0xFFFF;
    buf[0] = 0x01;
    buf[1] = 0x10;
    buf[2] = 0x75;
    buf[3] = 0x81;  // 30081 R脉冲
    buf[4] = 0x00;
    buf[5] = 0x02;
    buf[6] = 0x04;
    buf[7] = (low  >> 8) & 0xFF;
    buf[8] =  low        & 0xFF;
    buf[9] = (high >> 8) & 0xFF;
    buf[10]=  high       & 0xFF;
    unsigned short crc = crc16_modbus(buf, 11);
    buf[11] =  crc & 0xFF;
    buf[12] = (crc >> 8) & 0xFF;

    return 13;  // 固定 13 字节

}

//多轴运动
int Multi_axis(uint8_t axis,unsigned char *buf,int clicked)
{

    buf[0] = 0x01;
    buf[1] = 0x10;
    buf[2] = 0x75;
    buf[3] = 0x61;
    buf[4] = 0x00;
    buf[5] = 0x03;
    buf[6] = 0x06;
    buf[7] = 0x00;
    buf[8] = 0x65;
    buf[9] = 0x00;
    buf[10]= axis;
    buf[11] = 0x00;
    buf[12]=buf[12] | clicked;
    unsigned short crc = crc16_modbus(buf, 13);
    buf[13] =  crc & 0xFF;
    buf[14] = (crc >> 8) & 0xFF;

    return 15;
}



//x轴单位类型
int XunitType(int type,unsigned char *buf)
{
    buf[0] = 0x01;
    buf[1] = 0x10;
    buf[2] = 0x75;
    buf[3] = 0x77;
    buf[4] = 0x00;
    buf[5] = 0x01;
    buf[6] = 0x02;
    buf[7] = 0x00;
    buf[8] = 0;
    if(type==1){                //mm
        buf[8] = 0x01;
    }
    if(type == 0)               //脉冲
    {
        buf[8] = 0x00;
    }
    if(type == 2)               //deg
    {
        buf[8] = 0x02;
    }
    unsigned short crc = crc16_modbus(buf, 9);
    buf[9] =  crc & 0xFF;
    buf[10] = (crc >> 8) & 0xFF;

    return 11;

}


//Y轴 滑台类型
int YunitType(int type,unsigned char *buf)
{
    buf[0] = 0x01;
    buf[1] = 0x10;
    buf[2] = 0x75;
    buf[3] = 0x78;
    buf[4] = 0x00;
    buf[5] = 0x01;
    buf[6] = 0x02;
    buf[7] = 0x00;
    buf[8] = 0;
    if(type==1){
        buf[8] = 0x01;
    }
    if(type == 0)
    {
        buf[8] = 0x00;
    }
    if(type == 2)
    {
        buf[8] = 0x02;
    }
    unsigned short crc = crc16_modbus(buf, 9);
    buf[9] =  crc & 0xFF;
    buf[10] = (crc >> 8) & 0xFF;

    return 11;

}

//一键清零

//X轴位置归零
int XRestPosition(unsigned char *buf)
{
    buf[0] = 0x01;
    buf[1] = 0x10;
    buf[2] = 0x75;  //30016
    buf[3] = 0x4c;
    buf[4] = 0x00;
    buf[5] = 0x01;  //02
    buf[6] = 0x02;  //04

    buf[7] = 0x00;
    buf[8] = 0x01;
    unsigned short crc = crc16_modbus(buf, 9);
    buf[9] =  crc & 0xFF;
    buf[10] = (crc >> 8) & 0xFF;
    return 11;
}


//请求 获取当前位置 30016 与 轴的运动状态                     ----------现在加上获取运动状态 +1个寄存器  第一位代表x第二个代表y
int GetStepPosition(unsigned char *buf)
{
    buf[0] = 0x01;
    buf[1] = 0x03;
    buf[2] = 0x75;
    buf[3] = 0x40;
    buf[4] = 0x00;
    buf[5] = 0x0b;
    unsigned short crc = crc16_modbus(buf, 6);
    buf[6] =  crc & 0xFF;
    buf[7] = (crc >> 8) & 0xFF;
    return 8;  // 固定 13 字节

}


//所有轴位置清零
int RestPosition(unsigned char *buf)
{
    buf[0] = 0x01;
    buf[1] = 0x10;
    buf[2] = 0x75;  //30028
    buf[3] = 0x4b;
    buf[4] = 0x00;
    buf[5] = 0x04;  //13
    buf[6] = 0x08;  //26
    //X轴 (30028)
    buf[7] = 0x00;
    buf[8] = 0x01;
    //Y轴 (30029)
    buf[9] = 0x00;
    buf[10] = 0x01;
    //Z轴 (30030)
    buf[11] = 0x00;
    buf[12] = 0x01;
    //R轴 (30031)
    buf[13] = 0x00;
    buf[14] = 0x01;
    unsigned short crc = crc16_modbus(buf, 15);
    buf[15] =  crc & 0xFF;
    buf[16] = (crc >> 8) & 0xFF;
    return 17;  // 固定 29 字节

}




// X限位归零：向 0x7561 写入命令 0x6A
int XLimitZeroReset(unsigned char *buf, int dir)
{
    buf[0] = 0x01;      //从机地址
    buf[1] = 0x10;      //功能码
    buf[2] = 0x75;      //起始地址
    buf[3] = 0x61;
    buf[4] = 0x00;      //寄存器数量
    buf[5] = 0x03;
    buf[6] = 0x06;      //总数据数

    // 命令码 0x6A (限位归零)
    buf[7] = 0x00;      //数据
    buf[8] = 0x6A;

    // 轴选择
    buf[9] = 0x00;
    buf[10]= 0x01;
    //方向
    buf[11]= 0x00;
    buf[12]= (dir==1)?0x60:0x50;  //正方向 60 反方向50


    unsigned short crc = crc16_modbus(buf, 13);
    buf[13] = crc & 0xFF;
    buf[14] = (crc >> 8) & 0xFF;

    return 15;
}

// X原点/光电归零：向 0x7561 写入命令 0x6B
int XZeroBackReset( unsigned char *buf, int dir)
{
    buf[0] = 0x01;      //从机地址
    buf[1] = 0x10;      //功能码
    buf[2] = 0x75;      //起始地址
    buf[3] = 0x61;
    buf[4] = 0x00;      //寄存器数量
    buf[5] = 0x03;
    buf[6] = 0x06;      //总数据数

    // 命令码 0x6B (原点归零)
    buf[7] = 0x00;      //数据
    buf[8] = 0x6B;

    // 轴选择
    buf[9] = 0x00;
    buf[10]= 0x01;
    //方向
    buf[11]= 0x00;
    buf[12]= (dir==1)?0x60:0x50;


    unsigned short crc = crc16_modbus(buf, 13);
    buf[13] = crc & 0xFF;
    buf[14] = (crc >> 8) & 0xFF;

    return 15;
}



// Y限位归零：向 0x7561 写入命令 0x6A
int YLimitZeroReset(unsigned char *buf, int dir)
{
    buf[0] = 0x01;      //从机地址
    buf[1] = 0x10;      //功能码
    buf[2] = 0x75;      //起始地址
    buf[3] = 0x61;
    buf[4] = 0x00;      //寄存器数量
    buf[5] = 0x03;
    buf[6] = 0x06;      //总数据数

    // 命令码 0x6A (限位归零)
    buf[7] = 0x00;      //数据
    buf[8] = 0x6A;

    // 轴选择
    buf[9] = 0x00;
    buf[10]= 0x02;
    //方向
    buf[11]= 0x00;
    buf[12]= (dir==1)?0x60:0x50;  //正方向 60 反方向50


    unsigned short crc = crc16_modbus(buf, 13);
    buf[13] = crc & 0xFF;
    buf[14] = (crc >> 8) & 0xFF;

    return 15;
}

// Y原点/光电归零：向 0x7561 写入命令 0x6B
int YZeroBackReset(unsigned char *buf, int dir)
{
    buf[0] = 0x01;      //从机地址
    buf[1] = 0x10;      //功能码
    buf[2] = 0x75;      //起始地址
    buf[3] = 0x61;
    buf[4] = 0x00;      //寄存器数量
    buf[5] = 0x03;
    buf[6] = 0x06;      //总数据数

    // 命令码 0x6B (原点归零)
    buf[7] = 0x00;      //数据
    buf[8] = 0x6B;

    // 轴选择
    buf[9] = 0x00;
    buf[10]= 0x02;
    //方向
    buf[11]= 0x00;
    buf[12]= (dir==1)?0x60:0x50;


    unsigned short crc = crc16_modbus(buf, 13);
    buf[13] = crc & 0xFF;
    buf[14] = (crc >> 8) & 0xFF;

    return 15;
}







//Y轴位置归零
int YRestPosition(unsigned char *buf)
{
    buf[0] = 0x01;
    buf[1] = 0x10;
    buf[2] = 0x75;  //30018
    buf[3] = 0x4d;
    buf[4] = 0x00;
    buf[5] = 0x01;  //02
    buf[6] = 0x02;  //04

    buf[7] = 0x00;
    buf[8] = 0x01;

    unsigned short crc = crc16_modbus(buf, 9);
    buf[9] =  crc & 0xFF;
    buf[10] = (crc >> 8) & 0xFF;
    return 11;

}


//Z轴位置归零
int ZRestPosition(unsigned char *buf)
{
    buf[0] = 0x01;
    buf[1] = 0x10;
    buf[2] = 0x75;  //30018
    buf[3] = 0x4e;
    buf[4] = 0x00;
    buf[5] = 0x01;  //02
    buf[6] = 0x02;  //04

    buf[7] = 0x00;
    buf[8] = 0x01;

    unsigned short crc = crc16_modbus(buf, 9);
    buf[9] =  crc & 0xFF;
    buf[10] = (crc >> 8) & 0xFF;
    return 11;

}


//Y轴位置归零
int RRestPosition(unsigned char *buf)
{
    buf[0] = 0x01;
    buf[1] = 0x10;
    buf[2] = 0x75;  //30018
    buf[3] = 0x4f;
    buf[4] = 0x00;
    buf[5] = 0x01;  //02
    buf[6] = 0x02;  //04

    buf[7] = 0x00;
    buf[8] = 0x01;


    unsigned short crc = crc16_modbus(buf, 9);
    buf[9] =  crc & 0xFF;
    buf[10] = (crc >> 8) & 0xFF;
    return 11;

}

//用户归零
int XUserZeroReset(unsigned char *buf)
{
    buf[0] = 0x01;      //从机地址
    buf[1] = 0x10;      //功能码
    buf[2] = 0x75;      //起始地址
    buf[3] = 0x61;
    buf[4] = 0x00;      //寄存器数量
    buf[5] = 0x02;
    buf[6] = 0x04;      //总数据数

    buf[7] = 0x00;      //数据
    buf[8] = 0x6E;

    buf[9] = 0x00;
    buf[10]= 0x01;
    unsigned short crc = crc16_modbus(buf, 11);
    buf[11] = crc & 0xFF;
    buf[12] = (crc >> 8) & 0xFF;

    return 13;

}

int YUserZeroReset(unsigned char *buf)
{
    buf[0] = 0x01;      //从机地址
    buf[1] = 0x10;      //功能码
    buf[2] = 0x75;      //起始地址
    buf[3] = 0x61;
    buf[4] = 0x00;      //寄存器数量
    buf[5] = 0x02;
    buf[6] = 0x04;      //总数据数
    buf[7] = 0x00;      //数据
    buf[8] = 0x6E;
    buf[9] = 0x00;
    buf[10]= 0x02;
    unsigned short crc = crc16_modbus(buf, 11);
    buf[11] = crc & 0xFF;
    buf[12] = (crc >> 8) & 0xFF;
    return 13;
}
