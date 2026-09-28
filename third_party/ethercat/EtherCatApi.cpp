#include "pch.h"
#include "EtherCatApi.h"
#include "EtherCatManager.h"
static std::vector<std::string> _apts;
extern "C" {
	ECT_EXPORT void SetReadyCallBack(ReadyCall ready, ReadyCall enable)
	{
		EtherCatManager::Instance()->SetReadyCallBack(ready, enable);
	}
	ECT_EXPORT int  ListAllAdapters()
	{
		_apts=EtherCatManager::Instance()->ListAllAdapters();
		return _apts.size();
	}
	ECT_EXPORT const char*  GetAdapter(int id)
	{
		if (id >= 0 && id < _apts.size()) {
			return _apts[id].c_str();
		}
		return nullptr;
	}
	ECT_EXPORT void  SetDCParam(uint16_t slave, uint32_t cycleTime, int32_t shiftTime)
	{
		EtherCatManager::Instance()->SetDCParam(slave, cycleTime, shiftTime);
	}
	ECT_EXPORT void  SetHomeParam(uint16_t slave, int8_t homeMethod,
		uint32_t homeSpeedSwitch, uint32_t homeSpeedZero,
		uint32_t homeAcc)
	{
		EtherCatManager::Instance()->SetHomeParam(slave, homeMethod, homeSpeedSwitch, homeSpeedZero, homeAcc);
	}
	ECT_EXPORT void  Config()
	{
		EtherCatManager::Instance()->Config();
	}
	ECT_EXPORT int  Init(const char* adapter)
	{
		return EtherCatManager::Instance()->Init(adapter);
	}
	ECT_EXPORT void  Exit()
	{
		EtherCatManager::Instance()->Exit();
	}
	ECT_EXPORT void  Loop()
	{
		EtherCatManager::Instance()->Loop();
	}
	ECT_EXPORT bool WaitRunStateAll()
	{
		return EtherCatManager::Instance()->WaitRunStateAll();
	}
	ECT_EXPORT void  Move(uint16_t slave, int32_t position, uint32_t speed, uint32_t acc, uint32_t dec, bool abs)
	{
		EtherCatManager::Instance()->Move(slave, position, speed, acc, dec, abs);
	}
	ECT_EXPORT void  Jog(uint16_t slave, int32_t distance, uint32_t speed, uint32_t acc, uint32_t dec)
	{
		EtherCatManager::Instance()->Jog(slave, distance, speed, acc, dec);
	}
	ECT_EXPORT void  JogS(uint16_t slave, bool condition,uint32_t speed, uint32_t acc, uint32_t dec)
	{
		EtherCatManager::Instance()->JogS(slave, condition, speed, acc, dec);
	}
	ECT_EXPORT void  Home(uint16_t slave)
	{
		EtherCatManager::Instance()->Home(slave);
	}
	ECT_EXPORT void  Enable(uint16_t slave, bool enable)
	{
		EtherCatManager::Instance()->Enable(slave, enable);
	}
	ECT_EXPORT bool  IsEnable(uint16_t slave)
	{
		return EtherCatManager::Instance()->IsEnable(slave);
	}
	ECT_EXPORT void  Reset(uint16_t slave)
	{
		EtherCatManager::Instance()->Reset(slave);
	}
	ECT_EXPORT void  Stop(uint16_t slave)
	{
		EtherCatManager::Instance()->Stop(slave);
	}
	ECT_EXPORT bool  IsBusy(uint16_t slave)
	{
		return EtherCatManager::Instance()->IsBusy(slave);
	}
	ECT_EXPORT bool  IsDone(uint16_t slave)
	{
		return EtherCatManager::Instance()->IsDone(slave);
	}
	ECT_EXPORT bool  IsError(uint16_t slave)
	{
		return EtherCatManager::Instance()->IsError(slave);
	}
	ECT_EXPORT uint32_t  GetErrorCode(uint16_t slave)
	{
		return EtherCatManager::Instance()->GetErrorCode(slave);
	}
	ECT_EXPORT bool  IsHome(uint16_t slave)
	{
		return EtherCatManager::Instance()->IsHome(slave);
	}
	ECT_EXPORT int32_t  ActPosition(uint16_t slave)
	{
		return EtherCatManager::Instance()->ActPosition(slave);
	}
	ECT_EXPORT int32_t  ActSpeed(uint16_t slave)
	{
		return EtherCatManager::Instance()->ActSpeed(slave);
	}
	ECT_EXPORT uint32_t  GetState(uint16_t slave)
	{
		return EtherCatManager::Instance()->GetState(slave);
	}
	ECT_EXPORT bool  IsReady(uint16_t slave)
	{
		return EtherCatManager::Instance()->IsReady(slave);
	}
	ECT_EXPORT void  SetMode(uint16_t slave, uint8_t mode)
	{
		 EtherCatManager::Instance()->SetMode(slave,mode);
	}
	ECT_EXPORT uint8_t  GetMode(uint16_t slave)
	{
		return EtherCatManager::Instance()->GetMode(slave);
	}
	ECT_EXPORT void  SetSleepTime(uint32_t st)
	{
		 EtherCatManager::Instance()->SetSleepTime(st);
	}
	ECT_EXPORT int32_t GetSDOData(uint16_t slave, uint16_t index, uint8_t subIndex, int32_t size)
	{
		return EtherCatManager::Instance()->GetSDOData(slave, index, subIndex, size);
	}
	ECT_EXPORT bool SetSDOData(uint16_t slave, uint16_t index, uint8_t subIndex, int32_t data, int32_t size)
	{
		return EtherCatManager::Instance()->SetSDOData(slave, index, subIndex,data,size);
	}
	ECT_EXPORT bool GetIO(uint16_t slave, uint16_t idx)
	{
		return EtherCatManager::Instance()->GetIO(slave, idx);
	}
	ECT_EXPORT void SetIO(uint16_t slave, uint16_t idx, bool value)
	{
		EtherCatManager::Instance()->SetIO(slave, idx , value);
	}
	ECT_EXPORT bool IsMotor(uint16_t slave)
	{
		return EtherCatManager::Instance()->IsMotorHC(slave);
	}
	ECT_EXPORT int32_t GetInputCount(uint16_t slave)
	{
		return EtherCatManager::Instance()->GetInputCount(slave);
	}
	ECT_EXPORT int32_t GetOutputCount(uint16_t slave)
	{
		return EtherCatManager::Instance()->GetOutputCount(slave);
	}
}