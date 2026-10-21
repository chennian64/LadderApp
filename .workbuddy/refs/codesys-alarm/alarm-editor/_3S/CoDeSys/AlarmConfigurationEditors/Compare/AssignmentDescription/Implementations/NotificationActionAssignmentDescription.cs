namespace _3S.CoDeSys.AlarmConfigurationEditors.Compare.AssignmentDescription.Implementations;

internal class NotificationActionAssignmentDescription : INotificationActionAssignmentDescription, IAssignmentDescription
{
	private int _iIndex;

	public int Index => _iIndex;

	internal NotificationActionAssignmentDescription(int iIndex)
	{
		_iIndex = iIndex;
	}
}
