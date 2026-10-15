#define DEBUG
using System;
using System.Collections.Generic;
using System.ComponentModel;
using System.Diagnostics;
using System.Drawing;
using System.Linq;
using System.Windows.Forms;
using _3S.CoDeSys.CFCObject;
using _3S.CoDeSys.Controls.Controls;
using _3S.CoDeSys.Core.Objects;
using _3S.CoDeSys.Core.Options;
using _3S.CoDeSys.Core.Views;
using _3S.CoDeSys.Utilities;

namespace _3S.CoDeSys.CFCEditor;

public class CFCViewer : UserControl
{
	private class TmpImplementationObjectProvider : ICFCImplementationObjectProvider
	{
		private ICFCImplementationObject _impl;

		public TmpImplementationObjectProvider(ICFCImplementationObject impl)
		{
			_impl = impl;
		}

		public ICFCImplementationObject GetCFCImplementationObject(IObject obj)
		{
			return _impl;
		}
	}

	private ICFCImplementationObject _implObj;

	private GfxEdAdapter _adapter;

	private CFCEditor _editor;

	private CFCGfxEdControl _gfxEdControl;

	private int _nProjectHandle;

	private Guid _objGuid;

	private bool _bLeft;

	private CFCDiff _cfcDiff;

	private CFCViewer _buddyViewer;

	private LList<ICFCItem> _shadowItemList = new LList<ICFCItem>();

	private IContainer components;

	public IEditorView Editor => (IEditorView)(object)_editor;

	internal GfxEdAdapter Adapter => _adapter;

	public Guid ObjectGuid
	{
		get
		{
			return _objGuid;
		}
		set
		{
			_objGuid = value;
		}
	}

	public int ProjectHandle
	{
		get
		{
			return _nProjectHandle;
		}
		set
		{
			_nProjectHandle = value;
		}
	}

	public Point ScrollPosition
	{
		get
		{
			return _gfxEdControl.AutoScrollPosition;
		}
		set
		{
			_gfxEdControl.AutoScrollPosition = value;
		}
	}

	internal int SelectedElement
	{
		get
		{
			int num = -1;
			if (_gfxEdControl.FocusedCell is CFCCell)
			{
				CFCCell cFCCell = _gfxEdControl.FocusedCell as CFCCell;
				long num2 = -1L;
				if (cFCCell != null && cFCCell is CFCPinCell)
				{
					ICFCItem obj = _adapter.Host.ImplementationObject.Find(cFCCell.ItemId);
					ICFCPin pin = (ICFCPin)(object)((obj is ICFCPin) ? obj : null);
					IList<ICFCConnection> associatedConnections = Common.GetAssociatedConnections(_adapter.Host.ImplementationObject, pin);
					if (associatedConnections != null && associatedConnections.Count == 1)
					{
						num2 = ((ICFCItem)associatedConnections[0]).Id;
					}
				}
				else
				{
					num2 = cFCCell.ItemId;
				}
				if (num2 != -1)
				{
					if (_bLeft)
					{
						num = _cfcDiff.GetLeftDiffIndex(num2);
						if (num == -1)
						{
							num = _cfcDiff.GetRightDiffIndex(num2);
						}
					}
					else
					{
						num = _cfcDiff.GetRightDiffIndex(num2);
						if (num == -1)
						{
							num = _cfcDiff.GetLeftDiffIndex(num2);
						}
					}
				}
			}
			else if (_editor.SelectedPageIds != null && _editor.SelectedPageIds.Count() > 0)
			{
				if (_bLeft)
				{
					num = _cfcDiff.GetLeftDiffIndex(_editor.SelectedPageIds.First());
					if (num == -1)
					{
						num = _cfcDiff.GetRightDiffIndex(_editor.SelectedPageIds.First());
					}
				}
				else
				{
					num = _cfcDiff.GetRightDiffIndex(_editor.SelectedPageIds.First());
					if (num == -1)
					{
						num = _cfcDiff.GetLeftDiffIndex(_editor.SelectedPageIds.First());
					}
				}
			}
			return num;
		}
		set
		{
			_gfxEdControl.DeselectAll();
			if (value > -1)
			{
				ICFCItem val = (_bLeft ? _cfcDiff.GetVirtualLeftItem(value) : _cfcDiff.GetVirtualRightItem(value));
				if (val != null)
				{
					Select(val);
				}
			}
		}
	}

	public event ScrollEventHandler VertScroll;

	public event EventHandler ContentChanged;

	public event SelectedPageIdChangedEventHandler SelectedPageIdChanged;

	public CFCViewer(bool bLeft)
	{
		_bLeft = bLeft;
		InitializeComponent();
		InitializeGfxControl();
	}

	private void InitializeGfxControl()
	{
		_gfxEdControl = new CFCGfxEdControl();
		_gfxEdControl.AllowDrop = true;
		_gfxEdControl.AutoScroll = true;
		_gfxEdControl.AutoScrollMinSize = new Size(32, 32);
		_gfxEdControl.AutoUpdateCanvasSize = true;
		_gfxEdControl.BackColor = SystemColors.Window;
		_gfxEdControl.CanvasSize = new Size(32, 32);
		_gfxEdControl.CellSelectionHandler = null;
		_gfxEdControl.CenterPoint = new Point(190, 165);
		_gfxEdControl.DanglingCellsArea = null;
		_gfxEdControl.Dock = DockStyle.Fill;
		_gfxEdControl.FilterRect = null;
		_gfxEdControl.FocusedCell = null;
		_gfxEdControl.Font = new Font("Tahoma", 8.25f, FontStyle.Regular, GraphicsUnit.Point, 0);
		_gfxEdControl.Location = new Point(0, 0);
		_gfxEdControl.MinimumCanvasSize = new Size(0, 0);
		_gfxEdControl.MouseTool = MouseTool.Pointer;
		_gfxEdControl.Name = "_gfxEdControl";
		_gfxEdControl.NeighborCellHandler = null;
		_gfxEdControl.OppressRubberline = false;
		_gfxEdControl.Size = new Size(381, 330);
		_gfxEdControl.TabIndex = 0;
		_gfxEdControl.ZoomButtonVisible = true;
		_gfxEdControl.ZoomFactor = 1f;
		_gfxEdControl.Load += OnLoad;
	}

	public void Initialize(CFCCompareWrapper wrapper)
	{
		_editor = new CFCEditor();
		_editor.Dock = DockStyle.Fill;
		InitializeGfxControl();
		IEditor val = ParentEditorFactory.Create((IEditorView)(object)_editor, _nProjectHandle, _objGuid, wrapper.OriginalImplementationObjectProvider);
		Debug.Assert(val != null);
		_adapter = new GfxEdAdapter(_editor, _gfxEdControl, bPrintMode: false, bPaintRoutingButton: false, readOnly: true);
		_editor.Initialize(val, wrapper.ImplementationObjectProvider, wrapper.PageOriented, _adapter);
		base.Controls.Add(_editor);
		_gfxEdControl.Select();
	}

	internal void SetBuddyViewer(CFCViewer buddy)
	{
		_buddyViewer = buddy;
	}

	private void OnLoad(object sender, EventArgs e)
	{
		//IL_0030: Unknown result type (might be due to invalid IL or missing references)
		//IL_003a: Expected O, but got Unknown
		_gfxEdControl.FilterRect = null;
		if (!base.DesignMode)
		{
			base.OnLoad(e);
			APEnvironment.OptionStorage.OptionChanged += new OptionEventHandler(OnOptionChanged);
			_gfxEdControl.KeyDown += OnKeyDown;
			_gfxEdControl.Scroll += OnScroll;
			_gfxEdControl.MouseDown += OnControlMouseDown;
			_gfxEdControl.MouseWheel += OnControlMouseWheel;
			_editor.SelectedPageIdChanged += OnEditorSelectedPageIdChanged;
		}
	}

	private void OnEditorSelectedPageIdChanged(object sender, SelectedPageChangedEventArgs e)
	{
		OnSelectedPageIdChanged(sender, e);
	}

	protected override void OnHandleDestroyed(EventArgs e)
	{
		//IL_001c: Unknown result type (might be due to invalid IL or missing references)
		//IL_0026: Expected O, but got Unknown
		if (!base.DesignMode)
		{
			base.OnHandleDestroyed(e);
			APEnvironment.OptionStorage.OptionChanged -= new OptionEventHandler(OnOptionChanged);
			_gfxEdControl.KeyDown -= OnKeyDown;
			_gfxEdControl.Scroll -= OnScroll;
			_gfxEdControl.MouseDown -= OnControlMouseDown;
			_gfxEdControl.MouseWheel -= OnControlMouseWheel;
		}
	}

	public void SetImplementationObject(ICFCImplementationObject implObj)
	{
		_editor.SetImplementationObject(implObj);
		_implObj = implObj;
	}

	public void SetDiff(CFCDiff diff)
	{
		if (diff == null)
		{
			throw new ArgumentNullException("diff");
		}
		_shadowItemList.Clear();
		if (_cfcDiff != null)
		{
			_cfcDiff.ShadowItemCreated -= _cfcDiff_ShadowItemCreated;
		}
		_cfcDiff = null;
		_cfcDiff = diff;
		_cfcDiff.ShadowItemCreated += _cfcDiff_ShadowItemCreated;
	}

	internal void RemoveShadowItem(ICFCItem item)
	{
		if (_shadowItemList.Contains(item))
		{
			_shadowItemList.Remove(item);
		}
	}

	private void OnOptionChanged(object sender, OptionEventArgs e)
	{
		if (e.OptionKey != null && base.IsHandleCreated && e.OptionKey.Name == OptionsHelper.OptionKey.Name && this.ContentChanged != null)
		{
			this.ContentChanged(this, new EventArgs());
		}
	}

	protected virtual void OnScroll(object sender, ScrollEventArgs e)
	{
		if (this.VertScroll != null)
		{
			this.VertScroll(this, e);
		}
	}

	protected virtual void OnSelectedPageIdChanged(object sender, SelectedPageChangedEventArgs e)
	{
		if (this.SelectedPageIdChanged != null)
		{
			this.SelectedPageIdChanged(this, e);
		}
	}

	internal void MoveUp()
	{
		if (_gfxEdControl.FocusedCell != null)
		{
			MoveToCell(_gfxEdControl.GetSelectableTopNeighborCell(_gfxEdControl.FocusedCell));
		}
	}

	internal void MoveDown()
	{
		if (_gfxEdControl.FocusedCell != null)
		{
			MoveToCell(_gfxEdControl.GetSelectableBottomNeighborCell(_gfxEdControl.FocusedCell));
		}
	}

	private void MoveToCell(GfxCell cell)
	{
		if (cell == null || _gfxEdControl.FocusedCell == null)
		{
			return;
		}
		bool flag = (Control.ModifierKeys & Keys.Shift) != 0;
		bool flag2 = (Control.ModifierKeys & Keys.Control) != 0;
		if (!CellSelectionHandler(_gfxEdControl.FocusedCell, cell, flag, flag2, bDoubleClick: false, GfxSelectionEvent.MouseDown))
		{
			if (!flag && !flag2)
			{
				_gfxEdControl.DeselectAll();
			}
			_gfxEdControl.FocusedCell = cell;
			_gfxEdControl.FocusedCell.Selected = true;
		}
		_gfxEdControl.EnsureVisible(cell.AbsoluteBounds);
	}

	private bool CellSelectionHandler(GfxCell lastFocusedCell, GfxCell clickedCell, bool bShift, bool bCtrl, bool bDoubleClick, GfxSelectionEvent selectionEvent)
	{
		if (clickedCell is CFCBasicElementCell && selectionEvent == GfxSelectionEvent.MouseDown && bShift)
		{
			CFCBasicElementCell cFCBasicElementCell = lastFocusedCell.TopLevelParent as CFCBasicElementCell;
			int val = 0;
			int val2 = 0;
			for (int i = 0; i < _gfxEdControl.Cells.Count; i++)
			{
				if (_gfxEdControl.Cells[i] == clickedCell)
				{
					val2 = i;
				}
				if (_gfxEdControl.Cells[i] == cFCBasicElementCell)
				{
					val = i;
				}
			}
			int num = Math.Min(val, val2);
			int num2 = Math.Max(val, val2);
			if (num < 0)
			{
				return false;
			}
			for (int j = num; j <= num2; j++)
			{
				_gfxEdControl.Cells[j].Selected = true;
			}
			_gfxEdControl.FocusedCell = clickedCell;
			return true;
		}
		return false;
	}

	private void OnControlMouseDown(object sender, MouseEventArgs e)
	{
		MouseButtons button = e.Button;
		if (button == MouseButtons.Left)
		{
			Point pointCanvas = _gfxEdControl.PointToCanvas(new Point(e.X, e.Y));
			_gfxEdControl.GetCellAt(pointCanvas);
		}
		OnEnter(e);
	}

	private void OnControlMouseWheel(object sender, MouseEventArgs e)
	{
	}

	private void OnKeyDown(object sender, KeyEventArgs e)
	{
		if (e.KeyCode == Keys.Down)
		{
			MoveDown();
			e.Handled = true;
		}
		else if (e.KeyCode == Keys.Up)
		{
			MoveUp();
			e.Handled = true;
		}
		else
		{
			e.Handled = false;
		}
	}

	internal void UpdateContent(bool bDirty)
	{
		Debug.Assert(_cfcDiff != null);
		_gfxEdControl.Cells.Clear();
		_adapter.RefillConnectionColorTable(null, bIncludeColorMapping: false);
		if (bDirty)
		{
			_adapter.Reload();
		}
		else
		{
			_editor.Reload();
		}
	}

	private void _cfcDiff_ShadowItemCreated(object sender, ShadowItemEventArgs e)
	{
		if (_bLeft == e.Left)
		{
			_shadowItemList.Add(e.Item);
		}
	}

	internal void DrawShadowElements()
	{
		foreach (ICFCItem shadowItem in _shadowItemList)
		{
			GfxCell cellForItem = _buddyViewer.Adapter.GetCellForItem(shadowItem.Id);
			if (cellForItem != null)
			{
				GfxCell gfxCell = new CFCShadowElementCell();
				gfxCell.Bounds = cellForItem.AbsoluteBounds;
				_gfxEdControl.Cells.Add(gfxCell);
			}
		}
	}

	internal void Select(ICFCItem item)
	{
		//IL_0017: Unknown result type (might be due to invalid IL or missing references)
		//IL_0047: Unknown result type (might be due to invalid IL or missing references)
		//IL_0107: Unknown result type (might be due to invalid IL or missing references)
		//IL_006e: Unknown result type (might be due to invalid IL or missing references)
		//IL_008e: Unknown result type (might be due to invalid IL or missing references)
		//IL_00e8: Unknown result type (might be due to invalid IL or missing references)
		if (item is ICFCPage)
		{
			_editor.SelectedPageIds = new long[1] { ((ICFCItem)(ICFCPage)item).Id };
			return;
		}
		_gfxEdControl.DeselectAll();
		if (_adapter != null)
		{
			if (item is ICFCElement2 && ((ICFCElement2)item).OwningPageId > -1 && _editor.SelectedPageIds != null && !_editor.SelectedPageIds.Contains(((ICFCElement2)item).OwningPageId))
			{
				_editor.SelectedPageIds = new long[1] { ((ICFCElement2)item).OwningPageId };
			}
			else if (item is ICFCText && item.OwningList != null && item.OwningList.Owner != null && item.OwningList.Owner is ICFCPage)
			{
				_editor.SelectedPageIds = new long[1] { ((ICFCItem)(ICFCPage)item.OwningList.Owner).Id };
			}
			GfxCell gfxCell = ((!(item is ICFCConnection)) ? _adapter.GetCellForItem(item.Id) : _adapter.GetCellForItem(((ICFCConnection)item).DestinationPinId));
			if (gfxCell != null)
			{
				gfxCell.Selected = true;
				_gfxEdControl.FocusedCell = gfxCell;
				_gfxEdControl.EnsureVisible(gfxCell);
				_gfxEdControl.Focus();
			}
		}
	}

	protected override void Dispose(bool disposing)
	{
		if (disposing && components != null)
		{
			components.Dispose();
		}
		base.Dispose(disposing);
	}

	private void InitializeComponent()
	{
		System.ComponentModel.ComponentResourceManager componentResourceManager = new System.ComponentModel.ComponentResourceManager(typeof(_3S.CoDeSys.CFCEditor.CFCViewer));
		base.SuspendLayout();
		componentResourceManager.ApplyResources(this, "$this");
		base.AutoScaleMode = System.Windows.Forms.AutoScaleMode.Font;
		base.Name = "CFCViewer";
		base.ResumeLayout(false);
	}
}
