#define DEBUG
using System.Diagnostics;
using System.Drawing;
using _3S.CoDeSys.AlarmConfigurationObjects;
using _3S.CoDeSys.Core.Objects;

namespace _3S.CoDeSys.AlarmConfigurationEditors.AlarmGroup.TableModels.Adapter;

internal sealed class DefaultAlarmClassAdapter : IAlarmClassAdapter
{
	private IAlarmClassObject _alarmClass;

	private IAlarm _alarm;

	private int _iProjectHandle;

	public string Name
	{
		get
		{
			ReloadAlarmClassIfNecessary();
			if (((IObject)_alarmClass).MetaObject == null)
			{
				return Strings.NoFound_Text;
			}
			return ((IObject)_alarmClass).MetaObject.Name;
		}
	}

	public bool Available
	{
		get
		{
			ReloadAlarmClassIfNecessary();
			return ((IObject)_alarmClass).MetaObject != null;
		}
	}

	public Icon Icon => AlarmTreeTableModel.DetermineIcon(_alarmClass);

	internal DefaultAlarmClassAdapter(IAlarmClassObject alarmClass, IAlarm alarm, int iProjectHandle)
	{
		Debug.Assert(alarmClass != null, "DefaultAlarmClassAdapter needs a valid IAlarmClassObject instance");
		_alarmClass = alarmClass;
		_alarm = alarm;
		_iProjectHandle = iProjectHandle;
	}

	private void ReloadAlarmClassIfNecessary()
	{
		if (((IObject)_alarmClass).MetaObject == null)
		{
			try
			{
				_alarmClass = _alarm.GetAlarmClass(_iProjectHandle);
			}
			catch (InvalidObjectGuidException)
			{
			}
		}
	}
}
