#pragma once
#include "def.h"
extern "C" {
	ECT_EXPORT int  ListAllAdapters();
	ECT_EXPORT void SetReadyCallBack(ReadyCall ready, ReadyCall enable);
	ECT_EXPORT const char*  GetAdapter(int id);
	ECT_EXPORT void  SetDCParam(uint16_t slave, uint32_t cycleTime, int32_t shiftTime);
	ECT_EXPORT void  SetHomeParam(uint16_t slave, int8_t homeMethod,
		uint32_t homeSpeedSwitch, uint32_t homeSpeedZero,
		uint32_t homeAcc);
	ECT_EXPORT void  Config();
	ECT_EXPORT int  Init(const char* adapter);
	ECT_EXPORT void  Exit();
	ECT_EXPORT void  Loop();
	ECT_EXPORT bool WaitRunStateAll();
	ECT_EXPORT void  Move(uint16_t slave, int32_t position, uint32_t speed, uint32_t acc, uint32_t dec, bool abs);
	ECT_EXPORT void  Jog(uint16_t slave, int32_t distance, uint32_t speed, uint32_t acc, uint32_t dec);
	ECT_EXPORT void  JogS(uint16_t slave,bool condition, uint32_t speed, uint32_t acc, uint32_t dec);
	ECT_EXPORT void  Home(uint16_t slave);
	ECT_EXPORT void  Enable(uint16_t slave, bool enable);
	ECT_EXPORT bool  IsEnable(uint16_t slave);
	ECT_EXPORT void  Reset(uint16_t slave);
	ECT_EXPORT void  Stop(uint16_t slave);
	ECT_EXPORT bool  IsBusy(uint16_t slave);
	ECT_EXPORT bool  IsDone(uint16_t slave);
	ECT_EXPORT bool  IsError(uint16_t slave);
	ECT_EXPORT uint32_t  GetErrorCode(uint16_t slave);
	ECT_EXPORT bool  IsHome(uint16_t slave);
	ECT_EXPORT int32_t  ActPosition(uint16_t slave);
	ECT_EXPORT int32_t  ActSpeed(uint16_t slave);
	ECT_EXPORT uint32_t  GetState(uint16_t slave);
	ECT_EXPORT bool  IsReady(uint16_t slave);
	ECT_EXPORT void  SetMode(uint16_t slave, uint8_t mode);
	ECT_EXPORT uint8_t  GetMode(uint16_t slave);
	ECT_EXPORT void  SetSleepTime(uint32_t st);
	ECT_EXPORT int32_t GetSDOData(uint16_t slave, uint16_t index, uint8_t subIndex, int32_t size);
	ECT_EXPORT bool SetSDOData(uint16_t slave, uint16_t index, uint8_t subIndex, int32_t data, int32_t size);
	ECT_EXPORT bool GetIO(uint16_t slave, uint16_t idx);
	ECT_EXPORT void SetIO(uint16_t slave, uint16_t idx, bool value);
	ECT_EXPORT bool IsMotor(uint16_t slave);
	ECT_EXPORT int32_t GetInputCount(uint16_t slave);
	ECT_EXPORT int32_t GetOutputCount(uint16_t slave);
}

