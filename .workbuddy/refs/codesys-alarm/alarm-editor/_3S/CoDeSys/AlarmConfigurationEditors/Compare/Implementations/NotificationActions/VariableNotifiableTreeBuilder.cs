using _3S.CoDeSys.AlarmConfigurationEditors.AlarmClass.TableModels;
using _3S.CoDeSys.AlarmConfigurationEditors.Compare.AssignmentDescription;
using _3S.CoDeSys.AlarmConfigurationEditors.Compare.Nodes;
using _3S.CoDeSys.AlarmConfigurationEditors.Compare.TreeBuilder;
using _3S.CoDeSys.AlarmConfigurationObjects;
using _3S.CoDeSys.ProjectCompare;

namespace _3S.CoDeSys.AlarmConfigurationEditors.Compare.Implementations.NotificationActions;

internal sealed class VariableNotifiableTreeBuilder : ITreeBuilder
{
	private IVariableNotifiable _variableNotifiable;

	internal VariableNotifiableTreeBuilder(IAlarmNotifiable alarmNotifiable)
	{
		//IL_0008: Unknown result type (might be due to invalid IL or missing references)
		//IL_0012: Expected O, but got Unknown
		_variableNotifiable = (IVariableNotifiable)alarmNotifiable;
	}

	public void AddChildNodes(TitledDiffNode rootNode, IAssignmentDescription assignmentDescription, IDiffGenericContentProviderBase provider)
	{
		TitledDiffNode titledDiffNode = new TitledDiffNode(Strings.CompareVariableNotifiable_Text, AlarmNotificationTreeTableModel.DetermineIcon((IAlarmNotifiable)(object)_variableNotifiable));
		rootNode.AddChild((IDiffGenericNode)(object)titledDiffNode);
		TitledDiffNode titledDiffNode2 = new TitledDiffNode(Strings.CompareVariableNotifiableLValue_Text, null);
		titledDiffNode.AddChild((IDiffGenericNode)(object)titledDiffNode2);
		titledDiffNode2.AddChild((IDiffGenericNode)(object)new EditableDiffNode(_variableNotifiable.LValue, ConfigurationEntry.VariableNotifiableLValue, assignmentDescription));
		titledDiffNode2 = new TitledDiffNode(Strings.CompareVariableNotifiableRValue_Text, null);
		titledDiffNode.AddChild((IDiffGenericNode)(object)titledDiffNode2);
		titledDiffNode2.AddChild((IDiffGenericNode)(object)new EditableDiffNode(_variableNotifiable.RValue, ConfigurationEntry.VariableNotifiableRValue, assignmentDescription));
	}
}
