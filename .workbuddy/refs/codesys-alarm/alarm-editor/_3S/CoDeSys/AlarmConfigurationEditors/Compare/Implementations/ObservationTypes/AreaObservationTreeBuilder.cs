using _3S.CoDeSys.AlarmConfigurationEditors.Compare.AssignmentDescription;
using _3S.CoDeSys.AlarmConfigurationEditors.Compare.Nodes;
using _3S.CoDeSys.AlarmConfigurationEditors.Compare.TreeBuilder;
using _3S.CoDeSys.AlarmConfigurationObjects;
using _3S.CoDeSys.ProjectCompare;

namespace _3S.CoDeSys.AlarmConfigurationEditors.Compare.Implementations.ObservationTypes;

internal sealed class AreaObservationTreeBuilder : ITreeBuilder
{
	private IAreaObservation _areaObservation;

	internal AreaObservationTreeBuilder(IObservationType observationType)
	{
		//IL_0008: Unknown result type (might be due to invalid IL or missing references)
		//IL_0012: Expected O, but got Unknown
		_areaObservation = (IAreaObservation)observationType;
	}

	public void AddChildNodes(TitledDiffNode rootNode, IAssignmentDescription assignmentDescription, IDiffGenericContentProviderBase provider)
	{
		//IL_0046: Unknown result type (might be due to invalid IL or missing references)
		//IL_00a3: Unknown result type (might be due to invalid IL or missing references)
		TitledDiffNode titledDiffNode = new TitledDiffNode(Strings.CompareLowerBound_Text, null);
		rootNode.AddChild((IDiffGenericNode)(object)titledDiffNode);
		titledDiffNode.AddChild((IDiffGenericNode)(object)new EditableDiffNode(_areaObservation.LowerBound, ConfigurationEntry.AreaLowerBoundExpression, assignmentDescription));
		titledDiffNode = new TitledDiffNode(Strings.CompareOperatorLowerBound_Text, null);
		rootNode.AddChild((IDiffGenericNode)(object)titledDiffNode);
		titledDiffNode.AddChild((IDiffGenericNode)(object)new OperatorEditableDiffNode(_areaObservation.ComparisonLowerBound, ConfigurationEntry.AreaLowerBoundOperator, assignmentDescription));
		titledDiffNode = new TitledDiffNode(Strings.CompareExpression_Text, null);
		rootNode.AddChild((IDiffGenericNode)(object)titledDiffNode);
		titledDiffNode.AddChild((IDiffGenericNode)(object)new EditableDiffNode(((IExpressionObservation)_areaObservation).Expression, ConfigurationEntry.AreaExpression, assignmentDescription));
		titledDiffNode = new TitledDiffNode(Strings.CompareOperatorUpperBound_Text, null);
		rootNode.AddChild((IDiffGenericNode)(object)titledDiffNode);
		titledDiffNode.AddChild((IDiffGenericNode)(object)new OperatorEditableDiffNode(_areaObservation.ComparisonUpperBound, ConfigurationEntry.AreaUpperBoundOperator, assignmentDescription));
		titledDiffNode = new TitledDiffNode(Strings.CompareUpperBound_Text, null);
		rootNode.AddChild((IDiffGenericNode)(object)titledDiffNode);
		titledDiffNode.AddChild((IDiffGenericNode)(object)new EditableDiffNode(_areaObservation.UpperBound, ConfigurationEntry.AreaUpperBoundExpression, assignmentDescription));
		titledDiffNode = new TitledDiffNode(Strings.CompareHysteresis_Text, null);
		rootNode.AddChild((IDiffGenericNode)(object)titledDiffNode);
		titledDiffNode.AddChild((IDiffGenericNode)(object)new EditableDiffNode(((IHysteresisSupportingObservation)_areaObservation).Hysteresis, ConfigurationEntry.AreaHysteresis, assignmentDescription));
	}
}
