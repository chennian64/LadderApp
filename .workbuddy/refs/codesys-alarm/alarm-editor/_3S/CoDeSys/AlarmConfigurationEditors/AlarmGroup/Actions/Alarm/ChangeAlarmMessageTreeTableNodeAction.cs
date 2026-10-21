using _3S.CoDeSys.AlarmConfigurationEditors.AlarmGroup.TableModels;
using _3S.CoDeSys.AlarmConfigurationEditors.AlarmGroup.Textlist;
using _3S.CoDeSys.Core.Objects;

namespace _3S.CoDeSys.AlarmConfigurationEditors.AlarmGroup.Actions.Alarm;

internal sealed class ChangeAlarmMessageTreeTableNodeAction : AbstractAlarmTreeTableNodeAction, IUndoableAction
{
	private TextListRowState _textListRowState;

	private string _stID;

	private string _stOldMessage;

	private string _stNewMessage;

	public string Description
	{
		get
		{
			string text = _stOldMessage;
			if (text == null)
			{
				text = string.Empty;
			}
			return string.Format(Strings.ChangeAlarmMessageTreeTableNodeAction_Description, text, _stNewMessage);
		}
	}

	internal static IUndoableAction CreateAction(AlarmTreeTableNode node, int iCol, object value, IAlarmGroupObjectModel alarmGroupObjectModel, IAlarmGroupObjectEditorModelListener alarmGroupObjectEditorModelListener)
	{
		IUndoableAction result = null;
		string stID = null;
		string text = null;
		string text2 = null;
		TextListRowState textListRowState = TextListRowState.Existing;
		bool flag = false;
		if (value is ITextListRowAdapter textListRowAdapter)
		{
			stID = node.Alarm.ID;
			text2 = textListRowAdapter.Default;
			textListRowState = textListRowAdapter.State;
			switch (textListRowAdapter.State)
			{
			case TextListRowState.CreatedNew:
				flag = true;
				break;
			case TextListRowState.Modified:
				text = alarmGroupObjectModel.TextListAdapter.GetText(stID).Default;
				flag = true;
				break;
			}
		}
		if (flag && ((text == null && text2 != null) || (text != null && text2 == null) || (text != null && text2 != null && !text2.Equals(text))) && alarmGroupObjectModel.AlarmGroupObjectToModify != null)
		{
			result = (IUndoableAction)(object)new ChangeAlarmMessageTreeTableNodeAction(node, iCol, stID, text, text2, textListRowState, alarmGroupObjectModel, alarmGroupObjectEditorModelListener);
		}
		return result;
	}

	private ChangeAlarmMessageTreeTableNodeAction(AlarmTreeTableNode node, int iCol, string stID, string stOldMessage, string stNewMessage, TextListRowState textListRowState, IAlarmGroupObjectModel alarmGroupObjectModel, IAlarmGroupObjectEditorModelListener alarmGroupObjectEditorModelListener)
		: base(node, iCol, alarmGroupObjectModel, alarmGroupObjectEditorModelListener)
	{
		_stID = stID;
		_stOldMessage = stOldMessage;
		_stNewMessage = stNewMessage;
		_textListRowState = textListRowState;
	}

	public object Undo()
	{
		//IL_0062: Unknown result type (might be due to invalid IL or missing references)
		try
		{
			switch (_textListRowState)
			{
			case TextListRowState.CreatedNew:
				_alarmGroupObjectModel.TextListAdapter.RemoveId(_stID);
				break;
			case TextListRowState.Modified:
				_alarmGroupObjectModel.TextListAdapter.SetText(_stID, _stOldMessage);
				break;
			}
			_alarmGroupObjectModel.AlarmTreeTableModel.RaiseChanged(_node);
		}
		catch (NonEditableTextListException)
		{
		}
		return base.EditorPosition;
	}

	public object Redo()
	{
		//IL_0038: Unknown result type (might be due to invalid IL or missing references)
		try
		{
			_alarmGroupObjectModel.TextListAdapter.SetText(_stID, _stNewMessage);
			_alarmGroupObjectModel.AlarmTreeTableModel.RaiseChanged(_node);
		}
		catch (NonEditableTextListException)
		{
		}
		return base.EditorPosition;
	}
}
