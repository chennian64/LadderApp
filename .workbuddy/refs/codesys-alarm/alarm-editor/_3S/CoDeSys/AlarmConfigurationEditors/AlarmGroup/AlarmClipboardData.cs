using System;
using _3S.CoDeSys.AlarmConfigurationEditors.Common;
using _3S.CoDeSys.AlarmConfigurationObjects;
using _3S.CoDeSys.Core;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.Core.Objects;

namespace _3S.CoDeSys.AlarmConfigurationEditors.AlarmGroup;

[TypeGuid("{8C418887-ED8C-4849-ACAC-2B5589A45B7D}")]
[StorageVersion("3.4.3.0")]
public class AlarmClipboardData : GenericObject2, IClipboardData, IArchivable
{
	public const string KEYWORD = "Alarms";

	private IAlarm[] _alarms;

	[DefaultSerialization("Alarms")]
	[StorageVersion("3.4.3.0")]
	[DefaultDuplication(/*Could not decode attribute arguments.*/)]
	private object[] AlarmsToStore
	{
		get
		{
			object[] array = new object[_alarms.Length];
			Array.Copy(_alarms, array, _alarms.Length);
			return array;
		}
		set
		{
			_alarms = (IAlarm[])(object)new IAlarm[value.Length];
			Array.Copy(value, _alarms, value.Length);
		}
	}

	internal IAlarm[] Alarms => _alarms;

	public string Format => "Alarms";

	public AlarmClipboardData()
	{
	}

	internal AlarmClipboardData(IAlarm[] alarms)
	{
		_alarms = alarms;
	}
}
