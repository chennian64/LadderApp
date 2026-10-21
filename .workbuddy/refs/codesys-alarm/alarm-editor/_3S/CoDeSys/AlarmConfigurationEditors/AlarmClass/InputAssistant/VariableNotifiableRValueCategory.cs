using System;
using _3S.CoDeSys.AlarmConfigurationObjects;
using _3S.CoDeSys.InputAssistant;

namespace _3S.CoDeSys.AlarmConfigurationEditors.AlarmClass.InputAssistant;

internal sealed class VariableNotifiableRValueCategory : IInputAssistantCategory
{
	private IAlarmClassObjectModel _alarmClassObjectModel;

	public string Name
	{
		get
		{
			return Strings.PlaceholderCategory_Name;
		}
		set
		{
		}
	}

	public bool EnableStructuredView => false;

	internal VariableNotifiableRValueCategory(IAlarmClassObjectModel alarmClassObjectModel)
	{
		_alarmClassObjectModel = alarmClassObjectModel;
	}

	public IInputAssistantItem[] GetItems(bool bStructuredView, int nProjectHandle, Guid objectGuid)
	{
		IInputAssistantItem[] result = null;
		if (_alarmClassObjectModel.SelectedAlarmNotifiable != null)
		{
			IAlarmNotifiable selectedAlarmNotifiable = _alarmClassObjectModel.SelectedAlarmNotifiable;
			IVariableNotifiable val = (IVariableNotifiable)(object)((selectedAlarmNotifiable is IVariableNotifiable) ? selectedAlarmNotifiable : null);
			if (val != null && !string.IsNullOrEmpty(val.LValue))
			{
				result = (IInputAssistantItem[])(object)new IInputAssistantItem[2]
				{
					new PlaceholderInputAssistantItem("STATE", Strings.PlaceholderStateDocumentation_Text),
					new PlaceholderInputAssistantItem("ALARM", Strings.PlaceholderAlarmDocumentation_Text)
				};
			}
		}
		return result;
	}
}
