namespace _3S.CoDeSys.AlarmConfigurationEditors.Compare.AssignmentDescription;

internal interface ILatchVariableAssignmentDescription : IAlarmAssignmentDescription, IAssignmentDescription
{
	int WhichLatchVariable { get; }
}
