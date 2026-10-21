using _3S.CoDeSys.AlarmConfigurationEditors.AlarmClass.TableModels;
using _3S.CoDeSys.AlarmConfigurationEditors.Compare.AssignmentDescription;
using _3S.CoDeSys.AlarmConfigurationEditors.Compare.Nodes;
using _3S.CoDeSys.AlarmConfigurationEditors.Compare.TreeBuilder;
using _3S.CoDeSys.AlarmConfigurationObjects;
using _3S.CoDeSys.ProjectCompare;

namespace _3S.CoDeSys.AlarmConfigurationEditors.Compare.Implementations.NotificationActions;

internal sealed class ExecuteNotifiableTreeBuilder : ITreeBuilder
{
	private IExecuteNotifiable _executeNotifiable;

	internal ExecuteNotifiableTreeBuilder(IAlarmNotifiable alarmNotifiable)
	{
		//IL_0008: Unknown result type (might be due to invalid IL or missing references)
		//IL_0012: Expected O, but got Unknown
		_executeNotifiable = (IExecuteNotifiable)alarmNotifiable;
	}

	public void AddChildNodes(TitledDiffNode rootNode, IAssignmentDescription assignmentDescription, IDiffGenericContentProviderBase provider)
	{
		TitledDiffNode titledDiffNode = new TitledDiffNode(Strings.CompareExecuteNotifiable_Text, AlarmNotificationTreeTableModel.DetermineIcon((IAlarmNotifiable)(object)_executeNotifiable));
		rootNode.AddChild((IDiffGenericNode)(object)titledDiffNode);
		TitledDiffNode titledDiffNode2 = new TitledDiffNode(Strings.CompareExecuteNotifiableExecutable_Text, null);
		titledDiffNode.AddChild((IDiffGenericNode)(object)titledDiffNode2);
		titledDiffNode2.AddChild((IDiffGenericNode)(object)new EditableDiffNode(_executeNotifiable.Executable, ConfigurationEntry.ExecuteNotifiableExecutable, assignmentDescription));
		string[] parameters = _executeNotifiable.Parameters;
		if (parameters != null && parameters.Length != 0)
		{
			titledDiffNode2 = new TitledDiffNode(Strings.CompareExecuteNotifiableParameters_Text, null);
			titledDiffNode.AddChild((IDiffGenericNode)(object)titledDiffNode2);
			int index = ((INotificationActionAssignmentDescription)assignmentDescription).Index;
			for (int i = 0; i < parameters.Length; i++)
			{
				IParameterAssignmentDescription assignmentDescription2 = AssignmentDescriptionFactory.Instance.CreateParameterAssignmentDescription(index, i);
				titledDiffNode2.AddChild((IDiffGenericNode)(object)new EditableDiffNode(parameters[i], ConfigurationEntry.ExecuteNotifiableParameters, assignmentDescription2));
			}
		}
	}
}
