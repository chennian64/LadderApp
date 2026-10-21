using System.Collections.Generic;
using _3S.CoDeSys.AlarmConfigurationEditors.AlarmGroup.TableModels;
using _3S.CoDeSys.AlarmConfigurationObjects;
using _3S.CoDeSys.Core.Objects;

namespace _3S.CoDeSys.AlarmConfigurationEditors.AlarmGroup.Actions.Alarm;

internal sealed class ChangeAlarmObservationTypeTreeTableNodeAction : AbstractAlarmTreeTableNodeAction, IUndoableAction
{
	private static Dictionary<ObservationType, SubObject> s_MapObservationTypeToSubObject;

	private IObservationType _newObservationType;

	private IObservationType _oldObservationType;

	public string Description
	{
		get
		{
			string arg = "(none)";
			string arg2 = "(none)";
			if (_oldObservationType != null)
			{
				arg = ((IConfigurable)_oldObservationType).Name;
			}
			if (_newObservationType != null)
			{
				arg2 = ((IConfigurable)_newObservationType).Name;
			}
			return string.Format(Strings.ChangeAlarmObservationTypeTreeTableNodeAction_Description, arg, arg2);
		}
	}

	static ChangeAlarmObservationTypeTreeTableNodeAction()
	{
		s_MapObservationTypeToSubObject = new Dictionary<ObservationType, SubObject>();
		s_MapObservationTypeToSubObject.Add((ObservationType)0, SubObject.ObservationTypeDigital);
		s_MapObservationTypeToSubObject.Add((ObservationType)1, SubObject.ObservationTypeUpperLimit);
		s_MapObservationTypeToSubObject.Add((ObservationType)2, SubObject.ObservationTypeLowerLimit);
		s_MapObservationTypeToSubObject.Add((ObservationType)3, SubObject.ObservationTypeOutOfArea);
		s_MapObservationTypeToSubObject.Add((ObservationType)4, SubObject.ObservationTypeForbiddenArea);
		s_MapObservationTypeToSubObject.Add((ObservationType)5, SubObject.ObservationTypeChange);
		s_MapObservationTypeToSubObject.Add((ObservationType)6, SubObject.SubObjectUndefined);
	}

	internal static IUndoableAction CreateAction(AlarmTreeTableNode node, int iCol, object value, IAlarmGroupObjectModel alarmGroupObjectModel, IAlarmGroupObjectEditorModelListener alarmGroupObjectEditorModelListener)
	{
		//IL_0019: Unknown result type (might be due to invalid IL or missing references)
		//IL_001f: Unknown result type (might be due to invalid IL or missing references)
		IUndoableAction result = null;
		IObservationType observationType = node.Alarm.ObservationType;
		IObservationType val = (IObservationType)((value is IObservationType) ? value : null);
		if (val != null && observationType.Type != val.Type && alarmGroupObjectModel.AlarmGroupObjectToModify != null)
		{
			result = (IUndoableAction)(object)new ChangeAlarmObservationTypeTreeTableNodeAction(node, iCol, observationType, val, alarmGroupObjectModel, alarmGroupObjectEditorModelListener);
		}
		return result;
	}

	private ChangeAlarmObservationTypeTreeTableNodeAction(AlarmTreeTableNode node, int iCol, IObservationType oldObservationType, IObservationType newObservationType, IAlarmGroupObjectModel alarmGroupObjectModel, IAlarmGroupObjectEditorModelListener alarmGroupObjectEditorModelListener)
		: base(node, iCol, alarmGroupObjectModel, alarmGroupObjectEditorModelListener)
	{
		_newObservationType = newObservationType;
		_oldObservationType = oldObservationType;
	}

	public object Undo()
	{
		//IL_0007: Unknown result type (might be due to invalid IL or missing references)
		return SetObservationType(_oldObservationType);
	}

	public object Redo()
	{
		//IL_0007: Unknown result type (might be due to invalid IL or missing references)
		return SetObservationType(_newObservationType);
	}

	private EditorPosition SetObservationType(IObservationType observationType)
	{
		//IL_005a: Unknown result type (might be due to invalid IL or missing references)
		_node.Alarm.ObservationType = observationType;
		_alarmGroupObjectModel.AlarmGroupObjectToModify.GetAlarm(_node.Alarm.ID).ObservationType = observationType;
		_alarmGroupObjectModel.AlarmTreeTableModel.RaiseChanged(_node);
		HandleObservationTypeChanged(observationType, _alarmGroupObjectEditorModelListener);
		return base.EditorPosition;
	}

	internal static void HandleObservationTypeChanged(IObservationType observationType, IAlarmGroupObjectEditorModelListener alarmGroupObjectEditorModelListener)
	{
		//IL_0008: Unknown result type (might be due to invalid IL or missing references)
		//IL_0029: Unknown result type (might be due to invalid IL or missing references)
		//IL_0057: Unknown result type (might be due to invalid IL or missing references)
		//IL_005d: Unknown result type (might be due to invalid IL or missing references)
		//IL_006e: Unknown result type (might be due to invalid IL or missing references)
		//IL_008a: Unknown result type (might be due to invalid IL or missing references)
		//IL_00c8: Unknown result type (might be due to invalid IL or missing references)
		//IL_00cf: Unknown result type (might be due to invalid IL or missing references)
		//IL_00e0: Unknown result type (might be due to invalid IL or missing references)
		//IL_00f3: Unknown result type (might be due to invalid IL or missing references)
		//IL_00fa: Unknown result type (might be due to invalid IL or missing references)
		//IL_010b: Unknown result type (might be due to invalid IL or missing references)
		SubObject value = SubObject.SubObjectUndefined;
		s_MapObservationTypeToSubObject.TryGetValue(observationType.Type, out value);
		alarmGroupObjectEditorModelListener.ActivateDetailView(value, observationType);
		IExpressionObservation val = (IExpressionObservation)(object)((observationType is IExpressionObservation) ? observationType : null);
		if (val != null)
		{
			alarmGroupObjectEditorModelListener.ObservedExpressionChanged(observationType.Type, val.Expression);
			alarmGroupObjectEditorModelListener.SetSupportedOperators(val, OperatorAdapter.CreateInstances(val.SupportedOperators));
		}
		ISingleComparisonObservation val2 = (ISingleComparisonObservation)(object)((observationType is ISingleComparisonObservation) ? observationType : null);
		if (val2 != null)
		{
			alarmGroupObjectEditorModelListener.CompareOperatorChanged(observationType.Type, OperatorAdapter.CreateInstance(val2.Comparison));
			alarmGroupObjectEditorModelListener.CompareExpressionChanged(observationType.Type, val2.ExpressionToCompare);
		}
		IHysteresisSupportingObservation val3 = (IHysteresisSupportingObservation)(object)((observationType is IHysteresisSupportingObservation) ? observationType : null);
		if (val3 != null)
		{
			alarmGroupObjectEditorModelListener.HysteresisExpressionChanged(observationType.Type, val3.Hysteresis);
		}
		IAreaObservation val4 = (IAreaObservation)(object)((observationType is IAreaObservation) ? observationType : null);
		if (val4 != null)
		{
			alarmGroupObjectEditorModelListener.SetSupportedOperators(val4, OperatorAdapter.CreateInstances(((IExpressionObservation)val4).SupportedOperators), OperatorAdapter.CreateInstances(((IExpressionObservation)val4).SupportedOperators));
			alarmGroupObjectEditorModelListener.LowerBoundOperatorChanged(observationType.Type, OperatorAdapter.CreateInstance(val4.ComparisonLowerBound));
			alarmGroupObjectEditorModelListener.LowerBoundExpressionChanged(observationType.Type, val4.LowerBound);
			alarmGroupObjectEditorModelListener.UpperBoundOperatorChanged(observationType.Type, OperatorAdapter.CreateInstance(val4.ComparisonUpperBound));
			alarmGroupObjectEditorModelListener.UpperBoundExpressionChanged(observationType.Type, val4.UpperBound);
		}
	}
}
