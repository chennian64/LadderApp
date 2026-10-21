namespace _3S.CoDeSys.AlarmConfigurationEditors.Compare.AssignmentDescription.Implementations;

internal sealed class LatchVariableAssignmentDescription : AlarmAssignmentDescription, ILatchVariableAssignmentDescription, IAlarmAssignmentDescription, IAssignmentDescription
{
	private int _iWhichLatchVariable;

	public int WhichLatchVariable => _iWhichLatchVariable;

	internal LatchVariableAssignmentDescription(int iIndex, int iWhichLatchVariable)
		: base(iIndex)
	{
		_iWhichLatchVariable = iWhichLatchVariable;
	}
}
