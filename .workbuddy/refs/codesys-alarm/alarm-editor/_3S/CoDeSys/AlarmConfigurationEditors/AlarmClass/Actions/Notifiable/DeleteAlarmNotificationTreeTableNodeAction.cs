using System;
using _3S.CoDeSys.AlarmConfigurationEditors.AlarmClass.TableModels;
using _3S.CoDeSys.AlarmConfigurationObjects;
using _3S.CoDeSys.Core.Objects;

namespace _3S.CoDeSys.AlarmConfigurationEditors.AlarmClass.Actions.Notifiable;

internal sealed class DeleteAlarmNotificationTreeTableNodeAction : AbstractAction, IUndoableAction
{
	private sealed class AlarmNotificationTreeTableNodeAndLocation
	{
		private AlarmNotificationTreeTableNode _node;

		private int _iIndex;

		public AlarmNotificationTreeTableNode Node => _node;

		public int Index => _iIndex;

		public AlarmNotificationTreeTableNodeAndLocation(int iIndex, AlarmNotificationTreeTableNode node)
		{
			_node = node;
			_iIndex = iIndex;
		}
	}

	private AlarmNotificationTreeTableNodeAndLocation[] _selection;

	public string Description => Strings.DeleteAlarmNotificationTreeTableNodeAction_Description;

	internal DeleteAlarmNotificationTreeTableNodeAction(int[] selection, AlarmNotificationTreeTableNode[] selectedDeletableNodes, IAlarmClassObjectModel alarmClassObjectModel, IAlarmClassObjectEditorModelListener alarmClassObjectEditorModelListener)
		: base(alarmClassObjectModel, alarmClassObjectEditorModelListener)
	{
		int num = Math.Min(selection.Length, selectedDeletableNodes.Length);
		_selection = new AlarmNotificationTreeTableNodeAndLocation[num];
		for (int i = 0; i < num; i++)
		{
			_selection[i] = new AlarmNotificationTreeTableNodeAndLocation(selection[i], selectedDeletableNodes[i]);
		}
	}

	public object Undo()
	{
		//IL_0087: Unknown result type (might be due to invalid IL or missing references)
		AlarmNotificationTreeTableModel alarmNotificationTreeTableModel = _alarmClassObjectModel.AlarmNotificationTreeTableModel;
		try
		{
			_alarmClassObjectEditorModelListener.BeginUpdate(alarmNotificationTreeTableModel);
			for (int i = 0; i < _selection.Length; i++)
			{
				int index = _selection[i].Index;
				alarmNotificationTreeTableModel.InsertRow(_selection[i].Node, index);
				_alarmClassObjectModel.AlarmClassObjectToModify.InsertNotificationActionAt(_selection[i].Node.AlarmNotificationAction, index);
			}
		}
		finally
		{
			_alarmClassObjectEditorModelListener.EndUpdate(alarmNotificationTreeTableModel);
		}
		return ((IEditorPositionCalculator)APEnvironment.EditorPositionCalculator).CalculateEditorPosition((EmbeddedSubelement)1, 0, (byte)0);
	}

	public object Redo()
	{
		//IL_006a: Unknown result type (might be due to invalid IL or missing references)
		AlarmNotificationTreeTableModel alarmNotificationTreeTableModel = _alarmClassObjectModel.AlarmNotificationTreeTableModel;
		try
		{
			_alarmClassObjectEditorModelListener.BeginUpdate(alarmNotificationTreeTableModel);
			for (int num = _selection.Length - 1; num >= 0; num--)
			{
				int index = _selection[num].Index;
				alarmNotificationTreeTableModel.DeleteRow(index);
				_alarmClassObjectModel.AlarmClassObjectToModify.RemoveNotificationActionAt(index);
			}
		}
		finally
		{
			_alarmClassObjectEditorModelListener.EndUpdate(alarmNotificationTreeTableModel);
		}
		return ((IEditorPositionCalculator)APEnvironment.EditorPositionCalculator).CalculateEditorPosition((EmbeddedSubelement)1, 0, (byte)0);
	}
}
