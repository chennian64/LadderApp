using _3S.CoDeSys.AlarmConfigurationEditors.AlarmGroup.TableModels;
using _3S.CoDeSys.AlarmConfigurationObjects;
using _3S.CoDeSys.Core.Objects;

namespace _3S.CoDeSys.AlarmConfigurationEditors.AlarmGroup.Actions.ObservationTypes;

internal sealed class ChangeExpressionToCompareAction : AbstractExpressionAction
{
	public override string Description => string.Format(Strings.ChangeCompareExpression_Description, _stOldExpression, _stNewExpression);

	internal static IUndoableAction CreateAction(ISingleComparisonObservation singleComparisonObservation, AlarmTreeTableNode node, string stExpression, IAlarmGroupObjectModel alarmGroupObjectModel, IAlarmGroupObjectEditorModelListener alarmGroupObjectEditorModelListener)
	{
		//IL_0022: Unknown result type (might be due to invalid IL or missing references)
		IUndoableAction result = null;
		if (singleComparisonObservation != null)
		{
			string expressionToCompare = singleComparisonObservation.ExpressionToCompare;
			if (!stExpression.Equals(expressionToCompare))
			{
				IAlarmGroupObject alarmGroupObjectToModify = alarmGroupObjectModel.AlarmGroupObjectToModify;
				if (alarmGroupObjectToModify == null)
				{
					alarmGroupObjectEditorModelListener.CompareExpressionChanged(((IObservationType)singleComparisonObservation).Type, expressionToCompare);
				}
				else
				{
					result = (IUndoableAction)(object)new ChangeExpressionToCompareAction(node, stExpression, alarmGroupObjectModel, alarmGroupObjectEditorModelListener);
				}
			}
		}
		return result;
	}

	private ChangeExpressionToCompareAction(AlarmTreeTableNode node, object value, IAlarmGroupObjectModel alarmGroupObjectModel, IAlarmGroupObjectEditorModelListener alarmGroupObjectEditorModelListener)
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
			base.EditorPosition = (EditorPosition)104;
			break;
		case 1:
			base.EditorPosition = (EditorPosition)107;
			break;
		case 2:
			base.EditorPosition = (EditorPosition)111;
			break;
		}
	}

	protected override bool DetermineOldAndNewValue(IObservationType observationType, object value)
	{
		bool result = false;
		_stNewExpression = value as string;
		ISingleComparisonObservation val = (ISingleComparisonObservation)(object)((observationType is ISingleComparisonObservation) ? observationType : null);
		if (value != null && val != null)
		{
			result = true;
			_stOldExpression = val.ExpressionToCompare;
		}
		return result;
	}

	protected override void SetValue(IAlarm alarm, object value)
	{
		//IL_0006: Unknown result type (might be due to invalid IL or missing references)
		((ISingleComparisonObservation)alarm.ObservationType).ExpressionToCompare = (string)value;
	}

	protected override void NotifyPresentationLayer(IAlarmGroupObjectEditorModelListener alarmGroupObjectEditorModelListener, object value)
	{
		//IL_0002: Unknown result type (might be due to invalid IL or missing references)
		alarmGroupObjectEditorModelListener.CompareExpressionChanged(_observationType, (string)value);
	}
}
