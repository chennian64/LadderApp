namespace _3S.CoDeSys.AlarmConfigurationEditors.Compare.AssignmentDescription.Implementations;

internal class AlarmAssignmentDescription : IAlarmAssignmentDescription, IAssignmentDescription
{
	private int _iIndex;

	public int Index => _iIndex;

	internal AlarmAssignmentDescription(int iIndex)
	{
		_iIndex = iIndex;
	}
}
