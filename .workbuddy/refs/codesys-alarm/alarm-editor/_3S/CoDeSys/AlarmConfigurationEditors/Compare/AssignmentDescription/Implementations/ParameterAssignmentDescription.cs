namespace _3S.CoDeSys.AlarmConfigurationEditors.Compare.AssignmentDescription.Implementations;

internal sealed class ParameterAssignmentDescription : NotificationActionAssignmentDescription, IParameterAssignmentDescription, INotificationActionAssignmentDescription, IAssignmentDescription
{
	private int _iParameterIndex;

	public int ParameterIndex => _iParameterIndex;

	internal ParameterAssignmentDescription(int iIndex, int iParameterIndex)
		: base(iIndex)
	{
		_iParameterIndex = iParameterIndex;
	}
}
