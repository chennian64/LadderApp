using _3S.CoDeSys.AlarmConfigurationEditors.AlarmGroup.TableModels;
using _3S.CoDeSys.AlarmConfigurationObjects;
using _3S.CoDeSys.Core.Objects;

namespace _3S.CoDeSys.AlarmConfigurationEditors.AlarmGroup.Actions.ObservationTypes;

internal sealed class ChangeLowerBoundExpressionAction : AbstractExpressionAction
{
	public override string Description => string.Format(Strings.ChangeLowerBoundExpression_Description, _stOldExpression, _stNewExpression);

	internal static IUndoableAction CreateAction(IAreaObservation areaObservation, AlarmTreeTableNode node, string stExpression, IAlarmGroupObjectModel alarmGroupObjectModel, IAlarmGroupObjectEditorModelListener alarmGroupObjectEditorModelListener)
	{
		//IL_0022: Unknown result type (might be due to invalid IL or missing references)
		IUndoableAction result = null;
		if (areaObservation != null)
		{
			string lowerBound = areaObservation.LowerBound;
			if (!stExpression.Equals(lowerBound))
			{
				IAlarmGroupObject alarmGroupObjectToModify = alarmGroupObjectModel.AlarmGroupObjectToModify;
				if (alarmGroupObjectToModify == null)
				{
					alarmGroupObjectEditorModelListener.LowerBoundExpressionChanged(((IObservationType)areaObservation).Type, lowerBound);
				}
				else
				{
					result = (IUndoableAction)(object)new ChangeLowerBoundExpressionAction(node, stExpression, alarmGroupObjectModel, alarmGroupObjectEditorModelListener);
				}
			}
		}
		return result;
	}

	private ChangeLowerBoundExpressionAction(AlarmTreeTableNode node, object value, IAlarmGroupObjectModel alarmGroupObjectModel, IAlarmGroupObjectEditorModelListener alarmGroupObjectEditorModelListener)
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
				base.EditorPosition = (EditorPosition)121;
			}
		}
		else
		{
			base.EditorPosition = (EditorPosition)115;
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
			_stOldExpression = val.LowerBound;
		}
		return result;
	}

	protected override void SetValue(IAlarm alarm, object value)
	{
		//IL_0006: Unknown result type (might be due to invalid IL or missing references)
		((IAreaObservation)alarm.ObservationType).LowerBound = (string)value;
	}

	protected override void NotifyPresentationLayer(IAlarmGroupObjectEditorModelListener alarmGroupObjectEditorModelListener, object value)
	{
		//IL_0002: Unknown result type (might be due to invalid IL or missing references)
		alarmGroupObjectEditorModelListener.LowerBoundExpressionChanged(_observationType, (string)value);
	}
}
