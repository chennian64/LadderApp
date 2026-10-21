using System;
using _3S.CoDeSys.AlarmConfigurationEditors.AlarmGroup.TableModels;
using _3S.CoDeSys.AlarmConfigurationEditors.AlarmGroup.Textlist;
using _3S.CoDeSys.AlarmConfigurationEditors.Common;
using _3S.CoDeSys.AlarmConfigurationObjects;
using _3S.CoDeSys.Core.Objects;

namespace _3S.CoDeSys.AlarmConfigurationEditors.AlarmGroup.Actions.Alarm;

internal sealed class ChangeAlarmIDTreeTableNodeAction : AbstractAlarmTreeTableNodeAction, IUndoableAction
{
	private enum TextListAction
	{
		UseExistingID,
		ChangeExistingID,
		CreateNewID
	}

	private const int DEFAULT_MESSAGE = 0;

	private TextListAction[] _textListActions;

	private string[] _stNewIDs;

	private string[] _stOldIDs;

	public string Description => string.Format(Strings.ChangeAlarmIDTreeTableNodeAction_Description, _stOldIDs, _stNewIDs);

	internal static IUndoableAction CreateAction(AlarmTreeTableNode node, int iCol, object value, IAlarmGroupObjectModel alarmGroupObjectModel, IAlarmGroupObjectEditorModelListener alarmGroupObjectEditorModelListener)
	{
		IUndoableAction result = null;
		int num = alarmGroupObjectModel.CountMessages;
		IAlarm alarm = node.Alarm;
		IAlarm3 val = (IAlarm3)(object)((alarm is IAlarm3) ? alarm : null);
		if (val != null)
		{
			num = Math.Max(num, val.CountMessages);
		}
		string text = value as string;
		string text2 = null;
		string[] array = new string[num];
		array[0] = text;
		string[] array2 = new string[num];
		TextListAction[] array3 = new TextListAction[num];
		array3[0] = TextListAction.ChangeExistingID;
		bool flag = false;
		if (text != null)
		{
			if (!Utils.IsValidAlarmID(text))
			{
				APEnvironment.MessageService.Error(string.Format(Strings.InvalidID_Error, text), string.Empty, (object[])null);
				return null;
			}
			text2 = (array2[0] = node.Alarm.ID);
			if (!text.Equals(text2))
			{
				if (alarmGroupObjectModel.AlarmGroupObjectToRead.GetAlarm(text) == null)
				{
					array2[0] = node.Alarm.ID;
					if (val != null && 1 < val.CountMessages)
					{
						for (int i = 2; i <= val.CountMessages; i++)
						{
							array2[i - 1] = val.GetMessageID(i);
							array[i - 1] = Utils.GetAdditionalTextID(text, i);
						}
					}
					flag = true;
					for (int j = 0; j < num; j++)
					{
						if (alarmGroupObjectModel.TextListAdapter.ContainsId(array2[j]))
						{
							if (alarmGroupObjectModel.TextListAdapter.ContainsId(array[j]))
							{
								array3[j] = TextListAction.UseExistingID;
							}
							else
							{
								array3[j] = TextListAction.ChangeExistingID;
							}
						}
						else if (alarmGroupObjectModel.TextListAdapter.ContainsId(array[j]))
						{
							array3[j] = TextListAction.UseExistingID;
						}
						else
						{
							array3[j] = TextListAction.CreateNewID;
						}
					}
				}
				else
				{
					APEnvironment.MessageService.Error(string.Format(Strings.AlarmIDAlreadyExists_Error, text), string.Empty, (object[])null);
				}
			}
		}
		if (flag && ((text2 == null && text != null) || (text2 != null && text == null) || (text2 != null && text != null && !text2.Equals(text))) && alarmGroupObjectModel.AlarmGroupObjectToModify != null)
		{
			result = (IUndoableAction)(object)new ChangeAlarmIDTreeTableNodeAction(node, iCol, array2, array, array3, alarmGroupObjectModel, alarmGroupObjectEditorModelListener);
		}
		return result;
	}

	private ChangeAlarmIDTreeTableNodeAction(AlarmTreeTableNode node, int iCol, string[] stOldIDs, string[] stNewIDs, TextListAction[] textListActions, IAlarmGroupObjectModel alarmGroupObjectModel, IAlarmGroupObjectEditorModelListener alarmGroupObjectEditorModelListener)
		: base(node, iCol, alarmGroupObjectModel, alarmGroupObjectEditorModelListener)
	{
		_stNewIDs = stNewIDs;
		_stOldIDs = stOldIDs;
		_textListActions = textListActions;
	}

	public object Undo()
	{
		//IL_0158: Unknown result type (might be due to invalid IL or missing references)
		try
		{
			IAlarmGroupObject alarmGroupObjectToModify = _alarmGroupObjectModel.AlarmGroupObjectToModify;
			IAlarm alarm = alarmGroupObjectToModify.GetAlarm(_stNewIDs[0]);
			IAlarm3 val = (IAlarm3)(object)((alarm is IAlarm3) ? alarm : null);
			_node.Alarm.ID = _stOldIDs[0];
			if (alarm != null)
			{
				alarm.ID = _stNewIDs[0];
				alarmGroupObjectToModify.RemoveAlarm(alarm);
				alarm.ID = _stOldIDs[0];
				alarmGroupObjectToModify.AddAlarm(alarm);
			}
			if (val != null)
			{
				for (int i = 2; i <= val.CountMessages; i++)
				{
					val.SetMessageID(i, _stOldIDs[i - 1]);
					_node.SetMessageID(i, _stOldIDs[i - 1]);
				}
			}
			for (int j = 0; j < _textListActions.Length; j++)
			{
				switch (_textListActions[j])
				{
				case TextListAction.ChangeExistingID:
					_alarmGroupObjectModel.TextListAdapter.RenameId(_stNewIDs[j], _stOldIDs[j]);
					break;
				case TextListAction.CreateNewID:
					_alarmGroupObjectModel.TextListAdapter.RemoveId(_stNewIDs[j]);
					break;
				}
			}
			UpdateAlarmIDGenerator();
			UpdateAlarmReferences(_stNewIDs[0], _stOldIDs[0]);
			_alarmGroupObjectModel.AlarmTreeTableModel.RaiseChanged(_node);
		}
		catch (NonEditableTextListException)
		{
		}
		return GetEditorPosition(_stOldIDs[0]);
	}

	public object Redo()
	{
		//IL_0158: Unknown result type (might be due to invalid IL or missing references)
		try
		{
			IAlarmGroupObject alarmGroupObjectToModify = _alarmGroupObjectModel.AlarmGroupObjectToModify;
			IAlarm alarm = alarmGroupObjectToModify.GetAlarm(_stOldIDs[0]);
			IAlarm3 val = (IAlarm3)(object)((alarm is IAlarm3) ? alarm : null);
			_node.Alarm.ID = _stNewIDs[0];
			if (alarm != null)
			{
				alarm.ID = _stOldIDs[0];
				alarmGroupObjectToModify.RemoveAlarm(alarm);
				alarm.ID = _stNewIDs[0];
				alarmGroupObjectToModify.AddAlarm(alarm);
			}
			if (val != null)
			{
				for (int i = 2; i <= val.CountMessages; i++)
				{
					val.SetMessageID(i, _stNewIDs[i - 1]);
					_node.SetMessageID(i, _stNewIDs[i - 1]);
				}
			}
			for (int j = 0; j < _textListActions.Length; j++)
			{
				switch (_textListActions[j])
				{
				case TextListAction.ChangeExistingID:
					_alarmGroupObjectModel.TextListAdapter.RenameId(_stOldIDs[j], _stNewIDs[j]);
					break;
				case TextListAction.CreateNewID:
					_alarmGroupObjectModel.TextListAdapter.AddId(_stNewIDs[j]);
					break;
				}
			}
			UpdateAlarmIDGenerator();
			UpdateAlarmReferences(_stOldIDs[0], _stNewIDs[0]);
			_alarmGroupObjectModel.AlarmTreeTableModel.RaiseChanged(_node);
		}
		catch (NonEditableTextListException)
		{
		}
		return GetEditorPosition(_stNewIDs[0]);
	}

	private void UpdateAlarmReferences(string stOldID, string stNewID)
	{
		AlarmTreeTableNode[] nodes = _alarmGroupObjectModel.AlarmTreeTableModel.Nodes;
		if (nodes != null)
		{
			for (int i = 0; i < nodes.Length; i++)
			{
				IAlarm alarm = nodes[i].Alarm;
				if (alarm != null && stOldID.Equals(alarm.HigherPrioAlarm))
				{
					alarm.HigherPrioAlarm = stNewID;
					_alarmGroupObjectModel.AlarmTreeTableModel.RaiseChanged(nodes[i]);
				}
			}
		}
		IAlarm[] alarms = _alarmGroupObjectModel.AlarmGroupObjectToModify.Alarms;
		if (alarms == null)
		{
			return;
		}
		for (int j = 0; j < alarms.Length; j++)
		{
			if (stOldID.Equals(alarms[j].HigherPrioAlarm))
			{
				alarms[j].HigherPrioAlarm = stNewID;
			}
		}
	}

	private EditorPosition GetEditorPosition(string stID)
	{
		//IL_000f: Unknown result type (might be due to invalid IL or missing references)
		int hashCode = stID.GetHashCode();
		return ((IEditorPositionCalculator)APEnvironment.EditorPositionCalculator).CalculateEditorPosition((EmbeddedSubelement)3, hashCode, (byte)0);
	}
}
