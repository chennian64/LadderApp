using _3S.CoDeSys.AlarmConfigurationEditors.AlarmGroup.TableModels;
using _3S.CoDeSys.AlarmConfigurationObjects;
using _3S.CoDeSys.Core.Objects;

namespace _3S.CoDeSys.AlarmConfigurationEditors.AlarmGroup.Actions.ObservationTypes;

internal sealed class ChangeUpperBoundExpressionAction : AbstractExpressionAction
{
	public override string Description => string.Format(Strings.ChangeUpperBoundExpression_Description, _stOldExpression, _stNewExpression);

	internal static IUndoableAction CreateAction(IAreaObservation areaObservation, AlarmTreeTableNode node, string stExpression, IAlarmGroupObjectModel alarmGroupObjectModel, IAlarmGroupObjectEditorModelListener alarmGroupObjectEditorModelListener)
	{
		//IL_0022: Unknown result type (might be due to invalid IL or missing references)
		IUndoableAction result = null;
		if (areaObservation != null)
		{
			string upperBound = areaObservation.UpperBound;
			if (!stExpression.Equals(upperBound))
			{
				IAlarmGroupObject alarmGroupObjectToModify = alarmGroupObjectModel.AlarmGroupObjectToModify;
				if (alarmGroupObjectToModify == null)
				{
					alarmGroupObjectEditorModelListener.UpperBoundExpressionChanged(((IObservationType)areaObservation).Type, upperBound);
				}
				else
				{
					result = (IUndoableAction)(object)new ChangeUpperBoundExpressionAction(node, stExpression, alarmGroupObjectModel, alarmGroupObjectEditorModelListener);
				}
			}
		}
		return result;
	}

	private ChangeUpperBoundExpressionAction(AlarmTreeTableNode node, object value, IAlarmGroupObjectModel alarmGroupObjectModel, IAlarmGroupObjectEditorModelListener alarmGroupObjectEditorModelListener)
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
				base.EditorPosition = (EditorPosition)123;
			}
		}
		else
		{
			base.EditorPosition = (EditorPosition)117;
		}
	}

	protected override bool DetermineOldAndNewValue(IObservationType observationType, object value)
	{
		bool result = false;
		_stNewExpression = value as string;
		IAreaObservation val = (IAreaObservation)(object)((observationType is IAreaObservation) ? observationType : null);
		if (value != null && val != null)
		{
			result = true;
			_stOldExpression = val.UpperBound;
		}
		return result;
	}

	protected override void SetValue(IAlarm alarm, object value)
	{
		//IL_0006: Unknown result type (might be due to invalid IL or missing references)
		((IAreaObservation)alarm.ObservationType).UpperBound = (string)value;
	}

	protected override void NotifyPresentationLayer(IAlarmGroupObjectEditorModelListener alarmGroupObjectEditorModelListener, object value)
	{
		//IL_0002: Unknown result type (might be due to invalid IL or missing references)
		alarmGroupObjectEditorModelListener.UpperBoundExpressionChanged(_observationType, (string)value);
	}
}
