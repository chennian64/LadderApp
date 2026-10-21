using System.Collections;
using System.Collections.Generic;
using _3S.CoDeSys.AlarmConfigurationEditors.Compare.AssignmentDescription;
using _3S.CoDeSys.AlarmConfigurationObjects;
using _3S.CoDeSys.Core.Objects;
using _3S.CoDeSys.ProjectCompare;

namespace _3S.CoDeSys.AlarmConfigurationEditors.Compare.Nodes;

internal sealed class AlarmNotifiableTypeDiffNode : TitledDiffNode, IDiffGenericNodeWithReplacableChildren, IAcceptSingleChecker
{
	private IAlarmNotifiable _alarmNotifiable;

	private INotificationActionAssignmentDescription _notificationActionAssignmentDescription;

	internal AlarmNotifiableTypeDiffNode(IAlarmNotifiable alarmNotifiable, INotificationActionAssignmentDescription notificationActionAssignmentDescription)
		: base(Strings.CompareAlarmClassDetails_Text, null)
	{
		_alarmNotifiable = alarmNotifiable;
		_notificationActionAssignmentDescription = notificationActionAssignmentDescription;
	}

	public void AssignChildReplacements(IObject modifiableObject, IEnumerable<IDiffGenericChildReplacement> replacements)
	{
		//IL_0012: Unknown result type (might be due to invalid IL or missing references)
		//IL_002e: Unknown result type (might be due to invalid IL or missing references)
		IEnumerator<IDiffGenericChildReplacement> enumerator = replacements.GetEnumerator();
		enumerator.MoveNext();
		if (((IDiffGenericChildReplacement)((IEnumerator)enumerator).Current).Replacement is AlarmNotifiableTypeDiffNode alarmNotifiableTypeDiffNode && modifiableObject is IAlarmClassObject)
		{
			((IAlarmClassObject)modifiableObject).NotificationActions[_notificationActionAssignmentDescription.Index].Executable = alarmNotifiableTypeDiffNode._alarmNotifiable;
		}
	}

	public bool CanAcceptSingle(IDiffGenericViewer viewer, IDiffGenericNode nodeLeft, IDiffGenericNode nodeRight)
	{
		AlarmNotifiableTypeDiffNode alarmNotifiableTypeDiffNode = NodeUtilities.GetAcceptSingleCheckerParent(nodeLeft, viewer, bLeftNode: true) as AlarmNotifiableTypeDiffNode;
		AlarmNotifiableTypeDiffNode alarmNotifiableTypeDiffNode2 = NodeUtilities.GetAcceptSingleCheckerParent(nodeRight, viewer, bLeftNode: false) as AlarmNotifiableTypeDiffNode;
		if (alarmNotifiableTypeDiffNode != null && alarmNotifiableTypeDiffNode2 != null)
		{
			IAlarmNotifiable alarmNotifiable = alarmNotifiableTypeDiffNode._alarmNotifiable;
			IVariableNotifiable val = (IVariableNotifiable)(object)((alarmNotifiable is IVariableNotifiable) ? alarmNotifiable : null);
			IAlarmNotifiable alarmNotifiable2 = alarmNotifiableTypeDiffNode2._alarmNotifiable;
			IVariableNotifiable val2 = (IVariableNotifiable)(object)((alarmNotifiable2 is IVariableNotifiable) ? alarmNotifiable2 : null);
			if (val != null && val2 != null)
			{
				return true;
			}
			IAlarmNotifiable alarmNotifiable3 = alarmNotifiableTypeDiffNode._alarmNotifiable;
			IExecuteNotifiable val3 = (IExecuteNotifiable)(object)((alarmNotifiable3 is IExecuteNotifiable) ? alarmNotifiable3 : null);
			IAlarmNotifiable alarmNotifiable4 = alarmNotifiableTypeDiffNode2._alarmNotifiable;
			IExecuteNotifiable val4 = (IExecuteNotifiable)(object)((alarmNotifiable4 is IExecuteNotifiable) ? alarmNotifiable4 : null);
			if (val3 != null && val4 != null)
			{
				return true;
			}
			IAlarmNotifiable alarmNotifiable5 = alarmNotifiableTypeDiffNode._alarmNotifiable;
			ICallNotifiable val5 = (ICallNotifiable)(object)((alarmNotifiable5 is ICallNotifiable) ? alarmNotifiable5 : null);
			IAlarmNotifiable alarmNotifiable6 = alarmNotifiableTypeDiffNode2._alarmNotifiable;
			ICallNotifiable val6 = (ICallNotifiable)(object)((alarmNotifiable6 is ICallNotifiable) ? alarmNotifiable6 : null);
			if (val5 != null)
			{
				return val6 != null;
			}
			return false;
		}
		return false;
	}
}
