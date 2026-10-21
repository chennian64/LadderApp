using _3S.CoDeSys.AlarmConfigurationEditors.AlarmClass.TableModels;
using _3S.CoDeSys.AlarmConfigurationObjects;
using _3S.CoDeSys.Core.Objects;

namespace _3S.CoDeSys.AlarmConfigurationEditors.AlarmClass.Actions.DisplayOptions;

internal sealed class ChangeTransparentTreeTableNodeAction : AbstractDisplayOptionsTreeTableNodeAction, IUndoableAction
{
	private bool _bOldFlag;

	private bool _bNewFlag;

	public string Description => string.Format(Strings.ChangeTransparentTreeTableNodeAction_Description, _bOldFlag, _bNewFlag);

	internal ChangeTransparentTreeTableNodeAction(DisplayOptionsTreeTableNode node, int iRow, int iCol, object value, IAlarmClassObjectModel alarmClassObjectModel, IAlarmClassObjectEditorModelListener alarmClassObjectEditorModelListener)
		: base(node, iRow, iCol, value, alarmClassObjectModel, alarmClassObjectEditorModelListener)
	{
		_bOldFlag = base.DisplayOptionsToStore.Transparent;
		if (value is bool)
		{
			_bNewFlag = (bool)value;
			_bUndoRedoPossible = true;
		}
	}

	public object Undo()
	{
		//IL_0007: Unknown result type (might be due to invalid IL or missing references)
		return SetTransparentFlag(_bOldFlag);
	}

	public object Redo()
	{
		//IL_0007: Unknown result type (might be due to invalid IL or missing references)
		return SetTransparentFlag(_bNewFlag);
	}

	private EditorPosition SetTransparentFlag(bool bTransparent)
	{
		//IL_0039: Unknown result type (might be due to invalid IL or missing references)
		if (_bUndoRedoPossible)
		{
			IDisplayOptions displayOptionsInNode = base.DisplayOptionsInNode;
			IDisplayOptions displayOptionsToStore = base.DisplayOptionsToStore;
			displayOptionsInNode.Transparent = bTransparent;
			displayOptionsToStore.Transparent = bTransparent;
			_alarmClassObjectModel.DisplayOptionsTreeTableModel.RaiseChanged(_node);
		}
		return _editorPosition;
	}
}
