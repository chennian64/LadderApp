using _3S.CoDeSys.AlarmConfigurationEditors.AlarmClass.TableModels;
using _3S.CoDeSys.AlarmConfigurationObjects;
using _3S.CoDeSys.Core.Objects;

namespace _3S.CoDeSys.AlarmConfigurationEditors.AlarmClass.Actions.DisplayOptions;

internal sealed class ChangeTransparentColorTreeTableNodeAction : AbstractColorTreeTableNodeAction, IUndoableAction
{
	public string Description => string.Format(Strings.ChangeTransparentColorTreeTableNodeAction_Description, _oldColor, _newColor);

	internal ChangeTransparentColorTreeTableNodeAction(DisplayOptionsTreeTableNode node, int iRow, int iCol, object value, IAlarmClassObjectModel alarmClassObjectModel, IAlarmClassObjectEditorModelListener alarmClassObjectEditorModelListener)
		: base(node, iRow, iCol, value, alarmClassObjectModel, alarmClassObjectEditorModelListener)
	{
		_oldColor = base.DisplayOptionsToStore.TransparentColor;
	}

	public object Undo()
	{
		//IL_0007: Unknown result type (might be due to invalid IL or missing references)
		return SetTransparentColor(_oldColor);
	}

	public object Redo()
	{
		//IL_0007: Unknown result type (might be due to invalid IL or missing references)
		return SetTransparentColor(_newColor);
	}

	private EditorPosition SetTransparentColor(INullableColor color)
	{
		//IL_0039: Unknown result type (might be due to invalid IL or missing references)
		if (_bUndoRedoPossible)
		{
			IDisplayOptions displayOptionsInNode = base.DisplayOptionsInNode;
			IDisplayOptions displayOptionsToStore = base.DisplayOptionsToStore;
			displayOptionsInNode.TransparentColor = color;
			displayOptionsToStore.TransparentColor = color;
			_alarmClassObjectModel.DisplayOptionsTreeTableModel.RaiseChanged(_node);
		}
		return _editorPosition;
	}
}
