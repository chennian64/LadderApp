using _3S.CoDeSys.AlarmConfigurationEditors.AlarmGroup.TableModels;
using _3S.CoDeSys.AlarmConfigurationObjects;
using _3S.CoDeSys.Core.Objects;

namespace _3S.CoDeSys.AlarmConfigurationEditors.AlarmGroup.Actions.ObservationTypes;

internal sealed class ChangeHysteresisAction : AbstractExpressionAction
{
	public override string Description => string.Format(Strings.ChangeHysteresis_Description, _stOldExpression, _stNewExpression);

	internal static IUndoableAction CreateAction(IHysteresisSupportingObservation hysteresisSupportingObservation, AlarmTreeTableNode node, string stExpression, IAlarmGroupObjectModel alarmGroupObjectModel, IAlarmGroupObjectEditorModelListener alarmGroupObjectEditorModelListener)
	{
		//IL_0022: Unknown result type (might be due to invalid IL or missing references)
		IUndoableAction result = null;
		if (hysteresisSupportingObservation != null)
		{
			string hysteresis = hysteresisSupportingObservation.Hysteresis;
			if (!stExpression.Equals(hysteresis))
			{
				IAlarmGroupObject alarmGroupObjectToModify = alarmGroupObjectModel.AlarmGroupObjectToModify;
				if (alarmGroupObjectToModify == null)
				{
					alarmGroupObjectEditorModelListener.HysteresisExpressionChanged(((IObservationType)hysteresisSupportingObservation).Type, hysteresis);
				}
				else
				{
					result = (IUndoableAction)(object)new ChangeHysteresisAction(node, stExpression, alarmGroupObjectModel, alarmGroupObjectEditorModelListener);
				}
			}
		}
		return result;
	}

	private ChangeHysteresisAction(AlarmTreeTableNode node, object value, IAlarmGroupObjectModel alarmGroupObjectModel, IAlarmGroupObjectEditorModelListener alarmGroupObjectEditorModelListener)
		: base(node, value, alarmGroupObjectModel, alarmGroupObjectEditorModelListener)
	{
		//IL_000c: Unknown result type (might be due to invalid IL or missing references)
		//IL_0011: Unknown result type (might be due to invalid IL or missing references)
		//IL_0012: Unknown result type (might be due to invalid IL or missing references)
		//IL_0014: Unknown result type (might be due to invalid IL or missing references)
		//IL_002a: Expected I4, but got Unknown
		ObservationType observationType = _observationType;
		switch (observationType - 1)
		{
		case 0:
			base.EditorPosition = (EditorPosition)108;
			break;
		case 1:
			base.EditorPosition = (EditorPosition)112;
			break;
		case 2:
			base.EditorPosition = (EditorPosition)118;
			break;
		case 3:
			base.EditorPosition = (EditorPosition)124;
			break;
		}
	}

	protected override bool DetermineOldAndNewValue(IObservationType observationType, object value)
	{
		bool result = false;
		_stNewExpression = value as string;
		IHysteresisSupportingObservation val = (IHysteresisSupportingObservation)(object)((observationType is IHysteresisSupportingObservation) ? observationType : null);
		if (value != null && val != null)
		{
			result = true;
			_stOldExpression = val.Hysteresis;
		}
		return result;
	}

	protected override void SetValue(IAlarm alarm, object value)
	{
		//IL_0006: Unknown result type (might be due to invalid IL or missing references)
		((IHysteresisSupportingObservation)alarm.ObservationType).Hysteresis = (string)value;
	}

	protected override void NotifyPresentationLayer(IAlarmGroupObjectEditorModelListener alarmGroupObjectEditorModelListener, object value)
	{
		//IL_0002: Unknown result type (might be due to invalid IL or missing references)
		alarmGroupObjectEditorModelListener.HysteresisExpressionChanged(_observationType, (string)value);
	}
}
