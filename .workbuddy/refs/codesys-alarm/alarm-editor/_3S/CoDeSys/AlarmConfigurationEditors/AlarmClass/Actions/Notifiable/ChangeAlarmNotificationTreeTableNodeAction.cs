using _3S.CoDeSys.AlarmConfigurationEditors.AlarmClass.TableModels;
using _3S.CoDeSys.AlarmConfigurationEditors.Common.Messages;
using _3S.CoDeSys.AlarmConfigurationObjects;
using _3S.CoDeSys.Core.Objects;

namespace _3S.CoDeSys.AlarmConfigurationEditors.AlarmClass.Actions.Notifiable;

internal sealed class ChangeAlarmNotificationTreeTableNodeAction : AbstractAlarmNotificationTreeTableNodeAction, IUndoableAction
{
	private IAlarmNotifiable _oldAlarmNotifiable;

	private AlarmStateTransitionWrapper _alarmStateTransitionWrapper;

	private string _stOldDeactivation;

	private IAlarmNotifiable _newAlarmNotifiable;

	private bool _bNewSelected;

	private string _stNewDeactivation;

	public string Description => Strings.ChangeAlarmNotificationTreeTableNodeAction_Description;

	internal ChangeAlarmNotificationTreeTableNodeAction(AlarmNotificationTreeTableNode node, int iRow, int iCol, object value, IAlarmClassObjectModel alarmClassObjectModel, IAlarmClassObjectEditorModelListener alarmClassObjectEditorModelListener)
		: base(node, iRow, iCol, value, alarmClassObjectModel, alarmClassObjectEditorModelListener)
	{
		//IL_004a: Unknown result type (might be due to invalid IL or missing references)
		//IL_0054: Expected O, but got Unknown
		//IL_013f: Unknown result type (might be due to invalid IL or missing references)
		//IL_0144: Unknown result type (might be due to invalid IL or missing references)
		//IL_0175: Unknown result type (might be due to invalid IL or missing references)
		IAlarmNotificationAction val = _alarmClassObjectModel.AlarmClassObjectToModify.NotificationActions[_iRow];
		if (_node.IsColumnIndex(_iCol, 0))
		{
			if (value is IAlarmNotifiable)
			{
				_newAlarmNotifiable = (IAlarmNotifiable)value;
				_oldAlarmNotifiable = val.Executable;
				_bUndoRedoPossible = true;
			}
		}
		else if (_node.IsColumnIndex(_iCol, -1))
		{
			if (value is string)
			{
				_stNewDeactivation = (string)value;
				_stOldDeactivation = val.Deactivation;
				_bUndoRedoPossible = true;
			}
		}
		else
		{
			if (!(value is bool))
			{
				return;
			}
			_alarmStateTransitionWrapper = _node.AlarmStateTransitionWrappers[_iCol - 1];
			_bNewSelected = (bool)value;
			if (_bNewSelected)
			{
				_bUndoRedoPossible = true;
				return;
			}
			bool flag = false;
			int num = 0;
			int num2 = _node.AlarmStateTransitionWrappers.Length;
			while (!flag && num < num2)
			{
				if (num != _iCol - 1)
				{
					flag = _node.AlarmStateTransitionWrappers[num].Selected;
				}
				if (!flag)
				{
					num++;
				}
			}
			_bUndoRedoPossible = flag;
			if (!flag)
			{
				EditorPosition position = ((IEditorPositionCalculator)APEnvironment.EditorPositionCalculator).CalculateEditorPosition((EmbeddedSubelement)1, iRow, (byte)iCol);
				AlarmManagementMessageCategory.AddErrorMessage(Strings.SelectAtLeastOneTransistion_Error, ((IObject)_alarmClassObjectModel.AlarmClassObjectToModify).MetaObject.ProjectHandle, ((IObject)_alarmClassObjectModel.AlarmClassObjectToModify).MetaObject.ObjectGuid, position);
			}
		}
	}

	public object Undo()
	{
		//IL_00c2: Unknown result type (might be due to invalid IL or missing references)
		if (_bUndoRedoPossible)
		{
			IAlarmNotificationAction alarmNotificationAction = _node.AlarmNotificationAction;
			IAlarmNotificationAction val = _alarmClassObjectModel.AlarmClassObjectToModify.NotificationActions[_iRow];
			if (_node.IsColumnIndex(_iCol, 0))
			{
				alarmNotificationAction.Executable = _oldAlarmNotifiable;
				val.Executable = _oldAlarmNotifiable;
				_alarmClassObjectModel.HandleAlarmNotifableChanged(_oldAlarmNotifiable);
			}
			else if (_node.IsColumnIndex(_iCol, -1))
			{
				alarmNotificationAction.Deactivation = _stOldDeactivation;
				val.Deactivation = _stOldDeactivation;
			}
			else
			{
				HandleChangeAlarmStateTransition(!_bNewSelected);
			}
			_alarmClassObjectModel.AlarmNotificationTreeTableModel.RaiseChanged(_node);
		}
		return _editorPosition;
	}

	public object Redo()
	{
		//IL_00bf: Unknown result type (might be due to invalid IL or missing references)
		if (_bUndoRedoPossible)
		{
			IAlarmNotificationAction alarmNotificationAction = _node.AlarmNotificationAction;
			IAlarmNotificationAction val = _alarmClassObjectModel.AlarmClassObjectToModify.NotificationActions[_iRow];
			if (_node.IsColumnIndex(_iCol, 0))
			{
				alarmNotificationAction.Executable = _newAlarmNotifiable;
				val.Executable = _newAlarmNotifiable;
				_alarmClassObjectModel.HandleAlarmNotifableChanged(_newAlarmNotifiable);
			}
			else if (_node.IsColumnIndex(_iCol, -1))
			{
				alarmNotificationAction.Deactivation = _stNewDeactivation;
				val.Deactivation = _stNewDeactivation;
			}
			else
			{
				HandleChangeAlarmStateTransition(_bNewSelected);
			}
			_alarmClassObjectModel.AlarmNotificationTreeTableModel.RaiseChanged(_node);
		}
		return _editorPosition;
	}

	private void HandleChangeAlarmStateTransition(bool bSelected)
	{
		//IL_0036: Unknown result type (might be due to invalid IL or missing references)
		//IL_003b: Unknown result type (might be due to invalid IL or missing references)
		//IL_004f: Unknown result type (might be due to invalid IL or missing references)
		//IL_0056: Unknown result type (might be due to invalid IL or missing references)
		//IL_0040: Unknown result type (might be due to invalid IL or missing references)
		//IL_0047: Unknown result type (might be due to invalid IL or missing references)
		IAlarmNotificationAction alarmNotificationAction = _node.AlarmNotificationAction;
		IAlarmNotificationAction val = _alarmClassObjectModel.AlarmClassObjectToModify.NotificationActions[_iRow];
		_alarmStateTransitionWrapper.Selected = bSelected;
		AlarmStateTransition alarmStateTransition = _alarmStateTransitionWrapper.AlarmStateTransition;
		if (bSelected)
		{
			alarmNotificationAction.AddRelevantTransition(alarmStateTransition);
			val.AddRelevantTransition(alarmStateTransition);
		}
		else
		{
			alarmNotificationAction.RemoveRelevantTransition(alarmStateTransition);
			val.RemoveRelevantTransition(alarmStateTransition);
		}
	}
}
