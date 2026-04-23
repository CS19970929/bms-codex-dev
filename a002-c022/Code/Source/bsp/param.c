/*
*********************************************************************************************************
*
*	模块名称 : 应用程序参数模块
*	文件名称 : param.c
*	版    本 : V1.0
*	说    明 : 读取和保存应用程序的参数
*	修改记录 :
*		版本号  日期        作者     说明
*		V1.0    2013-01-01 armfly  正式发布
*
*	Copyright (C), 2012-2013, 安富莱电子 www.armfly.com
*
*********************************************************************************************************
*/

// #include "bsp.h"
#include "main.h"
#include "param.h"

UINT16 Sci_CRC16RTU_over_255(UINT8 *pszBuf, uint16_t unLength);

PARAM_T g_tParam;
PARAM_T g_tParam_default;

uint16_t size_param;
uint16_t size_g_param;
uint16_t size_uint8;
uint16_t num_param;

uint32_t addr_crc;

uint16_t CRC_param;
uint16_t CRC_param2;

void crc_verify(void);

/* 将16KB 一个扇区的空间预留出来做为参数区 For MDK */
// const uint8_t para_flash_area[16*1024] __attribute__((at(ADDR_FLASH_SECTOR_3)));

/*
*********************************************************************************************************
*	函 数 名: LoadParam
*	功能说明: 从Flash读参数到g_tParam
*	形    参：无
*	返 回 值: 无
*********************************************************************************************************
*/
void LoadParam(void)
{
test:
	int8_t i = 0;
	uint16_t t_u16RdTemp;

#ifdef PARAM_SAVE_TO_FLASH
	/* 读取CPU Flash中的参数 */
	bsp_ReadCpuFlash(PARAM_ADDR, (uint8_t *)&g_tParam, sizeof(PARAM_T));
#endif

#ifdef PARAM_SAVE_TO_EEPROM
	/* 读取EEPROM中的参数 */
	ee_ReadBytes((uint8_t *)&g_tParam, PARAM_ADDR, sizeof(PARAM_T));
#endif

	// test:
	/* 填充缺省参数 */
	// if (g_tParam.ParamVer != PARAM_VER)
	if (ReadEEPROM_Word_NoZone(PARAM_VER_ADD) != PARAM_VER)
	{

		{
			PARAM_T g_tParam_default = {
				// .sysinfo	=	{}
				.protect = E2P_PROTECT_DEFAULT_PRT,
				// .protect = PROTECT_DEFAULT,
				.other = OtherElement_default,
				.heatcool = HeatCoolElement_Default,
				// .CalibCoefK		= {1024, 1024, 1024, 1024, 1024},
				// .CalibCoefB		= {0},

				//.BMS_LOG_POINT = 0,
				// todo 仔细考虑两个soc的处理
				.disp_soc = 88,
				// .g_tParam.SOC_Table		= SOC_Table_Default,
			};
			g_tParam = g_tParam_default;

			// g_tParam.ParamVer = PARAM_VER;

			for (i = 0; i < E2P_PARA_NUM_CALIB_K; ++i)
			{
				g_tParam.CalibCoefK[i] = SYSKDEFAULT;
				g_tParam.CalibCoefB[i] = SYSBDEFAULT;
			}

			for (i = 0; i < E2P_PARA_NUM_SOC_TABLE; ++i)
			{
				g_tParam.SOC_Table[i] = SOC_Table_Default[i];
			}

			// for (i = 0; i < Record_len; ++i)
			// {
			// 	g_tParam.Fault_record_First[i] = 0;
			// 	g_tParam.Fault_record_Second[i] = 0;
			// 	Fault_record_Third[i] = 0;
			// }

			CRC_param = Sci_CRC16RTU_over_255(&g_tParam, sizeof(g_tParam) / sizeof(uint8_t) - 2);
			g_tParam.CRCtest = CRC_param;

			{
				EEPROM_ResetData_EventRecord_ToDefault();

				SystemMonitorResetData_EEPROM();

				WriteProID_Default();

				// WriteEEPROM_Word_NoZone(EEPROM_ADDR_PASS, PARAM_VER); // 第一次上电初始化完成
			}
		}

		SaveParam(); /* 将新参数写入Flash */

		WriteEEPROM_Word_NoZone(PARAM_VER_ADD, PARAM_VER);
	}

	crc_verify();

	{
		// todo 日志记录
		ReadEEPROM_EventRecord_Parameters();
	}
	g_tParam_default = g_tParam;
}

/*
*********************************************************************************************************
*	函 数 名: SaveParam
*	功能说明: 将全局变量g_tParam 写入到CPU内部Flash
*	形    参: 无
*	返 回 值: 无
*********************************************************************************************************
*/
void SaveParam(void)
{
#ifdef __test
	MCUO_DEBUG_LED1 = !MCUO_DEBUG_LED1;
#endif

#ifdef PARAM_SAVE_TO_FLASH
	/* 将全局的参数变量保存到 CPU Flash */
	bsp_WriteCpuFlash(PARAM_ADDR, (unsigned char *)&g_tParam, sizeof(PARAM_T));
#endif

#ifdef PARAM_SAVE_TO_EEPROM
	/* 将全局的参数变量保存到EEPROM */
	ee_WriteBytes((uint8_t *)&g_tParam, PARAM_ADDR, sizeof(PARAM_T));
#endif
}

// todo 会不会有bug
// 1、没完全写完，突然断电等 2、WriteEEPROM_Byte、WriteEEPROM_Word_NoZone等函数后续考虑完善的机制，读写失败等
// 3、会不会中途有中断
void modify_Param(void)
{
	uint8_t *p_pram_default = (uint8_t *)&g_tParam_default, *p_param = (uint8_t *)&g_tParam;

	uint16_t i;

	uint16_t cnt = 0;

	/*

	*/
	for (i = 0; i < sizeof(PARAM_T) / sizeof(uint8_t); i++)
	{
		if (*(p_pram_default + i) != *(p_param + i))
		{
			*(p_pram_default + i) = *(p_param + i);

			WriteEEPROM_Byte(PARAM_ADDR + i, *(p_param + i));

			cnt++;
		}
	}

	// todo
	if (cnt)
	{
		CRC_param = Sci_CRC16RTU_over_255(&g_tParam, sizeof(g_tParam) / sizeof(uint8_t) - 2);
		g_tParam.CRCtest = CRC_param;
		g_tParam_default.CRCtest = g_tParam.CRCtest;

		WriteEEPROM_Word_NoZone(PARAM_ADDR + ((uint8_t *)&g_tParam.CRCtest - (uint8_t *)&g_tParam), g_tParam.CRCtest);
	}
}

UINT16 Sci_CRC16RTU_over_255(UINT8 *pszBuf, uint16_t unLength)
{
	UINT16 CRCC = 0XFFFF;
	UINT32 CRC_count;

	for (CRC_count = 0; CRC_count < unLength; CRC_count++)
	{
		int i;

		CRCC = CRCC ^ *(pszBuf + CRC_count);

		for (i = 0; i < 8; i++)
		{
			if (CRCC & 1)
			{
				CRCC >>= 1;
				CRCC ^= 0xA001;
			}
			else
			{
				CRCC >>= 1;
			}
		}
	}

	return CRCC;
}

void crc_verify(void)
{
	CRC_param = Sci_CRC16RTU_over_255(&g_tParam, sizeof(g_tParam) / sizeof(uint8_t) - 2);
	if (g_tParam.CRCtest != CRC_param)
	{
		// todo crc校验错误   如何处理 复位？ 多次复位，还出错，得找具体原因
		System_ERROR_UserCallback(ERROR_EEPROM_STORE);

	#ifdef __test__ 
		// todo 蜂鸣器报警
		while (1)
		{
			static uint8_t cnt = 0;
			static UINT16 su16_AntiShake_Cnt2 = 0;

			MCUO_DEBUG_LED1 = !MCUO_DEBUG_LED1;
			__delay_ms(50);

			// if (++cnt >= 20)
			// {
			// 	break;
			// }

			// todo 长按或其他交互指令 或超时等
			//				if (longkeyu)
			//				{
			//				}
			if (0 == MCUI_ENI_DI1)
			{
				if (++su16_AntiShake_Cnt2 >= 40)
				{
					WriteEEPROM_Word_NoZone(PARAM_ADDR, PARAM_VER + 1);

					__delay_ms(20);

					// MCU_RESET();
					// goto test;
				}
			}
			// else
			//  su16_AntiShake_Cnt2 = 0;
		}

		if (System_ERROR_UserCallback(ERROR_STATUS_EEPROM_STORE))
		{

			// 通过修改PARAM_VER 靠谱吗？
			WriteEEPROM_Word_NoZone(PARAM_ADDR, PARAM_VER + 1);

			// MCU_RESET();
			// goto test;
		}
	#endif
	}
}