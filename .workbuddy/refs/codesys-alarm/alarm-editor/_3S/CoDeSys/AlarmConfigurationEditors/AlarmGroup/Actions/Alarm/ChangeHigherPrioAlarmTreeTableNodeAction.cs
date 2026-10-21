using _3S.CoDeSys.AlarmConfigurationEditors.AlarmGroup.TableModels;
using _3S.CoDeSys.AlarmConfigurationObjects;
using _3S.CoDeSys.Core.Objects;

namespace _3S.CoDeSys.AlarmConfigurationEditors.AlarmGroup.Actions.Alarm;

internal sealed class ChangeHigherPrioAlarmTreeTableNodeAction : AbstractAlarmTreeTableNodeAction, IUndoableAction
{
	private string _stNewHigherPrioAlarm;

	private string _stOldHigherPrioAlarm;

	public string Description => string.Format(Strings.ChangeHigherPrioAlarmAction_Description, _stOldHigherPrioAlarm, _stNewHigherPrioAlarm);

	internal static IUndoableAction CreateAction(AlarmTreeTableNode node, int iCol, object value, IAlarmGroupObjectModel alarmGroupObjectModel, IAlarmGroupObjectEditorModelListener alarmGroupObjectEditorModelListener)
	{
		IUndoableAction result = null;
		string text = null;
		IAlarm val = (IAlarm)((value is IAlarm) ? value : null);
		if (val != null)
		{
			text = val.ID;
		}
		string higherPrioAlarm = node.Alarm.HigherPrioAlarm;
		if (((!string.IsNullOrEmpty(higherPrioAlarm) && string.IsNullOrEmpty(text)) || (string.IsNullOrEmpty(higherPrioAlarm) && !string.IsNullOrEmpty(text)) || (!string.IsNullOrEmpty(higherPrioAlarm) && !string.IsNullOrEmpty(text) && !text.Equals(higherPrioAlarm))) && alarmGroupObjectModel.AlarmGroupObjectToModify != null)
		{
			result = (IUndoableAction)(object)new ChangeHigherPrioAlarmTreeTableNodeAction(node, iCol, higherPrioAlarm, text, alarmGroupObjectModel, alarmGroupObjectEditorModelListener);
		}
		return result;
	}

	private ChangeHigherPrioAlarmTreeTableNodeAction(AlarmTreeTableNode node, int iCol, string stOldHigherPrioAlarm, string stNewHigherPrioAlarm, IAlarmGroupObjectModel alarmGroupObjectModel, IAlarmGroupObjectEditorModelListener alarmGroupObjectEditorModelListener)
		: base(node, iCol, alarmGroupObjectModel, alarmGroupObjectEditorModelListener)
	{
		_stNewHigherPrioAlarm = stNewHigherPrioAlarm;
		_stOldHigherPrioAlarm = stOldHigherPrioAlarm;
	}

	public object Undo()
	{
		//IL_0007: Unknown result type (might be due to invalid IL or missing references)
		return SetHigherPrioAlarm(_stOldHigherPrioAlarm);
	}

	public object Redo()
	{
		//IL_0007: Unknown result type (might be due to invalid IL or missing references)
		return SetHigherPrioAlarm(_stNewHigherPrioAlarm);
	}

	private EditorPosition SetHigherPrioAlarm(string stHigherPrioAlarm)
	{
		//IL_004e: Unknown result type (might be due to invalid IL or missing references)
		_node.Alarm.HigherPrioAlarm = stHigherPrioAlarm;
		_alarmGroupObjectModel.AlarmGroupObjectToModify.GetAlarm(_node.Alarm.ID).HigherPrioAlarm = stHigherPrioAlarm;
		_alarmGroupObjectModel.AlarmTreeTableModel.RaiseChanged(_node);
		return base.EditorPosition;
	}
}
