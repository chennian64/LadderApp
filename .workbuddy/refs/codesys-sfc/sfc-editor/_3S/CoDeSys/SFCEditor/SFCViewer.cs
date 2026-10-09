using System;
using System.ComponentModel;
using System.Drawing;
using System.Windows.Forms;
using _3S.CoDeSys.Controls.Controls;
using _3S.CoDeSys.Core.Views;
using _3S.CoDeSys.OnlineUI;
using _3S.CoDeSys.ProjectCompare;
using _3S.CoDeSys.PropertyView;
using _3S.CoDeSys.SFCObject;
using _3S.CoDeSys.Utilities;

namespace _3S.CoDeSys.SFCEditor;

public class SFCViewer : UserControl
{
	private SFCEmbeddedDiffViewer _sfcParentViewer;

	private IPropertyView _propertyView;

	private ISFCImplementationObject _implObj;

	private SFCGfxAdapter _adapter;

	private int _nProjectHandle;

	private Guid _objectGuid;

	private long _lCurrentSegment = -1L;

	private InfoBarControl _headerPanel = new InfoBarControl();

	private EventHandler _ehDblClick;

	private bool _bLeft;

	private SFCDiff _sfcDiff;

	private LDictionary<int, HeightInfo> _heights;

	private IContainer components;

	private GfxEdControl _gfxEdControl;

	[Browsable(true)]
	public bool LeftViewer
	{
		get
		{
			return _bLeft;
		}
		set
		{
			_bLeft = value;
		}
	}

	internal ISFCSegment CurrentSegment
	{
		get
		{
			ISFCSegment result = null;
			if (_implObj != null && _lCurrentSegment != _implObj.IDVOID)
			{
				ISFCElement element = _implObj.GetElement(_lCurrentSegment);
				result = (ISFCSegment)(object)((element is ISFCSegment) ? element : null);
			}
			return result;
		}
	}

	internal ISFCSegment RootSegment
	{
		get
		{
			ISFCSegment result = null;
			if (_implObj != null)
			{
				result = _implObj.Root;
			}
			return result;
		}
	}

	internal int SelectedElement
	{
		get
		{
			int num = -1;
			if (_gfxEdControl.FocusedCell is SFCCell)
			{
				long itemId = (_gfxEdControl.FocusedCell as SFCCell).ItemId;
				if (itemId != -1)
				{
					if (_bLeft)
					{
						num = _sfcDiff.GetLeftDiffIndex(itemId, bChangesAllowed: false);
						if (num == -1)
						{
							num = _sfcDiff.GetRightDiffIndex(itemId, bChangesAllowed: false);
						}
					}
					else
					{
						num = _sfcDiff.GetRightDiffIndex(itemId, bChangesAllowed: false);
						if (num == -1)
						{
							num = _sfcDiff.GetLeftDiffIndex(itemId, bChangesAllowed: false);
						}
					}
				}
			}
			return num;
		}
		set
		{
			if (value == -1)
			{
				_gfxEdControl.DeselectAll();
				return;
			}
			ISFCElement val = (_bLeft ? _sfcDiff.GetVirtualLeftSFCElement(value) : _sfcDiff.GetVirtualRightSFCElement(value));
			if (val != null)
			{
				Select(((ISFCItem)val).Id, -1);
			}
		}
	}

	internal LDictionary<int, HeightInfo> Heights => _heights;

	internal ISFCImplementationObject SFCImplementationObject => _implObj;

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

	public event MacroNavigationEventHandler MacroNavigation;

	public event ScrollEventHandler VertScroll;

	public SFCViewer()
	{
		InitializeComponent();
		_ehDblClick = OnCellDoubleClick;
		_headerPanel.HeaderVisible = false;
		_headerPanel.ContentControl = _gfxEdControl;
		_headerPanel.Dock = DockStyle.Fill;
		base.Controls.Clear();
		base.Controls.Add(_headerPanel);
		_adapter = new SFCGfxAdapter(_gfxEdControl, bPrintMode: false);
	}

	protected override void OnLoad(EventArgs e)
	{
		base.OnLoad(e);
		_ = base.DesignMode;
	}

	internal SFCCell GetCell(long id)
	{
		return _adapter.GetCell(id) as SFCCell;
	}

	protected override void OnHandleCreated(EventArgs e)
	{
		base.OnHandleCreated(e);
		_ = _propertyView;
		_adapter.Control.Scroll += OnScroll;
	}

	protected override void OnHandleDestroyed(EventArgs e)
	{
		base.OnHandleDestroyed(e);
		if (_propertyView != null)
		{
			IPropertyView propertyView = _propertyView;
			_propertyView = null;
			propertyView.UpdateModel();
		}
	}

	public void SetObject(int nProjectHandle, Guid objectGuid, ISFCImplementationObject implObj)
	{
		_implObj = implObj;
		_nProjectHandle = nProjectHandle;
		_objectGuid = objectGuid;
		_adapter.SetObject(nProjectHandle, objectGuid, implObj);
	}

	internal void UpdateContent(SFCDiff sfcDiff)
	{
		if (_implObj != null)
		{
			if (_lCurrentSegment == _implObj.IDVOID)
			{
				_lCurrentSegment = ((ISFCItem)_implObj.Root).Id;
			}
		}
		else
		{
			_lCurrentSegment = _implObj.IDVOID;
		}
		_sfcDiff = sfcDiff;
		RefreshEditorContent(bReset: true);
	}

	internal void RefreshEditorContent(bool bReset)
	{
		try
		{
			if (bReset)
			{
				UpdateCells((ISFCElement)(object)CurrentSegment, bRemove: false, bReset: true);
			}
			LayoutCells(null);
		}
		catch
		{
		}
	}

	internal void UpdateCells(ISFCElement element, bool bRemove, bool bReset)
	{
		if (bRemove)
		{
			SFCCellRemover sFCCellRemover = new SFCCellRemover(_adapter);
			element.Accept((ISFCElementVisitor)(object)sFCCellRemover);
			return;
		}
		SFCCellGenerator sFCCellGenerator = new SFCCellGenerator(_adapter, null, _ehDblClick);
		if (bReset)
		{
			_adapter.ClearCells();
		}
		element.Accept((ISFCElementVisitor)(object)sFCCellGenerator);
	}

	internal void LayoutCells(LDictionary<int, HeightInfo> maxHeights)
	{
		//IL_0033: Unknown result type (might be due to invalid IL or missing references)
		//IL_0039: Unknown result type (might be due to invalid IL or missing references)
		ISFCSegment currentSegment = CurrentSegment;
		bool bCalcActiveTransOnly = false;
		ISFCImplementationObject implObj = _implObj;
		ISFCImplementationObject2 val = (ISFCImplementationObject2)(object)((implObj is ISFCImplementationObject2) ? implObj : null);
		if (val != null)
		{
			bCalcActiveTransOnly = val.CalcActiveTransOnly;
		}
		SFCComparisingCellLayouter sFCComparisingCellLayouter = new SFCComparisingCellLayouter(_nProjectHandle, _objectGuid, _adapter, default(OnlineState), currentSegment == RootSegment, bCalcActiveTransOnly, bReadOnly: true, _sfcDiff, _bLeft, maxHeights);
		if (currentSegment != null)
		{
			((ISFCElement)currentSegment).Accept((ISFCElementVisitor)(object)sFCComparisingCellLayouter);
		}
		_heights = sFCComparisingCellLayouter.Heights;
	}

	public void ZoomMacro(bool bOut)
	{
		ISFCSegment rootSegment = RootSegment;
		ISFCSegment currentSegment = CurrentSegment;
		_adapter.EndEdit(bCommit: true);
		if (bOut)
		{
			if (rootSegment == null || currentSegment == null || ((ISFCItem)rootSegment).Id == ((ISFCItem)currentSegment).Id)
			{
				return;
			}
			ISFCSegment val = FindParentEditorSegment((ISFCElement)(object)currentSegment);
			if (val == null)
			{
				return;
			}
			ISFCElement element = _implObj.GetElement(((ISFCItem)currentSegment).Id);
			ISFCMacro val2 = null;
			if (element != null)
			{
				ISFCElement element2 = _implObj.GetElement(((ISFCItem)element).IdParent);
				val2 = (ISFCMacro)(object)((element2 is ISFCMacro) ? element2 : null);
			}
			DisplaySegment(((ISFCItem)val).Id);
			if (val2 != null)
			{
				GfxCell cell = _adapter.GetCell(((ISFCItem)val2).Id);
				if (cell != null)
				{
					cell.Selected = true;
					_gfxEdControl.FocusedCell = cell;
					_gfxEdControl.EnsureVisible(cell);
				}
			}
			this.MacroNavigation(this, new MacroNavigationEventArgs(((ISFCItem)val).Id, bOut: true));
		}
		else
		{
			if (_gfxEdControl.FocusedCell == null)
			{
				return;
			}
			long id = GetId(_gfxEdControl.FocusedCell);
			if (id != _implObj.IDVOID)
			{
				ISFCElement element3 = _implObj.GetElement(id);
				ISFCMacro val3 = (ISFCMacro)(object)((element3 is ISFCMacro) ? element3 : null);
				if (val3 != null)
				{
					DisplaySegment(((ISFCItem)val3.GetSegment()).Id);
				}
				this.MacroNavigation(this, new MacroNavigationEventArgs(id, bOut));
			}
		}
	}

	public bool ZoomMacro(long Id, bool bOut)
	{
		ISFCSegment rootSegment = RootSegment;
		ISFCSegment currentSegment = CurrentSegment;
		bool result = false;
		_adapter.EndEdit(bCommit: true);
		if (bOut)
		{
			if (rootSegment != null && currentSegment != null && ((ISFCItem)rootSegment).Id != ((ISFCItem)currentSegment).Id)
			{
				ISFCSegment val = FindParentEditorSegment((ISFCElement)(object)currentSegment);
				if (val != null)
				{
					ISFCElement element = _implObj.GetElement(((ISFCItem)currentSegment).Id);
					ISFCMacro val2 = null;
					if (element != null)
					{
						ISFCElement element2 = _implObj.GetElement(((ISFCItem)element).IdParent);
						val2 = (ISFCMacro)(object)((element2 is ISFCMacro) ? element2 : null);
					}
					DisplaySegment(((ISFCItem)val).Id);
					if (val2 != null)
					{
						GfxCell cell = _adapter.GetCell(((ISFCItem)val2).Id);
						if (cell != null)
						{
							cell.Selected = true;
							_gfxEdControl.FocusedCell = cell;
							_gfxEdControl.EnsureVisible(cell);
						}
					}
					result = true;
				}
			}
		}
		else
		{
			ISFCElement element3 = _implObj.GetElement(Id);
			ISFCMacro val3 = (ISFCMacro)(object)((element3 is ISFCMacro) ? element3 : null);
			if (val3 != null)
			{
				DisplaySegment(((ISFCItem)val3.GetSegment()).Id);
				result = true;
			}
		}
		return result;
	}

	private long GetId(GfxCell cell)
	{
		long result = _implObj.IDVOID;
		if (cell != null)
		{
			try
			{
				result = (long)cell.Tag;
			}
			catch
			{
			}
		}
		return result;
	}

	private void DisplaySegment(long idSegment)
	{
		_lCurrentSegment = idSegment;
		RefreshEditorContent(bReset: true);
		ISFCSegment rootSegment = RootSegment;
		ISFCSegment currentSegment = CurrentSegment;
		if (rootSegment != null && ((ISFCItem)rootSegment).Id != ((ISFCItem)currentSegment).Id)
		{
			int nIndex = -1;
			AcceptState acceptState;
			IDiffItem diffItem = _sfcDiff.GetDiffItem(_implObj.GetElement(((ISFCItem)currentSegment).IdParent), _bLeft, out acceptState, out nIndex);
			bool flag = true;
			if (diffItem != null && ((_bLeft && diffItem.LeftItem == null) || (!_bLeft && diffItem.RightItem == null)))
			{
				flag = false;
			}
			_headerPanel.HeaderText = _implObj.GetElementPath((ISFCElement)(object)currentSegment, "", " -> ");
			if (!flag)
			{
				_headerPanel.HeaderText = " [" + _headerPanel.HeaderText + "]";
			}
			_headerPanel.HeaderVisible = true;
		}
		else
		{
			_headerPanel.HeaderVisible = false;
		}
	}

	internal ISFCSegment GetParentEditorSegment(ISFCElement element)
	{
		if (((ISFCItem)element).IdParent != _implObj.IDVOID)
		{
			for (ISFCElement element2 = _implObj.GetElement(((ISFCItem)element).IdParent); element2 != null; element2 = _implObj.GetElement(((ISFCItem)element2).IdParent))
			{
				ISFCMacro val = (ISFCMacro)(object)((element2 is ISFCMacro) ? element2 : null);
				if (val != null)
				{
					return val.GetSegment();
				}
			}
		}
		return RootSegment;
	}

	private ISFCSegment FindParentEditorSegment(ISFCElement element)
	{
		if (((ISFCItem)element).IdParent != _implObj.IDVOID)
		{
			ISFCElement element2 = _implObj.GetElement(((ISFCItem)element).IdParent);
			ISFCMacro val = (ISFCMacro)(object)((element2 is ISFCMacro) ? element2 : null);
			if (val != null)
			{
				return GetParentEditorSegment((ISFCElement)(object)val);
			}
		}
		return RootSegment;
	}

	public void Select(long nPosition, int nLength)
	{
		PositionHelper.SplitPosition(nPosition, out var nPositionId, out var _);
		ISFCElement element = _implObj.GetElement(nPositionId);
		GfxCell gfxCell = null;
		if (element == null)
		{
			return;
		}
		try
		{
			_gfxEdControl.DeselectAll();
			ISFCSegment parentEditorSegment = GetParentEditorSegment(element);
			if (parentEditorSegment != null && ((ISFCItem)parentEditorSegment).Id != ((ISFCItem)CurrentSegment).Id)
			{
				DisplaySegment(((ISFCItem)parentEditorSegment).Id);
			}
			gfxCell = _adapter.GetCell(nPositionId);
			if (gfxCell == null || !gfxCell.Visible)
			{
				gfxCell = _adapter.GetCell(((ISFCItem)element).Id);
			}
			if (gfxCell != null)
			{
				gfxCell.Selected = true;
				_gfxEdControl.FocusedCell = gfxCell;
			}
		}
		finally
		{
			if (gfxCell != null)
			{
				_gfxEdControl.EnsureVisible(gfxCell);
				_gfxEdControl.Focus();
			}
		}
	}

	private void OnCellDoubleClick(object sender, EventArgs e)
	{
		if (sender is SFCMacroCell)
		{
			ZoomMacro(bOut: false);
		}
		else if ((sender is SFCStepCell || sender is SFCTransitionCell || sender is SFCJumpCell || sender is SFCActionCell) && ((sender as SFCCell).Changed || (sender as SFCCell).Added || (sender as SFCCell).Accepted))
		{
			ISFCItem item = (sender as SFCCell).Item;
			ISFCElement sfcElement = (ISFCElement)(object)((item is ISFCElement) ? item : null);
			_sfcParentViewer.OpenPropertiesCompareView(sfcElement, _bLeft);
		}
	}

	private void OnControlMouseDown(object sender, MouseEventArgs e)
	{
		MouseButtons button = e.Button;
		if (button == MouseButtons.Right)
		{
			APEnvironment.Engine.Frame.DisplayContextMenu(Guid.Empty, (Guid[])null, (ContextMenuFilterCallback)null, (Control)_gfxEdControl, new Point(e.X, e.Y));
		}
	}

	internal void SetParentViewer(SFCEmbeddedDiffViewer sfcEmbeddedDiffViewer)
	{
		_sfcParentViewer = sfcEmbeddedDiffViewer;
	}

	protected virtual void OnScroll(object sender, ScrollEventArgs e)
	{
		if (this.VertScroll != null)
		{
			this.VertScroll(this, e);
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
		System.ComponentModel.ComponentResourceManager componentResourceManager = new System.ComponentModel.ComponentResourceManager(typeof(_3S.CoDeSys.SFCEditor.SFCViewer));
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
		this._gfxEdControl.MouseDown += new System.Windows.Forms.MouseEventHandler(OnControlMouseDown);
		componentResourceManager.ApplyResources(this, "$this");
		base.AutoScaleMode = System.Windows.Forms.AutoScaleMode.Font;
		base.Controls.Add(this._gfxEdControl);
		base.Name = "SFCViewer";
		base.ResumeLayout(false);
	}
}
