using _3S.CoDeSys.AlarmConfigurationEditors.Compare.AssignmentDescription.Implementations;
using _3S.CoDeSys.AlarmConfigurationObjects;

namespace _3S.CoDeSys.AlarmConfigurationEditors.Compare.AssignmentDescription;

internal sealed class AssignmentDescriptionFactory
{
	private static AssignmentDescriptionFactory s_Instance;

	internal static AssignmentDescriptionFactory Instance
	{
		get
		{
			if (s_Instance == null)
			{
				s_Instance = new AssignmentDescriptionFactory();
			}
			return s_Instance;
		}
	}

	private AssignmentDescriptionFactory()
	{
	}

	internal IAlarmAssignmentDescription CreateAlarmAssignmentDescription(int iIndex)
	{
		return new AlarmAssignmentDescription(iIndex);
	}

	internal ILatchVariableAssignmentDescription CreateLatchVariableAssignmentDescription(int iIndex, int iWhichLatchVariable)
	{
		return new LatchVariableAssignmentDescription(iIndex, iWhichLatchVariable);
	}

	internal IAlarmStateAssignmentDescription CreateAlarmStateAssignmentDescription(AlarmState eAlarmState)
	{
		//IL_0000: Unknown result type (might be due to invalid IL or missing references)
		return new AlarmStateAssignmentDescription(eAlarmState);
	}

	internal IAlarmStateTransitionAssignmentDescription CreateAlarmStateTransitionAssignmentDescription(int iIndex, AlarmStateTransition eAlarmStateTransition)
	{
		//IL_0001: Unknown result type (might be due to invalid IL or missing references)
		return new AlarmStateTransitionAssignmentDescription(iIndex, eAlarmStateTransition);
	}

	internal INotificationActionAssignmentDescription CreateNotificationActionAssignmentDescription(int iIndex)
	{
		return new NotificationActionAssignmentDescription(iIndex);
	}

	internal IParameterAssignmentDescription CreateParameterAssignmentDescription(int iIndex, int iParameterIndex)
	{
		return new ParameterAssignmentDescription(iIndex, iParameterIndex);
	}
}
