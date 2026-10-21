using _3S.CoDeSys.AlarmConfigurationEditors.Compare.AssignmentDescription;
using _3S.CoDeSys.AlarmConfigurationEditors.Compare.Nodes;
using _3S.CoDeSys.AlarmConfigurationEditors.Compare.TreeBuilder;
using _3S.CoDeSys.AlarmConfigurationObjects;
using _3S.CoDeSys.ProjectCompare;

namespace _3S.CoDeSys.AlarmConfigurationEditors.Compare.Implementations.ObservationTypes;

internal sealed class ChangeObservationTreeBuilder : ITreeBuilder
{
	private IChangeObservation _changeObservation;

	internal ChangeObservationTreeBuilder(IObservationType observationType)
	{
		//IL_0008: Unknown result type (might be due to invalid IL or missing references)
		//IL_0012: Expected O, but got Unknown
		_changeObservation = (IChangeObservation)observationType;
	}

	public void AddChildNodes(TitledDiffNode rootNode, IAssignmentDescription assignmentDescription, IDiffGenericContentProviderBase provider)
	{
		TitledDiffNode titledDiffNode = new TitledDiffNode(Strings.CompareExpression_Text, null);
		rootNode.AddChild((IDiffGenericNode)(object)titledDiffNode);
		titledDiffNode.AddChild((IDiffGenericNode)(object)new EditableDiffNode(((IExpressionObservation)_changeObservation).Expression, ConfigurationEntry.ChangeExpression, assignmentDescription));
	}
}
