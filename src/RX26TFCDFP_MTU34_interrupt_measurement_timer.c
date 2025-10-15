/***********************************************************************
*
*  FILE        : RX26TFCDFP_MTU34_interrupt_measurement_timer.c
*  DATE        : 2025-07-24
*  DESCRIPTION : Main Program
*
*  NOTE:THIS IS A TYPICAL EXAMPLE.
*
***********************************************************************/
#include "r_smc_entry.h"
#include <stdio.h>
#include <stdint.h>
#include "smc_gen/Config_MTU3_MTU4/Config_MTU3_MTU4.h"
#include "smc_gen/r_bsp/mcu/all/r_bsp_common.h"

// ================= 定时器相关宏定义 =================

#define STR2(x) #x
#define STR(x)  STR2(x)

#define TIMER_SAMPLE_NUM      300
#define TIMER_COUNT_START     g_CMTW0_Count_start
#define TIMER_COUNT_STOP      g_CMTW0_Count_stop
//#define TIMER_COUNT_DIFF      g_CMTW0_Count_diff
#define TIMER_TIME_NS         g_CMTW0_Time_ns
#define TIMER_SAMPLE_INDEX    g_100_count


// ====================================================

extern uint32_t TIMER_COUNT_START[TIMER_SAMPLE_NUM];
extern uint32_t TIMER_COUNT_STOP[TIMER_SAMPLE_NUM];
extern uint32_t TIMER_COUNT_DIFF[TIMER_SAMPLE_NUM];
extern float    TIMER_TIME_US[TIMER_SAMPLE_NUM];
extern uint32_t TIMER_SAMPLE_INDEX;
extern uint8_t printf_flag;
uint8_t init_flag = 0;
uint32_t overflow_test;

void main(void);

void main(void)
{
	R_Config_MTU3_MTU4_Start();
	MTU.TRWERA.BIT.RWE = 1U;

	while(1)
	{

		if(printf_flag == 1 && init_flag == 0)
		{
			for(int i = 0; i < TIMER_SAMPLE_NUM; i++)
			{
				printf("TIMER_COUNT_DIFF[%d]: %d, time: %.1f us\r\n", i, TIMER_COUNT_DIFF[i], TIMER_TIME_US[i]);
			}
			printf_flag = 0;
			init_flag = 1;
		}
		R_BSP_SoftwareDelay(1000,BSP_DELAY_MILLISECS);
	}
}
