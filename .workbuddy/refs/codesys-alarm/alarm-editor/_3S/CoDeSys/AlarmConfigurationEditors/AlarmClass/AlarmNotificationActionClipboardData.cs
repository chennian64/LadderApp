using System;
using _3S.CoDeSys.AlarmConfigurationEditors.Common;
using _3S.CoDeSys.AlarmConfigurationObjects;
using _3S.CoDeSys.Core;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.Core.Objects;

namespace _3S.CoDeSys.AlarmConfigurationEditors.AlarmClass;

[TypeGuid("{427D62A5-53A5-4564-A612-22229BD81784}")]
[StorageVersion("3.4.3.0")]
public class AlarmNotificationActionClipboardData : GenericObject2, IClipboardData, IArchivable
{
	public const string KEYWORD = "AlarmNotificationActions";

	private IAlarmNotificationAction[] _alarmNotificationActions;

	[DefaultSerialization("AlarmNotificationActions")]
	[StorageVersion("3.4.3.0")]
	[DefaultDuplication(/*Could not decode attribute arguments.*/)]
	private object[] AlarmNotificationActionsToStore
	{
		get
		{
			object[] array = new object[_alarmNotificationActions.Length];
			Array.Copy(_alarmNotificationActions, array, _alarmNotificationActions.Length);
			return array;
		}
		set
		{
			_alarmNotificationActions = (IAlarmNotificationAction[])(object)new IAlarmNotificationAction[value.Length];
			Array.Copy(value, _alarmNotificationActions, value.Length);
		}
	}

	internal IAlarmNotificationAction[] AlarmNotificationActions => _alarmNotificationActions;

	public string Format => "AlarmNotificationActions";

	public AlarmNotificationActionClipboardData()
	{
	}

	internal AlarmNotificationActionClipboardData(IAlarmNotificationAction[] alarmNotificationActions)
	{
		_alarmNotificationActions = alarmNotificationActions;
	}
}
