using _3S.CoDeSys.Core.Options;

namespace _3S.CoDeSys.AlarmConfigurationEditors.Common;

internal sealed class LocalOptions
{
	private const string ALARMCLASS_UPPER_SPLITTER_POSITION = "AlarmclassUpperSplitterPosition";

	private const string ALARMCLASS_LOWER_SPLITTER_POSITION = "AlarmclassLowerSplitterPosition";

	private const string ALARMGROUP_SPLITTER_POSITION = "AlarmgroupSplitterPosition";

	private const string SUB_KEY = "{8172EFB0-15F0-4134-B259-A6C90BC67D20}";

	private static LocalOptions _instance;

	internal static LocalOptions Instance
	{
		get
		{
			if (_instance == null)
			{
				_instance = new LocalOptions();
			}
			return _instance;
		}
	}

	private static IOptionKey OptionKey => APEnvironment.OptionStorage.GetRootKey((OptionRoot)2).CreateSubKey("{8172EFB0-15F0-4134-B259-A6C90BC67D20}");

	private LocalOptions()
	{
	}

	internal int GetAlarmClassUpperSplitterPosition(int iDefaultPosition)
	{
		int result = iDefaultPosition;
		if (OptionKey.HasValue("AlarmclassUpperSplitterPosition", typeof(int)))
		{
			result = (int)OptionKey["AlarmclassUpperSplitterPosition"];
		}
		return result;
	}

	internal int GetAlarmClassLowerSplitterPosition(int iDefaultPosition)
	{
		int result = iDefaultPosition;
		if (OptionKey.HasValue("AlarmclassLowerSplitterPosition", typeof(int)))
		{
			result = (int)OptionKey["AlarmclassLowerSplitterPosition"];
		}
		return result;
	}

	internal int GetAlarmGroupSplitterPosition(int iDefaultPosition)
	{
		int result = iDefaultPosition;
		if (OptionKey.HasValue("AlarmgroupSplitterPosition", typeof(int)))
		{
			result = (int)OptionKey["AlarmgroupSplitterPosition"];
		}
		return result;
	}

	internal void SetAlarmClassUpperSplitterPosition(int iPosition)
	{
		OptionKey["AlarmclassUpperSplitterPosition"] = iPosition;
	}

	internal void SetAlarmClassLowerSplitterPosition(int iPosition)
	{
		OptionKey["AlarmclassLowerSplitterPosition"] = iPosition;
	}

	internal void SetAlarmGroupSplitterPosition(int iPosition)
	{
		OptionKey["AlarmgroupSplitterPosition"] = iPosition;
	}
}
