using System;
using System.Drawing;
using _3S.CoDeSys.Controls.Controls;
using _3S.CoDeSys.NWLObject;
using _3S.CoDeSys.Utilities;

namespace _3S.CoDeSys.NWLEditor;

public abstract class BaseNetworkCommand
{
	protected GfxCell _cell;

	protected NWLDisplayMode _displayMode = (NWLDisplayMode)1;

	private NWLEditor _editor;

	public virtual string Name => "";

	public virtual string OptionalModifierArgument => null;

	public virtual string OptionalNameArgument => null;

	public virtual Pos OptionalPositionArgument => Pos.None;

	public string ToolTipText => Name;

	public Icon LargeIcon => SmallIcon;

	public virtual bool Enabled
	{
		get
		{
			//IL_003b: Unknown result type (might be due to invalid IL or missing references)
			//IL_0040: Unknown result type (might be due to invalid IL or missing references)
			NWLEditor editor = Editor;
			if (editor != null)
			{
				_cell = editor.FocusedCell;
				if (_cell is NWLNavigationConnectorCell)
				{
					_cell = (_cell as NWLNavigationConnectorCell).MainCell;
				}
				_displayMode = editor.View;
				return !editor.IsOnline;
			}
			_cell = null;
			return false;
		}
	}

	public virtual Icon SmallIcon => null;

	public Guid Category => NWLCommandCategory.TypeGuid;

	public GfxCell Cell => _cell;

	public NWLDisplayMode Mode => _displayMode;

	public NWLEditor Editor
	{
		get
		{
			_editor = Common.FocusedNWLEditor;
			return _editor;
		}
	}

	public virtual string[] CreateBatchArguments()
	{
		NWLEditor focusedNWLEditor = Common.FocusedNWLEditor;
		if (focusedNWLEditor != null)
		{
			LList<string> lList = new LList<string>();
			if (OptionalModifierArgument != null)
			{
				lList.Add(OptionalModifierArgument);
			}
			if (OptionalNameArgument != null)
			{
				lList.Add(OptionalNameArgument);
			}
			if (OptionalPositionArgument != 0)
			{
				lList.Add(OptionalPositionArgument.ToString());
			}
			return focusedNWLEditor.GetSelectionAsArgument(lList);
		}
		return new string[0];
	}

	public void ExecuteBatch(string[] arguments)
	{
		NWLEditor focusedNWLEditor = Common.FocusedNWLEditor;
		if (focusedNWLEditor != null)
		{
			focusedNWLEditor.GeneralActionsBeforeCommand();
			ExecuteBatchSpecific(focusedNWLEditor, arguments);
		}
	}

	public virtual void ExecuteBatchSpecific(NWLEditor editor, string[] arguments)
	{
	}

	public virtual bool IsVisible(bool bContextMenu)
	{
		if (bContextMenu)
		{
			if (Common.FocusedNWLEditor != null)
			{
				return Enabled;
			}
			return false;
		}
		return Common.IsEditingNWLObject;
	}

	public void AddedToUI()
	{
	}

	public void RemovedFromUI()
	{
	}
}
