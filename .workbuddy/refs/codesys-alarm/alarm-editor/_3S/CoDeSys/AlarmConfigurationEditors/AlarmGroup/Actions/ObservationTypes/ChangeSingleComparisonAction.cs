using _3S.CoDeSys.AlarmConfigurationEditors.AlarmGroup.TableModels;
using _3S.CoDeSys.AlarmConfigurationObjects;
using _3S.CoDeSys.Core.LanguageModel;
using _3S.CoDeSys.Core.Objects;

namespace _3S.CoDeSys.AlarmConfigurationEditors.AlarmGroup.Actions.ObservationTypes;

internal sealed class ChangeSingleComparisonAction : AbstractComparisonAction
{
	public override string Description => string.Format(Strings.ChangeSingleComparison_Description, _oldOperator, _newOperator);

	internal static IUndoableAction CreateAction(ISingleComparisonObservation singleComparisonObservation, AlarmTreeTableNode node, OperatorAdapter operatorAdapter, IAlarmGroupObjectModel alarmGroupObjectModel, IAlarmGroupObjectEditorModelListener alarmGroupObjectEditorModelListener)
	{
		//IL_0006: Unknown result type (might be due to invalid IL or missing references)
		//IL_000b: Unknown result type (might be due to invalid IL or missing references)
		//IL_000d: Unknown result type (might be due to invalid IL or missing references)
		//IL_0012: Unknown result type (might be due to invalid IL or missing references)
		//IL_0022: Unknown result type (might be due to invalid IL or missing references)
		//IL_0027: Unknown result type (might be due to invalid IL or missing references)
		IUndoableAction result = null;
		if (singleComparisonObservation != null)
		{
			Operator comparison = singleComparisonObservation.Comparison;
			if (operatorAdapter.Operator != comparison)
			{
				IAlarmGroupObject alarmGroupObjectToModify = alarmGroupObjectModel.AlarmGroupObjectToModify;
				if (alarmGroupObjectToModify == null)
				{
					alarmGroupObjectEditorModelListener.CompareOperatorChanged(((IObservationType)singleComparisonObservation).Type, OperatorAdapter.CreateInstance(comparison));
				}
				else
				{
					result = (IUndoableAction)(object)new ChangeSingleComparisonAction(node, operatorAdapter, alarmGroupObjectModel, alarmGroupObjectEditorModelListener);
				}
			}
		}
		return result;
	}

	private ChangeSingleComparisonAction(AlarmTreeTableNode node, object value, IAlarmGroupObjectModel alarmGroupObjectModel, IAlarmGroupObjectEditorModelListener alarmGroupObjectEditorModelListener)
		: base(node, value, alarmGroupObjectModel, alarmGroupObjectEditorModelListener)
	{
		//IL_000c: Unknown result type (might be due to invalid IL or missing references)
		//IL_0011: Unknown result type (might be due to invalid IL or missing references)
		//IL_0012: Unknown result type (might be due to invalid IL or missing references)
		//IL_0024: Expected I4, but got Unknown
		ObservationType observationType = _observationType;
		switch ((int)observationType)
		{
		case 0:
			base.EditorPosition = (EditorPosition)103;
			break;
		case 1:
			base.EditorPosition = (EditorPosition)106;
			break;
		case 2:
			base.EditorPosition = (EditorPosition)110;
			break;
		}
	}

	protected override bool DetermineOldAndNewValue(IObservationType observationType, object value)
	{
		//IL_001f: Unknown result type (might be due to invalid IL or missing references)
		bool result = false;
		_newOperator = value as OperatorAdapter;
		ISingleComparisonObservation val = (ISingleComparisonObservation)(object)((observationType is ISingleComparisonObservation) ? observationType : null);
		if (value != null && val != null)
		{
			result = true;
			_oldOperator = OperatorAdapter.CreateInstance(val.Comparison);
		}
		return result;
	}

	protected override void SetValue(IAlarm alarm, object value)
	{
		//IL_0006: Unknown result type (might be due to invalid IL or missing references)
		//IL_0011: Unknown result type (might be due to invalid IL or missing references)
		((ISingleComparisonObservation)alarm.ObservationType).Comparison = ((OperatorAdapter)value).Operator;
	}

	protected override void NotifyPresentationLayer(IAlarmGroupObjectEditorModelListener alarmGroupObjectEditorModelListener, object value)
	{
		//IL_0002: Unknown result type (might be due to invalid IL or missing references)
		alarmGroupObjectEditorModelListener.CompareOperatorChanged(_observationType, (OperatorAdapter)value);
	}
}
