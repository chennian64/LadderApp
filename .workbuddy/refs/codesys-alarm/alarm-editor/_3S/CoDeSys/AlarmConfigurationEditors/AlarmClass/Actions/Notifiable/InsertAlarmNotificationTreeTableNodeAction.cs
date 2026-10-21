using _3S.CoDeSys.AlarmConfigurationEditors.AlarmClass.TableModels;
using _3S.CoDeSys.AlarmConfigurationObjects;
using _3S.CoDeSys.Core.Objects;

namespace _3S.CoDeSys.AlarmConfigurationEditors.AlarmClass.Actions.Notifiable;

internal sealed class InsertAlarmNotificationTreeTableNodeAction : AbstractAction, IUndoableAction
{
	private AlarmNotificationTreeTableNode[] _nodesToInsert;

	private int _iInsertPosition;

	private bool _bExactlyOneRowSelected;

	public string Description => Strings.InsertAlarmNotificationTreeTableNodeAction_Description;

	internal InsertAlarmNotificationTreeTableNodeAction(IAlarmNotificationAction[] alarmNotificationActions, int iInsertPosition, bool bExactlyOneRowSelected, IAlarmClassObjectModel alarmClassObjectModel, IAlarmClassObjectEditorModelListener alarmClassObjectEditorModelListener)
		: base(alarmClassObjectModel, alarmClassObjectEditorModelListener)
	{
		//IL_0038: Unknown result type (might be due to invalid IL or missing references)
		//IL_0059: Unknown result type (might be due to invalid IL or missing references)
		_iInsertPosition = iInsertPosition;
		_bExactlyOneRowSelected = bExactlyOneRowSelected;
		int num = alarmNotificationActions.Length;
		_nodesToInsert = new AlarmNotificationTreeTableNode[num];
		for (int i = 0; i < num; i++)
		{
			IAlarmNotificationAction val = APEnvironment.AlarmNotificationActionFactory.CreateInstance(alarmClassObjectModel.AlarmClassObjectToModify.AcknowledgeMethod, alarmNotificationActions[i]);
			if (val.Executable is IUpdateableGuids)
			{
				((IUpdateableGuids)val.Executable).UpdateGuids();
			}
			_nodesToInsert[i] = new AlarmNotificationTreeTableNode(val, alarmClassObjectModel.AlarmNotificationTreeTableModel, _alarmClassObjectEditorModelListener);
		}
	}

	public object Undo()
	{
		//IL_008d: Unknown result type (might be due to invalid IL or missing references)
		AlarmNotificationTreeTableModel alarmNotificationTreeTableModel = _alarmClassObjectModel.AlarmNotificationTreeTableModel;
		try
		{
			_alarmClassObjectEditorModelListener.BeginUpdate(alarmNotificationTreeTableModel);
			int num = _nodesToInsert.Length;
			for (int i = 0; i < num; i++)
			{
				alarmNotificationTreeTableModel.DeleteRow(_iInsertPosition);
				_alarmClassObjectModel.AlarmClassObjectToModify.RemoveNotificationActionAt(_iInsertPosition);
			}
			if (_bExactlyOneRowSelected)
			{
				_alarmClassObjectModel.SelectedNotificationActionsChanged(new int[1] { _iInsertPosition });
			}
		}
		finally
		{
			_alarmClassObjectEditorModelListener.EndUpdate(alarmNotificationTreeTableModel);
		}
		return ((IEditorPositionCalculator)APEnvironment.EditorPositionCalculator).CalculateEditorPosition((EmbeddedSubelement)1, _iInsertPosition, (byte)0);
	}

	public object Redo()
	{
		//IL_00a5: Unknown result type (might be due to invalid IL or missing references)
		int num = 0;
		AlarmNotificationTreeTableModel alarmNotificationTreeTableModel = _alarmClassObjectModel.AlarmNotificationTreeTableModel;
		try
		{
			_alarmClassObjectEditorModelListener.BeginUpdate(alarmNotificationTreeTableModel);
			int num2 = _nodesToInsert.Length;
			for (int num3 = num2 - 1; num3 >= 0; num3--)
			{
				alarmNotificationTreeTableModel.InsertRow(_nodesToInsert[num3], _iInsertPosition);
				_alarmClassObjectModel.AlarmClassObjectToModify.InsertNotificationActionAt(_nodesToInsert[num3].AlarmNotificationAction, _iInsertPosition);
			}
			if (_bExactlyOneRowSelected)
			{
				num = _iInsertPosition + num2;
				_alarmClassObjectModel.SelectedNotificationActionsChanged(new int[1] { num });
			}
		}
		finally
		{
			_alarmClassObjectEditorModelListener.EndUpdate(alarmNotificationTreeTableModel);
		}
		return ((IEditorPositionCalculator)APEnvironment.EditorPositionCalculator).CalculateEditorPosition((EmbeddedSubelement)1, num, (byte)0);
	}
}
