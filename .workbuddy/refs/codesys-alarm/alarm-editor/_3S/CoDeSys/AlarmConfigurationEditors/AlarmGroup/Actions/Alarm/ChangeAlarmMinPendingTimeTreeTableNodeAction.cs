using _3S.CoDeSys.AlarmConfigurationEditors.AlarmGroup.TableModels;
using _3S.CoDeSys.AlarmConfigurationObjects;
using _3S.CoDeSys.Core.Objects;

namespace _3S.CoDeSys.AlarmConfigurationEditors.AlarmGroup.Actions.Alarm;

internal sealed class ChangeAlarmMinPendingTimeTreeTableNodeAction : AbstractAlarmTreeTableNodeAction, IUndoableAction
{
	private string _stNewMinPendingTime;

	private string _stOldMinPendingTime;

	public string Description => string.Format(Strings.ChangeMinPendingTimeAction_Description, _stOldMinPendingTime, _stNewMinPendingTime);

	internal static IUndoableAction CreateAction(AlarmTreeTableNode node, int iCol, object value, IAlarmGroupObjectModel alarmGroupObjectModel, IAlarmGroupObjectEditorModelListener alarmGroupObjectEditorModelListener)
	{
		IUndoableAction result = null;
		string text = value as string;
		string minPendingTime = node.Alarm.MinPendingTime;
		if (((!string.IsNullOrEmpty(minPendingTime) && string.IsNullOrEmpty(text)) || (string.IsNullOrEmpty(minPendingTime) && !string.IsNullOrEmpty(text)) || (!string.IsNullOrEmpty(minPendingTime) && !string.IsNullOrEmpty(text) && !text.Equals(minPendingTime))) && alarmGroupObjectModel.AlarmGroupObjectToModify != null)
		{
			result = (IUndoableAction)(object)new ChangeAlarmMinPendingTimeTreeTableNodeAction(node, iCol, minPendingTime, text, alarmGroupObjectModel, alarmGroupObjectEditorModelListener);
		}
		return result;
	}

	private ChangeAlarmMinPendingTimeTreeTableNodeAction(AlarmTreeTableNode node, int iCol, string stOldMinPendingTime, string stNewMinPendingTime, IAlarmGroupObjectModel alarmGroupObjectModel, IAlarmGroupObjectEditorModelListener alarmGroupObjectEditorModelListener)
		: base(node, iCol, alarmGroupObjectModel, alarmGroupObjectEditorModelListener)
	{
		_stNewMinPendingTime = stNewMinPendingTime;
		_stOldMinPendingTime = stOldMinPendingTime;
	}

	public object Undo()
	{
		//IL_0007: Unknown result type (might be due to invalid IL or missing references)
		return SetMinPendingTime(_stOldMinPendingTime);
	}

	public object Redo()
	{
		//IL_0007: Unknown result type (might be due to invalid IL or missing references)
		return SetMinPendingTime(_stNewMinPendingTime);
	}

	private EditorPosition SetMinPendingTime(string stMinPendingTime)
	{
		//IL_004e: Unknown result type (might be due to invalid IL or missing references)
		_node.Alarm.MinPendingTime = stMinPendingTime;
		_alarmGroupObjectModel.AlarmGroupObjectToModify.GetAlarm(_node.Alarm.ID).MinPendingTime = stMinPendingTime;
		_alarmGroupObjectModel.AlarmTreeTableModel.RaiseChanged(_node);
		return base.EditorPosition;
	}
}
