using _3S.CoDeSys.AlarmConfigurationEditors.AlarmClass.TableModels;
using _3S.CoDeSys.AlarmConfigurationObjects;
using _3S.CoDeSys.Core.Objects;

namespace _3S.CoDeSys.AlarmConfigurationEditors.AlarmClass.Actions.Notifiable;

internal sealed class AddAlarmNotificationTreeTableNodeAction : AbstractAlarmNotificationTreeTableNodeAction, IUndoableAction
{
	private IAlarmNotificationAction _newAlarmNotificationAction;

	public string Description => Strings.AddAlarmNotificationTreeTableNodeAction_Description;

	internal AddAlarmNotificationTreeTableNodeAction(AlarmNotificationTreeTableNode node, int iRow, int iCol, object value, IAlarmClassObjectModel alarmClassObjectModel, IAlarmClassObjectEditorModelListener alarmClassObjectEditorModelListener)
		: base(node, iRow, iCol, value, alarmClassObjectModel, alarmClassObjectEditorModelListener)
	{
		//IL_0028: Unknown result type (might be due to invalid IL or missing references)
		//IL_003f: Unknown result type (might be due to invalid IL or missing references)
		if (value is IAlarmNotifiable)
		{
			_newAlarmNotificationAction = APEnvironment.AlarmNotificationActionFactory.CreateInstance(alarmClassObjectModel.AlarmNotificationTreeTableModel.AcknowledgeMethod);
			_newAlarmNotificationAction.Executable = ((IAlarmNotifiable)value).NewInstance;
			AlarmStateTransition[] transitions = _newAlarmNotificationAction.StateGraph.Transitions;
			for (int i = 0; i < transitions.Length; i++)
			{
				_newAlarmNotificationAction.AddRelevantTransition(transitions[i]);
			}
			for (int j = 0; j < node.AlarmStateTransitionWrappers.Length; j++)
			{
				node.AlarmStateTransitionWrappers[j].Selected = true;
			}
			_bUndoRedoPossible = true;
		}
	}

	public object Undo()
	{
		//IL_0069: Unknown result type (might be due to invalid IL or missing references)
		if (_bUndoRedoPossible)
		{
			_node.AlarmNotificationAction = null;
			_alarmClassObjectModel.AlarmNotificationTreeTableModel.DeleteRow(_iRow + 1);
			_alarmClassObjectModel.AlarmNotificationTreeTableModel.EnsureEmptyNode();
			_alarmClassObjectModel.AlarmClassObjectToModify.RemoveNotificationAction(_newAlarmNotificationAction);
			_alarmClassObjectModel.AlarmNotificationTreeTableModel.RaiseChanged(_node);
		}
		return _editorPosition;
	}

	public object Redo()
	{
		//IL_0056: Unknown result type (might be due to invalid IL or missing references)
		if (_bUndoRedoPossible)
		{
			_node.AlarmNotificationAction = _newAlarmNotificationAction;
			_alarmClassObjectModel.AlarmNotificationTreeTableModel.EnsureEmptyNode();
			_alarmClassObjectModel.AlarmClassObjectToModify.AddNotificationAction(_newAlarmNotificationAction);
			_alarmClassObjectModel.AlarmNotificationTreeTableModel.RaiseChanged(_node);
		}
		return _editorPosition;
	}
}
