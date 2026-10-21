using _3S.CoDeSys.AlarmConfigurationEditors.AlarmClass.Actions.Notifiable;
using _3S.CoDeSys.AlarmConfigurationEditors.AlarmClass.TableModels;
using _3S.CoDeSys.AlarmConfigurationObjects;
using _3S.CoDeSys.Core.Objects;

namespace _3S.CoDeSys.AlarmConfigurationEditors.AlarmClass.Actions.NotifiableDetails;

internal sealed class ChangeMessageNotifiableAction : AbstractAlarmNotificationTreeTableNodeAction, IUndoableAction
{
	private string _stOldMessage;

	private string _stNewMessage;

	public string Description => string.Format(Strings.ChangeMessageAction_Description, _stOldMessage, _stNewMessage);

	internal ChangeMessageNotifiableAction(AlarmNotificationTreeTableNode node, int iRow, string stMessage, IAlarmClassObjectModel alarmClassObjectModel, IAlarmClassObjectEditorModelListener alarmClassObjectEditorModelListener)
		: base(node, iRow, 0, stMessage, alarmClassObjectModel, alarmClassObjectEditorModelListener)
	{
		//IL_003e: Unknown result type (might be due to invalid IL or missing references)
		//IL_0044: Expected O, but got Unknown
		IAlarmNotificationAction val = alarmClassObjectModel.AlarmClassObjectToModify.NotificationActions[iRow];
		_stNewMessage = stMessage;
		if (val.Executable is IMessageNotifiable)
		{
			_bUndoRedoPossible = true;
			IMessageNotifiable val2 = (IMessageNotifiable)val.Executable;
			_stOldMessage = val2.Message;
		}
	}

	public object Undo()
	{
		if (_bUndoRedoPossible)
		{
			IAlarmNotificationAction alarmNotificationAction = _node.AlarmNotificationAction;
			IAlarmNotificationAction val = _alarmClassObjectModel.AlarmClassObjectToModify.NotificationActions[_iRow];
			SetMessage(alarmNotificationAction.Executable, _stOldMessage);
			SetMessage(val.Executable, _stOldMessage);
			_alarmClassObjectModel.AlarmNotificationTreeTableModel.RaiseChanged(_node);
			_alarmClassObjectEditorModelListener.MessageChanged(_stOldMessage);
		}
		return (object)(EditorPosition)5;
	}

	public object Redo()
	{
		if (_bUndoRedoPossible)
		{
			IAlarmNotificationAction alarmNotificationAction = _node.AlarmNotificationAction;
			IAlarmNotificationAction val = _alarmClassObjectModel.AlarmClassObjectToModify.NotificationActions[_iRow];
			SetMessage(alarmNotificationAction.Executable, _stNewMessage);
			SetMessage(val.Executable, _stNewMessage);
			_alarmClassObjectModel.AlarmNotificationTreeTableModel.RaiseChanged(_node);
			_alarmClassObjectEditorModelListener.MessageChanged(_stNewMessage);
		}
		return (object)(EditorPosition)5;
	}

	private void SetMessage(IAlarmNotifiable alarmNotifiable, string stMessage)
	{
		//IL_0009: Unknown result type (might be due to invalid IL or missing references)
		if (alarmNotifiable is IMessageNotifiable)
		{
			((IMessageNotifiable)alarmNotifiable).Message = stMessage;
		}
	}
}
