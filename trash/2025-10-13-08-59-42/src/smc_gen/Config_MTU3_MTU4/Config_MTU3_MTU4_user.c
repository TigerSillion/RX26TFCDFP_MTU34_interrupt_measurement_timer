/***********************************************************************************************************************
* DISCLAIMER
* This software is supplied by Renesas Electronics Corporation and is only intended for use with Renesas products.
* No other uses are authorized. This software is owned by Renesas Electronics Corporation and is protected under all
* applicable laws, including copyright laws. 
* THIS SOFTWARE IS PROVIDED "AS IS" AND RENESAS MAKES NO WARRANTIES REGARDING THIS SOFTWARE, WHETHER EXPRESS, IMPLIED
* OR STATUTORY, INCLUDING BUT NOT LIMITED TO WARRANTIES OF MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND
* NON-INFRINGEMENT.  ALL SUCH WARRANTIES ARE EXPRESSLY DISCLAIMED.TO THE MAXIMUM EXTENT PERMITTED NOT PROHIBITED BY
* LAW, NEITHER RENESAS ELECTRONICS CORPORATION NOR ANY OF ITS AFFILIATED COMPANIES SHALL BE LIABLE FOR ANY DIRECT,
* INDIRECT, SPECIAL, INCIDENTAL OR CONSEQUENTIAL DAMAGES FOR ANY REASON RELATED TO THIS SOFTWARE, EVEN IF RENESAS OR
* ITS AFFILIATES HAVE BEEN ADVISED OF THE POSSIBILITY OF SUCH DAMAGES.
* Renesas reserves the right, without notice, to make changes to this software and to discontinue the availability 
* of this software. By using this software, you agree to the additional terms and conditions found by accessing the 
* following link:
* http://www.renesas.com/disclaimer
*
* Copyright (C) 2022 Renesas Electronics Corporation. All rights reserved.
***********************************************************************************************************************/

/***********************************************************************************************************************
* File Name        : Config_MTU3_MTU4_user.c
* Component Version: 1.11.0
* Device(s)        : R5F526TFCxFP
* Description      : This file implements device driver for Config_MTU3_MTU4.
***********************************************************************************************************************/

/***********************************************************************************************************************
Pragma directive
***********************************************************************************************************************/
/* Start user code for pragma. Do not edit comment generated here */
/* End user code. Do not edit comment generated here */

/***********************************************************************************************************************
Includes
***********************************************************************************************************************/
#include "r_cg_macrodriver.h"
#include "Config_MTU3_MTU4.h"
/* Start user code for include. Do not edit comment generated here */
#include "r_smc_entry.h"
/* End user code. Do not edit comment generated here */
#include "r_cg_userdefine.h"

/***********************************************************************************************************************
Global variables and functions
***********************************************************************************************************************/
/* Start user code for global. Do not edit comment generated here */
// ================= 定时器相关宏定义 =================
#define TIMER_SAMPLE_NUM      100
#define TIMER_COUNT_START     g_CMTW0_Count_start
#define TIMER_COUNT_STOP      g_CMTW0_Count_stop
#define TIMER_COUNT_DIFF      g_CMTW0_Count_diff
#define TIMER_TIME_NS         g_CMTW0_Time_ns
#define TIMER_SAMPLE_INDEX    g_100_count

uint32_t TIMER_COUNT_START[TIMER_SAMPLE_NUM] = {0};
uint32_t TIMER_COUNT_STOP[TIMER_SAMPLE_NUM] = {0};
uint32_t TIMER_COUNT_DIFF[TIMER_SAMPLE_NUM] = {0}; // 计数器差值，1 tick = 1/7,500,000 秒 ≈ 133ns
float    TIMER_TIME_NS[TIMER_SAMPLE_NUM] = {0};    // 差值换算成纳秒
uint32_t TIMER_SAMPLE_INDEX = 0;
uint8_t printf_flag;
// 定时器操作宏
#define TIMER_START()         R_Config_CMTW0_Start()
#define TIMER_STOP()          R_Config_CMTW0_Stop()
#define TIMER_CLEAR()         (CMTW0.CMWCNT = 0)
#define TIMER_READ()          (CMTW0.CMWCNT)
#define TIMER_CLOCK_HZ        (7500000U)
#define TIMER_TICK_NS         (1000000000.0f / (float)TIMER_CLOCK_HZ)
// ====================================================
/* End user code. Do not edit comment generated here */

/***********************************************************************************************************************
* Function Name: R_Config_MTU3_MTU4_Create_UserInit
* Description  : This function adds user code after initializing the MTU3 channel
* Arguments    : None
* Return Value : None
***********************************************************************************************************************/

void R_Config_MTU3_MTU4_Create_UserInit(void)
{
    /* Start user code for user init. Do not edit comment generated here */
    /* End user code. Do not edit comment generated here */
}

/***********************************************************************************************************************
* Function Name: r_Config_MTU3_MTU4_tgia3_interrupt
* Description  : This function is TGIA3 interrupt service routine
* Arguments    : None
* Return Value : None
***********************************************************************************************************************/

#if FAST_INTERRUPT_VECTOR == VECT_MTU3_TGIA3
#pragma interrupt r_Config_MTU3_MTU4_tgia3_interrupt(vect=VECT(MTU3,TGIA3),fint)
#else
#pragma interrupt r_Config_MTU3_MTU4_tgia3_interrupt(vect=VECT(MTU3,TGIA3))
#endif
static void r_Config_MTU3_MTU4_tgia3_interrupt(void)
{
    /* Start user code for r_Config_MTU3_MTU4_tgia3_interrupt. Do not edit comment generated here */
    
    if(TIMER_SAMPLE_INDEX < TIMER_SAMPLE_NUM)
    {
        TIMER_CLEAR();
        TIMER_START();
        PORTB.PODR.BIT.B4 = 1;
        TIMER_COUNT_START[TIMER_SAMPLE_INDEX] = TIMER_READ();
        uint32_t delay_time;
        switch (TIMER_SAMPLE_INDEX % 3) {
            case 0:
                delay_time = 5;
                break;
            case 1:
                delay_time = 10;
                break;
            case 2:
                delay_time = 20;
                break;
        }
        R_BSP_SoftwareDelay(delay_time, BSP_DELAY_MICROSECS);
        TIMER_COUNT_STOP[TIMER_SAMPLE_INDEX] = TIMER_READ();
        TIMER_COUNT_DIFF[TIMER_SAMPLE_INDEX] = TIMER_COUNT_STOP[TIMER_SAMPLE_INDEX] - TIMER_COUNT_START[TIMER_SAMPLE_INDEX];
        // 换算成纳秒，1 tick = TIMER_TICK_NS ns
        TIMER_TIME_NS[TIMER_SAMPLE_INDEX] = TIMER_COUNT_DIFF[TIMER_SAMPLE_INDEX] * TIMER_TICK_NS;
        PORTB.PODR.BIT.B4 = 0;
        TIMER_STOP();
        TIMER_CLEAR();
        TIMER_SAMPLE_INDEX++;
    }
    else
    {
        printf_flag = 1;
    }



    /* End user code. Do not edit comment generated here */
}

/* Start user code for adding. Do not edit comment generated here */
/* End user code. Do not edit comment generated here */
