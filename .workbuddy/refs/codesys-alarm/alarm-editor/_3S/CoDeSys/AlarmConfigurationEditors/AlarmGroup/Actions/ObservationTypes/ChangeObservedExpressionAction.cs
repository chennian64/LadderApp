using _3S.CoDeSys.AlarmConfigurationEditors.AlarmGroup.TableModels;
using _3S.CoDeSys.AlarmConfigurationObjects;
using _3S.CoDeSys.Core.Objects;

namespace _3S.CoDeSys.AlarmConfigurationEditors.AlarmGroup.Actions.ObservationTypes;

internal sealed class ChangeObservedExpressionAction : AbstractExpressionAction
{
	public override string Description => string.Format(Strings.ChangeObservedExpression_Description, _stOldExpression, _stNewExpression);

	internal static IUndoableAction CreateAction(IExpressionObservation expressionObservation, AlarmTreeTableNode node, string stExpression, IAlarmGroupObjectModel alarmGroupObjectModel, IAlarmGroupObjectEditorModelListener alarmGroupObjectEditorModelListener)
	{
		//IL_0022: Unknown result type (might be due to invalid IL or missing references)
		IUndoableAction result = null;
		if (expressionObservation != null)
		{
			string expression = expressionObservation.Expression;
			if (!stExpression.Equals(expression))
			{
				IAlarmGroupObject alarmGroupObjectToModify = alarmGroupObjectModel.AlarmGroupObjectToModify;
				if (alarmGroupObjectToModify == null)
				{
					alarmGroupObjectEditorModelListener.ObservedExpressionChanged(((IObservationType)expressionObservation).Type, expression);
				}
				else
				{
					result = (IUndoableAction)(object)new ChangeObservedExpressionAction(node, stExpression, alarmGroupObjectModel, alarmGroupObjectEditorModelListener);
				}
			}
		}
		return result;
	}

	private ChangeObservedExpressionAction(AlarmTreeTableNode node, object value, IAlarmGroupObjectModel alarmGroupObjectModel, IAlarmGroupObjectEditorModelListener alarmGroupObjectEditorModelListener)
		: base(node, value, alarmGroupObjectModel, alarmGroupObjectEditorModelListener)
	{
		//IL_000c: Unknown result type (might be due to invalid IL or missing references)
		//IL_0011: Unknown result type (might be due to invalid IL or missing references)
		//IL_0012: Unknown result type (might be due to invalid IL or missing references)
		//IL_0030: Expected I4, but got Unknown
		ObservationType observationType = _observationType;
		switch ((int)observationType)
		{
		case 0:
			base.EditorPosition = (EditorPosition)102;
			break;
		case 1:
			base.EditorPosition = (EditorPosition)105;
			break;
		case 2:
			base.EditorPosition = (EditorPosition)109;
			break;
		case 3:
			base.EditorPosition = (EditorPosition)113;
			break;
		case 4:
			base.EditorPosition = (EditorPosition)119;
			break;
		case 5:
			base.EditorPosition = (EditorPosition)125;
			break;
		}
	}

	protected override bool DetermineOldAndNewValue(IObservationType observationType, object value)
	{
		bool result = false;
		_stNewExpression = value as string;
		IExpressionObservation val = (IExpressionObservation)(object)((observationType is IExpressionObservation) ? observationType : null);
		if (value != null && val != null)
		{
			result = true;
			_stOldExpression = val.Expression;
		}
		return result;
	}

	protected override void SetValue(IAlarm alarm, object value)
	{
		//IL_0006: Unknown result type (might be due to invalid IL or missing references)
		((IExpressionObservation)alarm.ObservationType).Expression = (string)value;
	}

	protected override void NotifyPresentationLayer(IAlarmGroupObjectEditorModelListener alarmGroupObjectEditorModelListener, object value)
	{
		//IL_0002: Unknown result type (might be due to invalid IL or missing references)
		alarmGroupObjectEditorModelListener.ObservedExpressionChanged(_observationType, (string)value);
	}
}
