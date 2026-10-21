using _3S.CoDeSys.AlarmConfigurationEditors.AlarmClass.TableModels;
using _3S.CoDeSys.AlarmConfigurationEditors.Common;
using _3S.CoDeSys.AlarmConfigurationEditors.Compare.AssignmentDescription;
using _3S.CoDeSys.AlarmConfigurationEditors.Compare.Nodes;
using _3S.CoDeSys.AlarmConfigurationEditors.Compare.TreeBuilder;
using _3S.CoDeSys.AlarmConfigurationObjects;
using _3S.CoDeSys.ProjectCompare;

namespace _3S.CoDeSys.AlarmConfigurationEditors.Compare.Implementations.NotificationActions;

internal sealed class CallNotifiableTreeBuilder : ITreeBuilder
{
	private ICallNotifiable _callNotifiable;

	internal CallNotifiableTreeBuilder(IAlarmNotifiable alarmNotifiable)
	{
		//IL_0008: Unknown result type (might be due to invalid IL or missing references)
		//IL_0012: Expected O, but got Unknown
		_callNotifiable = (ICallNotifiable)alarmNotifiable;
	}

	public void AddChildNodes(TitledDiffNode rootNode, IAssignmentDescription assignmentDescription, IDiffGenericContentProviderBase provider)
	{
		TitledDiffNode titledDiffNode = new TitledDiffNode(Strings.CompareCallNotifiable_Text, AlarmNotificationTreeTableModel.DetermineIcon((IAlarmNotifiable)(object)_callNotifiable));
		rootNode.AddChild((IDiffGenericNode)(object)titledDiffNode);
		TitledDiffNode titledDiffNode2 = new TitledDiffNode(Strings.CompareCallNotifiableFunctionBlockInstance_Text, null);
		titledDiffNode.AddChild((IDiffGenericNode)(object)titledDiffNode2);
		titledDiffNode2.AddChild((IDiffGenericNode)(object)new EditableDiffNode(_callNotifiable.FunctionblockInstance, ConfigurationEntry.CallNotifiableFBInstance, assignmentDescription));
		if (string.IsNullOrEmpty(_callNotifiable.AdditionalParameterStructure))
		{
			return;
		}
		TitledDiffNode titledDiffNode3 = new TitledDiffNode(string.Format(Strings.CompareCallNotifiableAdditionalParameterStructure_Text, _callNotifiable.AdditionalParameterStructure), Utils.GetIcon("DUTSmall"));
		titledDiffNode.AddChild((IDiffGenericNode)(object)titledDiffNode3);
		IStructureComponentAssignment[] structureComponents = _callNotifiable.StructureComponents;
		if (structureComponents != null && structureComponents.Length != 0)
		{
			int index = ((INotificationActionAssignmentDescription)assignmentDescription).Index;
			for (int i = 0; i < structureComponents.Length; i++)
			{
				IParameterAssignmentDescription assignmentDescription2 = AssignmentDescriptionFactory.Instance.CreateParameterAssignmentDescription(index, i);
				titledDiffNode2 = new TitledDiffNode(structureComponents[i].LValue, Utils.GetIcon("VarSmall"));
				titledDiffNode3.AddChild((IDiffGenericNode)(object)titledDiffNode2);
				titledDiffNode2.AddChild((IDiffGenericNode)(object)new EditableDiffNode(structureComponents[i].RValue, ConfigurationEntry.CallNotifiableAdditionalParameterAssigment, assignmentDescription2));
			}
		}
	}
}
