using _3S.CoDeSys.AlarmConfigurationEditors.AlarmGroup.Actions.Alarm;
using _3S.CoDeSys.AlarmConfigurationEditors.AlarmGroup.TableModels;
using _3S.CoDeSys.AlarmConfigurationObjects;
using _3S.CoDeSys.Core.Objects;

namespace _3S.CoDeSys.AlarmConfigurationEditors.AlarmGroup.Actions.ObservationTypes;

internal abstract class AbstractObservationTypeAction : AbstractAlarmTreeTableNodeAction, IUndoableAction
{
	protected ObservationType _observationType;

	public abstract string Description { get; }

	protected abstract object OldValue { get; }

	protected abstract object NewValue { get; }

	internal AbstractObservationTypeAction(AlarmTreeTableNode node, object value, IAlarmGroupObjectModel alarmGroupObjectModel, IAlarmGroupObjectEditorModelListener alarmGroupObjectEditorModelListener)
		: base(node, 1, alarmGroupObjectModel, alarmGroupObjectEditorModelListener)
	{
		//IL_002f: Unknown result type (might be due to invalid IL or missing references)
		//IL_0034: Unknown result type (might be due to invalid IL or missing references)
		_bUndoRedoPossible = DetermineOldAndNewValue(node.Alarm.ObservationType, value);
		_observationType = node.Alarm.ObservationType.Type;
	}

	public object Undo()
	{
		//IL_0066: Unknown result type (might be due to invalid IL or missing references)
		if (_bUndoRedoPossible)
		{
			IAlarm alarm = _node.Alarm;
			IAlarm alarm2 = _alarmGroupObjectModel.AlarmGroupObjectToModify.GetAlarm(alarm.ID);
			object oldValue = OldValue;
			SetValue(alarm, oldValue);
			SetValue(alarm2, oldValue);
			_alarmGroupObjectModel.AlarmTreeTableModel.RaiseChanged(_node);
			NotifyPresentationLayer(_alarmGroupObjectEditorModelListener, oldValue);
		}
		return base.EditorPosition;
	}

	public object Redo()
	{
		//IL_0066: Unknown result type (might be due to invalid IL or missing references)
		if (_bUndoRedoPossible)
		{
			IAlarm alarm = _node.Alarm;
			IAlarm alarm2 = _alarmGroupObjectModel.AlarmGroupObjectToModify.GetAlarm(alarm.ID);
			object newValue = NewValue;
			SetValue(alarm, newValue);
			SetValue(alarm2, newValue);
			_alarmGroupObjectModel.AlarmTreeTableModel.RaiseChanged(_node);
			NotifyPresentationLayer(_alarmGroupObjectEditorModelListener, newValue);
		}
		return base.EditorPosition;
	}

	protected abstract bool DetermineOldAndNewValue(IObservationType observationType, object value);

	protected abstract void SetValue(IAlarm alarm, object value);

	protected abstract void NotifyPresentationLayer(IAlarmGroupObjectEditorModelListener alarmGroupObjectEditorModelListener, object value);
}
