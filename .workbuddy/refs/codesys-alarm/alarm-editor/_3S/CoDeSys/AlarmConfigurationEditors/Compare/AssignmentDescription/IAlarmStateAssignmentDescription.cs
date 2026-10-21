using _3S.CoDeSys.AlarmConfigurationObjects;

namespace _3S.CoDeSys.AlarmConfigurationEditors.Compare.AssignmentDescription;

internal interface IAlarmStateAssignmentDescription : IAssignmentDescription
{
	AlarmState State { get; }
}
