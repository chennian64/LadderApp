#include "pch.h"
#include "EtherCatManager.h"
#include <stdio.h>
#include <inttypes.h>
#include <mmiscapi2.h>
#include "ethercat.h"
#pragma warning(disable : 4996)
#define EC_TIMEOUTMON 500
static std::thread* task{ nullptr };
static int expectedWKC;
static boolean needlf;
static volatile int wkc;
static volatile int rtcnt;
static boolean inOP;
static uint8 currentgroup = 0;
static bool _exitTask{ false };
static bool _exitRT{ false };
static bool _isRunning{ false };
std::shared_ptr<EtherCatManager> EtherCatManager::_manager{ nullptr };
std::mutex EtherCatManager::_lock;
//#define EC_DEBUG
/* most basic RT thread for process data, just does IO transfer */
void CALLBACK RTthread(UINT uTimerID, UINT uMsg, DWORD_PTR dwUser, DWORD_PTR dw1, DWORD_PTR dw2)
{
	ec_send_processdata();
	wkc = ec_receive_processdata(EC_TIMEOUTRET);
	rtcnt++;
}
void ecatcheck()
{
	int slave;
	while (true) {
		if (_exitTask)
			break;
		EtherCatManager::Instance()->ScanOp();
		if (inOP && ((wkc < expectedWKC) || ec_group[currentgroup].docheckstate)) {
			if (needlf) {
				needlf = FALSE;
				EC_PRINT("\n");
			}
			EC_PRINT("MESSAGE : processdata WKC %d\n", rtcnt);
			/* one ore more slaves are not responding */
			ec_group[currentgroup].docheckstate = FALSE;
			ec_readstate();
			for (slave = 1; slave <= ec_slavecount; slave++) {
				if ((ec_slave[slave].group == currentgroup) &&
					(ec_slave[slave].state != EC_STATE_OPERATIONAL)) {
					ec_group[currentgroup].docheckstate = TRUE;
					if (ec_slave[slave].state == (EC_STATE_SAFE_OP + EC_STATE_ERROR)) {
						EC_PRINT("ERROR : slave %d is in SAFE_OP + ERROR, attempting ack.\n", slave);
						ec_slave[slave].state = (EC_STATE_SAFE_OP + EC_STATE_ACK);
						ec_writestate(slave);
					}
					else if (ec_slave[slave].state == EC_STATE_SAFE_OP) {
						EC_PRINT("WARNING : slave %d is in SAFE_OP, change to OPERATIONAL.\n", slave);
						ec_slave[slave].state = EC_STATE_OPERATIONAL;
						ec_writestate(slave);
					}
					else if (ec_slave[slave].state > EC_STATE_NONE) {
						if (ec_reconfig_slave(slave, EC_TIMEOUTMON)) {
							ec_slave[slave].islost = FALSE;
							EC_PRINT("MESSAGE : slave %d reconfigured\n", slave);
						}
					}
					else if (!ec_slave[slave].islost) {
						/* re-check state */
						ec_statecheck(slave, EC_STATE_OPERATIONAL, EC_TIMEOUTRET);
						if (ec_slave[slave].state == EC_STATE_NONE) {
							ec_slave[slave].islost = TRUE;
							EC_PRINT("ERROR : slave %d lost\n", slave);
						}
					}
				}
				if (ec_slave[slave].islost) {
					if (ec_slave[slave].state == EC_STATE_NONE) {
						if (ec_recover_slave(slave, EC_TIMEOUTMON)) {
							ec_slave[slave].islost = FALSE;
							EC_PRINT("MESSAGE : slave %d recovered\n", slave);
						}
					}
					else {
						ec_slave[slave].islost = FALSE;
						EC_PRINT("MESSAGE : slave %d found\n", slave);
					}
				}
			}
			if (!ec_group[currentgroup].docheckstate)
				EC_PRINT("OK : all slaves resumed OPERATIONAL.\n");
		}
		auto sleep = EtherCatManager::Instance()->GetSleepTime();
		osal_usleep(sleep);
	}
}
std::vector<std::string> EtherCatManager::ListAllAdapters()
{
	std::vector<std::string> ret;
	auto apts = ec_find_adapters();
	auto first = apts;
	while (apts != nullptr) {
		ret.push_back(apts->name);
		apts = apts->next;
	}
	ec_free_adapters(first);
	return ret;
}
void EtherCatManager::PO2SOConfig(uint16_t slave)
{
	int32_t retval = 0;
	uint8_t  b;
	uint16_t w, ind;
	uint32_t dw;
	//rpdo------------
	//1c12.0
	b = 0;
	retval += ec_SDOwrite(slave, 0x1c12, 0x00, FALSE, sizeof(b), &b, EC_TIMEOUTRXM);
	w = htoes(0x1600);
	ec_SDOwrite(slave, 0x1c12, 0x01, FALSE, sizeof(w), &w, EC_TIMEOUTRXM);

	//1600
	ind = 0;
	b = 0;
	retval += ec_SDOwrite(slave, 0x1600, 0, FALSE, sizeof(b), &b, EC_TIMEOUTRXM);
	dw = htoel(0x60600008);//6060h(模式)
	retval += ec_SDOwrite(slave, 0x1600, ++ind, FALSE, sizeof(dw), &dw, EC_TIMEOUTRXM);
	dw = htoel(0x60400010);//6040h(控制字)
	retval += ec_SDOwrite(slave, 0x1600, ++ind, FALSE, sizeof(dw), &dw, EC_TIMEOUTRXM);
	dw = htoel(0x607a0020);//607Ah(目标位置)
	retval += ec_SDOwrite(slave, 0x1600, ++ind, FALSE, sizeof(dw), &dw, EC_TIMEOUTRXM);
	dw = htoel(0x60810020);//6081h(目标速度)
	retval += ec_SDOwrite(slave, 0x1600, ++ind, FALSE, sizeof(dw), &dw, EC_TIMEOUTRXM);
	dw = htoel(0x60830020);//6083h(acc)
	retval += ec_SDOwrite(slave, 0x1600, ++ind, FALSE, sizeof(dw), &dw, EC_TIMEOUTRXM);
	dw = htoel(0x60840020);//6084h(dec)
	retval += ec_SDOwrite(slave, 0x1600, ++ind, FALSE, sizeof(dw), &dw, EC_TIMEOUTRXM);
	dw = htoel(0x60FF0020);//60FFh(目标速度2)
	retval += ec_SDOwrite(slave, 0x1600, ++ind, FALSE, sizeof(dw), &dw, EC_TIMEOUTRXM);
	b = ind;
	retval += ec_SDOwrite(slave, 0x1600, 0, FALSE, sizeof(b), &b, EC_TIMEOUTRXM);

	//1c12.0
	b = 1;
	retval += ec_SDOwrite(slave, 0x1c12, 0x00, FALSE, sizeof(b), &b, EC_TIMEOUTRXM);

	//tpdo-------------
	//1c13.0
	b = 0;
	retval += ec_SDOwrite(slave, 0x1c13, 0x00, FALSE, sizeof(b), &b, EC_TIMEOUTRXM);
	w = htoes(0x1a00);
	retval += ec_SDOwrite(slave, 0x1c13, 0x01, FALSE, sizeof(w), &w, EC_TIMEOUTRXM);

	//1a00
	ind = 0;
	b = 0;
	retval += ec_SDOwrite(slave, 0x1a00, 0, FALSE, sizeof(b), &b, EC_TIMEOUTRXM);
	dw = htoel(0x603F0010);//603Fh(错误码)
	retval += ec_SDOwrite(slave, 0x1a00, ++ind, FALSE, sizeof(dw), &dw, EC_TIMEOUTRXM);
	dw = htoel(0x60410010);//6041h(状态字)
	retval += ec_SDOwrite(slave, 0x1a00, ++ind, FALSE, sizeof(dw), &dw, EC_TIMEOUTRXM);
	dw = htoel(0x60640020);//6064h(位置反馈)
	retval += ec_SDOwrite(slave, 0x1a00, ++ind, FALSE, sizeof(dw), &dw, EC_TIMEOUTRXM);
	dw = htoel(0x606C0020);//606Ch(速度反馈)
	retval += ec_SDOwrite(slave, 0x1a00, ++ind, FALSE, sizeof(dw), &dw, EC_TIMEOUTRXM);
	b = ind;
	retval += ec_SDOwrite(slave, 0x1a00, 0, FALSE, sizeof(b), &b, EC_TIMEOUTRXM);

	//1c13.0
	b = 1;
	retval += ec_SDOwrite(slave, 0x1c13, 0x00, FALSE, sizeof(b), &b, EC_TIMEOUTRXM);
}
void EtherCatManager::SetDCParam(uint16_t slave, uint32_t cycleTime, int32_t shiftTime)
{
	auto id = slave - 1;
	if (id < _motorInits.size() && id >= 0) {
		_motorInits[id].cycleTime = cycleTime;
		_motorInits[id].shiftTime = shiftTime;
	}
}
void EtherCatManager::SetHomeParam(uint16_t slave, int8_t homeMethod,
	uint32_t homeSpeedSwitch, uint32_t homeSpeedZero,
	uint32_t homeAcc)
{
	auto id = slave - 1;
	if (id < _motorInits.size() && id >= 0) {
		_motorInits[id].homeMethod = homeMethod;
		_motorInits[id].homeSpeedSwitch = homeSpeedSwitch;
		_motorInits[id].homeSpeedZero = homeSpeedZero;
		_motorInits[id].homeAcc = homeAcc;
	}
}
bool EtherCatManager::SetSDOData(uint16_t slave, uint16_t index, uint8_t subIndex, int32_t data, int32_t size)
{
	if (!IsSlaveValid(slave))
		return false;
	int32_t wkc = 0;
	wkc=ec_SDOwrite(slave, index, subIndex, FALSE, size, &data, EC_TIMEOUTRXM);
	return wkc > 0;
}
int32_t EtherCatManager::GetSDOData(uint16_t slave, uint16_t index, uint8_t subIndex, int32_t size)
{
	if (!IsSlaveValid(slave))
		return 0;
	if (size == 1) {
		uint8_t data = 0;
		int32_t s = sizeof(data);
		ec_SDOread(slave, index, subIndex, FALSE, &s, &data, EC_TIMEOUTRXM);
		return data;
	}
	else if (size == 2) {
		uint16_t data = 0;
		int32_t s = sizeof(data);
		ec_SDOread(slave, index, subIndex, FALSE, &s, &data, EC_TIMEOUTRXM);
		return data;
	}
	int32_t data = 0;
	int32_t s = sizeof(data);
	ec_SDOread(slave, index, subIndex, FALSE, &s, &data, EC_TIMEOUTRXM);
	return data;
}
bool EtherCatManager::HasIoStatusHeader(uint16_t slave)const
{
	if (slave > *ecx_context.slavecount || slave == 0)
		return false;
	// 型号识别只用来决定"过程数据前面有没有那 16 位状态字"，不再用来决定
	// 这块卡算不算 IO —— 那是厂商私有 ID，现场换一块第三方 IO 卡就穷举不动。
	return ec_slave[slave].eep_man == 0x00884443 &&
		ec_slave[slave].eep_id == 0x000B6;
}
int EtherCatManager::IoHeaderBits(uint16_t slave)const
{
	return HasIoStatusHeader(slave) ? 16 : 0;
}
bool EtherCatManager::IsIO(uint16_t slave)const
{
	if (slave > *ecx_context.slavecount || slave == 0)
		return false;
	// 曾按单一厂商/型号硬编码判定：只要现场换一块第三方 IO 从站（耦合器、远程 IO
	// 模块），输入不采样、输出不推送，整条 IO 通道静默失效。改按**过程数据拓扑**
	// 判定：不是运动从站（IsMotorHC），且剥掉本型号的状态头之后仍带输入/输出 PDO
	// 位，就是 IO 从站。状态头约定见 HasIoStatusHeader —— 它是型号属性，不是通则：
	// 一律按 16 位剥的话，标准 16 点 DI 模块（Ibits==16，全是用户数据）会被判成
	// "只有状态头"而整块卡当非 IO 用。
	if (IsMotorHC(slave))
		return false;
	const int32_t hdr = IoHeaderBits(slave);
	return ec_slave[slave].Ibits - hdr > 0 || ec_slave[slave].Obits - hdr > 0;
}
bool EtherCatManager::IsMotorHC(uint16_t slave)const
{
	if (slave > *ecx_context.slavecount)
		return false;
	auto is_hc = ec_slave[slave].eep_man == 0x00100000;
	auto is_ls = ec_slave[slave].eep_man == 0x00004321;
	auto is_mv = is_hc || is_ls;
	return is_mv &&
		(ec_slave[slave].eep_id == 0x000C010D || 
			ec_slave[slave].eep_id == 0x000C010E || 
			ec_slave[slave].eep_id == 0x000C0112 ||
			ec_slave[slave].eep_id == 0x000C011E ||
			ec_slave[slave].eep_id == 0x000C0116 ||
			ec_slave[slave].eep_id == 0x000000E2);
}
bool EtherCatManager::CheckIOSlave(uint16_t slave)const
{
	return IsSlaveValid(slave) && IsIO(slave);
}
bool EtherCatManager::GetIO(uint16_t slave, uint16_t idx)
{
	if (!CheckIOSlave(slave))
		return false;
	// 状态头只属于本驱动那块卡；其它从站的过程数据从头开始。
	const int32_t hdr = IoHeaderBits(slave);
	auto address = ec_slave[slave].inputs + hdr / 8;
	auto max = ec_slave[slave].Ibits - hdr;
	if (idx >= max)
		return false;
	auto bitIdx = idx / 8;
	auto bitValue = idx % 8;
	return (address[bitIdx] & (1 << bitValue))!=0;
}
void EtherCatManager::SetIO(uint16_t slave, uint16_t idx, bool value)
{
	if (!CheckIOSlave(slave))
		return;
	const int32_t hdr = IoHeaderBits(slave);
	auto address = ec_slave[slave].outputs + hdr / 8;
	auto max = ec_slave[slave].Obits - hdr;
	if (idx >= max)
		return;
	auto bitIdx = idx / 8;
	auto bitValue = idx % 8;
	if (value)
		address[bitIdx] = address[bitIdx] | (1 << bitValue);
	else
		address[bitIdx] = address[bitIdx] & ~(1 << bitValue);
}
int32_t EtherCatManager::GetInputCount(uint16_t slave)
{
	if (!CheckIOSlave(slave))
		return 0;
	return ec_slave[slave].Ibits - IoHeaderBits(slave);
}
int32_t EtherCatManager::GetOutputCount(uint16_t slave)
{
	if (!CheckIOSlave(slave))
		return 0;
	return ec_slave[slave].Obits - IoHeaderBits(slave);
}
void EtherCatManager::ConfigIO(uint16_t slave)
{
	uint8_t sv;
	int32_t size = sizeof(sv);
	int32_t retval = 0;
	uint8_t  b;
	uint16_t w;
	uint32_t dw;
	retval += ec_SDOread(slave, 0xF050, 0, FALSE, &size, &sv, EC_TIMEOUTRXM);
	retval += ec_SDOwrite(slave, 0xF030, 0, FALSE, sizeof(sv), &sv, EC_TIMEOUTRXM);
	std::vector<uint32_t> vas;
	for (int i = 1; i <= sv; i++) {
		int32_t size = sizeof(dw);
		retval += ec_SDOread(slave, 0xF050, i, FALSE, &size, &dw, EC_TIMEOUTRXM);
		vas.push_back(dw);
		retval += ec_SDOwrite(slave, 0xF030, i, FALSE, sizeof(dw), &dw, EC_TIMEOUTRXM);
	}
	//rpdo------------
	//1c12.0
	b = 0;
	retval += ec_SDOwrite(slave, 0x1c12, 0x00, FALSE, sizeof(b), &b, EC_TIMEOUTRXM);
	retval += ec_SDOwrite(slave, 0x1c13, 0x00, FALSE, sizeof(b), &b, EC_TIMEOUTRXM);
	w = htoes(0x16ff);
	ec_SDOwrite(slave, 0x1c12, 0x01, FALSE, sizeof(w), &w, EC_TIMEOUTRXM);
	w = htoes(0x1aff);
	ec_SDOwrite(slave, 0x1c13, 0x01, FALSE, sizeof(w), &w, EC_TIMEOUTRXM);
	//16ff
	b = 0;
	retval += ec_SDOwrite(slave, 0x16ff, 0, FALSE, sizeof(b), &b, EC_TIMEOUTRXM);
	dw = htoel(0xF2000010);
	retval += ec_SDOwrite(slave, 0x16ff, 1, FALSE, sizeof(dw), &dw, EC_TIMEOUTRXM);
	b = 1;
	retval += ec_SDOwrite(slave, 0x16ff, 0, FALSE, sizeof(b), &b, EC_TIMEOUTRXM);
	//1aff
	b = 0;
	retval += ec_SDOwrite(slave, 0x1aff, 0, FALSE, sizeof(b), &b, EC_TIMEOUTRXM);
	dw = htoel(0xF1000010);
	retval += ec_SDOwrite(slave, 0x1aff, 1, FALSE, sizeof(dw), &dw, EC_TIMEOUTRXM);
	b = 1;
	retval += ec_SDOwrite(slave, 0x1aff, 0, FALSE, sizeof(b), &b, EC_TIMEOUTRXM);
	int iIdx = 0;
	int oIdx = 0;
	int iC = 0;
	int oC = 0;
	for (int j = 1; j <= sv; j++) {
		int idx = j - 1;
		auto va = vas[idx];
		switch (va) {
		case  0x620: {
			//1616A
			w = htoes(0x1600 + idx);
			retval += ec_SDOwrite(slave, 0x1c12, j + 1, FALSE, sizeof(w), &w, EC_TIMEOUTRXM);
			b = 0;
			retval += ec_SDOwrite(slave, w, 0, FALSE, sizeof(b), &b, EC_TIMEOUTRXM);
			dw = htoel((0xF7000 + iIdx * 16) << 16);
			dw = htoel(dw | 0x0010);
			retval += ec_SDOwrite(slave, w, 1, FALSE, sizeof(dw), &dw, EC_TIMEOUTRXM);
			iIdx++;
			b = 1;
			retval += ec_SDOwrite(slave, w, 0, FALSE, sizeof(b), &b, EC_TIMEOUTRXM);
			iC++;
			w = htoes(0x1a00 + idx);
			retval += ec_SDOwrite(slave, 0x1c13, j + 1, FALSE, sizeof(w), &w, EC_TIMEOUTRXM);
			b = 0;
			retval += ec_SDOwrite(slave, w, 0, FALSE, sizeof(b), &b, EC_TIMEOUTRXM);
			dw = htoel((0xF6000 + oIdx * 16) << 16);
			dw = htoel(dw | 0x0010);
			retval += ec_SDOwrite(slave, w, 1, FALSE, sizeof(dw), &dw, EC_TIMEOUTRXM);
			oIdx++;
			b = 1;
			retval += ec_SDOwrite(slave, w, 0, FALSE, sizeof(b), &b, EC_TIMEOUTRXM);
			oC++;
		}
					 break;
		case  0x626: {
			//3200A
			w = htoes(0x1600 + idx);
			retval += ec_SDOwrite(slave, 0x1c12, j + 1, FALSE, sizeof(w), &w, EC_TIMEOUTRXM);
			b = 0;
			retval += ec_SDOwrite(slave, w, 0, FALSE, sizeof(b), &b, EC_TIMEOUTRXM);
			dw = htoel((0xF7000 + iIdx * 16) << 16);
			dw = htoel(dw | 0x0010);
			retval += ec_SDOwrite(slave, w, 1, FALSE, sizeof(dw), &dw, EC_TIMEOUTRXM);
			iIdx++;
			dw = htoel((0xF7000 + iIdx * 16) << 16);
			dw = htoel(dw | 0x0010);
			retval += ec_SDOwrite(slave, w, 0x11, FALSE, sizeof(dw), &dw, EC_TIMEOUTRXM);
			iIdx++;
			b = 2;
			retval += ec_SDOwrite(slave, w, 0, FALSE, sizeof(b), &b, EC_TIMEOUTRXM);
			iC++;
		}
					 break;
		case  0x622: {
			//0032A
			w = htoes(0x1a00 + idx);
			retval += ec_SDOwrite(slave, 0x1c13, j + 1, FALSE, sizeof(w), &w, EC_TIMEOUTRXM);
			b = 0;
			retval += ec_SDOwrite(slave, w, 0, FALSE, sizeof(b), &b, EC_TIMEOUTRXM);
			dw = htoel((0xF6000 + oIdx * 16) << 16);
			dw = htoel(dw | 0x0010);
			retval += ec_SDOwrite(slave, w, 1, FALSE, sizeof(dw), &dw, EC_TIMEOUTRXM);
			oIdx++;
			dw = htoel((0xF6000 + oIdx * 16) << 16);
			dw = htoel(dw | 0x0010);
			retval += ec_SDOwrite(slave, w, 0x11, FALSE, sizeof(dw), &dw, EC_TIMEOUTRXM);
			oIdx++;
			b = 2;
			retval += ec_SDOwrite(slave, w, 0, FALSE, sizeof(b), &b, EC_TIMEOUTRXM);
			oC++;
		}
					 break;
		}
	}
	//1c12.0
	b = iC + 1;
	retval += ec_SDOwrite(slave, 0x1c12, 0x00, FALSE, sizeof(b), &b, EC_TIMEOUTRXM);
	b = oC + 1;
	retval += ec_SDOwrite(slave, 0x1c13, 0x00, FALSE, sizeof(b), &b, EC_TIMEOUTRXM);
}
void EtherCatManager::Config()
{
	for (int slave = 1; slave <= *ecx_context.slavecount; slave++) {
		if (IsMotorHC(slave)) {
			auto maxspeed = 1048576000;
			ec_SDOwrite(slave, 0x607F, 0, FALSE, sizeof(maxspeed), &maxspeed, EC_TIMEOUTRXM);
			auto hm = _motorInits[slave - 1].homeMethod;
			ec_SDOwrite(slave, 0x6098, 0, FALSE, sizeof(hm), &hm, EC_TIMEOUTRXM);
			auto hs = _motorInits[slave - 1].homeSpeedSwitch;
			ec_SDOwrite(slave, 0x6099, 1, FALSE, sizeof(hs), &hs, EC_TIMEOUTRXM);
			auto hz = _motorInits[slave - 1].homeSpeedZero;
			ec_SDOwrite(slave, 0x6099, 2, FALSE, sizeof(hz), &hz, EC_TIMEOUTRXM);
			auto ha = _motorInits[slave - 1].homeAcc;
			ec_SDOwrite(slave, 0x609A, 0, FALSE, sizeof(ha), &ha, EC_TIMEOUTRXM);
			PO2SOConfig(slave);
		}
		else if (IsIO(slave)) {
			// ConfigIO 写的是本驱动那块卡的私有对象（0xF050/0xF030），并且把
			// 0x1c12/0x1c13 重新指派成 0x16ff/0x1aff 这套固定 PDO 映射。放到第三方
			// IO 模块上就是把人家 ESI 自带的映射覆盖掉（而这些 SDO 写在这里返回值
			// 全丢，写失败了也没人知道）。所以只对本型号执行，其它从站按其 ESI
			// 描述的映射原样配置。
			if (HasIoStatusHeader(slave))
				ConfigIO(slave);
		}
	}
	ConfigDC();
	BindingMotor();
}
void EtherCatManager::ScanOp()
{
	if (!inOP)
		return;
	int sta;
	for (int slave = 1; slave <= *ecx_context.slavecount; slave++) {
		if (!IsIO(slave)) {
			int idx = slave - 1;
			auto mi = _motorsInput[idx];
			if (mi == nullptr || mi->state==0 || _needRetartCount[idx]>1000) {
				RestartState();
				return;
			}
			auto sta8 = mi->state & 0xff;
			if ((sta8 == 0x33 || sta8 == 0xb3) && (sta8 != 0x37 && sta8 != 0xb7)) {
				if (_ready != nullptr && !_isReadyShow[idx]) {
					_ready(idx);
				}
				_isReadyShow[idx] = true;
			}
			else if (sta8 == 0x37 || sta8 == 0xb7) {
				if (_enable != nullptr && !_isEnableShow[idx]) {
					_enable(idx);
				}
				_isEnableShow[idx] = true;
			}
			else {
				_needRetartCount[idx]++;
			}
			sta = mi->state & 0x6F;
			if (sta & 0x8) {
				_motorsOutput[idx]->controlWord = 0x80;
			}
			switch (sta) {
			case 0x40:
			case 0x60:
				_motorsOutput[idx]->controlWord = 0x6;
				break;
			case 0x21:
				_motorsOutput[idx]->controlWord = 0x7;
				break;
			case 0x23:{
				if (_motorInits[idx].enable)
					_motorsOutput[idx]->controlWord = 0xf;
			}
						break;
			case 0x27:{
				if (!_motorInits[idx].enable)
					_motorsOutput[idx]->controlWord = 0x7;
			}
						break;
			default:
				if (sta & 0x8) {
					_motorsOutput[idx]->controlWord = 0x80;
				}
				break;
			}
		}
	}
}
void EtherCatManager::Loop()
{
	if (_isInited) {
		task = new std::thread([]() {
			ecatcheck();
		});
		CheckRunState();
	}
}
bool EtherCatManager::CheckSlave(uint16_t slave)const
{
	return IsSlaveValid(slave) && IsMotorHC(slave) && _isInited;
}
bool EtherCatManager::IsSlaveValid(uint16_t slave)const
{
	auto isValid = slave <= *ecx_context.slavecount && slave > 0 && slave <= _motorsOutput.size() && slave <= _motorsInput.size();
	if (isValid) {
		if (!IsIO(slave)) {
			auto id = slave - 1;
			if (_motorsOutput[id] == nullptr ||
				_motorsInput[id] == nullptr ||
				_motorsInput[id]->state == 0 || 
				_motorsInput[id]->errorCode !=0||
				!_isReadyShow)
				return false;
		}
	}
	return isValid;
}
void EtherCatManager::Home(uint16_t slave)
{
	if (!IsEnable(slave) || !IsDone(slave) || IsError(slave) || !CheckSlave(slave))
		return;
	auto id = slave - 1;
	_motorsOutput[id]->mode = 0x6;
	_motorsOutput[id]->controlWord = 0x0f;
	WaitSend();
	_motorsOutput[id]->controlWord = 0x1f;
}
bool EtherCatManager::IsEnable(uint16_t slave)const
{
	if (!CheckSlave(slave))
		return false;
	auto idx = slave - 1;
	return (_motorsInput[idx]->state & 0x4) != 0;
}
void EtherCatManager::Enable(uint16_t slave, bool enable)
{
	if (!CheckSlave(slave))
		return;
	auto idx = slave - 1;
	_motorInits[idx].enable = enable;
}
void EtherCatManager::Reset(uint16_t slave)
{
	if (!CheckSlave(slave))
		return;
	auto id = slave - 1;
	_motorsOutput[id]->controlWord = 0x80;
	WaitSend();
	_motorsOutput[id]->controlWord = 0x6;
}
void EtherCatManager::Stop(uint16_t slave)
{
	if (!CheckSlave(slave))
		return;
	auto id = slave - 1;
	_motorsOutput[id]->controlWord = 0x100;
	WaitSend();
	_motorsOutput[id]->controlWord = 0x0;
}
void  EtherCatManager::SetMode(uint16_t slave,uint8_t mode)
{
	if (!CheckSlave(slave))
		return;
	auto id = slave - 1;
	_motorsOutput[id]->mode = mode;
}
uint8_t EtherCatManager::GetMode(uint16_t slave)const
{
	if (!CheckSlave(slave))
		return 0;
	auto id = slave - 1;
	return _motorsOutput[id]->mode;
}
int32_t EtherCatManager::ActPosition(uint16_t slave)const
{
	if (!CheckSlave(slave))
		return 0;
	auto id = slave - 1;
	return _motorsInput[id]->actPosition;
}
int32_t EtherCatManager::ActSpeed(uint16_t slave)const
{
	if (!CheckSlave(slave))
		return 0;
	auto id = slave - 1;
	return _motorsInput[id]->actSpeed;
}
bool EtherCatManager::IsReady(uint16_t slave)const
{
	return ec_slave[slave].state == EC_STATE_OPERATIONAL;
}
uint32_t EtherCatManager::GetState(uint16_t slave)const
{
	if (!CheckSlave(slave))
		return 0;
	auto id = slave - 1;
	return _motorsInput[id]->state;
}
bool EtherCatManager::IsBusy(uint16_t slave)const
{
	if (!CheckSlave(slave))
		return false;
	auto id = slave - 1;
	return (_motorsInput[id]->state & 0x40) != 0;
}
bool EtherCatManager::IsDone(uint16_t slave)const
{
	if (!CheckSlave(slave))
		return false;
	auto id = slave - 1;
	return (_motorsInput[id]->state & 0x400) != 0;
}
bool EtherCatManager::IsError(uint16_t slave)const
{
	if (!CheckSlave(slave))
		return true;
	auto id = slave - 1;
	return (_motorsInput[id]->state & 0x8) != 0;
}
uint32_t EtherCatManager::GetErrorCode(uint16_t slave)const
{
	if (!CheckSlave(slave))
		return 0;
	auto id = slave - 1;
	return _motorsInput[id]->errorCode;
}
bool EtherCatManager::IsHome(uint16_t slave)const
{
	if (!CheckSlave(slave))
		return false;
	auto id = slave - 1;
	return (_motorsInput[id]->state & 0x8000) != 0;
}
void EtherCatManager::WaitSend()
{
	auto cur = rtcnt;
	while (cur == rtcnt) {
		if (_exitRT)
			break;
		osal_usleep(1000);
	}
}
void EtherCatManager::Move(uint16_t slave, int32_t position, uint32_t speed, uint32_t acc, uint32_t dec, bool abs)
{
	if (!IsEnable(slave) || !IsDone(slave) || IsError(slave) || !CheckSlave(slave))
		return;
	auto id = slave - 1;
	_motorsOutput[id]->mode = 0x1;
	_motorsOutput[id]->position = position;
	_motorsOutput[id]->speed = speed;
	_motorsOutput[id]->acc = acc;
	_motorsOutput[id]->dec = dec;
	_motorsOutput[id]->controlWord = abs ? 0x2f : 0x6f;
	int timeout = 0;
	WaitSend();
	while ((_motorsInput[id]->state & 0x1000) != 0 && timeout++ < 10)
		WaitSend();
	_motorsOutput[id]->controlWord = abs ? 0x3f : 0x7f;
	timeout = 0;
	WaitSend();
	while ((_motorsInput[id]->state & 0x1000) == 0 && timeout++ < 10)
		WaitSend();
	_motorsOutput[id]->controlWord = abs ? 0x2f : 0x6f;
}
void EtherCatManager::Jog(uint16_t slave, int32_t distance, uint32_t speed, uint32_t acc, uint32_t dec)
{
	if (!IsEnable(slave) || !IsDone(slave) || IsError(slave) || !CheckSlave(slave))
		return;
	auto id = slave - 1;
	_motorsOutput[id]->mode = 0x1;
	_motorsOutput[id]->position = distance;
	_motorsOutput[id]->speed = speed;
	_motorsOutput[id]->acc = acc;
	_motorsOutput[id]->dec = dec;
	_motorsOutput[id]->controlWord = 0x6f;
	int timeout = 0;
	WaitSend();
	while ((_motorsInput[id]->state & 0x1000) != 0 && timeout++ < 10)
		WaitSend();
	_motorsOutput[id]->controlWord =  0x7f;
	timeout = 0;
	WaitSend();
	while ((_motorsInput[id]->state & 0x1000) == 0 && timeout++ < 10)
		WaitSend();
	_motorsOutput[id]->controlWord = 0x6f;
}
void EtherCatManager::JogS(uint16_t slave, bool condition, uint32_t speed, uint32_t acc, uint32_t dec)
{
	if (!IsEnable(slave) || !IsDone(slave) || IsError(slave) || !CheckSlave(slave))
		return;
	auto id = slave - 1;
	_motorsOutput[id]->mode = 0x3;
	_motorsOutput[id]->speedS = speed;
	_motorsOutput[id]->acc = acc;
	_motorsOutput[id]->dec = dec;
	Enable(slave, condition);
}
static char IOMap[4096];
void EtherCatManager::BindingMotor()
{
	ec_config_map(&IOMap);
	_motorsInput.clear();
	_motorsOutput.clear();
	for (int32_t slc = 1; slc <= ec_slavecount; slc++) {
		if (IsMotorHC(slc)) {
			_motorsInput.push_back(reinterpret_cast<EtherCatInput*>(ec_slave[slc].inputs));
			_motorsOutput.push_back(reinterpret_cast<EtherCatOutput*>(ec_slave[slc].outputs));
		}
		else {
			_motorsInput.push_back(nullptr);
			_motorsOutput.push_back(nullptr);
		}
	}
}
void EtherCatManager::ConfigDC()
{
	ec_configdc();
	for (int slave = 1; slave <= *ecx_context.slavecount; slave++) {
		//if(ec_slave[slave].hasdc)
		if(IsMotorHC(slave))
			ec_dcsync0(slave, TRUE, _motorInits[slave - 1].cycleTime, _motorInits[slave - 1].shiftTime);
	}
}
bool EtherCatManager::WaitRunStateAll()
{
	bool run=false;
	int32_t idx = 20;
	while (!run && (idx>0)) {
		run = true;
		for (int slave = 1; slave <= *ecx_context.slavecount; slave++) {
			if (IsMotorHC(slave)) {
				int idx = slave - 1;
				auto mi = _motorsInput[idx];
				if (mi == nullptr)
					return false;
				int sta = mi->state & 0xff;
				auto ready = ec_slave[slave].state == EC_STATE_OPERATIONAL;
				auto isOK = (sta == 0x33 || sta == 0x37 ) && ready;
				if (!isOK) {
					run = false;
					break;
				}
			}
		}
		idx--;
		osal_usleep(100000);
	}
	return run;
}
void EtherCatManager::SetReadyCallBack(ReadyCall readyCall, ReadyCall enableCall)
{
	_ready = readyCall;
	_enable = enableCall;
}
void EtherCatManager::RestartState()
{
	inOP = FALSE;
	if (_isInited) {
		if (_isRunning) {
			ec_slave[0].state = EC_STATE_INIT;
			ec_writestate(0);
			WaitSend();
			_exitRT = true;
			timeKillEvent(_mmResult);
			_isRunning = false;
		}
		osal_usleep(10000);
		ec_close();
		_isInited = false;
		_exitRT = false;
		for (int i = 0; i < 200; i++) {
			_isEnableShow[i] = false;
			_isReadyShow[i] = false;
			_needRetartCount[i] = 0;
		}
	}
	if (!ec_init(_adapter.c_str())) {
		return;
	}
	if (ec_config_init(FALSE) <= 0) {
		ec_close();
		return;
	}
	_isInited = true;
	Config();
	ec_slave[0].state = EC_STATE_SAFE_OP; //write SAFEOP state to all salves
	ec_writestate(0);
	ec_statecheck(0, EC_STATE_SAFE_OP, EC_TIMEOUTSTATE);
	EC_PRINT("segments : %d : %d %d %d %d\n", ec_group[0].nsegments,
		ec_group[0].IOsegment[0], ec_group[0].IOsegment[1],
		ec_group[0].IOsegment[2], ec_group[0].IOsegment[3]);
	EC_PRINT("Request operational state for all slaves\n");
	expectedWKC = (ec_group[0].outputsWKC * 2) + ec_group[0].inputsWKC;
	EC_PRINT("Calculated workcounter %d\n", expectedWKC);
	ec_slave[0].state = EC_STATE_OPERATIONAL;
	ec_send_processdata();
	ec_receive_processdata(EC_TIMEOUTRET);
	_mmResult = timeSetEvent(8, 0, RTthread, 0, TIME_PERIODIC);
	_isRunning = true;
	ec_group[currentgroup].docheckstate = TRUE;
	inOP = TRUE;
}
bool EtherCatManager::CheckRunState()
{
	ec_slave[0].state = EC_STATE_SAFE_OP; //write SAFEOP state to all salves
	ec_writestate(0);
	ec_statecheck(0, EC_STATE_SAFE_OP, EC_TIMEOUTSTATE);
	EC_PRINT("segments : %d : %d %d %d %d\n", ec_group[0].nsegments,
		ec_group[0].IOsegment[0], ec_group[0].IOsegment[1],
		ec_group[0].IOsegment[2], ec_group[0].IOsegment[3]);
	EC_PRINT("Request operational state for all slaves\n");
	expectedWKC = (ec_group[0].outputsWKC * 2) + ec_group[0].inputsWKC;
	EC_PRINT("Calculated workcounter %d\n", expectedWKC);
	ec_slave[0].state = EC_STATE_OPERATIONAL;
	ec_send_processdata();
	ec_receive_processdata(EC_TIMEOUTRET);
	_mmResult = timeSetEvent(8, 0, RTthread, 0, TIME_PERIODIC);
	_isRunning = true;
	ec_writestate(0);
	ec_group[currentgroup].docheckstate = TRUE;
	inOP = TRUE;
#ifdef CHECK_OP
	auto chk = 200;
	do {
		ec_statecheck(0, EC_STATE_OPERATIONAL, 50000);
	} while (chk-- && (ec_slave[0].state != EC_STATE_OPERATIONAL));
	if (ec_slave[0].state != ec_state_operational) {
		std::string ret = "not all slaves reached operational state.\n";
		ec_readstate();
		for (int32_t i = 1; i <= ec_slavecount; i++) {
			auto state = ec_slave[i].state;
			if (state != ec_state_operational) {
				char str[256]{};
				sprintf(str, "slave %d state=0x%2.2x statuscode=0x%4.4x : %s\n",
					i, state, ec_slave[i].alstatuscode, ec_alstatuscode2string(ec_slave[i].alstatuscode));
				ret += str;
			}
		}
		ret += "\nrequest init state for all slaves\n";
		ec_slave[0].state = ec_state_init;
		/* request init state for all slaves */
		ec_writestate(0);
		_lasterror = ret;
		inop = false;
		return false;
	}
#endif
	return true;
}
void EtherCatManager::Debug()
{
	if (!inOP)
		return;
	for (int32_t i = 1; i <= ec_slavecount; i++) {
		if (ec_slave[i].state == EC_STATE_OPERATIONAL) {
			EC_PRINT("Slave %d State=0x%4.4x StatusCode=0x%4.4x \n",
				i, _motorsInput[i - 1]->state&0x3ff, _motorsInput[i-1]->errorCode);
			EC_PRINT("Slave %d Enable=%d Busy=%d \n",
				i, IsEnable(i),IsBusy(i));
			EC_PRINT("Slave %d Position=%d Speed=%d\n",
				i, _motorsInput[i - 1]->actPosition, _motorsInput[i - 1]->actSpeed);
			EC_PRINT("Processdata cycle %4d, WKC %d , O:", rtcnt, wkc);
		}
	}
}
int32_t EtherCatManager::Init(const std::string& adapter)
{
	_adapter = adapter;
	if (_isInited) {
		Exit();
	}
	_motorInits.clear();
	if (ec_init(adapter.c_str())) {
		if (ec_config_init(FALSE) > 0) {
			if ((ec_slavecount > 0)) {
				for (int slc = 1; slc <= ec_slavecount; slc++) {
					EtherCatInit initValue{};
					_motorInits.push_back(initValue);
				}
			}
			_isInited = true;
			return ec_slavecount;
		}
		else {
			_lastError = "End ethercat init, close socket\n";
			EC_PRINT(_lastError.c_str());
			ec_close();
			return 0;
		}
	}
	else {
		char str[256]{};
		sprintf(str, "No socket connection on %s\nExcecute as root\n", adapter.c_str());
		_lastError = str;
		EC_PRINT(_lastError.c_str());
	}
	return 0;
}
void EtherCatManager::Exit()
{
	if (_isInited) {
		inOP = FALSE;
		if (task != nullptr) {
			_exitTask = true;
			if (task->joinable())
				task->join();
			delete task;
			task = nullptr;
		}
		if (_isRunning) {
			ec_slave[0].state = EC_STATE_INIT;
			ec_writestate(0);
			WaitSend();
			_exitRT = true;
			timeKillEvent(_mmResult);
			_isRunning = false;
		}
		osal_usleep(10000);
		ec_close();
		_isInited = false;
		_exitTask = false;
		_exitRT = false;
		for (int i = 0; i < 200; i++) {
			_isEnableShow[i] = false;
			_isReadyShow[i] = false;
			_needRetartCount[i] = 0;
		}
	}
}
int main(int argc, char* argv[])
{
	auto em = EtherCatManager::Instance();
	auto apts = em->ListAllAdapters();
	if (!em->Init(apts[3]))
		return 0;
	em->SetDCParam(1, 8000000, 200);
	em->SetHomeParam(1, 21, 10000, 10000, 10000);
	em->Config();
	em->Loop();
	em->SetMode(1, 1);
	em->Enable(1, true);
	getchar();
	em->Exit();
}
