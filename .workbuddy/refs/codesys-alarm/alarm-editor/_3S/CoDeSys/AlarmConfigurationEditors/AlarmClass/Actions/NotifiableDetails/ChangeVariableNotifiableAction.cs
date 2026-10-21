using _3S.CoDeSys.AlarmConfigurationEditors.AlarmClass.Actions.Notifiable;
using _3S.CoDeSys.AlarmConfigurationEditors.AlarmClass.TableModels;
using _3S.CoDeSys.AlarmConfigurationObjects;
using _3S.CoDeSys.Core.Objects;

namespace _3S.CoDeSys.AlarmConfigurationEditors.AlarmClass.Actions.NotifiableDetails;

internal abstract class ChangeVariableNotifiableAction : AbstractAlarmNotificationTreeTableNodeAction, IUndoableAction
{
	protected string _stOldValue;

	protected string _stNewValue;

	public abstract string Description { get; }

	internal ChangeVariableNotifiableAction(AlarmNotificationTreeTableNode node, int iRow, string stValue, IAlarmClassObjectModel alarmClassObjectModel, IAlarmClassObjectEditorModelListener alarmClassObjectEditorModelListener)
		: base(node, iRow, 0, stValue, alarmClassObjectModel, alarmClassObjectEditorModelListener)
	{
		//IL_003e: Unknown result type (might be due to invalid IL or missing references)
		//IL_0044: Expected O, but got Unknown
		IAlarmNotificationAction val = alarmClassObjectModel.AlarmClassObjectToModify.NotificationActions[iRow];
		_stNewValue = stValue;
		if (val.Executable is IVariableNotifiable)
		{
			_bUndoRedoPossible = true;
			IVariableNotifiable variableNotifiable = (IVariableNotifiable)val.Executable;
			_stOldValue = GetOldValue(variableNotifiable);
		}
	}

	public object Undo()
	{
		//IL_0073: Unknown result type (might be due to invalid IL or missing references)
		if (_bUndoRedoPossible)
		{
			IAlarmNotificationAction alarmNotificationAction = _node.AlarmNotificationAction;
			IAlarmNotificationAction val = _alarmClassObjectModel.AlarmClassObjectToModify.NotificationActions[_iRow];
			SetValue(alarmNotificationAction.Executable, _stOldValue);
			SetValue(val.Executable, _stOldValue);
			_alarmClassObjectModel.AlarmNotificationTreeTableModel.RaiseChanged(_node);
			NotifyPresentationLayer(_stOldValue);
		}
		return _editorPosition;
	}

	public object Redo()
	{
		//IL_0073: Unknown result type (might be due to invalid IL or missing references)
		if (_bUndoRedoPossible)
		{
			IAlarmNotificationAction alarmNotificationAction = _node.AlarmNotificationAction;
			IAlarmNotificationAction val = _alarmClassObjectModel.AlarmClassObjectToModify.NotificationActions[_iRow];
			SetValue(alarmNotificationAction.Executable, _stNewValue);
			SetValue(val.Executable, _stNewValue);
			_alarmClassObjectModel.AlarmNotificationTreeTableModel.RaiseChanged(_node);
			NotifyPresentationLayer(_stNewValue);
		}
		return _editorPosition;
	}

	private void SetValue(IAlarmNotifiable alarmNotifiable, string stValue)
	{
		//IL_0009: Unknown result type (might be due to invalid IL or missing references)
		//IL_000f: Expected O, but got Unknown
		if (alarmNotifiable is IVariableNotifiable)
		{
			IVariableNotifiable variableNotifiable = (IVariableNotifiable)alarmNotifiable;
			SetValue(variableNotifiable, stValue);
		}
	}

	protected abstract string GetOldValue(IVariableNotifiable variableNotifiable);

	protected abstract void SetValue(IVariableNotifiable variableNotifiable, string stValue);

	protected abstract void NotifyPresentationLayer(string stValue);
}
