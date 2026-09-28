#pragma once
#include <memory>
#include <mutex>
#include <string>
#include <vector>
#include "ethercattype.h"
#include "def.h"
PACKED_BEGIN
typedef struct PACKED
{
	uint8_t mode;
	uint16_t controlWord;
	int32_t position;
	uint32_t speed;
	uint32_t acc;
	uint32_t dec;
	uint32_t speedS;
}EtherCatOutput;
PACKED_END
PACKED_BEGIN
typedef struct PACKED
{
	uint16_t errorCode;
	uint16_t state;
	int32_t actPosition;
	int32_t actSpeed;
}EtherCatInput;
PACKED_END
typedef struct
{
	uint32_t cycleTime;
	uint32_t shiftTime;
	int8_t homeMethod;
	uint32_t homeSpeedSwitch;
	uint32_t homeSpeedZero;
	uint32_t homeAcc;
	bool enable;
	bool fromXml;
}EtherCatInit;
class  EtherCatManager
{
private:
	static std::mutex _lock;
	bool _isInited = false;
	std::string _lastError;
	static std::shared_ptr<EtherCatManager> _manager;
	std::vector<EtherCatInput*> _motorsInput{ nullptr };
	std::vector<EtherCatOutput*> _motorsOutput{ nullptr };
	std::vector<EtherCatInit> _motorInits;
	uint32_t _mmResult{ 0 };
	uint32_t _sleepMonitor{ 10000 };
	std::string _adapter;
	ReadyCall _ready{ nullptr };
	ReadyCall _enable{ nullptr };
	bool _isReadyShow[200]{ };
	bool _isEnableShow[200]{ };
	int32_t _needRetartCount[200]{ 0 };
public:
	EtherCatManager() = default;
	~EtherCatManager() = default;
	static std::shared_ptr<EtherCatManager> Instance() {
		const std::lock_guard<std::mutex> lock(_lock);
		if (_manager == nullptr) {
			_manager = std::make_shared<EtherCatManager>();
		}
		return _manager;
	}
	std::vector<std::string> ListAllAdapters();
	void SetDCParam(uint16_t slave, uint32_t cycleTime, int32_t shiftTime);
	void SetHomeParam(uint16_t slave, int8_t homeMethod,
		uint32_t homeSpeedSwitch, uint32_t homeSpeedZero,
		uint32_t homeAcc);
	void Config();
	int32_t Init(const std::string& adapter);
	void Exit();
	void Loop();
	void Move(uint16_t slave, int32_t position, uint32_t speed, uint32_t acc, uint32_t dec, bool abs);
	void Jog(uint16_t slave, int32_t distance, uint32_t speed, uint32_t acc, uint32_t dec);
	void JogS(uint16_t slave, bool condition, uint32_t speed, uint32_t acc, uint32_t dec);
	void Home(uint16_t slave);
	void Enable(uint16_t slave, bool enable);
	bool IsEnable(uint16_t slave)const;
	void Reset(uint16_t slave);
	void Stop(uint16_t slave);
	bool IsBusy(uint16_t slave)const;
	bool IsDone(uint16_t slave)const;
	bool IsError(uint16_t slave)const;
	uint32_t GetErrorCode(uint16_t slave)const;
	bool IsHome(uint16_t slave)const;
	void ScanOp();
	int32_t ActPosition(uint16_t slave)const;
	int32_t ActSpeed(uint16_t slave)const;
	uint32_t GetState(uint16_t slave)const;
	bool IsReady(uint16_t slave)const;
	void SetMode(uint16_t slave,uint8_t mode);
	uint8_t GetMode(uint16_t slave)const;
	void Debug();
	uint32_t GetSleepTime()const{return _sleepMonitor;}
	void SetSleepTime(uint32_t st) { _sleepMonitor = st; }
	int32_t GetSDOData(uint16_t slave,uint16_t index,uint8_t subIndex,int32_t size);
	bool SetSDOData(uint16_t slave, uint16_t index, uint8_t subIndex,int32_t data,int32_t size);
	bool GetIO(uint16_t slave, uint16_t idx);
	void SetIO(uint16_t slave, uint16_t idx,bool value);
	int32_t GetInputCount(uint16_t slave);
	int32_t GetOutputCount(uint16_t slave);
	bool IsMotorHC(uint16_t slave)const;
	bool WaitRunStateAll();
	void SetReadyCallBack(ReadyCall readyCall,ReadyCall enableCall);
private:
	void ConfigDC();
	void ConfigIO(uint16_t slave);
	void BindingMotor();
	bool CheckRunState();
	void RestartState();
	bool CheckSlave(uint16_t slave)const;
	bool CheckIOSlave(uint16_t slave)const;
	bool IsSlaveValid(uint16_t slave)const;
	void PO2SOConfig(uint16_t slave);
	void WaitSend();
	bool IsIO(uint16_t slave)const;
};

