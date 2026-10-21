using _3S.CoDeSys.Core.Components;

namespace _3S.CoDeSys.AlarmConfigurationObjects;

[TypeGuid("{A8EA5042-02A0-4953-8709-91E7BF1B297E}")]
internal sealed class AlarmNotificationActionFactory : IAlarmNotificationActionFactory
{
	private AlarmStateGraphFactory _alarmStateGraphFactory = new AlarmStateGraphFactory();

	public IAlarmNotificationAction CreateInstance(AcknowledgeMethod acknowledgeMethod)
	{
		//IL_0001: Unknown result type (might be due to invalid IL or missing references)
		return CreateInstance(acknowledgeMethod, null);
	}

	public IAlarmNotificationAction CreateInstance(AcknowledgeMethod acknowledgeMethod, IAlarmNotificationAction template)
	{
		//IL_0006: Unknown result type (might be due to invalid IL or missing references)
		IAlarmStateGraph val = _alarmStateGraphFactory.CreateInstance(acknowledgeMethod);
		AlarmNotificationAction alarmNotificationAction = new AlarmNotificationAction(val);
		if (template != null && template is AlarmNotificationAction)
		{
			AlarmNotificationAction alarmNotificationAction2 = (AlarmNotificationAction)(object)template;
			alarmNotificationAction.Executable = alarmNotificationAction2.Executable;
			alarmNotificationAction.Deactivation = alarmNotificationAction2.Deactivation;
			bool flag = false;
			if (val != null)
			{
				AlarmStateTransition[] transitions = val.Transitions;
				if (transitions != null)
				{
					for (int i = 0; i < transitions.Length; i++)
					{
						if (alarmNotificationAction2.IsRelevantTransition(transitions[i]))
						{
							flag = true;
							alarmNotificationAction.AddRelevantTransition(transitions[i]);
						}
					}
				}
			}
			if (!flag)
			{
				alarmNotificationAction.AddRelevantTransition((AlarmStateTransition)1);
			}
		}
		return (IAlarmNotificationAction)(object)alarmNotificationAction;
	}
}
