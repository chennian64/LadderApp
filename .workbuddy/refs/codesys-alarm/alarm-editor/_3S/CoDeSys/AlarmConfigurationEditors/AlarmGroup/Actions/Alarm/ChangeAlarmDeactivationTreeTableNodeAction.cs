using _3S.CoDeSys.AlarmConfigurationEditors.AlarmGroup.TableModels;
using _3S.CoDeSys.AlarmConfigurationObjects;
using _3S.CoDeSys.Core.Objects;

namespace _3S.CoDeSys.AlarmConfigurationEditors.AlarmGroup.Actions.Alarm;

internal sealed class ChangeAlarmDeactivationTreeTableNodeAction : AbstractAlarmTreeTableNodeAction, IUndoableAction
{
	private string _stNewDeactivation;

	private string _stOldDeactivation;

	public string Description => string.Format(Strings.ChangeAlarmDeactivationTreeTableNodeAction_Description, _stOldDeactivation, _stNewDeactivation);

	internal static IUndoableAction CreateAction(AlarmTreeTableNode node, int iCol, object value, IAlarmGroupObjectModel alarmGroupObjectModel, IAlarmGroupObjectEditorModelListener alarmGroupObjectEditorModelListener)
	{
		IUndoableAction result = null;
		string text = value as string;
		string deactivation = node.Alarm.Deactivation;
		if (((!string.IsNullOrEmpty(deactivation) && string.IsNullOrEmpty(text)) || (string.IsNullOrEmpty(deactivation) && !string.IsNullOrEmpty(text)) || (!string.IsNullOrEmpty(deactivation) && !string.IsNullOrEmpty(text) && !text.Equals(deactivation))) && alarmGroupObjectModel.AlarmGroupObjectToModify != null)
		{
			result = (IUndoableAction)(object)new ChangeAlarmDeactivationTreeTableNodeAction(node, iCol, deactivation, text, alarmGroupObjectModel, alarmGroupObjectEditorModelListener);
		}
		return result;
	}

	private ChangeAlarmDeactivationTreeTableNodeAction(AlarmTreeTableNode node, int iCol, string stOldDeactivation, string stNewDeactivation, IAlarmGroupObjectModel alarmGroupObjectModel, IAlarmGroupObjectEditorModelListener alarmGroupObjectEditorModelListener)
		: base(node, iCol, alarmGroupObjectModel, alarmGroupObjectEditorModelListener)
	{
		_stNewDeactivation = stNewDeactivation;
		_stOldDeactivation = stOldDeactivation;
	}

	public object Undo()
	{
		//IL_0007: Unknown result type (might be due to invalid IL or missing references)
		return SetDeactivation(_stOldDeactivation);
	}

	public object Redo()
	{
		//IL_0007: Unknown result type (might be due to invalid IL or missing references)
		return SetDeactivation(_stNewDeactivation);
	}

	private EditorPosition SetDeactivation(string stDeactivation)
	{
		//IL_004e: Unknown result type (might be due to invalid IL or missing references)
		_node.Alarm.Deactivation = stDeactivation;
		_alarmGroupObjectModel.AlarmGroupObjectToModify.GetAlarm(_node.Alarm.ID).Deactivation = stDeactivation;
		_alarmGroupObjectModel.AlarmTreeTableModel.RaiseChanged(_node);
		return base.EditorPosition;
	}
}
