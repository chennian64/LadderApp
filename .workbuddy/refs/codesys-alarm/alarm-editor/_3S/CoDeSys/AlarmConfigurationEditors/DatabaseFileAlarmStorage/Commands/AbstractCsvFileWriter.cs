using System;
using System.Collections.Generic;
using System.IO;
using System.Text;
using _3S.CoDeSys.AlarmConfigurationEditors.DatabaseFileAlarmStorage.Service;
using _3S.CoDeSys.AlarmConfigurationObjects;
using _3S.CoDeSys.Core.Objects;
using _3S.CoDeSys.ObjectManagerUtilities;
using _3S.CoDeSys.Utilities;

namespace _3S.CoDeSys.AlarmConfigurationEditors.DatabaseFileAlarmStorage.Commands;

internal abstract class AbstractCsvFileWriter : IAlarmStorageServiceClientConsumer
{
	internal struct LatchVariable
	{
		internal ulong? _ulValue;

		internal byte? _byType;
	}

	private StreamWriter _sw;

	private AuthFileStream _afs;

	protected string _stDelimiter;

	protected long? _lTimestampLast;

	private long? _lTimestampActive;

	private long? _lTimestampInactive;

	private long? _lTimestampAcknowledge;

	protected ulong? _ulTriggerValue;

	private uint? _uiAlarmGroupID;

	private uint? _uiAlarmID;

	protected byte? _byState;

	protected byte? _byTriggerValueType;

	protected LatchVariable[] _latchVariables;

	private bool _bValidDataAvailable;

	private bool _bHeaderWritten;

	protected IMetaObjectStub _mosAppl;

	protected Dictionary<uint, IAlarmGroupObject> _htAlarmGroups;

	protected Guid ApplGuid
	{
		get
		{
			Guid result = Guid.Empty;
			if (_mosAppl != null)
			{
				result = _mosAppl.ObjectGuid;
			}
			return result;
		}
	}

	protected abstract string AlarmHeaderString { get; }

	protected abstract string AlarmGroupHeaderString { get; }

	protected abstract string AlarmClassHeaderString { get; }

	internal AbstractCsvFileWriter(string stFilePath, string stDelimiter, IMetaObjectStub mosAppl)
	{
		_afs = AuthFile.OpenWrite(stFilePath);
		_sw = new StreamWriter(_afs, Encoding.Unicode);
		_stDelimiter = stDelimiter;
		_mosAppl = mosAppl;
		_bHeaderWritten = false;
		_htAlarmGroups = new Dictionary<uint, IAlarmGroupObject>();
		List<IObject> allObjects = ((IObjectManagerUtilities)APEnvironment.ObjectMgrUtilities).GetAllObjects(mosAppl.ProjectHandle, typeof(IAlarmConfigurationObject), mosAppl.ObjectGuid);
		if (1 != allObjects.Count)
		{
			return;
		}
		Guid objectGuid = allObjects[0].MetaObject.ObjectGuid;
		foreach (IObject allObject in ((IObjectManagerUtilities)APEnvironment.ObjectMgrUtilities).GetAllObjects(mosAppl.ProjectHandle, typeof(IAlarmGroupObject), objectGuid))
		{
			IAlarmGroupObject val = (IAlarmGroupObject)(object)((allObject is IAlarmGroupObject) ? allObject : null);
			if (!_htAlarmGroups.ContainsKey(val.InternalID))
			{
				_htAlarmGroups.Add(val.InternalID, val);
			}
		}
	}

	protected abstract string GetTypedValueHeaderString(int iWhichTypedValue);

	protected abstract string TimestampToString(long lTimestamp);

	protected abstract string TypedValueToString(ulong? ulValue, byte? byType);

	protected abstract string AlarmGroupToString(uint uiAlarmGroupID);

	protected abstract string AlarmToString(uint? uiAlarmGroupID, uint? uiAlarmID);

	protected abstract string StateToString(byte byState);

	protected abstract string AlarmClassToString(IAlarmClassObject alarmClass);

	private void WriteHeader()
	{
		WriteString("TSLast", bWriteDelimiter: true);
		WriteString("TSActive", bWriteDelimiter: true);
		WriteString("TSInactive", bWriteDelimiter: true);
		WriteString("TSAck", bWriteDelimiter: true);
		WriteString(GetTypedValueHeaderString(0), bWriteDelimiter: true);
		WriteString(AlarmGroupHeaderString, bWriteDelimiter: true);
		WriteString(AlarmHeaderString, bWriteDelimiter: true);
		WriteString(AlarmClassHeaderString, bWriteDelimiter: true);
		WriteString("State", _latchVariables != null);
		if (_latchVariables != null)
		{
			for (int i = 0; i < _latchVariables.Length; i++)
			{
				WriteString(GetTypedValueHeaderString(i + 1), i < _latchVariables.Length - 1);
			}
		}
		_sw.Write("\r\n");
	}

	private void WriteString(string stString, bool bWriteDelimiter)
	{
		if (!string.IsNullOrEmpty(stString))
		{
			_sw.Write(stString);
		}
		if (bWriteDelimiter)
		{
			_sw.Write(_stDelimiter);
		}
	}

	private void WriteTimestamp(long? lTimestamp, bool bWriteDelimiter)
	{
		string stString = null;
		if (lTimestamp.HasValue)
		{
			stString = ((lTimestamp.Value != 0L) ? TimestampToString(lTimestamp.Value) : null);
		}
		WriteString(stString, bWriteDelimiter);
	}

	private void WriteTypedValue(ulong? ulValue, byte? byType, bool bWriteDelimiter)
	{
		string stString = TypedValueToString(ulValue, byType);
		WriteString(stString, bWriteDelimiter);
	}

	private void WriteAlarmGroup(bool bWriteDelimiter)
	{
		string stString = string.Empty;
		if (_uiAlarmGroupID.HasValue)
		{
			stString = AlarmGroupToString(_uiAlarmGroupID.Value);
		}
		WriteString(stString, bWriteDelimiter);
	}

	private void WriteAlarm(bool bWriteDelimiter)
	{
		string stString = AlarmToString(_uiAlarmGroupID, _uiAlarmID);
		WriteString(stString, bWriteDelimiter);
	}

	private void WriteState(bool bWriteDelimiter)
	{
		string stString = string.Empty;
		if (_byState.HasValue)
		{
			stString = StateToString(_byState.Value);
		}
		WriteString(stString, bWriteDelimiter);
	}

	protected IAlarm FindAlarm()
	{
		IAlarm result = null;
		if (_uiAlarmID.HasValue && _uiAlarmGroupID.HasValue)
		{
			IAlarmGroupObject value = null;
			if (_htAlarmGroups.TryGetValue(_uiAlarmGroupID.Value, out value))
			{
				result = value.GetAlarm(_uiAlarmID.Value);
			}
		}
		return result;
	}

	private IAlarmClassObject FindAlarmClass()
	{
		IAlarmClassObject result = null;
		IAlarm val = FindAlarm();
		if (val != null)
		{
			result = val.GetAlarmClass(_mosAppl.ProjectHandle);
		}
		return result;
	}

	private void WriteLine()
	{
		if (!_bHeaderWritten)
		{
			WriteHeader();
			_bHeaderWritten = true;
		}
		WriteTimestamp(_lTimestampLast, bWriteDelimiter: true);
		WriteTimestamp(_lTimestampActive, bWriteDelimiter: true);
		WriteTimestamp(_lTimestampInactive, bWriteDelimiter: true);
		WriteTimestamp(_lTimestampAcknowledge, bWriteDelimiter: true);
		WriteTypedValue(_ulTriggerValue, _byTriggerValueType, bWriteDelimiter: true);
		WriteAlarmGroup(bWriteDelimiter: true);
		WriteAlarm(bWriteDelimiter: true);
		IAlarmClassObject alarmClass = FindAlarmClass();
		string stString = AlarmClassToString(alarmClass);
		WriteString(stString, bWriteDelimiter: true);
		WriteState(bWriteDelimiter: false);
		if (_latchVariables != null)
		{
			_sw.Write(_stDelimiter);
			for (int i = 0; i < _latchVariables.Length; i++)
			{
				WriteTypedValue(_latchVariables[i]._ulValue, _latchVariables[i]._byType, i < _latchVariables.Length - 1);
			}
		}
		_sw.Write("\r\n");
	}

	public void LatchVarCountRead(int iCountLatchVariables)
	{
		_latchVariables = new LatchVariable[iCountLatchVariables];
		for (int i = 0; i < iCountLatchVariables; i++)
		{
			_latchVariables[i] = default(LatchVariable);
		}
	}

	public void BeforeNewAlarm()
	{
		if (_bValidDataAvailable)
		{
			WriteLine();
		}
		_bValidDataAvailable = false;
		_lTimestampLast = null;
		_lTimestampActive = null;
		_lTimestampInactive = null;
		_lTimestampAcknowledge = null;
		_ulTriggerValue = null;
		_byTriggerValueType = null;
		_uiAlarmGroupID = null;
		_uiAlarmID = null;
		_byState = null;
		if (_latchVariables != null)
		{
			for (int i = 0; i < _latchVariables.Length; i++)
			{
				_latchVariables[i]._byType = null;
				_latchVariables[i]._ulValue = null;
			}
		}
	}

	public void AfterLastAlarm()
	{
		if (_bValidDataAvailable)
		{
			WriteLine();
			_bValidDataAvailable = false;
		}
	}

	public void TimestampLastRead(long lTimestamp)
	{
		_lTimestampLast = lTimestamp;
		_bValidDataAvailable = true;
	}

	public void TimestampActiveRead(long lTimestamp)
	{
		_lTimestampActive = lTimestamp;
		_bValidDataAvailable = true;
	}

	public void TimestampInactiveRead(long lTimestamp)
	{
		_lTimestampInactive = lTimestamp;
		_bValidDataAvailable = true;
	}

	public void TimestampAcknowledgeRead(long lTimestamp)
	{
		_lTimestampAcknowledge = lTimestamp;
		_bValidDataAvailable = true;
	}

	public void TriggerValueRead(ulong ulValue)
	{
		_ulTriggerValue = ulValue;
		_bValidDataAvailable = true;
	}

	public void TriggerTypeRead(byte byType)
	{
		_byTriggerValueType = byType;
		_bValidDataAvailable = true;
	}

	public void AlarmIDRead(uint uiID)
	{
		_uiAlarmID = uiID;
		_bValidDataAvailable = true;
	}

	public void AlarmGroupIDRead(uint uiID)
	{
		_uiAlarmGroupID = uiID;
		_bValidDataAvailable = true;
	}

	public void StateRead(byte byState)
	{
		_byState = byState;
		_bValidDataAvailable = true;
	}

	public void LatchVarRead(int iWhichLatchVariable, ulong ulValue, byte byType)
	{
		int num = iWhichLatchVariable - 1;
		if (_latchVariables != null && num < _latchVariables.Length)
		{
			_latchVariables[num]._ulValue = ulValue;
			_latchVariables[num]._byType = byType;
			_bValidDataAvailable = true;
		}
	}

	public void Cleanup()
	{
		if (_sw != null)
		{
			_sw.Flush();
			_sw.Close();
			_sw = null;
		}
		if (_afs != null)
		{
			_afs.Close();
			_afs = null;
		}
	}
}
