using _3S.CoDeSys.AlarmConfigurationObjects;

namespace _3S.CoDeSys.AlarmConfigurationEditors.Compare.AssignmentDescription.Implementations;

internal sealed class AlarmStateTransitionAssignmentDescription : NotificationActionAssignmentDescription, IAlarmStateTransitionAssignmentDescription, INotificationActionAssignmentDescription, IAssignmentDescription
{
	private AlarmStateTransition _eAlarmStateTransition;

	public AlarmStateTransition StateTransition => _eAlarmStateTransition;

	internal AlarmStateTransitionAssignmentDescription(int iIndex, AlarmStateTransition eAlarmStateTransition)
		: base(iIndex)
	{
		//IL_0008: Unknown result type (might be due to invalid IL or missing references)
		//IL_0009: Unknown result type (might be due to invalid IL or missing references)
		_eAlarmStateTransition = eAlarmStateTransition;
	}
}
