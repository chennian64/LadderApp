using _3S.CoDeSys.AlarmConfigurationEditors.Compare.AssignmentDescription;
using _3S.CoDeSys.AlarmConfigurationEditors.Compare.Nodes;
using _3S.CoDeSys.AlarmConfigurationEditors.Compare.TreeBuilder;
using _3S.CoDeSys.AlarmConfigurationObjects;
using _3S.CoDeSys.ProjectCompare;

namespace _3S.CoDeSys.AlarmConfigurationEditors.Compare.Implementations.ObservationTypes;

internal sealed class DigitalObservationTreeBuilder : ITreeBuilder
{
	private IDigitalObservation _digitalObservation;

	internal DigitalObservationTreeBuilder(IObservationType observationType)
	{
		//IL_0008: Unknown result type (might be due to invalid IL or missing references)
		//IL_0012: Expected O, but got Unknown
		_digitalObservation = (IDigitalObservation)observationType;
	}

	public void AddChildNodes(TitledDiffNode rootNode, IAssignmentDescription assignmentDescription, IDiffGenericContentProviderBase provider)
	{
		//IL_0046: Unknown result type (might be due to invalid IL or missing references)
		TitledDiffNode titledDiffNode = new TitledDiffNode(Strings.CompareExpression_Text, null);
		rootNode.AddChild((IDiffGenericNode)(object)titledDiffNode);
		titledDiffNode.AddChild((IDiffGenericNode)(object)new EditableDiffNode(((IExpressionObservation)_digitalObservation).Expression, ConfigurationEntry.DigitalExpression, assignmentDescription));
		titledDiffNode = new TitledDiffNode(Strings.CompareOperator_Text, null);
		rootNode.AddChild((IDiffGenericNode)(object)titledDiffNode);
		titledDiffNode.AddChild((IDiffGenericNode)(object)new OperatorEditableDiffNode(((ISingleComparisonObservation)_digitalObservation).Comparison, ConfigurationEntry.DigitalComparison, assignmentDescription));
		titledDiffNode = new TitledDiffNode(Strings.CompareExpressionToCompareWith_Text, null);
		rootNode.AddChild((IDiffGenericNode)(object)titledDiffNode);
		titledDiffNode.AddChild((IDiffGenericNode)(object)new EditableDiffNode(((ISingleComparisonObservation)_digitalObservation).ExpressionToCompare, ConfigurationEntry.DigitalExpressionToCompareWith, assignmentDescription));
	}
}
