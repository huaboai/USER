#include <stdio.h>
#include "led.h"
#include "key.h"
#include "sys.h"
#include "exti.h"
#include "delay.h"
#include "tim.h"
#include "pwm.h"
#include "usart.h"
#include "sys.h"
#include "string.h"
#include "sr04.h"
#include "dht11.h"
#include "iwdg.h"
#include "rtc.h"
#include "adc.h"
#include "iic.h"
#include "i2c_ee.h"
#include "spiflash.h"
#include "flash.h"
#include "dma.h"

// DMA发送缓冲区大小
#define SEND_BUF_SIZE 64

// DMA发送缓冲区，存储要通过串口发送的字符串
u8 SendBuff[SEND_BUF_SIZE] = "USART DMA Example: Communication between two USART using DMA\r\n";

// 中断使用变量必须加volatile，防止编译器优化读取失效
volatile u8  g_i, g_count = 0, g_rxflag = 0;
volatile u8 buffer[32] = {0};  // 串口接收临时缓存
volatile u8 g_buffer[32] = {0}; // 存储完整一帧接收数据

/**
 * @brief  USART1中断服务函数，负责串口数据接收
 * @note   收到字节自动触发中断，以字符':'作为一帧数据结束标识符
 */
void USART1_IRQHandler(void)
{
    // 判断接收非空中断标志：收到新数据
    if(USART_GetITStatus(USART1, USART_IT_RXNE) == SET)
    {
        // 清除接收中断标志位
        USART_ClearITPendingBit(USART1, USART_IT_RXNE);
        // 读取接收到的一字节数据存入临时缓存
        buffer[g_count++] = USART_ReceiveData(USART1);

        // 判断收到结束符 ':'，代表一整包数据接收完成
        if(buffer[g_count - 1] == ':')
        {
            // 将临时缓存有效数据拷贝到全局缓存，丢弃结束符':'
            for(g_i = 0; g_i < g_count - 1; g_i++)
            {
                g_buffer[g_i] = buffer[g_i];
            }
            // 清空临时接收缓存
            memset(buffer, 0, sizeof(buffer));
            // 重置接收索引，准备接收下一帧数据
            g_count = 0;
            // 置位接收完成标志，主循环读取处理数据
            g_rxflag = 1;
        }
    }
}

int main(void)
{
    // 配置NVIC中断优先级分组2，整个工程仅允许配置一次分组
    // 抢占优先级范围0~3，子优先级范围0~3
    NVIC_PriorityGroupConfig(NVIC_PriorityGroup_2);

    // 延时函数初始化
    Delay_Init();
    // 串口1初始化，波特率115200
    Usart1_Init(115200);
    // LED引脚初始化
    Led_Init();

    // DMA2 Stream7初始化：内存→串口1发送DMA
    // 参数：DMA流、通道、外设地址(USART1_DR)、内存缓存地址、传输字节长度
    MYDMA_Config(DMA2_Stream7, DMA_Channel_4, (u32)&USART1->DR, (u32)SendBuff, strlen((char *)SendBuff));
    // 使能串口DMA发送请求，触发DMA自动传输
    USART_DMACmd(USART1, USART_DMAReq_Tx, ENABLE);

    while(1)
    {
        // 判断DMA是否完成一整段数据传输
        if(g_dma_send_flag == 1)
        {
            // 重置DMA传输计数，否则Normal模式第二次发送无数据
            DMA_SetCurrDataCounter(DMA2_Stream7, strlen((char *)SendBuff));
            // 重新使能DMA流
            DMA_Cmd(DMA2_Stream7, ENABLE);
            // 修改缓存第一个字符，每次发送内容发生变化
            SendBuff[0] = SendBuff[0] + 1;
            // 开启串口DMA发送触发
            USART_DMACmd(USART1, USART_DMAReq_Tx, ENABLE);
            // 清零DMA发送完成标志，等待下一次传输完成
            g_dma_send_flag = 0;
        }

        // 可在此处增加接收数据处理逻辑
        if(g_rxflag == 1)
        {
            // 此处添加处理g_buffer接收数据的业务代码
            g_rxflag = 0; // 清除接收标志
        }
    }
    return 0;
}