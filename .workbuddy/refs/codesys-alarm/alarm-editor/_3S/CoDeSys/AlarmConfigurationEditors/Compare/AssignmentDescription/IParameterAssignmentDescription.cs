namespace _3S.CoDeSys.AlarmConfigurationEditors.Compare.AssignmentDescription;

internal interface IParameterAssignmentDescription : INotificationActionAssignmentDescription, IAssignmentDescription
{
	int ParameterIndex { get; }
}
