#ifndef QFCONTROL_H
#define QFCONTROL_H
#include <stdint.h>

extern int XTable_Type(int type, unsigned char *buf);
extern int XZeroBackReset( unsigned char *buf, int dir);
extern int XRestPosition(unsigned char *buf);
/**
 * @brief  计算 Modbus-RTU CRC16 校验值（多项式 0xA001）
 * @param  data 待校验数据的首地址
 * @param  len  待校验数据的字节数
 * @return      16 位 CRC 值（低字节在前，高字节在后）
 */
extern uint16_t crc16_modbus(const uint8_t *data, int len);


/**
 * @brief  X轴每转脉冲数
 * @param  distance 待写入的距离值（0 ~ 0xFFFFFFFF）
 * @param  buf      用户提供的缓冲区，长度 ≥ DIST_FRAME_MAX（13 字节）
 * @return          实际写入 buf 的字节数（固定 13），≤0 表示参数错误
 */
extern int XSet_Distance_Long(float distance, unsigned char *buf);


/**
 * @brief 设置Y轴每转脉冲数
 * @param distance 脉冲数
 * @param buf 需要发送的数据帧
 * @return 数据帧长度
 */
extern int YSet_Distance_Long(int distance, unsigned char *buf);


/**
 * @brief 设置Z轴每转脉冲数
 * @param distance 脉冲数
 * @param buf 需要发送的数据帧
 * @return 数据帧长度
 */
extern int ZSet_Distance_Long(int distance, unsigned char *buf);


/**
 * @brief 设置R轴每转脉冲数
 * @param distance 脉冲数
 * @param buf 需要发送的数据帧
 * @return 数据帧长度
 */
extern int RSet_Distance_Long(int distance, unsigned char *buf);



/**
 * @brief X轴连续后退函数
 * @param buf要发送的数据帧
 * @return buf字符串的长度
 */
extern int XContinue_Retreat(unsigned char *buf);


/**
 * @brief Y轴连续后退函数
 * @param buf要发送的数据帧
 * @return buf字符串的长度
 */
extern int YContinue_Retreat(unsigned char *buf);


/**
 * @brief Z轴连续后退函数
 * @param buf要发送的数据帧
 * @return buf字符串长度
 */
extern int ZContinue_Retreat(unsigned char *buf);


/**
 * @brief R轴连续后退函数
 * @param buf要发送的数据帧
 * @return buf字符串长度
 */
extern int RContinue_Retreat(unsigned char *buf);


/**
 * @brief X轴连续前进函数
 * @param buf要发送的数据帧
 * @return buf字符串长度
 */
extern int XContinue_Forward(unsigned char *buf);


/**
 * @brief Y轴连续前进函数
 * @param buf要发送的数据帧
 * @return buf字符串长度
 */
extern int YContinue_Forward(unsigned char *buf);


/**
 * @brief Z轴连续前进函数
 * @param buf要发送的数据帧
 * @return buf字符串长度
 */
extern int ZContinue_Forward(unsigned char *buf);


/**
 * @brief R轴连续前进函数
 * @param buf要发送的数据帧
 * @return buf字符串长度
 */
extern int RContinue_Forward(unsigned char *buf);


/**
 * @brief 一键停止所有轴
 * @param buf要发送的数据帧
 * @return buf 字符串长度
 */
extern int Axis_Stop(unsigned char *buf);


/**
 * @brief X轴定长前移
 * @param buf发送的数据帧
 * @param numpn 移动距离的正负 正为1 负为0
 * @return buf字符串长度
 */
extern int X_Forward(unsigned char *buf,int numpn);

/**
 * @brief X轴定长后移
 * @param buf发送的数据帧
 * @param numpn 移动距离的正负 正为1 负为0
 * @return buf字符串长度
 */
extern int X_Backward(unsigned char *buf,int numpn);

/**
 * @brief XMax_Speed设置x轴最大速度
 * @param speed速度
 * @param buf 发送的数据帧
 * @return 数据帧长度
 */
extern int XMax_Speed(float speed, unsigned char *buf);

/**
 * @brief XAcceleration设置x轴加速度
 * @param acc加速度值
 * @param buf发送的数据帧
 * @return 数据帧长度
 */
extern int XAcceleration(float acc, unsigned char *buf);
/**
 * @brief XOriginvelocity 设置x轴减速度
 * @param acc 减速度值
 * @param buf 发送的数据帧
 * @return 数据帧长度
 */
extern int XOriginvelocity(float acc, unsigned char *buf);

/**
 * @brief XTable_Type 滑台类型设置
 * @param str 滑台类型（直线滑台or旋转滑台）
 * @param buf 发送的数据帧
 * @return 数据帧长度
 */
extern int XTable_Type(char * str,unsigned char *buf);
/**
 * @brief XAddr_Pluse每转脉冲数设置
 * @param plus脉冲数
 * @param buf发送的数据帧
 * @return 数据帧长度
 */
extern int XAddr_Pluse(int plus,unsigned char *buf);

/**
 * @brief Y_Forward Y轴定长前进
 * @param buf发送的数据帧
 * @param 移动距离的正负 正为1 负为0
 * @return 数据帧长度
 */
extern int Y_Forward(unsigned char *buf,int numpn);

/**
 * @brief Y_Backward Y轴定长后移
 * @param buf 发送的数据帧
 * @param numpn 移动距离的正负 正为1 负为0
 * @return 数据帧长度
 */
extern int Y_Backward(unsigned char *buf,int numpn);

/**
 * @brief YMax_Speed Y轴最大速度
 * @param speed设置的速度
 * @param buf组装完成的帧
 * @return 数据帧长度
 */
extern int YMax_Speed(int speed, unsigned char *buf);

/**
 * @brief YAcceleration y轴加速度设置
 * @param acc 加速度值
 * @param buf 组好的数据帧
 * @return 数据帧长度
 */
extern int YAcceleration(int acc, unsigned char *buf);

/**
 * @brief YOriginvelocity Y轴减速度
 * @param ov 减速度值
 * @param buf 组好的数据帧
 * @return  数据帧长度
 */
extern int YOriginvelocity(int ov, unsigned char *buf);

/**
 * @brief Multi_axis  多轴运动
 * @param axis 轴号  需要轴几运动那个值就为1 例如0b0001 轴x运动  0b0010轴y运动   0b0011 轴x和轴y共同运动
 * @param buf  需要发送的数据帧
 * @param clicked 选中的轴号的正负运动 例如0x0001 轴1正运动  0x0010轴2正运动 需要和axis配合使用
 * @return 数据帧长度
 */
extern int Multi_axis(uint8_t axis,unsigned char *buf,int clicked);

/**
 * @brief XInitialV  X轴初速度设置
 * @param velo   初速度的值
 * @param buf   组成的数据包
 * @return  数据包长度
 */
extern int XInitialV(float velo,unsigned char *buf);

/**
 * @brief YInitialV y轴初速度设置
 * @param velo   初速度的值
 * @param buf   组成的数据包
 * @return  数据包长度
 */
extern int YInitialV(int velo,unsigned char *buf);

/**
 * @brief YInitialV Z轴初速度设置
 * @param velo   初速度的值
 * @param buf   组成的数据包
 * @return  数据包长度
 */
extern int ZInitialV(int velo,unsigned char *buf);

/**
 * @brief YInitialV R轴初速度设置
 * @param velo   初速度的值
 * @param buf   组成的数据包
 * @return  数据包长度
 */
extern int RInitialV(int velo,unsigned char *buf);

/**
 * @brief XunitTypr 设置滑台类型
 * @param type  滑台的类型  0为脉冲 1为毫米 2为角度
 * @param buf   组成的数据帧
 * @return 返回数据帧长度
 */
extern int XunitType(int type,unsigned char *buf);

/**
 * @brief XunitTypr 设置滑台类型
 * @param type  滑台的类型  0为脉冲 1为毫米 2为角度
 * @param buf   组成的数据帧
 * @return 返回数据帧长度
 */
extern int YunitType(int type,unsigned char *buf);


/**
 * @brief YAddr_Pluse 设置y轴每转脉冲
 * @param plus  要设置的脉冲数
 * @param buf  组成的数据帧
 * @return  数据帧长度
 */
extern int YAddr_Pluse(int plus,unsigned char *buf);

/**
 * @brief parseModbusFrame 解析 Modbus 帧
 * @param recvBuf  接收的数据
 * @param recvLen  接受数据长度
 * @param sendBuf  发送的数据帧
 * @return  0  成功  -1  CRC错误  -2  数据长度不足 -3  输出缓冲区不足 -4  无效功能码
 */


extern int parseModbusFrame(const uint8_t *recvBuf, int recvLen, const uint8_t *sendBuf);

/**
 * @brief GetStepPosition 组成 获取当前位置的帧
 * @param buf 组成需要发送的帧
 * @return 发送的数据帧的长度
 */
extern int GetStepPosition(unsigned char *buf);

/**
 * @brief RestPosition 位置清零
 * @param buf   要发送的数据帧
 * @return  数据帧长度
 */
extern int RestPosition(unsigned char *buf);


/**
 * @brief getPosition 获取当前位置
 * @param x 输出x当前位置
 * @param y 输出y当前位置
 * @param z 输出z当前位置
 * @param r 输出r当前位置
 * @param status 轴运动状态
 */
extern void getPosition(float *x, float *y, float *z, float *r, uint16_t *status);
#endif // QFCONTROL_H
