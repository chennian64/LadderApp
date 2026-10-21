using System;
using _3S.CoDeSys.AlarmConfigurationEditors.AlarmGroup.TableModels;
using _3S.CoDeSys.AlarmConfigurationObjects;
using _3S.CoDeSys.Core.Objects;

namespace _3S.CoDeSys.AlarmConfigurationEditors.AlarmGroup.Actions.Alarm;

internal sealed class DeleteAlarmTreeTableNodeAction : AbstractAction, IUndoableAction
{
	private sealed class AlarmTreeTableNodeAndLocation
	{
		private AlarmTreeTableNode _node;

		private int _iIndex;

		public AlarmTreeTableNode Node => _node;

		public int Index => _iIndex;

		public AlarmTreeTableNodeAndLocation(int iIndex, AlarmTreeTableNode node)
		{
			_node = node;
			_iIndex = iIndex;
		}
	}

	private AlarmTreeTableNodeAndLocation[] _selection;

	public string Description => Strings.DeleteAlarmTreeTableNodeAction_Description;

	internal DeleteAlarmTreeTableNodeAction(int[] selection, AlarmTreeTableNode[] selectedDeletableNodes, IAlarmGroupObjectModel alarmGroupObjectModel, IAlarmGroupObjectEditorModelListener alarmGroupObjectEditorModelListener)
		: base(alarmGroupObjectModel, alarmGroupObjectEditorModelListener)
	{
		int num = Math.Min(selection.Length, selectedDeletableNodes.Length);
		_selection = new AlarmTreeTableNodeAndLocation[num];
		for (int i = 0; i < num; i++)
		{
			_selection[i] = new AlarmTreeTableNodeAndLocation(selection[i], selectedDeletableNodes[i]);
		}
	}

	public object Undo()
	{
		AlarmTreeTableModel alarmTreeTableModel = _alarmGroupObjectModel.AlarmTreeTableModel;
		try
		{
			_alarmGroupObjectEditorModelListener.BeginUpdate(alarmTreeTableModel);
			for (int i = 0; i < _selection.Length; i++)
			{
				int index = _selection[i].Index;
				alarmTreeTableModel.InsertRow(_selection[i].Node, index);
				_alarmGroupObjectModel.AlarmGroupObjectToModify.AddAlarm(_selection[i].Node.Alarm);
			}
			UpdateAlarmIDGenerator();
		}
		finally
		{
			_alarmGroupObjectEditorModelListener.EndUpdate(alarmTreeTableModel);
		}
		return (object)(EditorPosition)0;
	}

	public object Redo()
	{
		AlarmTreeTableModel alarmTreeTableModel = _alarmGroupObjectModel.AlarmTreeTableModel;
		try
		{
			_alarmGroupObjectEditorModelListener.BeginUpdate(alarmTreeTableModel);
			for (int num = _selection.Length - 1; num >= 0; num--)
			{
				int index = _selection[num].Index;
				alarmTreeTableModel.DeleteRow(index);
				_alarmGroupObjectModel.AlarmGroupObjectToModify.RemoveAlarm(_selection[num].Node.Alarm);
			}
			UpdateAlarmIDGenerator();
		}
		finally
		{
			_alarmGroupObjectEditorModelListener.EndUpdate(alarmTreeTableModel);
		}
		return (object)(EditorPosition)0;
	}
}
