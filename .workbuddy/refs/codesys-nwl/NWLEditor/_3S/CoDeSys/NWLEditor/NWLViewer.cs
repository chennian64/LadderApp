#define DEBUG
using System;
using System.ComponentModel;
using System.Diagnostics;
using System.Drawing;
using System.Windows.Forms;
using _3S.CoDeSys.Controls.Controls;
using _3S.CoDeSys.Core.LanguageModel;
using _3S.CoDeSys.Core.Options;
using _3S.CoDeSys.NWLObject;

namespace _3S.CoDeSys.NWLEditor;

public class NWLViewer : UserControl
{
	private IAdapter _adapter;

	private INWLImplementationObject _implObj;

	private int[] _networkHeights;

	private int _nProjectHandle;

	private Guid _objGuid;

	private NWLDisplayMode _dm;

	private IContainer components;

	private GfxEdControl _gfxEdControl;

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

	public IAdapter Adapter
	{
		get
		{
			if (_adapter == null)
			{
				_adapter = new Adapter();
			}
			return _adapter;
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

	internal int SelectedNetwork
	{
		get
		{
			if (_gfxEdControl.FocusedCell is NWLNetworkCell)
			{
				return (_gfxEdControl.FocusedCell as NWLNetworkCell).Number - 1;
			}
			return -1;
		}
		set
		{
			if (value == -1)
			{
				_gfxEdControl.DeselectAll();
			}
			else if (_gfxEdControl.Cells.Count > value)
			{
				_gfxEdControl.DeselectAll();
				_gfxEdControl.Cells[value].Selected = true;
				_gfxEdControl.FocusedCell = _gfxEdControl.Cells[value];
				_gfxEdControl.EnsureVisible(_gfxEdControl.FocusedCell);
			}
		}
	}

	public event ScrollEventHandler VertScroll;

	public event EventHandler SelectedNetworkChanged;

	public event EventHandler ContentChanged;

	public NWLViewer()
	{
		InitializeComponent();
	}

	protected override void OnHandleCreated(EventArgs e)
	{
		//IL_001c: Unknown result type (might be due to invalid IL or missing references)
		//IL_0026: Expected O, but got Unknown
		if (!base.DesignMode)
		{
			base.OnHandleCreated(e);
			APEnvironment.OptionStorage.OptionChanged += new OptionEventHandler(OnOptionChanged);
			_gfxEdControl.KeyDown += OnKeyDown;
			_gfxEdControl.Scroll += OnScroll;
			_gfxEdControl.MouseDown += OnControlMouseDown;
			_gfxEdControl.MouseWheel += OnControlMouseWheel;
		}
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

	public void SetImplementationObject(INWLImplementationObject implObj, string stDisplayMode)
	{
		//IL_0031: Unknown result type (might be due to invalid IL or missing references)
		//IL_0039: Unknown result type (might be due to invalid IL or missing references)
		//IL_0041: Unknown result type (might be due to invalid IL or missing references)
		_implObj = implObj;
		_implObj.DefaultViewMode = stDisplayMode;
		if (!(stDisplayMode == "Ld"))
		{
			if (stDisplayMode == "Il")
			{
				_dm = (NWLDisplayMode)2;
			}
			else
			{
				_dm = (NWLDisplayMode)1;
			}
		}
		else
		{
			_dm = (NWLDisplayMode)0;
		}
	}

	private void OnOptionChanged(object sender, OptionEventArgs e)
	{
		if (e.OptionKey != null && base.IsHandleCreated && (e.OptionKey.Name == Options.IEC_TEXTEDIT_SUB_KEY || e.OptionKey.Name == Options.NWL_SUB_KEY))
		{
			Attrs.Update();
			UpdateContent();
			if (this.ContentChanged != null)
			{
				this.ContentChanged(this, new EventArgs());
			}
		}
	}

	protected virtual void OnScroll(object sender, ScrollEventArgs e)
	{
		if (this.VertScroll != null)
		{
			this.VertScroll(this, e);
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
		if (cell is NWLNetworkCell)
		{
			this.SelectedNetworkChanged(this, new EventArgs());
		}
	}

	private bool CellSelectionHandler(GfxCell lastFocusedCell, GfxCell clickedCell, bool bShift, bool bCtrl, bool bDoubleClick, GfxSelectionEvent selectionEvent)
	{
		if (clickedCell is NWLNetworkCell && selectionEvent == GfxSelectionEvent.MouseDown && bShift)
		{
			NWLNetworkCell nWLNetworkCell = lastFocusedCell.TopLevelParent as NWLNetworkCell;
			int val = 0;
			int val2 = 0;
			for (int i = 0; i < _gfxEdControl.Cells.Count; i++)
			{
				if (_gfxEdControl.Cells[i] == clickedCell)
				{
					val2 = i;
				}
				if (_gfxEdControl.Cells[i] == nWLNetworkCell)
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
			if (_gfxEdControl.GetCellAt(pointCanvas) is NWLNetworkCell)
			{
				this.SelectedNetworkChanged(this, new EventArgs());
			}
		}
	}

	private void OnControlMouseWheel(object sender, MouseEventArgs e)
	{
		this.SelectedNetworkChanged(this, new EventArgs());
	}

	private void OnKeyDown(object sender, KeyEventArgs e)
	{
		if (e.KeyCode == Keys.Down && !e.Control)
		{
			MoveDown();
			e.Handled = true;
		}
		else if (e.KeyCode == Keys.Up && !e.Control)
		{
			MoveUp();
			e.Handled = true;
		}
		else
		{
			e.Handled = false;
		}
	}

	private void UpdateSymbolInfo(INWLImplementationObject nwlImplObject, int iStart, int iEnd, NWLDisplayMode dm)
	{
		//IL_003d: Unknown result type (might be due to invalid IL or missing references)
		Debug.Assert(nwlImplObject != null);
		INetwork[] networkList = nwlImplObject.NetworkList;
		Debug.Assert(networkList != null);
		IPreCompileContext precom = null;
		ISignature isign = ((ILanguageModelManager21)APEnvironment.LanguageModelMgr).FindSignature(ObjectGuid, ref precom);
		BoxTreeSymbolInfoSetter boxTreeSymbolInfoSetter = new BoxTreeSymbolInfoSetter(ProjectHandle, ObjectGuid, null, isign, precom, dm, bIsExcludedFromBuild: false, null);
		if (iStart < 0)
		{
			iStart = 0;
		}
		if (iEnd < 0 || iEnd > networkList.Length)
		{
			iEnd = networkList.Length;
		}
		if (iStart > iEnd)
		{
			iStart = iEnd;
		}
		for (int i = iStart; i < iEnd; i++)
		{
			INetwork val = networkList[i];
			INetworkWithIL val2 = (INetworkWithIL)(object)((val is INetworkWithIL) ? val : null);
			if (val2 != null && val2.ILActive)
			{
				for (int j = 0; j < val2.ILLineCount; j++)
				{
					IOperand operand = val2.GetILLine(j).Operand;
					boxTreeSymbolInfoSetter.SetOperandInfo(operand);
				}
				continue;
			}
			for (int k = 0; k < val.NetworkItemCount; k++)
			{
				IBoxTree tree = val.GetTree(k);
				if (tree != null)
				{
					boxTreeSymbolInfoSetter.OutCommented = val.OutCommented;
					tree.Visit((IBoxTreeVisitor)(object)boxTreeSymbolInfoSetter);
				}
			}
		}
	}

	internal void UpdateContent()
	{
		//IL_0091: Unknown result type (might be due to invalid IL or missing references)
		//IL_0153: Unknown result type (might be due to invalid IL or missing references)
		int num = 1000;
		num = _gfxEdControl.Right - SystemInformation.VerticalScrollBarWidth;
		if (num < 500)
		{
			num = 500;
		}
		_gfxEdControl.Cells.Clear();
		Debug.Assert(_implObj != null);
		INetwork[] networkList = _implObj.NetworkList;
		Debug.Assert(networkList != null);
		using Graphics gMeasure = _gfxEdControl.CreateGraphics();
		MetricsHelper metricsHelper = new MetricsHelper(gMeasure, Attrs.Label);
		int standardHeight = metricsHelper.StandardHeight;
		_networkHeights = new int[networkList.Length];
		UpdateSymbolInfo(_implObj, -1, -1, _dm);
		for (int i = 0; i < networkList.Length; i++)
		{
			NWLNetworkCell nWLNetworkCell = null;
			INetwork val = networkList[i];
			int num2 = 8;
			nWLNetworkCell = new NWLNetworkCell(((INWLItem)val).Id);
			nWLNetworkCell.Bounds = new Rectangle(0, 0, 32768, standardHeight * num2);
			nWLNetworkCell.Number = i + 1;
			nWLNetworkCell.EmptyNetwork = val.NetworkItemCount == 0;
			_gfxEdControl.Cells.Add(nWLNetworkCell);
			nWLNetworkCell.Tag = NWLElementPosition.Combine(((INWLItem)val).Id, 0L);
			EventsHandlerHelper ehHelper = new EventsHandlerHelper(OnTextChanged, OnCellDoubleClick);
			NetworkPainter networkPainter = new NetworkPainter(Adapter, nWLNetworkCell, ProjectHandle, ObjectGuid, val, _dm, null, metricsHelper, ehHelper, null, null, null, bFlowControlEnabled: false, num, bPrint: false, bReadOnly: true, bLineBreaksEnabled: false, null, 0, null);
			if (((IModification)((val is IModification) ? val : null)).Added)
			{
				nWLNetworkCell.Added = true;
			}
			else if (((IModification)((val is IModification) ? val : null)).Deleted)
			{
				nWLNetworkCell.Deleted = true;
			}
			else if (((IModification)((val is IModification) ? val : null)).Changed)
			{
				nWLNetworkCell.Changed = true;
			}
			else if (((IModification)((val is IModification) ? val : null)).Accepted)
			{
				nWLNetworkCell.Accepted = true;
			}
			if (((IModification)((val is IModification) ? val : null)).DeletedAfter)
			{
				nWLNetworkCell.DeletedAfter = true;
			}
			networkPainter.Paint();
			_networkHeights[i] = nWLNetworkCell.Height;
		}
	}

	internal int[] GetNetworkHeights()
	{
		return _networkHeights;
	}

	internal void SyncNetworksHeight(int[] neighbourHeighs)
	{
		if (_gfxEdControl.Cells.Count != neighbourHeighs.Length)
		{
			throw new ApplicationException("unbalanced network count");
		}
		_gfxEdControl.BeginUpdate();
		int num = 0;
		for (int i = 0; i < _gfxEdControl.Cells.Count; i++)
		{
			NWLNetworkCell nWLNetworkCell = _gfxEdControl.Cells[i] as NWLNetworkCell;
			nWLNetworkCell.Location = new Point(0, num);
			nWLNetworkCell.Height = Math.Max(nWLNetworkCell.Height, neighbourHeighs[i]);
			num += nWLNetworkCell.Height;
			if (nWLNetworkCell.Cells.Count > 0 && nWLNetworkCell.Cells[0] is NWLConnectionCell && (nWLNetworkCell.Cells[0] as NWLConnectionCell).Tag as string == "P0")
			{
				nWLNetworkCell.Cells[0].Height = nWLNetworkCell.Height;
			}
		}
		_gfxEdControl.EndUpdate();
	}

	private void OnTextChanged(object sender, EventArgs e)
	{
	}

	private void OnCellDoubleClick(object sender, EventArgs e)
	{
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
		System.ComponentModel.ComponentResourceManager componentResourceManager = new System.ComponentModel.ComponentResourceManager(typeof(_3S.CoDeSys.NWLEditor.NWLViewer));
		this._gfxEdControl = new _3S.CoDeSys.Controls.Controls.GfxEdControl();
		base.SuspendLayout();
		this._gfxEdControl.AllowDrop = true;
		componentResourceManager.ApplyResources(this._gfxEdControl, "_gfxEdControl");
		this._gfxEdControl.AutoUpdateCanvasSize = true;
		this._gfxEdControl.BackColor = System.Drawing.SystemColors.Window;
		this._gfxEdControl.CanvasSize = new System.Drawing.Size(32, 32);
		this._gfxEdControl.CausesValidation = false;
		this._gfxEdControl.CellSelectionHandler = null;
		this._gfxEdControl.CenterPoint = new System.Drawing.Point(190, 165);
		this._gfxEdControl.DanglingCellsArea = null;
		this._gfxEdControl.FocusedCell = null;
		this._gfxEdControl.MinimumCanvasSize = new System.Drawing.Size(0, 0);
		this._gfxEdControl.MouseTool = _3S.CoDeSys.Controls.Controls.MouseTool.Pointer;
		this._gfxEdControl.Name = "_gfxEdControl";
		this._gfxEdControl.NeighborCellHandler = null;
		this._gfxEdControl.ZoomButtonVisible = true;
		this._gfxEdControl.ZoomFactor = 1f;
		componentResourceManager.ApplyResources(this, "$this");
		base.AutoScaleMode = System.Windows.Forms.AutoScaleMode.Font;
		base.Controls.Add(this._gfxEdControl);
		base.Name = "NWLViewer";
		base.ResumeLayout(false);
	}
}
