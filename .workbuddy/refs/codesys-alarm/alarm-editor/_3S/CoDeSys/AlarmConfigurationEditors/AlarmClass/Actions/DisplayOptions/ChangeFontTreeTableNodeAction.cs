using System.Drawing;
using _3S.CoDeSys.AlarmConfigurationEditors.AlarmClass.TableModels;
using _3S.CoDeSys.AlarmConfigurationEditors.Common;
using _3S.CoDeSys.AlarmConfigurationObjects;
using _3S.CoDeSys.Controls.Controls;
using _3S.CoDeSys.Core.Objects;

namespace _3S.CoDeSys.AlarmConfigurationEditors.AlarmClass.Actions.DisplayOptions;

internal sealed class ChangeFontTreeTableNodeAction : AbstractDisplayOptionsTreeTableNodeAction, IUndoableAction
{
	private string _stOldFontName;

	private float _fOldFontSize;

	private FontStyleFlags _oldFontStyleFlags;

	private Color _oldFontColor;

	private string _stNewFontName;

	private float _fNewFontSize;

	private FontStyleFlags _newFontStyleFlags;

	private Color _newFontColor;

	public string Description => string.Format(Strings.ChangeFontTreeTableNodeAction_Description, _stOldFontName, _stNewFontName);

	internal ChangeFontTreeTableNodeAction(DisplayOptionsTreeTableNode node, int iRow, int iCol, object value, IAlarmClassObjectModel alarmClassObjectModel, IAlarmClassObjectEditorModelListener alarmClassObjectEditorModelListener)
		: base(node, iRow, iCol, value, alarmClassObjectModel, alarmClassObjectEditorModelListener)
	{
		//IL_0027: Unknown result type (might be due to invalid IL or missing references)
		//IL_00dd: Unknown result type (might be due to invalid IL or missing references)
		//IL_00e2: Unknown result type (might be due to invalid IL or missing references)
		//IL_0097: Unknown result type (might be due to invalid IL or missing references)
		//IL_009c: Unknown result type (might be due to invalid IL or missing references)
		if (value == null)
		{
			_stNewFontName = null;
			_fNewFontSize = 0f;
			_newFontStyleFlags = (FontStyleFlags)0;
			_newFontColor = Color.Black;
			_bUndoRedoPossible = true;
		}
		else if (value is ColorFont)
		{
			ColorFont colorFont = (ColorFont)value;
			if (colorFont.Font != null)
			{
				Font font = colorFont.Font;
				_stNewFontName = font.Name;
				if (font.Unit == GraphicsUnit.Point)
				{
					_fNewFontSize = Utils.FontSizePt2Px(font.Size);
				}
				else
				{
					_fNewFontSize = font.Size;
				}
				_newFontStyleFlags = GetFontFlags(font);
				_newFontColor = colorFont.Color;
				_bUndoRedoPossible = true;
			}
		}
		if (_bUndoRedoPossible)
		{
			IDisplayOptions displayOptionsToStore = base.DisplayOptionsToStore;
			_stOldFontName = displayOptionsToStore.FontName;
			_fOldFontSize = displayOptionsToStore.FontSize;
			_oldFontStyleFlags = displayOptionsToStore.Style;
			_oldFontColor = displayOptionsToStore.FontColor;
		}
	}

	public object Undo()
	{
		//IL_008e: Unknown result type (might be due to invalid IL or missing references)
		//IL_004a: Unknown result type (might be due to invalid IL or missing references)
		//IL_0056: Unknown result type (might be due to invalid IL or missing references)
		if (_bUndoRedoPossible)
		{
			IDisplayOptions displayOptionsInNode = base.DisplayOptionsInNode;
			IDisplayOptions displayOptionsToStore = base.DisplayOptionsToStore;
			displayOptionsInNode.FontName = _stOldFontName;
			displayOptionsToStore.FontName = _stOldFontName;
			displayOptionsInNode.FontSize = _fOldFontSize;
			displayOptionsToStore.FontSize = _fOldFontSize;
			displayOptionsInNode.Style = _oldFontStyleFlags;
			displayOptionsToStore.Style = _oldFontStyleFlags;
			displayOptionsInNode.FontColor = _oldFontColor;
			displayOptionsToStore.FontColor = _oldFontColor;
			_alarmClassObjectModel.DisplayOptionsTreeTableModel.RaiseChanged(_node);
		}
		return _editorPosition;
	}

	public object Redo()
	{
		//IL_008e: Unknown result type (might be due to invalid IL or missing references)
		//IL_004a: Unknown result type (might be due to invalid IL or missing references)
		//IL_0056: Unknown result type (might be due to invalid IL or missing references)
		if (_bUndoRedoPossible)
		{
			IDisplayOptions displayOptionsInNode = base.DisplayOptionsInNode;
			IDisplayOptions displayOptionsToStore = base.DisplayOptionsToStore;
			displayOptionsInNode.FontName = _stNewFontName;
			displayOptionsToStore.FontName = _stNewFontName;
			displayOptionsInNode.FontSize = _fNewFontSize;
			displayOptionsToStore.FontSize = _fNewFontSize;
			displayOptionsInNode.Style = _newFontStyleFlags;
			displayOptionsToStore.Style = _newFontStyleFlags;
			displayOptionsInNode.FontColor = _newFontColor;
			displayOptionsToStore.FontColor = _newFontColor;
			_alarmClassObjectModel.DisplayOptionsTreeTableModel.RaiseChanged(_node);
		}
		return _editorPosition;
	}

	private FontStyleFlags GetFontFlags(Font font)
	{
		ushort num = 0;
		if (font.Italic)
		{
			num = (ushort)(num | 1u);
		}
		if (font.Bold)
		{
			num = (ushort)(num | 2u);
		}
		if (font.Underline)
		{
			num = (ushort)(num | 4u);
		}
		if (font.Strikeout)
		{
			num = (ushort)(num | 8u);
		}
		return (FontStyleFlags)num;
	}
}
