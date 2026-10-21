using System;
using System.Drawing;
using _3S.CoDeSys.AlarmConfigurationObjects;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.Core.Messages;

namespace _3S.CoDeSys.AlarmConfigurationEditors.Common.Messages;

[TypeGuid("{BAF0BC39-FAFB-4369-9581-BF8B0A686070}")]
internal sealed class AlarmManagementMessageCategory : IMessageCategory
{
	private static AlarmManagementMessageCategory _instance;

	private static AlarmManagementMessageCategory Instance
	{
		get
		{
			if (_instance == null)
			{
				_instance = new AlarmManagementMessageCategory();
			}
			return _instance;
		}
	}

	public string Text => Strings.MessageCategory_Text;

	public Icon Icon => Utils.GetIcon("AlarmConfigurationSmall");

	private AlarmManagementMessageCategory()
	{
	}

	internal static void AddErrorMessage(string stErrMsg, int iProjectHandle, Guid gdObject, EditorPosition position)
	{
		//IL_0034: Unknown result type (might be due to invalid IL or missing references)
		//IL_003a: Expected I8, but got Unknown
		IMessageCategory instance = (IMessageCategory)(object)Instance;
		AlarmManagementMessage alarmManagementMessage = new AlarmManagementMessage();
		alarmManagementMessage.ProjectHandle = iProjectHandle;
		alarmManagementMessage.Severity = (Severity)2;
		alarmManagementMessage.Text = string.Format(stErrMsg);
		alarmManagementMessage.ObjectGuid = gdObject;
		alarmManagementMessage.Position = (long)position;
		APEnvironment.MessageStorage.AddMessage(instance, (IMessage)(object)alarmManagementMessage);
	}
}
