/*
*********************************************************************************************************
*
*	模块名称 : 应用程序参数模块
*	文件名称 : param.h
*	版    本 : V1.0
*	说    明 : 头文件
*
*	Copyright (C), 2012-2013, 安富莱电子 www.armfly.com
*
*********************************************************************************************************
*/

#ifndef __PARAM_H
#define __PARAM_H

// #include "Fault.h"
//#include "DataDeal.h"
#include "main.h"

#define EVENT_RECORD_LENGTH			100

/* 下面2行宏只能选择其一 */
#define PARAM_SAVE_TO_EEPROM			/* 参数存储到外部的EEPROM (AT24C128) */
//#define PARAM_SAVE_TO_FLASH		/* 参数存储到CPU内部Flash */

#ifdef PARAM_SAVE_TO_EEPROM
	// #define PARAM_ADDR		0			/* 参数区地址 */
	#define PARAM_ADDR		E2P_ADDR_PARAM			/* 参数区地址 */

	#define PARAM_VER_ADD			(PARAM_ADDR - 2)							/* 参数版本 */
#endif

#ifdef PARAM_SAVE_TO_FLASH
	#define PARAM_ADDR		ADDR_FLASH_SECTOR_3			/* 0x0800C000 中间的16KB扇区用来存放参数 */
	//#define PARAM_ADDR	 ADDR_FLASH_SECTOR_11		/* 0x080E0000 Flash最后128K扇区用来存放参数 */
#endif

#define PARAM_VER			0x4444							/* 参数版本 */


#define max_cali_points		(10 + 2)

// #define __lianxing__

#define MAX_BATSNUM_LEN			11




// #define PROTECT_DEFAULT  				
#define PROTECT_DEFAULT							{				{3550,	100 * 60 * 5,	3550,	100 * 30,	3650,	100, 3500},\
											{3550,	100 * 60 * 5,	3550,	100 * 30,	3650,	100, 3500},\
											{3550,	100 * 60 * 5,	3550,	100 * 30,	3650,	100, 3500},\
											{3550,	100 * 60 * 5,	3550,	100 * 30,	3650,	100, 3500},\
											{3550,	100 * 60 * 5,	3550,	100 * 30,	3650,	100, 3500},\
											{3550,	100 * 60 * 5,	3550,	100 * 30,	3650,	100, 3500},\
											{3550,	100 * 60 * 5,	3550,	100 * 30,	3650,	100, 3500},\
											{3550,	100 * 60 * 5,	3550,	100 * 30,	3650,	100, 3500},\
											{3550,	100 * 60 * 5,	3550,	100 * 30,	3650,	100, 3500},\
											{3550,	100 * 60 * 5,	3550,	100 * 30,	3650,	100, 3500},\
											{3550,	100 * 60 * 5,	3550,	100 * 30,	3650,	100, 3500},\
											{3550,	100 * 60 * 5,	3550,	100 * 30,	3650,	100, 3500},\
											{3550,	100 * 60 * 5,	3550,	100 * 30,	3650,	100, 3500}}



										

struct Cur_cali
{
	/* data */
	UINT8		nbr_of_caliPoints;
	
	UINT16		source_Dsg[max_cali_points];
	UINT16		dest_Dsg[max_cali_points];
	UINT16 		k_param_Dsg[max_cali_points];
	INT16		b_param_Dsg[max_cali_points];

	UINT8		nbr_of_caliPoints_CHG;
	UINT16		source_Chg[max_cali_points];
	UINT16		dest_Chg[max_cali_points];
	UINT16 		k_param_Chg[max_cali_points];
	INT16		b_param_Chg[max_cali_points];

};

typedef struct
{
	uint16_t	soc;
	uint16_t	soh;
	uint16_t	cap_full;
	uint16_t	cap_res;

	uint16_t	cap_fac;

}SOC_PARAM_T;



typedef struct
{
	uint16_t first;
	uint16_t filter_first;
	uint16_t sec;
	uint16_t filter_sec;	
	
	uint16_t third;
	uint16_t filter_third;
	uint16_t rcv;
	uint16_t filter_rcv;
}ITEM_PROTECT_T;

typedef struct
{
	ITEM_PROTECT_T	cellOVP;
	ITEM_PROTECT_T	cellUVP;
	ITEM_PROTECT_T	batOVP;
	ITEM_PROTECT_T 	batUVP;

	ITEM_PROTECT_T	OCD;
	ITEM_PROTECT_T  OCC;

	ITEM_PROTECT_T	OTD;
	ITEM_PROTECT_T	UTD;
	ITEM_PROTECT_T 	OTC;
	ITEM_PROTECT_T	UTC;

	ITEM_PROTECT_T	mosOTP;
	ITEM_PROTECT_T	unbalance;
	ITEM_PROTECT_T	socLow;

	// uint16_t		short_curr;

}PROTECT_PARAM_T;

//typedef struct
//{

//}AFE_T;


typedef struct SYSINFO
{
	// UINT8 BatSnum[MAX_BATSNUM_LEN];
	char BatSnum[MAX_BATSNUM_LEN];
	UINT16 BatSNUMLENGTH;
	UINT16 AddBatsnum;
}SYSINFO_T;


struct PRT_E2ROM_PARAS_T {
//--------------parameters store sequence and its address allocation-----------
	UINT16	u16VcellOvp_First;
	UINT16	u16VcellOvp_Second;
	UINT16	u16VcellOvp_Third;
	UINT16	u16VcellOvp_Rcv;
	UINT16	u16VcellOvp_Filter;

	UINT16	u16VcellUvp_First;
	UINT16	u16VcellUvp_Second;
	UINT16	u16VcellUvp_Third;
	UINT16	u16VcellUvp_Rcv;
	UINT16	u16VcellUvp_Filter;
	
	UINT16	u16VbusOvp_First;
	UINT16	u16VbusOvp_Second;
	UINT16	u16VbusOvp_Third;
	UINT16	u16VbusOvp_Rcv;
	UINT16	u16VbusOvp_Filter;

	UINT16	u16VbusUvp_First;
	UINT16	u16VbusUvp_Second;
	UINT16	u16VbusUvp_Third;
	UINT16	u16VbusUvp_Rcv;	
	UINT16	u16VbusUvp_Filter;

	UINT16	u16IchgOcp_First;
	UINT16	u16IchgOcp_Second;
	UINT16	u16IchgOcp_Third;
	UINT16	u16IchgOcp_Rcv;
	UINT16	u16IchgOcp_Filter;

	UINT16	u16IdsgOcp_First;
	UINT16	u16IdsgOcp_Second;
	UINT16	u16IdsgOcp_Third;
	UINT16	u16IdsgOcp_Rcv;
	UINT16	u16IdsgOcp_Filter;
	
	UINT16	u16TChgOTp_First;
	UINT16	u16TChgOTp_Second;
	UINT16	u16TChgOTp_Third;
	UINT16	u16TChgOTp_Rcv;
	UINT16	u16TChgOTp_Filter;

	UINT16	u16TchgUTp_First;
	UINT16	u16TchgUTp_Second;
	UINT16	u16TchgUTp_Third;
	UINT16	u16TchgUTp_Rcv;
	UINT16	u16TchgUTp_Filter;

	UINT16	u16TdischgOTp_First;
	UINT16	u16TdischgOTp_Second;
	UINT16	u16TdischgOTp_Third;
	UINT16	u16TdischgOTp_Rcv;
	UINT16	u16TdischgOTp_Filter;

	UINT16	u16TdischgUTp_First;
	UINT16	u16TdischgUTp_Second;
	UINT16	u16TdischgUTp_Third;
	UINT16	u16TdischgUTp_Rcv;
	UINT16  u16TdischgUTp_Filter;

	UINT16	u16TmosOTp_First;
	UINT16	u16TmosOTp_Second;
	UINT16	u16TmosOTp_Third;
	UINT16	u16TmosOTp_Rcv;
	UINT16	u16TmosOTp_Filter;

	UINT16	u16VdeltaOvp_First;
	UINT16	u16VdeltaOvp_Second;
	UINT16	u16VdeltaOvp_Third;
	UINT16	u16VdeltaOvp_Rcv;
	UINT16	u16VdeltaOvp_Filter;

	UINT16	u16SocUp_First;
	UINT16	u16SocUp_Second;
	UINT16	u16SocUp_Third;
	UINT16	u16SocUp_Rcv;
	UINT16	u16SocUp_Filter;
};

typedef struct
{
	// uint16_t ParamVer;			/* 参数区版本控制（可用于程序升级时，决定是否对参数区进行升级） */

#ifdef __lianxing__
	SYSINFO_T			sysinfo;

#endif

	struct PRT_E2ROM_PARAS		protect;
	// PROTECT_PARAM_T		protect;

	struct OTHER_ELEMENT		other;

	struct HEAT_COOL_ELEMENT	heatcool;

	uint16_t 				CalibCoefK[47];
	INT16 				CalibCoefB[47];

	// uint16_t					record_second2[10];
	// uint16_t					record_second3[10];
	// uint8_t						FaultPoint_Second;
	// uint8_t						FaultPoint_Third;

	// uint8_t						BMS_LOG_POINT;
	// uint8_t					 	BMS_LOG_RECORD[EVENT_RECORD_LENGTH][2];

	uint8_t						disp_soc;

	UINT16 						SOC_Table[SOC_TABLE_SIZE];

	
	// UINT16 						Fault_record_First[Record_len];
	// UINT16 						Fault_record_Second[Record_len];
	// UINT16 						Fault_record_Third[Record_len];




	struct Cur_cali		cur_cali;

	uint16_t				CRCtest;

	// PROTECT_PARAM_T		Protect;

	// BMS_SYS_PARAM_T		Bms_Sys;
	


	// uint16_t ParamVer;			/* 参数区版本控制（可用于程序升级时，决定是否对参数区进行升级） */

}
PARAM_T;



extern PARAM_T g_tParam;

void LoadParam(void);
void SaveParam(void);

void modify_Param(void);

#endif
