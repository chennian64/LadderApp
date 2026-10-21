using _3S.CoDeSys.AlarmConfigurationEditors.AlarmGroup.Textlist;
using _3S.CoDeSys.AlarmConfigurationObjects;
using _3S.CoDeSys.Core.Objects;
using _3S.CoDeSys.TextList;

namespace _3S.CoDeSys.AlarmConfigurationEditors.AlarmGroup.Actions;

internal sealed class ChangeTextListAction : AbstractAction, IUndoableAction
{
	private ITextListObject _oldTextList;

	private ITextListObject _newTextList;

	public string Description
	{
		get
		{
			string arg = "(none)";
			string arg2 = "(none)";
			if (_oldTextList != null)
			{
				arg = ((IObject)_oldTextList).MetaObject.Name;
			}
			if (_newTextList != null)
			{
				arg2 = ((IObject)_newTextList).MetaObject.Name;
			}
			return string.Format(Strings.ChangeTextListAction_Description, arg, arg2);
		}
	}

	internal ChangeTextListAction(ITextListObject oldTextList, ITextListObject newTextList, IAlarmGroupObjectModel alarmGroupObjectModel, IAlarmGroupObjectEditorModelListener alarmGroupObjectEditorModelListener)
		: base(alarmGroupObjectModel, alarmGroupObjectEditorModelListener)
	{
		_oldTextList = oldTextList;
		_newTextList = newTextList;
	}

	public object Undo()
	{
		//IL_0007: Unknown result type (might be due to invalid IL or missing references)
		return SetTextList(_oldTextList);
	}

	public object Redo()
	{
		//IL_0007: Unknown result type (might be due to invalid IL or missing references)
		return SetTextList(_newTextList);
	}

	private EditorPosition SetTextList(ITextListObject textList)
	{
		//IL_000b: Unknown result type (might be due to invalid IL or missing references)
		((IAlarmGroupObject2)_alarmGroupObjectModel.AlarmGroupObjectToModify).SetTextList(textList);
		DefaultTextListAdapter defaultTextListAdapter = new DefaultTextListAdapter(textList);
		_alarmGroupObjectModel.TextListAdapter = defaultTextListAdapter;
		_alarmGroupObjectEditorModelListener.SetTextListName(defaultTextListAdapter);
		_alarmGroupObjectEditorModelListener.SetTableModel(_alarmGroupObjectModel.AlarmTreeTableModel);
		return (EditorPosition)127;
	}
}
