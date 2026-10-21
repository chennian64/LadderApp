using _3S.CoDeSys.AlarmConfigurationEditors.AlarmClass.TableModels;
using _3S.CoDeSys.AlarmConfigurationObjects;
using _3S.CoDeSys.Core.Objects;

namespace _3S.CoDeSys.AlarmConfigurationEditors.AlarmClass.Actions.DisplayOptions;

internal sealed class ChangeBackgroundColorTreeTableNodeAction : AbstractColorTreeTableNodeAction, IUndoableAction
{
	public string Description => string.Format(Strings.ChangeBackgroundColorTreeTableNodeAction_Description, _oldColor, _newColor);

	internal ChangeBackgroundColorTreeTableNodeAction(DisplayOptionsTreeTableNode node, int iRow, int iCol, object value, IAlarmClassObjectModel alarmClassObjectModel, IAlarmClassObjectEditorModelListener alarmClassObjectEditorModelListener)
		: base(node, iRow, iCol, value, alarmClassObjectModel, alarmClassObjectEditorModelListener)
	{
		_oldColor = base.DisplayOptionsToStore.BackgroundColor;
	}

	public object Undo()
	{
		//IL_0043: Unknown result type (might be due to invalid IL or missing references)
		if (_bUndoRedoPossible)
		{
			IDisplayOptions displayOptionsInNode = base.DisplayOptionsInNode;
			IDisplayOptions displayOptionsToStore = base.DisplayOptionsToStore;
			displayOptionsInNode.BackgroundColor = _oldColor;
			displayOptionsToStore.BackgroundColor = _oldColor;
			_alarmClassObjectModel.DisplayOptionsTreeTableModel.RaiseChanged(_node);
		}
		return _editorPosition;
	}

	public object Redo()
	{
		//IL_0043: Unknown result type (might be due to invalid IL or missing references)
		if (_bUndoRedoPossible)
		{
			IDisplayOptions displayOptionsInNode = base.DisplayOptionsInNode;
			IDisplayOptions displayOptionsToStore = base.DisplayOptionsToStore;
			displayOptionsInNode.BackgroundColor = _newColor;
			displayOptionsToStore.BackgroundColor = _newColor;
			_alarmClassObjectModel.DisplayOptionsTreeTableModel.RaiseChanged(_node);
		}
		return _editorPosition;
	}
}
