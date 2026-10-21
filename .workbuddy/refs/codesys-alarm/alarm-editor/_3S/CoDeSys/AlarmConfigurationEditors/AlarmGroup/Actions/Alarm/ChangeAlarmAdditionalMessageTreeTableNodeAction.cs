using _3S.CoDeSys.AlarmConfigurationEditors.AlarmGroup.TableModels;
using _3S.CoDeSys.AlarmConfigurationEditors.AlarmGroup.Textlist;
using _3S.CoDeSys.AlarmConfigurationObjects;
using _3S.CoDeSys.Core.Objects;

namespace _3S.CoDeSys.AlarmConfigurationEditors.AlarmGroup.Actions.Alarm;

internal sealed class ChangeAlarmAdditionalMessageTreeTableNodeAction : AbstractAlarmTreeTableNodeAction, IUndoableAction
{
	private string _stDefaultText;

	private int _iWhichMessage;

	private string _stOldMessageID;

	private string _stOldDefaultText;

	public string Description
	{
		get
		{
			string text = _stOldDefaultText;
			if (text == null)
			{
				text = string.Empty;
			}
			return string.Format(Strings.ChangeAlarmAdditionalMessageTreeTableNodeAction_Description, _iWhichMessage, text, _stDefaultText);
		}
	}

	internal static IUndoableAction CreateAction(AlarmTreeTableNode node, int iCol, int iWhichMessage, object value, IAlarmGroupObjectModel alarmGroupObjectModel, IAlarmGroupObjectEditorModelListener alarmGroupObjectEditorModelListener)
	{
		IUndoableAction result = null;
		string stDefaultText = null;
		string text = null;
		string stOldDefaultText = null;
		IAlarm alarm = node.Alarm;
		IAlarm3 val = (IAlarm3)(object)((alarm is IAlarm3) ? alarm : null);
		if (val != null && value is ITextListRowAdapter)
		{
			ITextListRowAdapter textListRowAdapter = (ITextListRowAdapter)value;
			text = val.GetMessageID(iWhichMessage);
			stDefaultText = textListRowAdapter.Default;
			if (TextListRowState.Modified == textListRowAdapter.State && alarmGroupObjectModel.TextListAdapter.Available)
			{
				ITextListRowAdapter text2 = alarmGroupObjectModel.TextListAdapter.GetText(text);
				if (text2 != null && text2.State == TextListRowState.Existing)
				{
					stOldDefaultText = text2.Default;
				}
			}
		}
		if (alarmGroupObjectModel.AlarmGroupObjectToModify != null)
		{
			result = (IUndoableAction)(object)new ChangeAlarmAdditionalMessageTreeTableNodeAction(node, iCol, iWhichMessage, stDefaultText, text, stOldDefaultText, alarmGroupObjectModel, alarmGroupObjectEditorModelListener);
		}
		return result;
	}

	private ChangeAlarmAdditionalMessageTreeTableNodeAction(AlarmTreeTableNode node, int iCol, int iWhichMessage, string stDefaultText, string stOldMessageID, string stOldDefaultText, IAlarmGroupObjectModel alarmGroupObjectModel, IAlarmGroupObjectEditorModelListener alarmGroupObjectEditorModelListener)
		: base(node, iCol, alarmGroupObjectModel, alarmGroupObjectEditorModelListener)
	{
		_iWhichMessage = iWhichMessage;
		_stDefaultText = stDefaultText;
		_stOldMessageID = stOldMessageID;
		_stOldDefaultText = stOldDefaultText;
	}

	public object Undo()
	{
		//IL_0066: Unknown result type (might be due to invalid IL or missing references)
		try
		{
			IAlarm alarm = _node.Alarm;
			IAlarm3 val = (IAlarm3)(object)((alarm is IAlarm3) ? alarm : null);
			if (val != null && _alarmGroupObjectModel.TextListAdapter.Available)
			{
				string messageID = val.GetMessageID(_iWhichMessage);
				_alarmGroupObjectModel.TextListAdapter.SetText(messageID, _stOldDefaultText);
				_alarmGroupObjectModel.AlarmTreeTableModel.RaiseChanged(_node);
			}
		}
		catch (NonEditableTextListException)
		{
		}
		return base.EditorPosition;
	}

	public object Redo()
	{
		//IL_0066: Unknown result type (might be due to invalid IL or missing references)
		try
		{
			IAlarm alarm = _node.Alarm;
			IAlarm3 val = (IAlarm3)(object)((alarm is IAlarm3) ? alarm : null);
			if (val != null && _alarmGroupObjectModel.TextListAdapter.Available)
			{
				string messageID = val.GetMessageID(_iWhichMessage);
				_alarmGroupObjectModel.TextListAdapter.SetText(messageID, _stDefaultText);
				_alarmGroupObjectModel.AlarmTreeTableModel.RaiseChanged(_node);
			}
		}
		catch (NonEditableTextListException)
		{
		}
		return base.EditorPosition;
	}
}
