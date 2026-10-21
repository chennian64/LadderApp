using System.Collections.Generic;
using _3S.CoDeSys.AlarmConfigurationEditors.AlarmGroup.TableModels;
using _3S.CoDeSys.AlarmConfigurationEditors.AlarmGroup.Textlist;
using _3S.CoDeSys.AlarmConfigurationEditors.Common;
using _3S.CoDeSys.AlarmConfigurationObjects;
using _3S.CoDeSys.Core.Objects;

namespace _3S.CoDeSys.AlarmConfigurationEditors.AlarmGroup.Actions.Alarm;

internal sealed class InsertAlarmTreeTableNodeAction : AbstractAction, IUndoableAction
{
	private class InsertedAlarm
	{
		private AlarmTreeTableNode _nodeToInsert;

		private string _stOldID;

		private Dictionary<int, string> _htAdditionalMessageIDs;

		internal AlarmTreeTableNode NodeToInsert => _nodeToInsert;

		internal string OldID
		{
			get
			{
				return _stOldID;
			}
			set
			{
				_stOldID = value;
			}
		}

		internal InsertedAlarm(AlarmTreeTableNode nodeToInsert)
		{
			_nodeToInsert = nodeToInsert;
			_htAdditionalMessageIDs = new Dictionary<int, string>();
		}

		internal void SetOldAdditionalTextID(int iWhichMessage, string stID)
		{
			_htAdditionalMessageIDs.Add(iWhichMessage, stID);
		}

		internal string GetOldAdditionalTextID(int iWhichMessage)
		{
			string value = null;
			_htAdditionalMessageIDs.TryGetValue(iWhichMessage, out value);
			return value;
		}
	}

	private InsertedAlarm[] _alarmsToInsert;

	private int _iInsertPosition;

	private bool _bExactlyOneRowSelected;

	private bool _bDetermineNewIDs;

	private int _iCountLatchVarsToAddInExistingAlarms;

	private int _iCountLatchVarsToAddInPastedAlarms;

	private int _iCountMessageColumnsToAddInPastedAlarms;

	private int _iCountMessageColumnsToDeleteInPastedAlarms;

	private AlarmGroupObjectEditorController _alarmGroupObjectEditorController;

	public string Description => Strings.InsertAlarmTreeTableNodeAction_Description;

	internal InsertAlarmTreeTableNodeAction(IAlarm[] alarms, int iInsertPosition, bool bExactlyOneRowSelected, bool bDetermineNewIDs, AlarmGroupObjectEditorController alarmGroupObjectEditorController, IAlarmGroupObjectEditorModelListener alarmGroupObjectEditorModelListener)
		: base(alarmGroupObjectEditorController, alarmGroupObjectEditorModelListener)
	{
		_alarmGroupObjectEditorController = alarmGroupObjectEditorController;
		_iInsertPosition = iInsertPosition;
		_bExactlyOneRowSelected = bExactlyOneRowSelected;
		_bDetermineNewIDs = bDetermineNewIDs;
		int num = alarms.Length;
		_alarmsToInsert = new InsertedAlarm[num];
		for (int i = 0; i < num; i++)
		{
			AlarmTreeTableNode alarmTreeTableNode = new AlarmTreeTableNode(((IAlarmGroupObjectModel)alarmGroupObjectEditorController).AlarmTreeTableModel, alarmGroupObjectEditorModelListener);
			_alarmsToInsert[i] = new InsertedAlarm(alarmTreeTableNode);
			alarmTreeTableNode.Alarm = alarms[i];
			if (!bDetermineNewIDs)
			{
				continue;
			}
			string text = string.Empty + ((IAlarmGroupObjectModel)alarmGroupObjectEditorController).AlarmIDGenerator.GetNext(true);
			while (((IAlarmGroupObjectModel)alarmGroupObjectEditorController).TextListAdapter.ContainsId(text))
			{
				text = string.Empty + ((IAlarmGroupObjectModel)alarmGroupObjectEditorController).AlarmIDGenerator.GetNext(true);
			}
			_alarmsToInsert[i].OldID = alarms[i].ID;
			alarms[i].ID = text;
			IAlarm obj = alarms[i];
			IAlarm2 val = (IAlarm2)(object)((obj is IAlarm2) ? obj : null);
			if (val != null)
			{
				val.InternalID = 0u;
			}
			IAlarm obj2 = alarms[i];
			IAlarm3 val2 = (IAlarm3)(object)((obj2 is IAlarm3) ? obj2 : null);
			if (val2 == null)
			{
				continue;
			}
			int countMessages = val2.CountMessages;
			if (1 < countMessages)
			{
				for (int j = 2; j <= countMessages; j++)
				{
					string messageID = val2.GetMessageID(j);
					_alarmsToInsert[i].SetOldAdditionalTextID(j, messageID);
					messageID = Utils.GetAdditionalTextID(text, j);
					val2.SetMessageID(j, messageID);
				}
			}
		}
		int num2 = 2;
		int num3 = 1;
		alarms = _alarmGroupObjectModel.AlarmGroupObjectToModify.Alarms;
		if (alarms != null && alarms.Length != 0)
		{
			IAlarm obj3 = alarms[0];
			IAlarm3 val3 = (IAlarm3)(object)((obj3 is IAlarm3) ? obj3 : null);
			if (val3 != null)
			{
				num2 = val3.CountLatchVariables;
				num3 = val3.CountMessages;
			}
		}
		int num4 = 2;
		int num5 = 1;
		if (_alarmsToInsert.Length != 0)
		{
			IAlarm alarm = _alarmsToInsert[0].NodeToInsert.Alarm;
			IAlarm3 val4 = (IAlarm3)(object)((alarm is IAlarm3) ? alarm : null);
			if (val4 != null)
			{
				num4 = val4.CountLatchVariables;
				num5 = val4.CountMessages;
			}
		}
		if (num2 < num4)
		{
			_iCountLatchVarsToAddInExistingAlarms = num4 - num2;
		}
		else if (num2 > num4)
		{
			_iCountLatchVarsToAddInPastedAlarms = num2 - num4;
		}
		if (num3 > num5)
		{
			_iCountMessageColumnsToAddInPastedAlarms = num3 - num5;
		}
		_iCountMessageColumnsToDeleteInPastedAlarms = num5 - num3;
	}

	public object Undo()
	{
		AlarmTreeTableModel alarmTreeTableModel = _alarmGroupObjectModel.AlarmTreeTableModel;
		IAlarm[] array = null;
		try
		{
			_alarmGroupObjectEditorModelListener.BeginUpdate(alarmTreeTableModel);
			int num = _alarmsToInsert.Length;
			for (int i = 0; i < num; i++)
			{
				alarmTreeTableModel.DeleteRow(_iInsertPosition);
				_alarmGroupObjectModel.AlarmGroupObjectToModify.RemoveAlarm(_alarmsToInsert[i].NodeToInsert.Alarm);
				if (!_bDetermineNewIDs)
				{
					continue;
				}
				_alarmGroupObjectModel.TextListAdapter.RemoveId(_alarmsToInsert[i].NodeToInsert.Alarm.ID);
				IAlarm alarm = _alarmsToInsert[i].NodeToInsert.Alarm;
				IAlarm3 val = (IAlarm3)(object)((alarm is IAlarm3) ? alarm : null);
				if (val == null)
				{
					continue;
				}
				int countMessages = val.CountMessages;
				if (1 < countMessages)
				{
					for (int j = 2; j <= countMessages; j++)
					{
						string messageID = val.GetMessageID(j);
						_alarmGroupObjectModel.TextListAdapter.RemoveId(messageID);
					}
				}
			}
			if (_bExactlyOneRowSelected)
			{
				_alarmGroupObjectModel.SelectedAlarmsChanged(new int[1] { _iInsertPosition });
			}
			UpdateAlarmIDGenerator();
			if (0 < _iCountMessageColumnsToAddInPastedAlarms)
			{
				for (int k = 0; k < _alarmsToInsert.Length; k++)
				{
					RemoveMessages(_alarmsToInsert[k].NodeToInsert.Alarm, _iCountMessageColumnsToAddInPastedAlarms);
				}
			}
			if (0 < _iCountLatchVarsToAddInExistingAlarms)
			{
				array = _alarmGroupObjectModel.AlarmGroupObjectToModify.Alarms;
				if (array != null && array.Length != 0)
				{
					for (int l = 0; l < array.Length; l++)
					{
						RemoveLatchVariables(array[l], _iCountLatchVarsToAddInExistingAlarms);
					}
				}
			}
			else if (0 < _iCountLatchVarsToAddInPastedAlarms)
			{
				for (int m = 0; m < _alarmsToInsert.Length; m++)
				{
					RemoveLatchVariables(_alarmsToInsert[m].NodeToInsert.Alarm, _iCountLatchVarsToAddInPastedAlarms);
				}
			}
		}
		finally
		{
			_alarmGroupObjectEditorModelListener.EndUpdate(alarmTreeTableModel);
		}
		array = _alarmGroupObjectModel.AlarmGroupObjectToModify.Alarms;
		_alarmGroupObjectEditorController.CreateAlarmsTableModel(array);
		return (object)(EditorPosition)0;
	}

	public object Redo()
	{
		AlarmTreeTableModel alarmTreeTableModel = _alarmGroupObjectModel.AlarmTreeTableModel;
		IAlarm[] array = null;
		try
		{
			_alarmGroupObjectEditorModelListener.BeginUpdate(alarmTreeTableModel);
			if (0 < _iCountMessageColumnsToDeleteInPastedAlarms)
			{
				for (int i = 0; i < _alarmsToInsert.Length; i++)
				{
					RemoveMessages(_alarmsToInsert[i].NodeToInsert.Alarm, _iCountMessageColumnsToDeleteInPastedAlarms);
				}
			}
			else if (0 < _iCountMessageColumnsToAddInPastedAlarms)
			{
				for (int j = 0; j < _alarmsToInsert.Length; j++)
				{
					AddMessages(_alarmsToInsert[j].NodeToInsert.Alarm, _iCountMessageColumnsToAddInPastedAlarms);
				}
			}
			if (0 < _iCountLatchVarsToAddInExistingAlarms)
			{
				array = _alarmGroupObjectModel.AlarmGroupObjectToModify.Alarms;
				if (array != null && array.Length != 0)
				{
					for (int k = 0; k < array.Length; k++)
					{
						AddLatchVariables(array[k], _iCountLatchVarsToAddInExistingAlarms);
					}
				}
			}
			else if (0 < _iCountLatchVarsToAddInPastedAlarms)
			{
				for (int l = 0; l < _alarmsToInsert.Length; l++)
				{
					AddLatchVariables(_alarmsToInsert[l].NodeToInsert.Alarm, _iCountLatchVarsToAddInPastedAlarms);
				}
			}
			int num = _alarmsToInsert.Length;
			for (int num2 = num - 1; num2 >= 0; num2--)
			{
				alarmTreeTableModel.InsertRow(_alarmsToInsert[num2].NodeToInsert, _iInsertPosition);
				_alarmGroupObjectModel.AlarmGroupObjectToModify.AddAlarm(_alarmsToInsert[num2].NodeToInsert.Alarm);
				if (_bDetermineNewIDs)
				{
					string iD = _alarmsToInsert[num2].NodeToInsert.Alarm.ID;
					_alarmGroupObjectModel.TextListAdapter.AddId(iD);
					ITextListRowAdapter text = _alarmGroupObjectModel.TextListAdapter.GetText(_alarmsToInsert[num2].OldID);
					_alarmGroupObjectModel.TextListAdapter.SetText(iD, text.Default);
					IAlarm alarm = _alarmsToInsert[num2].NodeToInsert.Alarm;
					IAlarm3 val = (IAlarm3)(object)((alarm is IAlarm3) ? alarm : null);
					if (val != null)
					{
						int countMessages = val.CountMessages;
						if (1 < countMessages)
						{
							for (int m = 2; m <= countMessages; m++)
							{
								iD = val.GetMessageID(m);
								string oldAdditionalTextID = _alarmsToInsert[num2].GetOldAdditionalTextID(m);
								_alarmGroupObjectModel.TextListAdapter.AddId(iD);
								if (oldAdditionalTextID != null)
								{
									text = _alarmGroupObjectModel.TextListAdapter.GetText(oldAdditionalTextID);
									_alarmGroupObjectModel.TextListAdapter.SetText(iD, text.Default);
								}
							}
						}
					}
				}
			}
			if (_bExactlyOneRowSelected)
			{
				_alarmGroupObjectModel.SelectedAlarmsChanged(new int[1] { _iInsertPosition + num });
			}
			UpdateAlarmIDGenerator();
		}
		finally
		{
			_alarmGroupObjectEditorModelListener.EndUpdate(alarmTreeTableModel);
		}
		array = _alarmGroupObjectModel.AlarmGroupObjectToModify.Alarms;
		_alarmGroupObjectEditorController.CreateAlarmsTableModel(array);
		return (object)(EditorPosition)0;
	}

	private void AddMessages(IAlarm alarm, int iCountMessagesToAdd)
	{
		IAlarm3 val = (IAlarm3)(object)((alarm is IAlarm3) ? alarm : null);
		if (val != null)
		{
			for (int i = 0; i < iCountMessagesToAdd; i++)
			{
				val.AddMessage();
				int countMessages = val.CountMessages;
				string additionalTextID = Utils.GetAdditionalTextID(alarm, countMessages);
				val.SetMessageID(countMessages, additionalTextID);
			}
		}
	}

	private void AddLatchVariables(IAlarm alarm, int iCountLatchVariablesToAdd)
	{
		IAlarm3 val = (IAlarm3)(object)((alarm is IAlarm3) ? alarm : null);
		if (val != null)
		{
			for (int i = 0; i < iCountLatchVariablesToAdd; i++)
			{
				val.AddLatchVariable();
			}
		}
	}

	private void RemoveMessages(IAlarm alarm, int iCountMessagesToRemove)
	{
		IAlarm3 val = (IAlarm3)(object)((alarm is IAlarm3) ? alarm : null);
		if (val != null)
		{
			for (int i = 0; i < iCountMessagesToRemove; i++)
			{
				val.RemoveMessage(val.CountMessages);
			}
		}
	}

	private void RemoveLatchVariables(IAlarm alarm, int iCountLatchVariablesToRemove)
	{
		IAlarm3 val = (IAlarm3)(object)((alarm is IAlarm3) ? alarm : null);
		if (val != null)
		{
			for (int i = 0; i < iCountLatchVariablesToRemove; i++)
			{
				val.RemoveLatchVariable(val.CountLatchVariables);
			}
		}
	}
}
