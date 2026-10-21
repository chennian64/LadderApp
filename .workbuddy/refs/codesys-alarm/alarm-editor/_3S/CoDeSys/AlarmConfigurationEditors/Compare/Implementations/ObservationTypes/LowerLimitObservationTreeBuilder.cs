using _3S.CoDeSys.AlarmConfigurationEditors.Compare.AssignmentDescription;
using _3S.CoDeSys.AlarmConfigurationEditors.Compare.Nodes;
using _3S.CoDeSys.AlarmConfigurationEditors.Compare.TreeBuilder;
using _3S.CoDeSys.AlarmConfigurationObjects;
using _3S.CoDeSys.ProjectCompare;

namespace _3S.CoDeSys.AlarmConfigurationEditors.Compare.Implementations.ObservationTypes;

internal sealed class LowerLimitObservationTreeBuilder : ITreeBuilder
{
	private ILowerLimitObservation _lowerLimitObservation;

	internal LowerLimitObservationTreeBuilder(IObservationType observationType)
	{
		//IL_0008: Unknown result type (might be due to invalid IL or missing references)
		//IL_0012: Expected O, but got Unknown
		_lowerLimitObservation = (ILowerLimitObservation)observationType;
	}

	public void AddChildNodes(TitledDiffNode rootNode, IAssignmentDescription assignmentDescription, IDiffGenericContentProviderBase provider)
	{
		//IL_0046: Unknown result type (might be due to invalid IL or missing references)
		TitledDiffNode titledDiffNode = new TitledDiffNode(Strings.CompareExpression_Text, null);
		rootNode.AddChild((IDiffGenericNode)(object)titledDiffNode);
		titledDiffNode.AddChild((IDiffGenericNode)(object)new EditableDiffNode(((IExpressionObservation)_lowerLimitObservation).Expression, ConfigurationEntry.LowerLimitExpression, assignmentDescription));
		titledDiffNode = new TitledDiffNode(Strings.CompareOperator_Text, null);
		rootNode.AddChild((IDiffGenericNode)(object)titledDiffNode);
		titledDiffNode.AddChild((IDiffGenericNode)(object)new OperatorEditableDiffNode(((ISingleComparisonObservation)_lowerLimitObservation).Comparison, ConfigurationEntry.LowerLimitComparison, assignmentDescription));
		titledDiffNode = new TitledDiffNode(Strings.CompareExpressionToCompareWith_Text, null);
		rootNode.AddChild((IDiffGenericNode)(object)titledDiffNode);
		titledDiffNode.AddChild((IDiffGenericNode)(object)new EditableDiffNode(((ISingleComparisonObservation)_lowerLimitObservation).ExpressionToCompare, ConfigurationEntry.LowerLimitExpressionToCompareWith, assignmentDescription));
		titledDiffNode = new TitledDiffNode(Strings.CompareHysteresis_Text, null);
		rootNode.AddChild((IDiffGenericNode)(object)titledDiffNode);
		titledDiffNode.AddChild((IDiffGenericNode)(object)new EditableDiffNode(((IHysteresisSupportingObservation)_lowerLimitObservation).Hysteresis, ConfigurationEntry.LowerLimitHysteresis, assignmentDescription));
	}
}
