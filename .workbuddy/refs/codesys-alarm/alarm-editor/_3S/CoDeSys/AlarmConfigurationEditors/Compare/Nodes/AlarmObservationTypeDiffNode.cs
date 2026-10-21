using System.Collections;
using System.Collections.Generic;
using _3S.CoDeSys.AlarmConfigurationEditors.Compare.AssignmentDescription;
using _3S.CoDeSys.AlarmConfigurationObjects;
using _3S.CoDeSys.Core.Objects;
using _3S.CoDeSys.ProjectCompare;

namespace _3S.CoDeSys.AlarmConfigurationEditors.Compare.Nodes;

internal sealed class AlarmObservationTypeDiffNode : TitledDiffNode, IDiffGenericNodeWithReplacableChildren, IAcceptSingleChecker
{
	private IObservationType _observationType;

	private IAlarmAssignmentDescription _alarmAssignmentDescription;

	internal AlarmObservationTypeDiffNode(IObservationType observationType, IAlarmAssignmentDescription alarmAssignmentDescription)
		: base(Strings.CompareAlarmObservationType_Text, null)
	{
		_observationType = observationType;
		_alarmAssignmentDescription = alarmAssignmentDescription;
	}

	public void AssignChildReplacements(IObject modifiableObject, IEnumerable<IDiffGenericChildReplacement> replacements)
	{
		//IL_0012: Unknown result type (might be due to invalid IL or missing references)
		//IL_002e: Unknown result type (might be due to invalid IL or missing references)
		IEnumerator<IDiffGenericChildReplacement> enumerator = replacements.GetEnumerator();
		enumerator.MoveNext();
		if (((IDiffGenericChildReplacement)((IEnumerator)enumerator).Current).Replacement is AlarmObservationTypeDiffNode alarmObservationTypeDiffNode && modifiableObject is IAlarmGroupObject)
		{
			((IAlarmGroupObject)modifiableObject).Alarms[_alarmAssignmentDescription.Index].ObservationType = alarmObservationTypeDiffNode._observationType;
		}
	}

	public bool CanAcceptSingle(IDiffGenericViewer viewer, IDiffGenericNode nodeLeft, IDiffGenericNode nodeRight)
	{
		//IL_0028: Unknown result type (might be due to invalid IL or missing references)
		//IL_002d: Unknown result type (might be due to invalid IL or missing references)
		//IL_0036: Unknown result type (might be due to invalid IL or missing references)
		AlarmObservationTypeDiffNode alarmObservationTypeDiffNode = NodeUtilities.GetAcceptSingleCheckerParent(nodeLeft, viewer, bLeftNode: true) as AlarmObservationTypeDiffNode;
		AlarmObservationTypeDiffNode alarmObservationTypeDiffNode2 = NodeUtilities.GetAcceptSingleCheckerParent(nodeRight, viewer, bLeftNode: false) as AlarmObservationTypeDiffNode;
		if (alarmObservationTypeDiffNode != null && alarmObservationTypeDiffNode2 != null)
		{
			ObservationType type = alarmObservationTypeDiffNode._observationType.Type;
			return ((object)(ObservationType)(ref type)).Equals((object)alarmObservationTypeDiffNode2._observationType.Type);
		}
		return false;
	}
}
