using _3S.CoDeSys.AlarmConfigurationObjects;

namespace _3S.CoDeSys.AlarmConfigurationEditors.Compare.AssignmentDescription.Implementations;

internal class AlarmStateAssignmentDescription : IAlarmStateAssignmentDescription, IAssignmentDescription
{
	private AlarmState _eAlarmState;

	public AlarmState State => _eAlarmState;

	internal AlarmStateAssignmentDescription(AlarmState eAlarmState)
	{
		//IL_0007: Unknown result type (might be due to invalid IL or missing references)
		//IL_0008: Unknown result type (might be due to invalid IL or missing references)
		_eAlarmState = eAlarmState;
	}
}
