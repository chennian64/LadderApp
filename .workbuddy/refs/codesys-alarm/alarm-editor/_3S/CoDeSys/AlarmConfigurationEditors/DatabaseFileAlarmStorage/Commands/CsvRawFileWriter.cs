using System.Text;
using _3S.CoDeSys.AlarmConfigurationObjects;
using _3S.CoDeSys.Core.Objects;

namespace _3S.CoDeSys.AlarmConfigurationEditors.DatabaseFileAlarmStorage.Commands;

internal sealed class CsvRawFileWriter : AbstractCsvFileWriter
{
	protected override string AlarmHeaderString => "AlarmId";

	protected override string AlarmClassHeaderString => $"ClassId{_stDelimiter}Priority";

	protected override string AlarmGroupHeaderString => "GroupId";

	internal CsvRawFileWriter(string stFilePath, string stDelimiter, IMetaObjectStub mosAppl)
		: base(stFilePath, stDelimiter, mosAppl)
	{
	}

	protected override string GetTypedValueHeaderString(int iWhichTypedValue)
	{
		if (iWhichTypedValue == 0)
		{
			return $"TValue{_stDelimiter}TType";
		}
		return string.Format("LValue{0}{1}LType{0}", iWhichTypedValue, _stDelimiter);
	}

	protected override string TimestampToString(long lTimestamp)
	{
		return lTimestamp.ToString();
	}

	protected override string TypedValueToString(ulong? ulValue, byte? byType)
	{
		StringBuilder stringBuilder = new StringBuilder();
		if (ulValue.HasValue)
		{
			stringBuilder.Append(ulValue.Value);
		}
		stringBuilder.Append(_stDelimiter);
		if (byType.HasValue)
		{
			stringBuilder.Append(byType.Value);
		}
		return stringBuilder.ToString();
	}

	protected override string AlarmGroupToString(uint uiAlarmGroupID)
	{
		return uiAlarmGroupID.ToString();
	}

	protected override string AlarmToString(uint? uiAlarmGroupID, uint? uiAlarmID)
	{
		if (uiAlarmID.HasValue)
		{
			return uiAlarmID.Value.ToString();
		}
		return string.Empty;
	}

	protected override string StateToString(byte byState)
	{
		return byState.ToString();
	}

	protected override string AlarmClassToString(IAlarmClassObject alarmClass)
	{
		StringBuilder stringBuilder = new StringBuilder();
		IAlarmClassObject2 val = (IAlarmClassObject2)(object)((alarmClass is IAlarmClassObject2) ? alarmClass : null);
		string value = string.Empty;
		string value2 = string.Empty;
		if (val != null)
		{
			value = val.InternalID.ToString();
			value2 = ((IAlarmClassObject)val).Priority.ToString();
		}
		stringBuilder.Append(value);
		stringBuilder.Append(_stDelimiter);
		stringBuilder.Append(value2);
		return stringBuilder.ToString();
	}
}
