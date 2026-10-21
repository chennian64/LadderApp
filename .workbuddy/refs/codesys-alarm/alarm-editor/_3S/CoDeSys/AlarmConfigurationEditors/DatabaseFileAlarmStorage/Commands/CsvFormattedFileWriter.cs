using System;
using System.Collections.Generic;
using System.Text;
using _3S.CoDeSys.AlarmConfigurationEditors.Common;
using _3S.CoDeSys.AlarmConfigurationObjects;
using _3S.CoDeSys.Core.LanguageModel;
using _3S.CoDeSys.Core.Objects;
using _3S.CoDeSys.TextList;
using _3S.CoDeSys.UtilitiesContrib;

namespace _3S.CoDeSys.AlarmConfigurationEditors.DatabaseFileAlarmStorage.Commands;

internal sealed class CsvFormattedFileWriter : AbstractCsvFileWriter
{
	private enum EAlarmState : byte
	{
		Normal = 0,
		Active = 2,
		WaitingForAcknowledge = 3,
		ActiveAcknowledged = 4,
		Pending = 1
	}

	private string _stDateTimeFormatString;

	private string _stDateFormatString;

	private string _stTimeFormatString;

	private PrintFImplementation _printf;

	private ByteOrder _byteOrder;

	private Dictionary<TypeClass, IType> _htTypes;

	private Dictionary<IAlarmGroupObject, ITextListObject> _htTextLists;

	private string _stLanguage;

	private bool _bLocaltime;

	private Dictionary<EAlarmState, string> _htStateStrings;

	private int _iCountMessageColumns;

	protected override string AlarmHeaderString
	{
		get
		{
			IAlarm val = FindAlarm();
			if (val != null)
			{
				IAlarm3 val2 = (IAlarm3)(object)((val is IAlarm3) ? val : null);
				if (val2 != null)
				{
					_iCountMessageColumns = val2.CountMessages;
				}
			}
			StringBuilder stringBuilder = new StringBuilder();
			stringBuilder.Append("Alarm ID");
			if (1 == _iCountMessageColumns)
			{
				stringBuilder.Append(_stDelimiter).Append("Message");
			}
			else
			{
				for (int i = 1; i <= _iCountMessageColumns; i++)
				{
					stringBuilder.Append(_stDelimiter).Append($"Message{i}");
				}
			}
			return stringBuilder.ToString();
		}
	}

	protected override string AlarmGroupHeaderString => "AlarmGroup";

	protected override string AlarmClassHeaderString => $"AlarmClass{_stDelimiter}Priority";

	internal CsvFormattedFileWriter(string stFilePath, string stDelimiter, IMetaObjectStub mosAppl, string stRealFormat, string stDateFormat, string stTimeFormat, string stLanguage, bool bLocaltime)
		: base(stFilePath, stDelimiter, mosAppl)
	{
		//IL_0092: Unknown result type (might be due to invalid IL or missing references)
		//IL_0097: Unknown result type (might be due to invalid IL or missing references)
		_stDateFormatString = stDateFormat;
		_stTimeFormatString = stTimeFormat;
		_stDateTimeFormatString = stDateFormat + " " + stTimeFormat;
		_stDateTimeFormatString = _stDateTimeFormatString.Replace("ms", "fff");
		_stTimeFormatString = _stTimeFormatString.Replace("ms", "fff");
		_stLanguage = stLanguage;
		_bLocaltime = bLocaltime;
		_printf = new PrintFImplementation(stRealFormat);
		_htTypes = new Dictionary<TypeClass, IType>();
		_byteOrder = Utils.GetByteOrder(mosAppl.ObjectGuid);
		_htTextLists = new Dictionary<IAlarmGroupObject, ITextListObject>();
		foreach (KeyValuePair<uint, IAlarmGroupObject> htAlarmGroup in _htAlarmGroups)
		{
			try
			{
				IAlarmGroupObject value = htAlarmGroup.Value;
				ITextListObject textList = value.TextList;
				_htTextLists.Add(value, textList);
			}
			catch (TextListNotFoundException)
			{
			}
		}
		_htStateStrings = new Dictionary<EAlarmState, string>();
		_htStateStrings.Add(EAlarmState.Normal, "Normal");
		_htStateStrings.Add(EAlarmState.Active, "Active");
		_htStateStrings.Add(EAlarmState.ActiveAcknowledged, "ActiveAcknowledged");
		_htStateStrings.Add(EAlarmState.WaitingForAcknowledge, "WaitingForConfirmation");
		_htStateStrings.Add(EAlarmState.Pending, "Pending");
		_iCountMessageColumns = 1;
	}

	private IType GetType(TypeClass tc)
	{
		//IL_0008: Unknown result type (might be due to invalid IL or missing references)
		//IL_004a: Unknown result type (might be due to invalid IL or missing references)
		IType value = null;
		if (!_htTypes.TryGetValue(tc, out value))
		{
			IScanner val = ((ILanguageModelManager)APEnvironment.LanguageModelMgr).CreateScanner(((object)(TypeClass)(ref tc)).ToString(), false, false, false, false);
			IParser obj = ((ILanguageModelManager)APEnvironment.LanguageModelMgr).CreateParser(val);
			value = (IType)(object)((obj is IParser2) ? obj : null).ParseTypeDeclaration();
			_htTypes.Add(tc, value);
		}
		return value;
	}

	private string TimestampToString(long lTimestamp, ref string stFormatString, string stDefaultFormatString)
	{
		DateTime dateTime = Utils.ConvertToDateTime(lTimestamp);
		if (_bLocaltime)
		{
			dateTime = dateTime.ToLocalTime();
		}
		string text = null;
		try
		{
			return dateTime.ToString(stFormatString);
		}
		catch
		{
			stFormatString = stDefaultFormatString;
			return dateTime.ToString(stFormatString);
		}
	}

	private byte[] GetBytes(ulong ulValue, TypeClass tc)
	{
		//IL_0009: Unknown result type (might be due to invalid IL or missing references)
		//IL_00a7: Expected I4, but got Unknown
		//IL_00c8: Unknown result type (might be due to invalid IL or missing references)
		byte[] bytes = BitConverter.GetBytes(ulValue);
		int num = 0;
		switch ((int)tc)
		{
		case 0:
		case 2:
		case 6:
		case 10:
			num = 1;
			break;
		case 3:
		case 7:
		case 11:
			num = 2;
			break;
		case 4:
		case 8:
		case 12:
		case 14:
		case 18:
		case 19:
		case 20:
		case 21:
			num = 4;
			break;
		case 5:
		case 9:
		case 13:
		case 15:
		case 37:
			num = 8;
			break;
		}
		if (num == 0 || 8 == num)
		{
			return bytes;
		}
		byte[] array = new byte[num];
		int sourceIndex = (((int)_byteOrder != 0) ? (8 - num) : 0);
		Array.Copy(bytes, sourceIndex, array, 0, num);
		return array;
	}

	private string TypedValueToString(ulong? ulValue, byte? byType, PrintFImplementation printf)
	{
		//IL_0020: Unknown result type (might be due to invalid IL or missing references)
		//IL_0028: Unknown result type (might be due to invalid IL or missing references)
		//IL_002a: Unknown result type (might be due to invalid IL or missing references)
		//IL_0039: Unknown result type (might be due to invalid IL or missing references)
		//IL_0061: Unknown result type (might be due to invalid IL or missing references)
		//IL_0064: Unknown result type (might be due to invalid IL or missing references)
		//IL_0067: Invalid comparison between Unknown and I4
		//IL_0069: Unknown result type (might be due to invalid IL or missing references)
		//IL_006c: Invalid comparison between Unknown and I4
		string result = string.Empty;
		if (ulValue.HasValue && byType.HasValue)
		{
			TypeClass val = (TypeClass)29;
			TypeClass tc = (TypeClass)byType.Value;
			IType type = GetType(tc);
			byte[] bytes = GetBytes(ulValue.Value, tc);
			object obj = null;
			if (type != null)
			{
				obj = ((ILanguageModelManager)APEnvironment.LanguageModelMgr).ConvertRaw(bytes, type, base.ApplGuid, (ByteOrder)0);
				if (obj != null)
				{
					result = (((int)val == 0) ? (Convert.ToBoolean(obj) ? "TRUE" : "FALSE") : (((int)val != 14 && (int)val != 15) ? obj.ToString() : printf.Printf(obj)));
				}
			}
		}
		return result;
	}

	private string ReplaceValuePlaceholder(string stAlarmMessage, string stValuePlaceholder, ulong? ulValue, byte? byType)
	{
		string text = $"<{stValuePlaceholder} ";
		string text2 = null;
		int num = stAlarmMessage.IndexOf(text);
		if (0 <= num)
		{
			int num2 = num + text.Length;
			int num3 = stAlarmMessage.IndexOf(">", num2);
			if (0 <= num3)
			{
				string oldValue = stAlarmMessage.Substring(num, 1 + num3 - num);
				PrintFImplementation printf = new PrintFImplementation(stAlarmMessage.Substring(num2, num3 - num2));
				try
				{
					text2 = TypedValueToString(_ulTriggerValue, _byTriggerValueType, printf);
				}
				catch
				{
					text2 = TypedValueToString(_ulTriggerValue, _byTriggerValueType, _printf);
				}
				if (text2 == null)
				{
					text2 = string.Empty;
				}
				stAlarmMessage = stAlarmMessage.Replace(oldValue, text2);
			}
		}
		text2 = TypedValueToString(_ulTriggerValue, _byTriggerValueType, _printf);
		if (text2 == null)
		{
			text2 = string.Empty;
		}
		text = $"<{stValuePlaceholder}>";
		stAlarmMessage = stAlarmMessage.Replace(text, text2);
		stAlarmMessage = stAlarmMessage.Replace(stValuePlaceholder, text2);
		return stAlarmMessage;
	}

	private string ReplacePlaceholders(string stAlarmMessage, string stAlarmID, string stAlarmClassName, string stPriority)
	{
		string newValue = string.Empty;
		string newValue2 = string.Empty;
		string newValue3 = string.Empty;
		string newValue4 = string.Empty;
		if (_lTimestampLast.HasValue)
		{
			newValue = TimestampToString(_lTimestampLast.Value, ref _stDateFormatString, "yyyy-MM-dd");
			newValue2 = TimestampToString(_lTimestampLast.Value, ref _stTimeFormatString, "HH:mm:ss:fff");
		}
		if (_byState.HasValue)
		{
			EAlarmState value = (EAlarmState)_byState.Value;
			newValue3 = ((EAlarmState.Active == value) ? "TRUE" : "FALSE");
			newValue4 = StateToString(_byState.Value);
		}
		string text = " DATE;TIME;STATE;EXPRESSION;TRIGGERVALUE;CURRENTVALUE;CLASS;PRIORITY";
		if (";".Equals(_stDelimiter))
		{
			text = text.Replace(";", "/");
		}
		stAlarmMessage = stAlarmMessage.Replace("<ALLDEFAULT>", "ALLDEFAULT");
		stAlarmMessage = stAlarmMessage.Replace("ALLDEFAULT", text);
		stAlarmMessage = stAlarmMessage.Replace("<DATE>", "DATE");
		stAlarmMessage = stAlarmMessage.Replace("<TIME>", "TIME");
		stAlarmMessage = stAlarmMessage.Replace("<CLASS>", "CLASS");
		stAlarmMessage = stAlarmMessage.Replace("<PRIORITY>", "PRIORITY");
		stAlarmMessage = stAlarmMessage.Replace("<ALARMID>", "ALARMID");
		stAlarmMessage = stAlarmMessage.Replace("<ALARM>", "ALARM");
		stAlarmMessage = stAlarmMessage.Replace("<EXPRESSION>", "EXPRESSION");
		stAlarmMessage = stAlarmMessage.Replace("<STATE>", "STATE");
		stAlarmMessage = stAlarmMessage.Replace("CURRENTVALUE", "TRIGGERVALUE");
		stAlarmMessage = stAlarmMessage.Replace("DATE", newValue);
		stAlarmMessage = stAlarmMessage.Replace("TIME", newValue2);
		stAlarmMessage = stAlarmMessage.Replace("CLASS", stAlarmClassName);
		stAlarmMessage = stAlarmMessage.Replace("PRIORITY", stPriority);
		stAlarmMessage = stAlarmMessage.Replace("ALARMID", stAlarmID);
		stAlarmMessage = stAlarmMessage.Replace("ALARM", newValue3);
		stAlarmMessage = stAlarmMessage.Replace("EXPRESSION", "no longer supported");
		stAlarmMessage = stAlarmMessage.Replace("STATE", newValue4);
		stAlarmMessage = ReplaceValuePlaceholder(stAlarmMessage, "TRIGGERVALUE", _ulTriggerValue, _byTriggerValueType);
		if (_latchVariables != null)
		{
			for (int i = 0; i < _latchVariables.Length; i++)
			{
				stAlarmMessage = ReplaceValuePlaceholder(stAlarmMessage, $"LATCH{i + 1}", _latchVariables[i]._ulValue, _latchVariables[i]._byType);
			}
		}
		return stAlarmMessage;
	}

	protected override string GetTypedValueHeaderString(int iWhichTypedValue)
	{
		if (iWhichTypedValue == 0)
		{
			return Strings.AlarmStorageExportTriggerValue_Text;
		}
		return string.Format(Strings.AlarmStorageExportLatchVarValue_Text, iWhichTypedValue);
	}

	protected override string TimestampToString(long lTimestamp)
	{
		return TimestampToString(lTimestamp, ref _stDateTimeFormatString, "yyyy-MM-dd HH:mm:ss:fff");
	}

	protected override string TypedValueToString(ulong? ulValue, byte? byType)
	{
		return TypedValueToString(ulValue, byType, _printf);
	}

	protected override string AlarmGroupToString(uint uiAlarmGroupID)
	{
		string result = string.Empty;
		IAlarmGroupObject value = null;
		if (_htAlarmGroups.TryGetValue(uiAlarmGroupID, out value))
		{
			result = ((IObject)value).MetaObject.Name;
		}
		return result;
	}

	protected override string AlarmToString(uint? uiAlarmGroupID, uint? uiAlarmID)
	{
		StringBuilder stringBuilder = new StringBuilder();
		string value = string.Empty;
		string text = string.Empty;
		string stAlarmClassName = string.Empty;
		string stPriority = string.Empty;
		ITextListObject value2 = null;
		IAlarm3 val = null;
		if (uiAlarmGroupID.HasValue && uiAlarmID.HasValue)
		{
			IAlarmGroupObject value3 = null;
			if (_htAlarmGroups.TryGetValue(uiAlarmGroupID.Value, out value3) && _htTextLists.TryGetValue(value3, out value2))
			{
				IAlarm alarm = value3.GetAlarm(uiAlarmID.Value);
				if (alarm != null)
				{
					text = alarm.ID;
					try
					{
						IAlarmClassObject alarmClass = alarm.GetAlarmClass(_mosAppl.ProjectHandle);
						stAlarmClassName = ((IObject)alarmClass).MetaObject.Name;
						stPriority = alarmClass.Priority.ToString();
					}
					catch (AlarmClassNotFoundException)
					{
					}
					value = value2.GetTextFromID(alarm.ID, _stLanguage);
					if (string.IsNullOrEmpty(value) && !string.IsNullOrEmpty(_stLanguage))
					{
						value = value2.GetTextFromID(alarm.ID, string.Empty);
					}
					value = ReplacePlaceholders(value, text, stAlarmClassName, stPriority);
				}
				stringBuilder.Append(text).Append(_stDelimiter).Append(value);
				val = (IAlarm3)(object)((alarm is IAlarm3) ? alarm : null);
			}
		}
		if (1 < _iCountMessageColumns)
		{
			for (int i = 2; i <= _iCountMessageColumns; i++)
			{
				value = string.Empty;
				if (val != null && i <= val.CountMessages && value2 != null)
				{
					string messageID = val.GetMessageID(i);
					value = value2.GetTextFromID(messageID, _stLanguage);
					if (string.IsNullOrEmpty(value) && !string.IsNullOrEmpty(_stLanguage))
					{
						value = value2.GetTextFromID(messageID, string.Empty);
					}
					value = ReplacePlaceholders(value, text, stAlarmClassName, stPriority);
				}
				stringBuilder.Append(_stDelimiter).Append(value);
			}
		}
		return stringBuilder.ToString();
	}

	protected override string StateToString(byte byState)
	{
		string value = string.Empty;
		EAlarmState key = (EAlarmState)byState;
		if (!_htStateStrings.TryGetValue(key, out value))
		{
			value = $"State = {_byState.Value}";
		}
		return value;
	}

	protected override string AlarmClassToString(IAlarmClassObject alarmClass)
	{
		string arg = string.Empty;
		string arg2 = string.Empty;
		if (alarmClass != null)
		{
			arg = ((IObject)alarmClass).MetaObject.Name;
			arg2 = alarmClass.Priority.ToString();
		}
		return $"{arg}{_stDelimiter}{arg2}";
	}
}
