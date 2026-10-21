using _3S.CoDeSys.AlarmConfigurationEditors.AlarmClass.Actions.Notifiable;
using _3S.CoDeSys.AlarmConfigurationEditors.AlarmClass.TableModels;
using _3S.CoDeSys.AlarmConfigurationObjects;
using _3S.CoDeSys.Core.Objects;

namespace _3S.CoDeSys.AlarmConfigurationEditors.AlarmClass.Actions.NotifiableDetails;

internal sealed class ChangeExecutableNotifiableAction : AbstractAlarmNotificationTreeTableNodeAction, IUndoableAction
{
	private string _stOldExecutable;

	private string _stNewExecutable;

	public string Description => string.Format(Strings.ChangeExecutableAction_Description, _stOldExecutable, _stNewExecutable);

	internal ChangeExecutableNotifiableAction(AlarmNotificationTreeTableNode node, int iRow, string stExecutable, IAlarmClassObjectModel alarmClassObjectModel, IAlarmClassObjectEditorModelListener alarmClassObjectEditorModelListener)
		: base(node, iRow, 0, stExecutable, alarmClassObjectModel, alarmClassObjectEditorModelListener)
	{
		//IL_003e: Unknown result type (might be due to invalid IL or missing references)
		//IL_0044: Expected O, but got Unknown
		IAlarmNotificationAction val = alarmClassObjectModel.AlarmClassObjectToModify.NotificationActions[iRow];
		_stNewExecutable = stExecutable;
		if (val.Executable is IExecuteNotifiable)
		{
			_bUndoRedoPossible = true;
			IExecuteNotifiable val2 = (IExecuteNotifiable)val.Executable;
			_stOldExecutable = val2.Executable;
		}
	}

	public object Undo()
	{
		if (_bUndoRedoPossible)
		{
			IAlarmNotificationAction alarmNotificationAction = _node.AlarmNotificationAction;
			IAlarmNotificationAction val = _alarmClassObjectModel.AlarmClassObjectToModify.NotificationActions[_iRow];
			SetExecutable(alarmNotificationAction.Executable, _stOldExecutable);
			SetExecutable(val.Executable, _stOldExecutable);
			_alarmClassObjectModel.AlarmNotificationTreeTableModel.RaiseChanged(_node);
			_alarmClassObjectEditorModelListener.ExecutableChanged(_stOldExecutable);
		}
		return (object)(EditorPosition)6;
	}

	public object Redo()
	{
		if (_bUndoRedoPossible)
		{
			IAlarmNotificationAction alarmNotificationAction = _node.AlarmNotificationAction;
			IAlarmNotificationAction val = _alarmClassObjectModel.AlarmClassObjectToModify.NotificationActions[_iRow];
			SetExecutable(alarmNotificationAction.Executable, _stNewExecutable);
			SetExecutable(val.Executable, _stNewExecutable);
			_alarmClassObjectModel.AlarmNotificationTreeTableModel.RaiseChanged(_node);
			_alarmClassObjectEditorModelListener.ExecutableChanged(_stNewExecutable);
		}
		return (object)(EditorPosition)6;
	}

	private void SetExecutable(IAlarmNotifiable alarmNotifiable, string stExecutable)
	{
		//IL_0009: Unknown result type (might be due to invalid IL or missing references)
		if (alarmNotifiable is IExecuteNotifiable)
		{
			((IExecuteNotifiable)alarmNotifiable).Executable = stExecutable;
		}
	}
}
