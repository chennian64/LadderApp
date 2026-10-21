using _3S.CoDeSys.AlarmConfigurationObjects.CodeGeneration.NotificationActions;

namespace _3S.CoDeSys.AlarmConfigurationObjects.CodeGeneration;

internal sealed class AlarmNotifableSTCodeGeneratorFactory
{
	private static AlarmNotifableSTCodeGeneratorFactory _instance;

	internal static AlarmNotifableSTCodeGeneratorFactory Instance
	{
		get
		{
			if (_instance == null)
			{
				_instance = new AlarmNotifableSTCodeGeneratorFactory();
			}
			return _instance;
		}
	}

	private AlarmNotifableSTCodeGeneratorFactory()
	{
	}

	internal IAlarmNotifableSTCodeGenerator GetAlarmNotifableSTCodeGenerator(IAlarmNotificationAction alarmNotificationAction, int iRowIndex, string stMessageGuidPragma, string stUniqueID, string stAlarmClassName)
	{
		IAlarmNotifiable executable = alarmNotificationAction.Executable;
		IAlarmNotifableSTCodeGenerator result = null;
		if (!(executable is VariableNotifiable variableNotifiable))
		{
			if (!(executable is CallNotifiable callNotifiable))
			{
				if (executable is ExecuteNotifiable executeNotifiable)
				{
					result = new ExecuteNotifableSTCodeGenerator(executeNotifiable, alarmNotificationAction, iRowIndex, stMessageGuidPragma, stUniqueID, stAlarmClassName);
				}
			}
			else
			{
				result = new CallNotifableSTCodeGenerator(callNotifiable, alarmNotificationAction, iRowIndex, stMessageGuidPragma, stUniqueID, stAlarmClassName);
			}
		}
		else
		{
			result = new VariableNotifableSTCodeGenerator(variableNotifiable, alarmNotificationAction, iRowIndex, stMessageGuidPragma, stUniqueID, stAlarmClassName);
		}
		return result;
	}
}
