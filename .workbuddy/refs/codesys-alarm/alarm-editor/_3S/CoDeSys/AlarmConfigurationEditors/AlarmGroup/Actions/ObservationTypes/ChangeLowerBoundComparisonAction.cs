using _3S.CoDeSys.AlarmConfigurationEditors.AlarmGroup.TableModels;
using _3S.CoDeSys.AlarmConfigurationObjects;
using _3S.CoDeSys.Core.LanguageModel;
using _3S.CoDeSys.Core.Objects;

namespace _3S.CoDeSys.AlarmConfigurationEditors.AlarmGroup.Actions.ObservationTypes;

internal sealed class ChangeLowerBoundComparisonAction : AbstractComparisonAction
{
	public override string Description => string.Format(Strings.ChangeLowerBoundComparison_Description, _oldOperator, _newOperator);

	internal static IUndoableAction CreateAction(IAreaObservation areaObservation, AlarmTreeTableNode node, OperatorAdapter operatorAdapter, IAlarmGroupObjectModel alarmGroupObjectModel, IAlarmGroupObjectEditorModelListener alarmGroupObjectEditorModelListener)
	{
		//IL_0006: Unknown result type (might be due to invalid IL or missing references)
		//IL_000b: Unknown result type (might be due to invalid IL or missing references)
		//IL_000d: Unknown result type (might be due to invalid IL or missing references)
		//IL_0012: Unknown result type (might be due to invalid IL or missing references)
		//IL_0022: Unknown result type (might be due to invalid IL or missing references)
		//IL_0027: Unknown result type (might be due to invalid IL or missing references)
		IUndoableAction result = null;
		if (areaObservation != null)
		{
			Operator comparisonLowerBound = areaObservation.ComparisonLowerBound;
			if (operatorAdapter.Operator != comparisonLowerBound)
			{
				IAlarmGroupObject alarmGroupObjectToModify = alarmGroupObjectModel.AlarmGroupObjectToModify;
				if (alarmGroupObjectToModify == null)
				{
					alarmGroupObjectEditorModelListener.LowerBoundOperatorChanged(((IObservationType)areaObservation).Type, OperatorAdapter.CreateInstance(comparisonLowerBound));
				}
				else
				{
					result = (IUndoableAction)(object)new ChangeLowerBoundComparisonAction(node, operatorAdapter, alarmGroupObjectModel, alarmGroupObjectEditorModelListener);
				}
			}
		}
		return result;
	}

	private ChangeLowerBoundComparisonAction(AlarmTreeTableNode node, object value, IAlarmGroupObjectModel alarmGroupObjectModel, IAlarmGroupObjectEditorModelListener alarmGroupObjectEditorModelListener)
		: base(node, value, alarmGroupObjectModel, alarmGroupObjectEditorModelListener)
	{
		//IL_000c: Unknown result type (might be due to invalid IL or missing references)
		//IL_0011: Unknown result type (might be due to invalid IL or missing references)
		//IL_0012: Unknown result type (might be due to invalid IL or missing references)
		//IL_0014: Invalid comparison between Unknown and I4
		//IL_0016: Unknown result type (might be due to invalid IL or missing references)
		//IL_0018: Invalid comparison between Unknown and I4
		ObservationType observationType = _observationType;
		if ((int)observationType != 3)
		{
			if ((int)observationType == 4)
			{
				base.EditorPosition = (EditorPosition)120;
			}
		}
		else
		{
			base.EditorPosition = (EditorPosition)114;
		}
	}

	protected override bool DetermineOldAndNewValue(IObservationType observationType, object value)
	{
		//IL_001f: Unknown result type (might be due to invalid IL or missing references)
		bool result = false;
		_newOperator = value as OperatorAdapter;
		IAreaObservation val = (IAreaObservation)(object)((observationType is IAreaObservation) ? observationType : null);
		if (value != null && val != null)
		{
			result = true;
			_oldOperator = OperatorAdapter.CreateInstance(val.ComparisonLowerBound);
		}
		return result;
	}

	protected override void SetValue(IAlarm alarm, object value)
	{
		//IL_0006: Unknown result type (might be due to invalid IL or missing references)
		//IL_0011: Unknown result type (might be due to invalid IL or missing references)
		((IAreaObservation)alarm.ObservationType).ComparisonLowerBound = ((OperatorAdapter)value).Operator;
	}

	protected override void NotifyPresentationLayer(IAlarmGroupObjectEditorModelListener alarmGroupObjectEditorModelListener, object value)
	{
		//IL_0002: Unknown result type (might be due to invalid IL or missing references)
		alarmGroupObjectEditorModelListener.LowerBoundOperatorChanged(_observationType, (OperatorAdapter)value);
	}
}
