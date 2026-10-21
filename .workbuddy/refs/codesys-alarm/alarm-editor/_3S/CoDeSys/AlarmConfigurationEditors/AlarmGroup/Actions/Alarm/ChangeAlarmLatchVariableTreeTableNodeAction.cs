using _3S.CoDeSys.AlarmConfigurationEditors.AlarmGroup.TableModels;
using _3S.CoDeSys.AlarmConfigurationObjects;
using _3S.CoDeSys.Core.Objects;

namespace _3S.CoDeSys.AlarmConfigurationEditors.AlarmGroup.Actions.Alarm;

internal sealed class ChangeAlarmLatchVariableTreeTableNodeAction : AbstractAlarmTreeTableNodeAction, IUndoableAction
{
	private string _stNewLatchVariable;

	private string _stOldLatchVariable;

	private byte _byWhichLatchVar;

	public string Description => string.Format(Strings.ChangeAlarmLatchVariableAction_Description, _byWhichLatchVar, _stOldLatchVariable, _stNewLatchVariable);

	internal static IUndoableAction CreateAction(AlarmTreeTableNode node, int iCol, object value, byte byWhichLatchVar, IAlarmGroupObjectModel alarmGroupObjectModel, IAlarmGroupObjectEditorModelListener alarmGroupObjectEditorModelListener)
	{
		IUndoableAction result = null;
		string text = value as string;
		string text2 = null;
		bool flag = true;
		IAlarm alarm = node.Alarm;
		IAlarm3 val = (IAlarm3)(object)((alarm is IAlarm3) ? alarm : null);
		if (val == null)
		{
			switch (byWhichLatchVar)
			{
			case 1:
				text2 = node.Alarm.LatchVariable1;
				break;
			case 2:
				text2 = node.Alarm.LatchVariable2;
				break;
			default:
				flag = false;
				break;
			}
		}
		else if (byWhichLatchVar <= val.CountLatchVariables)
		{
			text2 = val.GetLatchVariable((int)byWhichLatchVar);
		}
		else
		{
			flag = false;
		}
		if (flag && ((!string.IsNullOrEmpty(text2) && string.IsNullOrEmpty(text)) || (string.IsNullOrEmpty(text2) && !string.IsNullOrEmpty(text)) || (!string.IsNullOrEmpty(text2) && !string.IsNullOrEmpty(text) && !text.Equals(text2))) && alarmGroupObjectModel.AlarmGroupObjectToModify != null)
		{
			result = (IUndoableAction)(object)new ChangeAlarmLatchVariableTreeTableNodeAction(node, iCol, text2, text, byWhichLatchVar, alarmGroupObjectModel, alarmGroupObjectEditorModelListener);
		}
		return result;
	}

	private ChangeAlarmLatchVariableTreeTableNodeAction(AlarmTreeTableNode node, int iCol, string stOldLatchVariable, string stNewLatchVariable, byte byWhichLatchVar, IAlarmGroupObjectModel alarmGroupObjectModel, IAlarmGroupObjectEditorModelListener alarmGroupObjectEditorModelListener)
		: base(node, iCol, alarmGroupObjectModel, alarmGroupObjectEditorModelListener)
	{
		_stNewLatchVariable = stNewLatchVariable;
		_stOldLatchVariable = stOldLatchVariable;
		_byWhichLatchVar = byWhichLatchVar;
	}

	public object Undo()
	{
		//IL_0007: Unknown result type (might be due to invalid IL or missing references)
		return SetLatchVariable(_stOldLatchVariable);
	}

	public object Redo()
	{
		//IL_0007: Unknown result type (might be due to invalid IL or missing references)
		return SetLatchVariable(_stNewLatchVariable);
	}

	private EditorPosition SetLatchVariable(string stLatchVariable)
	{
		//IL_0052: Unknown result type (might be due to invalid IL or missing references)
		SetLatchVariable(stLatchVariable, _node.Alarm);
		IAlarm alarm = _alarmGroupObjectModel.AlarmGroupObjectToModify.GetAlarm(_node.Alarm.ID);
		SetLatchVariable(stLatchVariable, alarm);
		_alarmGroupObjectModel.AlarmTreeTableModel.RaiseChanged(_node);
		return base.EditorPosition;
	}

	private void SetLatchVariable(string stLatchVariable, IAlarm alarm)
	{
		IAlarm3 val = (IAlarm3)(object)((alarm is IAlarm3) ? alarm : null);
		if (val == null)
		{
			switch (_byWhichLatchVar)
			{
			case 1:
				alarm.LatchVariable1 = stLatchVariable;
				break;
			case 2:
				alarm.LatchVariable2 = stLatchVariable;
				break;
			}
		}
		else
		{
			val.SetLatchVariable((int)_byWhichLatchVar, stLatchVariable);
		}
	}
}
