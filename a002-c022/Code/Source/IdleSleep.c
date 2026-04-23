#include "main.h"

#define IDLE_SLEEP_ENTRY_SEC_DEFAULT      3U
#define IDLE_RTC_WAKE_PERIOD_SEC_DEFAULT  5U
#define IDLE_IWDG_RUN_RELOAD_DEFAULT      160U
#define IDLE_IWDG_SLEEP_RELOAD_DEFAULT    3500U

static UINT8 s_u8IdleSleepEnable = 0;
static UINT8 s_u8IdleSeconds = 0;
static UINT8 s_u8ComCntSnapshot = 0;

static UINT8 IdleSleep_EntrySeconds(void)
{
#ifdef IDLE_SLEEP_ENTRY_SEC
	return (UINT8)IDLE_SLEEP_ENTRY_SEC;
#else
	return (UINT8)IDLE_SLEEP_ENTRY_SEC_DEFAULT;
#endif
}

static UINT8 IdleSleep_RtcPeriodSeconds(void)
{
#ifdef IDLE_RTC_WAKE_PERIOD_SEC
	return (UINT8)IDLE_RTC_WAKE_PERIOD_SEC;
#else
	return (UINT8)IDLE_RTC_WAKE_PERIOD_SEC_DEFAULT;
#endif
}

static UINT16 IdleSleep_IwdgRunReload(void)
{
#ifdef IDLE_SLEEP_IWDG_RUN_RELOAD
	return (UINT16)IDLE_SLEEP_IWDG_RUN_RELOAD;
#else
	return (UINT16)IDLE_IWDG_RUN_RELOAD_DEFAULT;
#endif
}

static UINT16 IdleSleep_IwdgSleepReload(void)
{
#ifdef IDLE_SLEEP_IWDG_SLEEP_RELOAD
	return (UINT16)IDLE_SLEEP_IWDG_SLEEP_RELOAD;
#else
	return (UINT16)IDLE_IWDG_SLEEP_RELOAD_DEFAULT;
#endif
}

static void IdleSleep_SetIwdgReload(UINT16 u16Reload)
{
#ifndef _DEBUG_
	if (u16Reload > 4095U)
	{
		u16Reload = 4095U;
	}
	if (u16Reload < 16U)
	{
		u16Reload = 16U;
	}

	IWDG_WriteAccessCmd(IWDG_WriteAccess_Enable);
	IWDG_SetReload(u16Reload);
	IWDG_ReloadCounter();
#endif
}

void InitIdleSleep(void)
{
	s_u8IdleSleepEnable = 1;
	s_u8IdleSeconds = 0;
	s_u8ComCntSnapshot = RTC_ExtComCnt;

	RCC_APB1PeriphClockCmd(RCC_APB1Periph_PWR, ENABLE);
	RTC_PeriodicWakeEnable(IdleSleep_RtcPeriodSeconds());
}

void App_IdleSleep(void)
{
	UINT8 u8EntrySec;

#ifdef IDLE_SLEEP_ENABLE
	if (!s_u8IdleSleepEnable)
	{
		return;
	}

	if (!System_OnOFF_Func.bits.b1OnOFF_Sleep)
	{
		s_u8IdleSeconds = 0;
		s_u8ComCntSnapshot = RTC_ExtComCnt;
		return;
	}

	if (SystemStatus.bits.b1StartUpBMS)
	{
		s_u8IdleSeconds = 0;
		s_u8ComCntSnapshot = RTC_ExtComCnt;
		return;
	}

	if (Sleep_Mode.all)
	{
		s_u8IdleSeconds = 0;
		s_u8ComCntSnapshot = RTC_ExtComCnt;
		return;
	}

	if (s_u8ComCntSnapshot != RTC_ExtComCnt)
	{
		s_u8ComCntSnapshot = RTC_ExtComCnt;
		s_u8IdleSeconds = 0;
		return;
	}

	if (g_st_SysTimeFlag.bits.b1Sys1000msFlag1)
	{
		if (s_u8IdleSeconds < 250)
		{
			s_u8IdleSeconds++;
		}
	}

	u8EntrySec = IdleSleep_EntrySeconds();
	if (u8EntrySec == 0)
	{
		u8EntrySec = 1;
	}

	if (s_u8IdleSeconds < u8EntrySec)
	{
		return;
	}

#ifdef IDLE_SLEEP_TIM17_GATE_ENABLE
	IdleSleep_SetIwdgReload(IdleSleep_IwdgSleepReload());
	TIM_Cmd(TIM17, DISABLE);
	PWR_EnterSleepMode(PWR_SLEEPEntry_WFI);
	TIM_Cmd(TIM17, ENABLE);
	IdleSleep_SetIwdgReload(IdleSleep_IwdgRunReload());
#else
	PWR_EnterSleepMode(PWR_SLEEPEntry_WFI);
#endif
#else
	(void)u8EntrySec;
#endif
}
