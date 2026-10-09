#define DEBUG
using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.Drawing;
using System.Windows.Forms;
using _3S.CoDeSys.BasicNWLEditor;
using _3S.CoDeSys.Controls.Controls;
using _3S.CoDeSys.Core;
using _3S.CoDeSys.Core.LanguageModel;
using _3S.CoDeSys.Core.Objects;
using _3S.CoDeSys.IECTextEditor;
using _3S.CoDeSys.NWLEditor.EditorCommon;
using _3S.CoDeSys.NWLObject;
using _3S.CoDeSys.OnlineUI;
using _3S.CoDeSys.STObject;

namespace _3S.CoDeSys.NWLEditor;

internal class NWLSTSnippetCell : NWLTextCell, IDisposable
{
	private STSnippetControl _stSnippetControl;

	private Guid _guidObject;

	private ISTImplementationObject _implObj;

	private ISTImplementationObject _impObjBackup;

	private STSnippetControlState _controlState;

	private bool _bToggledByUser;

	private Icon _icon;

	private int _nCurrentControlLineCount = -1;

	private IUniqueIdGenerator _idGenerator;

	private static readonly Guid GUID_AUTODECLARECOMMAND = new Guid("{A0D49995-418D-4935-BF03-7803E7D1EC06}");

	protected override IList<long> AssociatedPositions
	{
		get
		{
			if (_implObj == null)
			{
				return null;
			}
			return Common.CellAffectedPositions(this);
		}
	}

	public ISTImplementationObject STImplementationObject
	{
		get
		{
			return _implObj;
		}
		set
		{
			_implObj = value;
		}
	}

	private Rectangle PlusMinusBounds
	{
		get
		{
			Point location = base.AbsoluteBounds.Location;
			return new Rectangle(location.X - 13, location.Y, 9, 9);
		}
	}

	internal STSnippetControlState SnippetControlState => _controlState;

	internal bool ToggledByUser => _bToggledByUser;

	public override Rectangle DisplayRectangle => new Rectangle(0, 0, base.Width, base.Height);

	internal STSnippetControl STSnippetControl => _stSnippetControl;

	public override Size PreferredSize
	{
		get
		{
			if (_stSnippetControl != null)
			{
				SizeF sizeF = _stSnippetControl.CreateGraphics().MeasureString(_stSnippetControl.STContent, base.Font, 32767, _format);
				_ = sizeF.ToSize().Width;
				sizeF.Width += 10f;
				return sizeF.ToSize();
			}
			return Size.Empty;
		}
	}

	public NWLSTSnippetCell(Guid guidObject, ISTImplementationObject implObj, IUniqueIdGenerator idGenerator)
	{
		_guidObject = guidObject;
		_alignment = StringAlignment.Near;
		_implObj = implObj;
		_bIgnoreStringFormat = true;
		Debug.Assert(idGenerator != null);
		_idGenerator = idGenerator;
		_controlState = STSnippetControlState.None;
	}

	private void InitSnippetControl(bool bIncludeEvents)
	{
		if (!base.IsInEditMode || _stSnippetControl == null || _stSnippetControl.IsDisposed)
		{
			if (_stSnippetControl != null)
			{
				_stSnippetControl.TextChanged -= OnStSnippetControlTextChanged;
				_stSnippetControl.KeyDown -= OnStSnippetControlKeyDown;
				_stSnippetControl.Dispose();
				_stSnippetControl = null;
			}
			_stSnippetControl = new STSnippetControl(_guidObject, _implObj, _idGenerator, (base.Control.Parent as NWLEditor).Adapter.IsLocalizationActive);
			_nCurrentControlLineCount = -1;
			if (bIncludeEvents)
			{
				_stSnippetControl.TextChanged += OnStSnippetControlTextChanged;
				_stSnippetControl.KeyDown += OnStSnippetControlKeyDown;
			}
		}
	}

	protected override void OnPaintCellLayer(PaintEventArgs e)
	{
		//IL_0034: Unknown result type (might be due to invalid IL or missing references)
		base.OnPaintCellLayer(e);
		GfxEdControl control = base.Control;
		if (_stSnippetControl != null && control.Parent is NWLEditor && ((NWLEditor)control.Parent).OnlineState.InstancePath != null)
		{
			if (_controlState == STSnippetControlState.Collapsed)
			{
				_icon = Icons.Plus;
			}
			else if (_controlState == STSnippetControlState.Expanded)
			{
				_icon = Icons.Minus;
			}
			Rectangle plusMinusBounds = PlusMinusBounds;
			if (_icon != null)
			{
				e.Graphics.DrawIcon(_icon, plusMinusBounds.Left + (plusMinusBounds.Width - 9) / 2, plusMinusBounds.Top + (plusMinusBounds.Height - 9) / 2);
			}
		}
		else
		{
			_icon = null;
		}
	}

	private void OnCommandExecuted(object sender, CommandExecutedEventArgs e)
	{
		if (_stSnippetControl != null && ((IEditor)_stSnippetControl.Editor).ProjectHandle == ((IEngine)APEnvironment.Engine).Frame.EditorViewInFront.Editor.ProjectHandle && ((IEditor)_stSnippetControl.Editor).ObjectGuid == ((IEngine)APEnvironment.Engine).Frame.EditorViewInFront.Editor.ObjectGuid && ((AbstractCommandExecutionEventArgs)e).CommandGuid == GUID_AUTODECLARECOMMAND)
		{
			(base.Control.Parent as NWLEditor).DuringAutoDeclare = false;
			base.Control.FocusChanged += OnControlFocusChanged;
		}
	}

	private void OnCommandExecuting(object sender, CommandExecutingEventArgs e)
	{
		if (_stSnippetControl != null && ((IEditor)_stSnippetControl.Editor).ProjectHandle == ((IEngine)APEnvironment.Engine).Frame.EditorViewInFront.Editor.ProjectHandle && ((IEditor)_stSnippetControl.Editor).ObjectGuid == ((IEngine)APEnvironment.Engine).Frame.EditorViewInFront.Editor.ObjectGuid && ((AbstractCommandExecutionEventArgs)e).CommandGuid == GUID_AUTODECLARECOMMAND)
		{
			PutLanguageModel();
			(base.Control.Parent as NWLEditor).DuringAutoDeclare = true;
			base.Control.FocusChanged -= OnControlFocusChanged;
		}
	}

	private void OnControlMouseDown(object sender, MouseEventArgs e)
	{
		if (_icon != null && base.Control.RectangleToControl(PlusMinusBounds).Contains(e.Location))
		{
			ToggleSnippetControl(bByUser: true);
		}
	}

	internal void ToggleSnippetControl()
	{
		ToggleSnippetControl(bByUser: false);
	}

	private void ToggleSnippetControl(bool bByUser)
	{
		if (_stSnippetControl != null)
		{
			if (!_bToggledByUser)
			{
				_bToggledByUser = bByUser;
			}
			if (_controlState != STSnippetControlState.Expanded)
			{
				_controlState = STSnippetControlState.Expanded;
				_stSnippetControl.Visible = true;
				base.IsInEditMode = true;
			}
			else
			{
				_controlState = STSnippetControlState.Collapsed;
				_bToggledByUser = false;
				_stSnippetControl.Visible = false;
				base.IsInEditMode = false;
			}
		}
	}

	public override void GetLineByPosition(long nPosition, out int nLine, out int nLineStartOffset)
	{
		nLineStartOffset = -1;
		InitSnippetControl(bIncludeEvents: false);
		nLine = _implObj.TextDocument.FindLineById(nPosition);
		if (_implObj.TextDocument.GetLineText(nLine).StartsWith("\t"))
		{
			nLineStartOffset = _implObj.TextDocument.GetLineStartOffset(nLine);
		}
	}

	public override bool BeginEdit()
	{
		//IL_00fd: Unknown result type (might be due to invalid IL or missing references)
		//IL_0107: Expected O, but got Unknown
		//IL_007b: Unknown result type (might be due to invalid IL or missing references)
		//IL_009b: Unknown result type (might be due to invalid IL or missing references)
		//IL_00bb: Unknown result type (might be due to invalid IL or missing references)
		//IL_00db: Unknown result type (might be due to invalid IL or missing references)
		if (base.Attributes == Attrs.Comment || base.IsInEditMode)
		{
			return false;
		}
		if (_controlState != STSnippetControlState.None)
		{
			ToggleSnippetControl(bByUser: true);
			return true;
		}
		if (base.Control.Parent is NWLEditor)
		{
			((NWLEditor)base.Control.Parent).SuppressUpdate = true;
			base.Control.AutoScroll = false;
		}
		if (((IEngine)APEnvironment.Engine).CommandManager is ICommandManager7)
		{
			((ICommandManager3)(ICommandManager7)((IEngine)APEnvironment.Engine).CommandManager).CommandExecuting -= OnCommandExecuting;
			((ICommandManager3)(ICommandManager7)((IEngine)APEnvironment.Engine).CommandManager).CommandExecuted -= OnCommandExecuted;
			((ICommandManager3)(ICommandManager7)((IEngine)APEnvironment.Engine).CommandManager).CommandExecuting += OnCommandExecuting;
			((ICommandManager3)(ICommandManager7)((IEngine)APEnvironment.Engine).CommandManager).CommandExecuted += OnCommandExecuted;
		}
		((IObjectManager)APEnvironment.ObjectMgr).ObjectModified += new ObjectModifiedEventHandler(OnObjectModified);
		InitSnippetControl(bIncludeEvents: true);
		_stSnippetControl.Location = GetLocation(base.AbsoluteBounds);
		base.Control.Controls.Add(_stSnippetControl);
		_stSnippetControl.Select();
		base.Control.FocusChanged += OnControlFocusChanged;
		_stSnippetControl.Focus();
		ref ISTImplementationObject impObjBackup = ref _impObjBackup;
		object obj = ((ICloneable)_implObj).Clone();
		impObjBackup = (ISTImplementationObject)((obj is ISTImplementationObject) ? obj : null);
		base.IsInEditMode = true;
		_controlState = STSnippetControlState.None;
		(base.Control.Parent as NWLEditor).Adapter.RegisterSTControl(this);
		return true;
	}

	private Point GetLocation(Rectangle boundsCell)
	{
		Point point = boundsCell.Location.Scale(base.Control.ZoomFactor);
		Rectangle absoluteBounds = base.Control.Cells[base.Control.Cells.Count - 1].AbsoluteBounds;
		Rectangle rect = new Rectangle(0, 0, absoluteBounds.Right, absoluteBounds.Bottom);
		rect = rect.Scale(base.Control.ZoomFactor);
		Rectangle rect2 = new Rectangle(point, _stSnippetControl.Size);
		int num = 0;
		if (!rect.Contains(rect2))
		{
			num = rect.Bottom - rect2.Bottom;
		}
		if (num < 0 && point.Y + num > 0)
		{
			point.Offset(0, num);
		}
		return point;
	}

	private void OnObjectModified(object sender, ObjectModifiedEventArgs e)
	{
		if (_stSnippetControl == null || e.ProjectHandle != ((IEditor)_stSnippetControl.Editor).ProjectHandle || !(e.ObjectGuid == ((IEditor)_stSnippetControl.Editor).ObjectGuid))
		{
			return;
		}
		INWLImplementationObject implementationObject = (base.Control.Parent as NWLEditor).GetImplementationObject(bToModify: false);
		if (base.Parent is NWLBoxCell)
		{
			long getItemId = ((NWLBoxCell)base.Parent).GetItemId;
			INWLItem val = Common.FindItem(implementationObject, getItemId);
			if (val is IBoxTreeBox7 && ((IBoxTreeBox7)((val is IBoxTreeBox7) ? val : null)).STSnippet != null)
			{
				_implObj = ((IBoxTreeBox7)((val is IBoxTreeBox7) ? val : null)).STSnippet.Snippet;
				_stSnippetControl.UpdateImplementation(_implObj);
			}
		}
	}

	public STSnippetControl InitWithOnlineState(OnlineState onlineState)
	{
		//IL_0000: Unknown result type (might be due to invalid IL or missing references)
		//IL_00df: Unknown result type (might be due to invalid IL or missing references)
		//IL_00cf: Unknown result type (might be due to invalid IL or missing references)
		if (onlineState.InstancePath != null && base.Attributes != Attrs.Comment)
		{
			InitSnippetControl(bIncludeEvents: false);
			_stSnippetControl.Location = base.Control.RectangleToControl(base.AbsoluteBounds).Location;
			_stSnippetControl.Size = new Size(_stSnippetControl.PreferredSize.Width, PreferredSize.Height + 2 * SystemInformation.HorizontalScrollBarHeight);
			_stSnippetControl.AutoScroll = false;
			_stSnippetControl.Select();
			_stSnippetControl.Focus();
			_stSnippetControl.Visible = _bToggledByUser;
			if (_stSnippetControl.Editor is IIECTextEditor7)
			{
				((IIECTextEditor7)_stSnippetControl.Editor).DisableImplicitReturn();
			}
			_stSnippetControl.SetOnlineState(onlineState);
			_controlState = (_bToggledByUser ? STSnippetControlState.Expanded : STSnippetControlState.Collapsed);
			base.Control.MouseDown -= OnControlMouseDown;
			base.Control.MouseDown += OnControlMouseDown;
			return _stSnippetControl;
		}
		return null;
	}

	public override bool BeginEdit(int nSelectionStart, int nSelectionLength)
	{
		base.Selected = true;
		return true;
	}

	private void OnStSnippetControlKeyDown(object sender, KeyEventArgs e)
	{
		if (e.Modifiers == Keys.Control && e.KeyCode == Keys.Return)
		{
			EndEdit(bCancel: false);
		}
		else if (e.KeyCode == Keys.Escape)
		{
			EndEdit(bCancel: true);
		}
	}

	private void OnStSnippetControlTextChanged(object sender, EventArgs e)
	{
		if (_stSnippetControl == null)
		{
			return;
		}
		Size preferredSize = PreferredSize;
		if (preferredSize.Width > _stSnippetControl.Width)
		{
			_stSnippetControl.Width = preferredSize.Width;
		}
		if (e is ContentChangedEventArgs)
		{
			if (_nCurrentControlLineCount < 0)
			{
				_nCurrentControlLineCount = _implObj.TextDocument.LineCount;
			}
			else if (_nCurrentControlLineCount > -1 && _nCurrentControlLineCount != _implObj.TextDocument.LineCount)
			{
				PutLanguageModel();
				_nCurrentControlLineCount = _implObj.TextDocument.LineCount;
			}
		}
	}

	private void PutLanguageModel()
	{
		//IL_003e: Unknown result type (might be due to invalid IL or missing references)
		//IL_0049: Expected O, but got Unknown
		IMetaObject objectToRead = ((IObjectManager)APEnvironment.ObjectMgr).GetObjectToRead(((IEditor)_stSnippetControl.Editor).ProjectHandle, ((IEditor)_stSnippetControl.Editor).ObjectGuid);
		try
		{
			if (_stSnippetControl != null)
			{
				((ILanguageModelManager21)APEnvironment.LanguageModelMgr).PutLanguageModel((ILanguageModelProvider)objectToRead.Object, false);
			}
		}
		catch
		{
		}
	}

	private void OnControlFocusChanged(object sender, EventArgs e)
	{
		base.Control.FocusChanged -= OnControlFocusChanged;
		if (!base.Focused)
		{
			EndEdit(bCancel: false);
		}
	}

	public override bool EndEdit(bool bCancel)
	{
		//IL_000e: Unknown result type (might be due to invalid IL or missing references)
		//IL_0018: Expected O, but got Unknown
		//IL_0033: Unknown result type (might be due to invalid IL or missing references)
		//IL_0053: Unknown result type (might be due to invalid IL or missing references)
		string text = null;
		((IObjectManager)APEnvironment.ObjectMgr).ObjectModified -= new ObjectModifiedEventHandler(OnObjectModified);
		if (((IEngine)APEnvironment.Engine).CommandManager is ICommandManager7)
		{
			((ICommandManager3)(ICommandManager7)((IEngine)APEnvironment.Engine).CommandManager).CommandExecuting -= OnCommandExecuting;
			((ICommandManager3)(ICommandManager7)((IEngine)APEnvironment.Engine).CommandManager).CommandExecuted -= OnCommandExecuted;
		}
		if (_stSnippetControl != null && base.Control != null)
		{
			text = _stSnippetControl.STContent;
			base.Control.SuspendLayout();
			base.Control.AutoScroll = false;
			base.Control.FocusChanged -= OnControlFocusChanged;
			base.Control.Controls.Remove(_stSnippetControl);
			base.Control.Focus();
			_stSnippetControl.TextChanged -= OnStSnippetControlTextChanged;
			_stSnippetControl.KeyDown -= OnStSnippetControlKeyDown;
			_stSnippetControl.Dispose();
			_stSnippetControl = null;
			if (!bCancel)
			{
				AfterEditCancelEventArgs afterEditCancelEventArgs = new AfterEditCancelEventArgs(text);
				OnAfterEdit(afterEditCancelEventArgs);
				if (afterEditCancelEventArgs.Cancel)
				{
					BeginEdit();
					return false;
				}
			}
			base.Control.AutoScroll = true;
			base.Control.ResumeLayout();
		}
		if (bCancel)
		{
			if (!base.Text.Equals(Strings.NWLStSnippetCellDefaultText, StringComparison.InvariantCultureIgnoreCase) && _impObjBackup != null)
			{
				_implObj = _impObjBackup;
			}
			else
			{
				_implObj.TextDocument.Text = string.Empty;
			}
		}
		else if (text != null)
		{
			base.Text = text;
		}
		base.IsInEditMode = false;
		if (base.Control.Parent is NWLEditor)
		{
			((NWLEditor)base.Control.Parent).SuppressUpdate = false;
			((NWLEditor)base.Control.Parent).Adapter.UnregisterSTControl(this);
		}
		_impObjBackup = null;
		return true;
	}

	public override bool CanBeginDrag(Point p)
	{
		return false;
	}

	public void Dispose()
	{
		//IL_0091: Unknown result type (might be due to invalid IL or missing references)
		//IL_00b1: Unknown result type (might be due to invalid IL or missing references)
		base.Control.MouseDown -= OnControlMouseDown;
		base.Control.FocusChanged -= OnControlFocusChanged;
		if (_stSnippetControl != null)
		{
			_stSnippetControl.TextChanged -= OnStSnippetControlTextChanged;
			_stSnippetControl.KeyDown -= OnStSnippetControlKeyDown;
			_stSnippetControl.Dispose();
			_stSnippetControl = null;
		}
		if (((IEngine)APEnvironment.Engine).CommandManager is ICommandManager7)
		{
			((ICommandManager3)(ICommandManager7)((IEngine)APEnvironment.Engine).CommandManager).CommandExecuting -= OnCommandExecuting;
			((ICommandManager3)(ICommandManager7)((IEngine)APEnvironment.Engine).CommandManager).CommandExecuted -= OnCommandExecuted;
		}
	}
}
