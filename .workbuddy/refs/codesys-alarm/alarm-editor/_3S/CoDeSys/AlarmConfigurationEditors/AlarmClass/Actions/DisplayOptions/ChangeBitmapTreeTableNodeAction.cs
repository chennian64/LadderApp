using _3S.CoDeSys.AlarmConfigurationEditors.AlarmClass.TableModels;
using _3S.CoDeSys.AlarmConfigurationObjects;
using _3S.CoDeSys.Core.Objects;

namespace _3S.CoDeSys.AlarmConfigurationEditors.AlarmClass.Actions.DisplayOptions;

internal sealed class ChangeBitmapTreeTableNodeAction : AbstractDisplayOptionsTreeTableNodeAction, IUndoableAction
{
	private string _stOldImageID;

	private string _stNewImageID;

	public string Description => string.Format(Strings.ChangeBitmapTreeTableNodeAction_Description, _stOldImageID, _stNewImageID);

	internal ChangeBitmapTreeTableNodeAction(DisplayOptionsTreeTableNode node, int iRow, int iCol, object value, IAlarmClassObjectModel alarmClassObjectModel, IAlarmClassObjectEditorModelListener alarmClassObjectEditorModelListener)
		: base(node, iRow, iCol, value, alarmClassObjectModel, alarmClassObjectEditorModelListener)
	{
		_stOldImageID = base.DisplayOptionsToStore.BitmapID;
		if (value == null)
		{
			_bUndoRedoPossible = true;
		}
		else if (value is string)
		{
			_stNewImageID = (string)value;
			_bUndoRedoPossible = true;
		}
	}

	public object Undo()
	{
		//IL_0007: Unknown result type (might be due to invalid IL or missing references)
		return SetImageID(_stOldImageID);
	}

	public object Redo()
	{
		//IL_0007: Unknown result type (might be due to invalid IL or missing references)
		return SetImageID(_stNewImageID);
	}

	private EditorPosition SetImageID(string stImageID)
	{
		//IL_0039: Unknown result type (might be due to invalid IL or missing references)
		if (_bUndoRedoPossible)
		{
			IDisplayOptions displayOptionsInNode = base.DisplayOptionsInNode;
			IDisplayOptions displayOptionsToStore = base.DisplayOptionsToStore;
			displayOptionsInNode.BitmapID = stImageID;
			displayOptionsToStore.BitmapID = stImageID;
			_alarmClassObjectModel.DisplayOptionsTreeTableModel.RaiseChanged(_node);
		}
		return _editorPosition;
	}
}
