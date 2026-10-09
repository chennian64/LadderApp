#define DEBUG
using System;
using System.Collections.Generic;
using System.ComponentModel;
using System.Diagnostics;
using System.Drawing;
using System.IO;
using System.Linq;
using System.Text;
using System.Windows.Forms;
using _3S.CoDeSys.ActionObject;
using _3S.CoDeSys.ApplicationObject;
using _3S.CoDeSys.AutoDeclare;
using _3S.CoDeSys.BasicNWLEditor;
using _3S.CoDeSys.Bookmarks;
using _3S.CoDeSys.Breakpoints;
using _3S.CoDeSys.Controls.Controls;
using _3S.CoDeSys.Core;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.Core.LanguageModel;
using _3S.CoDeSys.Core.Objects;
using _3S.CoDeSys.Core.Online;
using _3S.CoDeSys.Core.OnlineHelp;
using _3S.CoDeSys.Core.Options;
using _3S.CoDeSys.Core.Printing;
using _3S.CoDeSys.Core.Views;
using _3S.CoDeSys.LibManEditor;
using _3S.CoDeSys.LibManObject;
using _3S.CoDeSys.NWLObject;
using _3S.CoDeSys.OnlineUI;
using _3S.CoDeSys.ProjectLocalization;
using _3S.CoDeSys.Refactoring;
using _3S.CoDeSys.ToolBox;
using _3S.CoDeSys.Utilities;

namespace _3S.CoDeSys.NWLEditor;

[TypeGuid("{19C56ACD-13BE-4739-830A-F38189818524}")]
public class NWLEditor : UserControl, IHasToolBoxItems2, IHasToolBoxItems, IHasBookmarks, IPrintableEx, IHasModifiableBreakpoints, INotifyOnVisibilityChanged, IHasAssociatedOnlineHelpTopic, IEditorBasedFindReplace, ISupportsMultiSelection, ISupportsUpdatePins, IEditor, INWLEditorView, IEditorView, IView, IHasOnlineMode3, IHasOnlineMode2, IHasOnlineMode, ILocalizableEditor, ISupportOnlineInstancePreselection
{
	private IAdapter _adapter;

	private GfxEdControl _gfxEdControl;

	private OnlineState _onlineState;

	private MonitoringHelper _monitor = new MonitoringHelper(null, null);

	private bool _bShowOnlineView;

	private IToolBoxView _toolBoxView;

	private NWLDisplayMode _dmView = (NWLDisplayMode)1;

	private long[] _cachedSelection;

	private NWLCurrentSelection _curSel;

	private Rectangle _dragLimitRect;

	private NWLCurrentSelection _startPointSel;

	private GfxCell _cellLastHover;

	private ToolTip _controlToolTip;

	private IWin32Window _win32windowEdControl;

	private string _stToolTip;

	private int _xPosToolTip;

	private int _yPosToolTip;

	private int _iToolTipState;

	private Point _pLastPosition;

	private Timer _updateTimer;

	private IUndoManager _undoMgr = APEnvironment.CreateUndoMgr();

	private IGenericInterfaceExtensionProvider _baseGenericInterfaceExtensionProvider;

	private int _nVisibleNetworkFirst = -1;

	private int _nVisibleNetworkLast = -1;

	private long _nPositionDeferred = -1L;

	private int _nLengthDeferred = -1;

	private int _xWindowWidth = -1;

	private string _stLastAutoName = string.Empty;

	private NWLTextCell _autoNameTextCell;

	private LDictionary<long, BoxPinGroups> _pinGroupsOfObject;

	private IRefactoringUpdatePinsContext _refactoringContext;

	private bool _bViewOpened;

	private IProjectStructure2 _projectStructure2;

	private OnlineValuesTable _ovTable;

	public bool _bFlowControlEnabled;

	private bool _bUpdate;

	private bool _bVisible;

	private bool _bSelectionChangedWhileUpdating;

	private bool _bUpdateSymbols = true;

	private bool _bViewportChanged = true;

	private bool _bViewModeChanged;

	private bool _bDuringAutoDeclare;

	private bool _bTextChangedByReplaceCommand;

	private bool _bDuringResize;

	private bool _bDoNotConsiderAdditionalInputs;

	private bool _bKeepInputOperand;

	private bool _bUpdateToolBox;

	private static readonly bool s_bShowCellRects;

	private LDictionary<long, bool> _symbolInfoValid;

	private LDictionary<long, bool> _bSafetyInfoSet;

	internal int _nCurrentlyPaintedNetwork = -1;

	public static Guid _guidBeginDragObj;

	private bool _bNeighborHandlerRecursion;

	private bool _bInTextChange;

	private bool _bSetSelectionOnText = true;

	private IEditor _pouEditor;

	private INWLImplementationObjectProvider _implObjectProvider;

	public MessageIndicationController MessageIndicationController { get; private set; }

	public STSnippetsHelper STSnippetsHelper { get; private set; }

	public bool SuppressUpdate { get; internal set; }

	internal bool DuringDragAndDrop { get; private set; }

	public IAdapter Adapter
	{
		get
		{
			if (_adapter == null)
			{
				_adapter = new Adapter();
				_adapter.Initialize(this, _pouEditor, _implObjectProvider);
			}
			return _adapter;
		}
	}

	public Icon SmallIcon => Adapter.EditorIcon;

	internal GfxEdControl GfxEdControl => _gfxEdControl;

	internal GfxCell DraggedCell { get; set; }

	public Guid ObjectGuid
	{
		get
		{
			if (_pouEditor == null)
			{
				throw _adapter.EditorNotInitializedException();
			}
			return _pouEditor.ObjectGuid;
		}
	}

	public int ProjectHandle => _pouEditor.ProjectHandle;

	public Control[] Panes => new Control[1] { _gfxEdControl };

	public Control Control => this;

	public Icon LargeIcon => SmallIcon;

	public string Caption
	{
		get
		{
			IMetaObject objectToRead = GetObjectToRead();
			if (objectToRead == null)
			{
				return string.Empty;
			}
			return objectToRead.Name;
		}
	}

	public string Description => Caption;

	public DockingPosition DefaultDockingPosition => (DockingPosition)32;

	internal GfxCell FocusedCell => _gfxEdControl.FocusedCell;

	public NWLDisplayMode View
	{
		get
		{
			//IL_001c: Unknown result type (might be due to invalid IL or missing references)
			//IL_0040: Unknown result type (might be due to invalid IL or missing references)
			//IL_0037: Unknown result type (might be due to invalid IL or missing references)
			//IL_0046: Unknown result type (might be due to invalid IL or missing references)
			INWLImplementationObject implementationObject = GetImplementationObject(bToModify: false);
			if (implementationObject.DefaultViewMode == "Ld")
			{
				_dmView = (NWLDisplayMode)0;
			}
			else if (implementationObject.DefaultViewMode == "Il")
			{
				_dmView = (NWLDisplayMode)2;
			}
			else
			{
				_dmView = (NWLDisplayMode)1;
			}
			return _dmView;
		}
		set
		{
			//IL_0009: Unknown result type (might be due to invalid IL or missing references)
			//IL_000e: Unknown result type (might be due to invalid IL or missing references)
			//IL_0015: Unknown result type (might be due to invalid IL or missing references)
			//IL_001a: Unknown result type (might be due to invalid IL or missing references)
			//IL_0024: Unknown result type (might be due to invalid IL or missing references)
			//IL_0025: Unknown result type (might be due to invalid IL or missing references)
			//IL_006f: Unknown result type (might be due to invalid IL or missing references)
			//IL_0071: Invalid comparison between Unknown and I4
			//IL_002e: Unknown result type (might be due to invalid IL or missing references)
			//IL_0033: Unknown result type (might be due to invalid IL or missing references)
			//IL_0034: Unknown result type (might be due to invalid IL or missing references)
			//IL_0046: Expected I4, but got Unknown
			//IL_012d: Unknown result type (might be due to invalid IL or missing references)
			//IL_012f: Invalid comparison between Unknown and I4
			//IL_0076: Unknown result type (might be due to invalid IL or missing references)
			//IL_0078: Invalid comparison between Unknown and I4
			//IL_0134: Unknown result type (might be due to invalid IL or missing references)
			//IL_0136: Invalid comparison between Unknown and I4
			if (Ad.IsSafetyEditor || _dmView == value)
			{
				return;
			}
			NWLDisplayMode dmView = _dmView;
			INWLImplementationObject implementationObject = GetImplementationObject(bToModify: true);
			_dmView = value;
			if (implementationObject != null)
			{
				NWLDisplayMode dmView2 = _dmView;
				switch ((int)dmView2)
				{
				case 0:
					implementationObject.DefaultViewMode = "Ld";
					break;
				case 2:
					implementationObject.DefaultViewMode = "Il";
					break;
				default:
					implementationObject.DefaultViewMode = "Fbd";
					break;
				}
			}
			string text = null;
			if ((int)dmView == 2 && (int)value != 2)
			{
				if (implementationObject != null)
				{
					INetwork[] networkList = implementationObject.NetworkList;
					for (int i = 0; i < networkList.Length; i++)
					{
						INetwork obj = networkList[i];
						INetworkWithIL val = (INetworkWithIL)(object)((obj is INetworkWithIL) ? obj : null);
						if (val != null)
						{
							val.ActivateFBD(ObjectGuid);
							if (val.ILActive)
							{
								text = ((text != null) ? (text + ", " + (i + 1)) : (i + 1).ToString());
							}
							else
							{
								implementationObject.ReplaceNetwork(i, networkList[i]);
							}
						}
					}
					if (text != null)
					{
						((IEngine)APEnvironment.Engine).MessageService.Information(Strings.NWLErrCouldNotConvertFromIL + "\n" + text);
					}
					_bUpdate = true;
				}
			}
			else if ((int)dmView != 2 && (int)value == 2)
			{
				if (implementationObject != null)
				{
					INetwork[] networkList2 = implementationObject.NetworkList;
					for (int j = 0; j < networkList2.Length; j++)
					{
						INetwork obj2 = networkList2[j];
						INetworkWithIL val2 = (INetworkWithIL)(object)((obj2 is INetworkWithIL) ? obj2 : null);
						if (val2 != null)
						{
							val2.ActivateIL(ObjectGuid);
							if (!val2.ILActive)
							{
								text = ((text != null) ? (text + ", " + (j + 1)) : (j + 1).ToString());
							}
							else
							{
								implementationObject.ReplaceNetwork(j, networkList2[j]);
							}
						}
					}
					if (text != null)
					{
						((IEngine)APEnvironment.Engine).MessageService.Information(Strings.NWLErrCouldNotConvertToIL + "\n" + text);
					}
				}
			}
			else
			{
				_bUpdate = true;
			}
			_nVisibleNetworkFirst = -1;
			_nVisibleNetworkLast = -1;
			_bViewportChanged = true;
			_bViewModeChanged = true;
			_bUpdateToolBox = true;
			OnUpdateTick(null, null);
		}
	}

	public DockingPosition PossibleDockingPositions => (DockingPosition)63;

	public bool IsOnline => _bShowOnlineView;

	public IEditor Editor => (IEditor)(object)this;

	public IToolBoxItem[] ToolBoxItems
	{
		get
		{
			try
			{
				return Tools.Singleton.GetToolBoxItems(this);
			}
			catch
			{
			}
			return (IToolBoxItem[])(object)new IToolBoxItem[0];
		}
	}

	public bool HasToolBoxItems => true;

	internal GfxCell CellUnderMouse => _cellLastHover;

	public NWLCurrentSelection BranchStartPoint => _startPointSel;

	public string LastAutoName
	{
		get
		{
			return _stLastAutoName;
		}
		set
		{
			_stLastAutoName = value;
			if (string.IsNullOrEmpty(_stLastAutoName))
			{
				_autoNameTextCell = null;
			}
		}
	}

	internal bool IsExcludedFromBuild
	{
		get
		{
			IMetaObject objectToRead = GetObjectToRead();
			if (objectToRead != null)
			{
				return _IsExcludedFromBuild(objectToRead);
			}
			return false;
		}
	}

	internal bool DuringAutoDeclare
	{
		get
		{
			return _bDuringAutoDeclare;
		}
		set
		{
			_bDuringAutoDeclare = value;
		}
	}

	public string TextOfSelectedElement
	{
		get
		{
			if (_gfxEdControl.FocusedCell is NWLTextCell)
			{
				return (_gfxEdControl.FocusedCell as NWLTextCell).Text;
			}
			return "";
		}
	}

	public NWLCurrentSelection NWLCurrentSelection => _curSel;

	public bool FlowControlEnabled
	{
		get
		{
			return false;
		}
		set
		{
			if (_bFlowControlEnabled != value)
			{
				InvalidateEditorContent(bImmediateUpdate: false);
			}
			_bFlowControlEnabled = value;
		}
	}

	public OnlineState OnlineState
	{
		get
		{
			//IL_0001: Unknown result type (might be due to invalid IL or missing references)
			return _onlineState;
		}
		set
		{
			//IL_000b: Unknown result type (might be due to invalid IL or missing references)
			//IL_0022: Unknown result type (might be due to invalid IL or missing references)
			//IL_0023: Unknown result type (might be due to invalid IL or missing references)
			//IL_0030: Unknown result type (might be due to invalid IL or missing references)
			bool num = _onlineState.InstancePath != value.InstancePath && _bVisible;
			_onlineState = value;
			_bShowOnlineView = Adapter.InOnlineMode(_onlineState);
			if (num)
			{
				if (_bShowOnlineView)
				{
					GeneralActionsBeforeCommand();
					_adapter.GoingOnline();
				}
				else
				{
					_adapter.GoingOffline();
				}
				InvalidateEditorContent(bImmediateUpdate: true);
			}
		}
	}

	public long[] SelectedNetworks
	{
		get
		{
			if (_cachedSelection == null)
			{
				LList<long> lList = new LList<long>();
				foreach (GfxCell cell in _gfxEdControl.Cells)
				{
					if (cell is NWLNetworkCell { Selected: not false, GetItemId: var getItemId } && getItemId != -1)
					{
						lList.Add(getItemId);
					}
				}
				_cachedSelection = lList.ToArray();
			}
			return _cachedSelection;
		}
	}

	public IUndoManager UndoManager => _undoMgr;

	internal bool ContainsILNetwork
	{
		get
		{
			INWLImplementationObject implementationObject = GetImplementationObject(bToModify: false);
			if (implementationObject != null)
			{
				for (int i = 0; i < implementationObject.NetworkList.Length; i++)
				{
					INetwork obj = implementationObject.NetworkList[i];
					INetworkWithIL val = (INetworkWithIL)(object)((obj is INetworkWithIL) ? obj : null);
					if (val != null && val.ILActive)
					{
						return true;
					}
				}
				return false;
			}
			return false;
		}
	}

	private void InitializeComponent()
	{
		System.ComponentModel.ComponentResourceManager componentResourceManager = new System.ComponentModel.ComponentResourceManager(typeof(_3S.CoDeSys.NWLEditor.NWLEditor));
		this._gfxEdControl = new _3S.CoDeSys.Controls.Controls.GfxEdControl();
		base.SuspendLayout();
		this._gfxEdControl.AllowDrop = true;
		componentResourceManager.ApplyResources(this._gfxEdControl, "_gfxEdControl");
		this._gfxEdControl.AutoUpdateCanvasSize = true;
		this._gfxEdControl.BackColor = System.Drawing.SystemColors.Window;
		this._gfxEdControl.CanvasSize = new System.Drawing.Size(32, 32);
		this._gfxEdControl.CellSelectionHandler = null;
		this._gfxEdControl.CenterPoint = new System.Drawing.Point(148, 156);
		this._gfxEdControl.DanglingCellsArea = null;
		this._gfxEdControl.Dock = System.Windows.Forms.DockStyle.Fill;
		this._gfxEdControl.FocusedCell = null;
		this._gfxEdControl.MinimumCanvasSize = new System.Drawing.Size(0, 0);
		this._gfxEdControl.MouseTool = _3S.CoDeSys.Controls.Controls.MouseTool.Pointer;
		this._gfxEdControl.Name = "_gfxEdControl";
		this._gfxEdControl.NeighborCellHandler = null;
		this._gfxEdControl.ZoomButtonVisible = true;
		this._gfxEdControl.ZoomFactor = 1f;
		base.Controls.Add(this._gfxEdControl);
		base.Name = "NWLEditor";
		componentResourceManager.ApplyResources(this, "$this");
		base.ResumeLayout(false);
	}

	public NWLEditor()
	{
		//IL_000f: Unknown result type (might be due to invalid IL or missing references)
		InitializeComponent();
		_gfxEdControl.CellSelectionHandler = CellSelectionHandler;
		_gfxEdControl.NeighborCellHandler = HandleNeighborCell;
		MessageIndicationController = new MessageIndicationController(this);
		STSnippetsHelper = new STSnippetsHelper(_gfxEdControl);
		_ovTable = new OnlineValuesTable();
		_symbolInfoValid = new LDictionary<long, bool>();
		_bSafetyInfoSet = new LDictionary<long, bool>();
	}

	protected override void Dispose(bool disposing)
	{
		if (disposing)
		{
			if (_gfxEdControl != null)
			{
				IList<NWLSTSnippetCell> list = Common.CollectCells<NWLSTSnippetCell>(_gfxEdControl.Cells);
				if (list != null && list.Any())
				{
					int count = list.Count;
					while (count-- > 0)
					{
						list[count].Dispose();
						list[count] = null;
					}
				}
				_gfxEdControl.Dispose();
				_gfxEdControl = null;
			}
			if (_updateTimer != null)
			{
				_updateTimer.Dispose();
				_updateTimer = null;
			}
		}
		base.Dispose(disposing);
	}

	protected override void OnHandleCreated(EventArgs e)
	{
		base.OnHandleCreated(e);
		_updateTimer = new Timer();
		ref IToolBoxView toolBoxView = ref _toolBoxView;
		IView obj = ((IEngine)APEnvironment.Engine).Frame.OpenView(Common.GUID_TOOLBOXVIEWFACTORY, (string)null);
		toolBoxView = (IToolBoxView)(object)((obj is IToolBoxView) ? obj : null);
		_win32windowEdControl = _gfxEdControl;
		_controlToolTip = new ToolTip();
		_baseGenericInterfaceExtensionProvider = APEnvironment.TryCreateGenericInterfaceExtensionProviderImpl();
		MessageIndicationController.Initialize();
		AttachToEvents(ProjectHandle);
	}

	protected override void OnHandleDestroyed(EventArgs e)
	{
		base.OnHandleDestroyed(e);
		MessageIndicationController.Uninitialize();
		_monitor.Dispose();
		_adapter.StopMonitoring();
		DetachFromEvents(ProjectHandle);
	}

	protected override void OnLoad(EventArgs e)
	{
		base.OnLoad(e);
		_gfxEdControl.ZoomFactor = OptionsEditorView.GetZoomFactor(ObjectGuid);
	}

	protected override void WndProc(ref Message m)
	{
		if (m.Msg == 2)
		{
			RemoveToolTip();
			_controlToolTip.RemoveAll();
			_controlToolTip.Active = false;
			_controlToolTip.Dispose();
			_win32windowEdControl = null;
		}
		if (m.Msg == 15 && !_bViewOpened)
		{
			_bViewOpened = true;
		}
		base.WndProc(ref m);
	}

	private void AttachToEvents(int nProjectHandle)
	{
		//IL_013c: Unknown result type (might be due to invalid IL or missing references)
		//IL_0146: Expected O, but got Unknown
		//IL_0152: Unknown result type (might be due to invalid IL or missing references)
		//IL_015c: Expected O, but got Unknown
		//IL_01c9: Unknown result type (might be due to invalid IL or missing references)
		//IL_01d3: Expected O, but got Unknown
		//IL_01e4: Unknown result type (might be due to invalid IL or missing references)
		//IL_01ee: Expected O, but got Unknown
		//IL_01ff: Unknown result type (might be due to invalid IL or missing references)
		//IL_0209: Expected O, but got Unknown
		//IL_0185: Unknown result type (might be due to invalid IL or missing references)
		//IL_018f: Expected O, but got Unknown
		_updateTimer.Interval = 300;
		_updateTimer.Tick += OnUpdateTick;
		_updateTimer.Enabled = true;
		_gfxEdControl.MouseDown += OnControlMouseDown;
		_gfxEdControl.MouseUp += OnControlMouseUp;
		_gfxEdControl.MouseMove += OnControlMouseMove;
		_gfxEdControl.MouseLeave += OnControlMouseLeave;
		_gfxEdControl.DragEnter += OnDragEnter;
		_gfxEdControl.DragLeave += OnDragLeave;
		_gfxEdControl.DragDrop += OnDragDrop;
		_gfxEdControl.DragOver += OnDragOver;
		_gfxEdControl.Leave += OnLeaveFocus;
		_gfxEdControl.SelectionChanged += OnSelectionChanged;
		_gfxEdControl.Click += OnGfxEdControlClick;
		APEnvironment.BookmarkMgr.BookmarkSet += new BookmarkEventHandler(OnBookmarkSet);
		APEnvironment.BookmarkMgr.BookmarkCleared += new BookmarkEventHandler(OnBookmarkCleared);
		_adapter.AttachBreakpointManagerEvents();
		_adapter.AttachOnlineManagerEvents();
		if (!Ad.IsSafetyEditor)
		{
			((ICompilerVersionManager2)APEnvironment.CompilerVersionMgr).CompilerVersionChanged += new CompilerVersionChangedEventHandler(OnCompilerVersionChanged);
			_gfxEdControl.KeyPress += OnKeyPress;
		}
		_gfxEdControl.KeyDown += OnKeyDown;
		APEnvironment.OptionStorage.OptionChanged += new OptionEventHandler(OnOptionChanged);
		((IEngine)APEnvironment.Engine).Frame.ViewOpened += new ViewEventHandler(OnFrameViewOpened);
		((IEngine)APEnvironment.Engine).Frame.ViewClosed += new ViewEventHandler(OnFrameViewClosed);
		ref IProjectStructure2 projectStructure = ref _projectStructure2;
		IProjectStructure projectStructure2 = APEnvironment.ObjectMgr.GetProjectStructure(nProjectHandle);
		projectStructure = (IProjectStructure2)(object)((projectStructure2 is IProjectStructure2) ? projectStructure2 : null);
		if (_projectStructure2 != null)
		{
			_projectStructure2.TransactionCompleted += OnTransactionCompleted;
		}
		else
		{
			_adapter.AttachObjectUpdateEvents();
		}
		_gfxEdControl.ZoomFactorChanged += OnZoomFactorChanged;
		_gfxEdControl.PaintOverlay += OnPaintOverlay;
		base.SizeChanged += OnSizeChanged;
		base.Scroll += OnScroll;
	}

	private void DetachFromEvents(int nProjectHandle)
	{
		//IL_012c: Unknown result type (might be due to invalid IL or missing references)
		//IL_0136: Expected O, but got Unknown
		//IL_0142: Unknown result type (might be due to invalid IL or missing references)
		//IL_014c: Expected O, but got Unknown
		//IL_01b9: Unknown result type (might be due to invalid IL or missing references)
		//IL_01c3: Expected O, but got Unknown
		//IL_01d4: Unknown result type (might be due to invalid IL or missing references)
		//IL_01de: Expected O, but got Unknown
		//IL_01ef: Unknown result type (might be due to invalid IL or missing references)
		//IL_01f9: Expected O, but got Unknown
		//IL_0175: Unknown result type (might be due to invalid IL or missing references)
		//IL_017f: Expected O, but got Unknown
		_updateTimer.Enabled = false;
		_updateTimer.Tick -= OnUpdateTick;
		_gfxEdControl.MouseDown -= OnControlMouseDown;
		_gfxEdControl.MouseUp -= OnControlMouseUp;
		_gfxEdControl.MouseMove -= OnControlMouseMove;
		_gfxEdControl.MouseLeave -= OnControlMouseLeave;
		_gfxEdControl.DragEnter -= OnDragEnter;
		_gfxEdControl.DragLeave -= OnDragLeave;
		_gfxEdControl.DragDrop -= OnDragDrop;
		_gfxEdControl.DragOver -= OnDragOver;
		_gfxEdControl.Leave -= OnLeaveFocus;
		_gfxEdControl.SelectionChanged -= OnSelectionChanged;
		_gfxEdControl.Click -= OnGfxEdControlClick;
		APEnvironment.BookmarkMgr.BookmarkSet -= new BookmarkEventHandler(OnBookmarkSet);
		APEnvironment.BookmarkMgr.BookmarkCleared -= new BookmarkEventHandler(OnBookmarkCleared);
		_adapter.DetachBreakpointManagerEvents();
		_adapter.DetachOnlineManagerEvents();
		if (!Ad.IsSafetyEditor)
		{
			((ICompilerVersionManager2)APEnvironment.CompilerVersionMgr).CompilerVersionChanged -= new CompilerVersionChangedEventHandler(OnCompilerVersionChanged);
			_gfxEdControl.KeyPress -= OnKeyPress;
		}
		_gfxEdControl.KeyDown -= OnKeyDown;
		APEnvironment.OptionStorage.OptionChanged -= new OptionEventHandler(OnOptionChanged);
		((IEngine)APEnvironment.Engine).Frame.ViewOpened -= new ViewEventHandler(OnFrameViewOpened);
		((IEngine)APEnvironment.Engine).Frame.ViewClosed -= new ViewEventHandler(OnFrameViewClosed);
		if (_projectStructure2 != null)
		{
			_projectStructure2.TransactionCompleted -= OnTransactionCompleted;
			_projectStructure2 = null;
		}
		else
		{
			_adapter.DetachObjectUpdateEvents();
		}
		_gfxEdControl.ZoomFactorChanged -= OnZoomFactorChanged;
		_gfxEdControl.PaintOverlay -= OnPaintOverlay;
		base.SizeChanged -= OnSizeChanged;
		base.Scroll -= OnScroll;
	}

	public void OnObjectChanged(object sender, NetworkEventArgs e)
	{
		//IL_0036: Unknown result type (might be due to invalid IL or missing references)
		//IL_0021: Unknown result type (might be due to invalid IL or missing references)
		GeneralActionsBeforeCommand();
		if (e is NetworkEventArgs2)
		{
			UpdateEditorContent(e.Index, ((NetworkEventArgs2)((e is NetworkEventArgs2) ? e : null)).NetworkID, e.Operation);
		}
		else
		{
			UpdateEditorContent(e.Index, -1L, e.Operation);
		}
	}

	public long ModifyPositionForBookmark(long nPosition)
	{
		GfxCell gfxCell = null;
		GfxCellCollection cells = _gfxEdControl.Cells;
		for (int i = 0; i < cells.Count; i++)
		{
			NWLNetworkCell nWLNetworkCell = cells[i] as NWLNetworkCell;
			if (gfxCell == null && nWLNetworkCell != null)
			{
				gfxCell = FindCell(nPosition, nWLNetworkCell);
				if (gfxCell != null && nWLNetworkCell != null)
				{
					return (long)nWLNetworkCell.Tag;
				}
			}
		}
		return nPosition;
	}

	private static object GetDragInfo(IDataObject dataObject)
	{
		if (dataObject == null)
		{
			return null;
		}
		object obj = Tools.ToolBoxItemFromDataObject(dataObject);
		if (obj != null)
		{
			return obj;
		}
		if (dataObject.GetData(typeof(string)) is string text)
		{
			IScanner val = ((ILanguageModelManager21)APEnvironment.LanguageModelMgr).CreateScanner(text, false, false, false, false);
			return ((ILanguageModelManager21)APEnvironment.LanguageModelMgr).CreateParser(val).ParseStatement();
		}
		return null;
	}

	public IMetaObject GetObjectToRead()
	{
		if (_pouEditor == null)
		{
			throw _adapter.EditorNotInitializedException();
		}
		if (_pouEditor.ObjectGuid == Guid.Empty)
		{
			return null;
		}
		return _pouEditor.GetObjectToRead();
	}

	public IMetaObject GetObjectToModify()
	{
		return _pouEditor.GetObjectToModify();
	}

	public void SaveItself(bool bCommit, bool bUpdateSymbolInfo)
	{
		_adapter.SaveItself(bCommit);
		_bUpdateSymbols = bUpdateSymbolInfo;
	}

	public void SetObject(int nProjectHandle, Guid objectGuid)
	{
	}

	public void Reload()
	{
		if (!_bDuringAutoDeclare)
		{
			GeneralActionsBeforeCommand();
			_undoMgr.Clear();
			_bUpdate = true;
		}
	}

	public void Save(bool bCommit)
	{
		Adapter.Save(bCommit);
	}

	public bool SelectOnlineState(IOnlineUIServices uiServices, out OnlineState onlineState)
	{
		if (uiServices == null)
		{
			throw new ArgumentNullException("uiServices");
		}
		return uiServices.SelectOnlineState(Editor.ProjectHandle, Editor.ObjectGuid, ref onlineState);
	}

	public void GetSelection(out long nPosition, out int nLength)
	{
		nPosition = 0L;
		nLength = 0;
		if (_bUpdate && _bSelectionChangedWhileUpdating)
		{
			nPosition = _nPositionDeferred;
			nLength = _nLengthDeferred;
			return;
		}
		GfxCell focusedCell = _gfxEdControl.FocusedCell;
		if ((STSnippetsHelper != null && STSnippetsHelper.GetSelection(out nPosition, out nLength)) || focusedCell == null || !(focusedCell.Tag is long))
		{
			return;
		}
		NWLTextCell nWLTextCell = focusedCell as NWLTextCell;
		if (nWLTextCell is NWLSTSnippetCell && ((NWLSTSnippetCell)nWLTextCell).STSnippetControl != null)
		{
			((IEditorView)((NWLSTSnippetCell)nWLTextCell).STSnippetControl.Editor).GetSelection(ref nPosition, ref nLength);
			return;
		}
		if (nWLTextCell != null)
		{
			nLength = nWLTextCell.SelectionLength;
			if (nWLTextCell.SelectionStart != -1)
			{
				nPosition = PositionHelper.CombinePosition((long)focusedCell.Tag, (short)nWLTextCell.SelectionStart);
			}
			else
			{
				nPosition = PositionHelper.CombinePosition((long)focusedCell.Tag, 0);
			}
			return;
		}
		if (focusedCell is NWLTextCell nWLTextCell2)
		{
			nLength = nWLTextCell2.SelectionLength;
			nPosition = PositionHelper.CombinePosition((long)focusedCell.Tag, (short)nWLTextCell2.SelectionStart);
			return;
		}
		if (focusedCell is NWLOperandConnectorCell || focusedCell is NWLBoxCell)
		{
			if (_curSel == null)
			{
				string[] selectionAsArgument = GetSelectionAsArgument(new LList<string>());
				INWLImplementationObject implementationObject = GetImplementationObject(bToModify: false);
				if (implementationObject != null)
				{
					_curSel = new NWLCurrentSelection(selectionAsArgument, 0, implementationObject, bCloneNetwork: false);
				}
			}
			if (_curSel != null)
			{
				long idElement = 0L;
				long positionType = 0L;
				NWLElementPosition.Split((long)focusedCell.Tag, out idElement, out positionType);
				INWLItem itemById = _curSel.CurrentNetwork.GetItemById(idElement);
				if (itemById is IOperand)
				{
					nLength = ((IOperand)((itemById is IOperand) ? itemById : null)).OperandExpr.Length;
				}
				else if (itemById is IBoxTreeBox)
				{
					nLength = ((IBoxTreeBox)((itemById is IBoxTreeBox) ? itemById : null)).BoxType.Length;
				}
			}
		}
		nPosition = PositionHelper.CombinePosition((long)focusedCell.Tag, 0);
	}

	internal string[] GetSelectionAsArgument(LList<string> arguments, bool bReplaceCell = false)
	{
		long num = -1L;
		long num2 = -1L;
		GfxCell gfxCell = null;
		Pos pos = Pos.None;
		GfxCell gfxCell2 = _gfxEdControl.FocusedCell;
		if (gfxCell2 != null)
		{
			if (gfxCell2 is NWLNavigationConnectorCell)
			{
				pos = (gfxCell2 as NWLNavigationConnectorCell).Position;
				if (bReplaceCell)
				{
					gfxCell2 = (gfxCell2 as NWLNavigationConnectorCell).MainCell;
				}
			}
			else if (gfxCell2 is NWLBoxConnectorCell && !(gfxCell2 as NWLBoxConnectorCell).Input)
			{
				pos = Pos.Right;
			}
			else if ((arguments.Count == 5 || arguments.Count == 6) && arguments[3] == "eneno")
			{
				pos = Common.ToPosition(arguments[4]);
			}
			gfxCell = gfxCell2.TopLevelParent;
			num = (long)gfxCell.Tag;
			if (gfxCell2.Tag is long)
			{
				num2 = (long)gfxCell2.Tag;
			}
			else if (gfxCell2.Tag is string)
			{
				num2 = long.Parse((gfxCell2.Tag as string).Substring(1, (gfxCell2.Tag as string).Length - 1));
			}
			if (num2 == -1 && gfxCell2 is AbstractNWLCell abstractNWLCell)
			{
				num2 = abstractNWLCell.GetItemId;
			}
		}
		arguments.Add(num.ToString());
		arguments.Add(num2 + "," + pos);
		StringBuilder stringBuilder = new StringBuilder();
		foreach (GfxCell cell in _gfxEdControl.Cells)
		{
			if (cell.Selected)
			{
				stringBuilder.Append(((long)cell.Tag).ToString());
				stringBuilder.Append(" ");
			}
		}
		arguments.Add(stringBuilder.ToString());
		StringBuilder stringBuilder2 = new StringBuilder();
		foreach (GfxCell selectedCell in _gfxEdControl.SelectedCells)
		{
			if (!(selectedCell is NWLUnselectableTextCell) && selectedCell != gfxCell && selectedCell.TopLevelParent == gfxCell && selectedCell.Tag != null)
			{
				Pos pos2 = Pos.None;
				if (selectedCell is NWLNavigationConnectorCell)
				{
					pos2 = (selectedCell as NWLNavigationConnectorCell).Position;
				}
				else if (selectedCell is NWLBoxConnectorCell && !(selectedCell as NWLBoxConnectorCell).Input)
				{
					pos2 = Pos.Right;
				}
				if (selectedCell.Tag is long)
				{
					stringBuilder2.Append(string.Concat(((long)selectedCell.Tag).ToString(), ",", pos2, " "));
				}
				else if (selectedCell.Tag is string)
				{
					stringBuilder2.Append(string.Concat((selectedCell.Tag as string).Substring(1, (selectedCell.Tag as string).Length - 1), ",", pos2, " "));
				}
			}
		}
		arguments.Add(stringBuilder2.ToString());
		return arguments.ToArray();
	}

	private GfxCell FindCell(long nIdToFind, GfxCell cell)
	{
		return _adapter.FindCell(nIdToFind, cell);
	}

	private void RestoreSelection(string[] arguments)
	{
		RestoreSelection(0, arguments);
	}

	private void RestoreSelection(int iStart, string[] arguments)
	{
		ArgumentsInfo argumentsInfo = new ArgumentsInfo(iStart, arguments);
		long focusedNetwork = argumentsInfo.FocusedNetwork;
		long id = argumentsInfo.IdPositionFocusedElement.Id;
		long[] selectedNetworks = argumentsInfo.SelectedNetworks;
		long[] array = new long[argumentsInfo.IdPositionsSelectedElements.Length];
		for (int i = 0; i < array.Length; i++)
		{
			array[i] = argumentsInfo.IdPositionsSelectedElements[i].Id;
		}
		if (_bUpdate)
		{
			UpdateEditorContent(-1, -1L, (NetworkOperation)0);
			_bUpdate = false;
			_bSelectionChangedWhileUpdating = false;
		}
		_gfxEdControl.DeselectAll();
		_gfxEdControl.FocusedCell = null;
		GfxCellCollection cells = _gfxEdControl.Cells;
		GfxCell gfxCell = null;
		GfxCell gfxCell2 = null;
		for (int j = 0; j < cells.Count; j++)
		{
			if (!(cells[j] is NWLNetworkCell nWLNetworkCell))
			{
				continue;
			}
			long num = (long)nWLNetworkCell.Tag;
			for (int k = 0; k < selectedNetworks.Length; k++)
			{
				if (selectedNetworks[k] == num)
				{
					nWLNetworkCell.Selected = true;
				}
			}
			if (num != focusedNetwork)
			{
				continue;
			}
			if (gfxCell == null)
			{
				gfxCell = FindCell(id, nWLNetworkCell);
				if (gfxCell != null)
				{
					gfxCell2 = nWLNetworkCell;
				}
			}
			for (int l = 0; l < array.Length; l++)
			{
				GfxCell gfxCell3 = FindCell(array[l], nWLNetworkCell);
				if (gfxCell3 != null)
				{
					gfxCell3.Selected = true;
				}
			}
		}
		if (gfxCell != null && gfxCell2 != null)
		{
			_gfxEdControl.FocusedCell = gfxCell;
			Focus();
			Rectangle absoluteBounds = gfxCell2.AbsoluteBounds;
			absoluteBounds.Width = 50;
			_gfxEdControl.EnsureVisible(absoluteBounds);
			_gfxEdControl.Update();
			absoluteBounds = gfxCell.AbsoluteBounds;
			_gfxEdControl.EnsureVisible(absoluteBounds);
		}
	}

	public void Select(long nPosition, int nLength)
	{
		Select(nPosition, nLength, bAlwaysBeginEdit: false);
	}

	internal void Select(long nPosition, int nLength, bool bAlwaysBeginEdit = false)
	{
		if (_bUpdate)
		{
			_bSelectionChangedWhileUpdating = true;
			_nPositionDeferred = nPosition;
			_nLengthDeferred = nLength;
			return;
		}
		PositionHelper.SplitPosition(nPosition, out var nPositionId, out var nPositionOffset);
		GfxCell gfxCell = null;
		NWLElementPosition.Split(nPositionId, out var idElement, out var positionType);
		if (positionType == 246290604621824L)
		{
			nPositionId = idElement;
		}
		_gfxEdControl.DeselectAll();
		_gfxEdControl.FocusedCell = null;
		GfxCellCollection cells = _gfxEdControl.Cells;
		for (int i = 0; i < cells.Count; i++)
		{
			NWLNetworkCell nWLNetworkCell = cells[i] as NWLNetworkCell;
			if (gfxCell != null)
			{
				continue;
			}
			gfxCell = FindCell(nPositionId, cells[i]);
			if (gfxCell == null)
			{
				continue;
			}
			if (nWLNetworkCell != null)
			{
				gfxCell.Selected = true;
				_gfxEdControl.FocusedCell = gfxCell;
				Focus();
				Rectangle rectangle = _gfxEdControl.RectangleToControl(gfxCell.AbsoluteBounds);
				Rectangle clientRectangle = _gfxEdControl.ClientRectangle;
				clientRectangle.Intersect(rectangle);
				if (clientRectangle != rectangle)
				{
					Rectangle absoluteBounds = nWLNetworkCell.AbsoluteBounds;
					absoluteBounds.Width = 50;
					_gfxEdControl.EnsureVisible(absoluteBounds);
					_gfxEdControl.Update();
					absoluteBounds = gfxCell.AbsoluteBounds;
					_gfxEdControl.EnsureVisible(absoluteBounds);
					_gfxEdControl.Update();
				}
			}
			break;
		}
		if (gfxCell == null || nLength < 0)
		{
			return;
		}
		NWLTextCell nWLTextCell = gfxCell as NWLTextCell;
		if (gfxCell is NWLSTSnippetCell nWLSTSnippetCell)
		{
			nWLSTSnippetCell.BeginEdit();
			Adapter.SelectInSTSnippets(nPosition, nLength);
		}
		else
		{
			if (nWLTextCell == null)
			{
				return;
			}
			if (nWLTextCell.IsILLine)
			{
				nWLTextCell.BeginEdit(nPositionOffset, nLength);
				return;
			}
			int textLength = nWLTextCell.TextLength;
			if (bAlwaysBeginEdit)
			{
				nWLTextCell.BeginEdit(nPositionOffset, nLength);
			}
			else if (textLength == nLength)
			{
				nWLTextCell.Focus();
			}
			else
			{
				nWLTextCell.BeginEdit(nPositionOffset, nLength);
			}
		}
	}

	internal void CopyFlags(IFlags destination, IFlags source)
	{
		if (destination == null)
		{
			throw new ArgumentNullException("destination");
		}
		if (source == null)
		{
			throw new ArgumentNullException("source");
		}
		IFlags2 val = (IFlags2)(object)((destination is IFlags2) ? destination : null);
		if (val != null)
		{
			val.CopyFrom(source);
			return;
		}
		destination.Negation = source.Negation;
		destination.Rtrig = source.Rtrig;
		destination.Ftrig = source.Ftrig;
		destination.Set = source.Set;
		destination.Jump = source.Jump;
		destination.Return = source.Return;
	}

	public IPrintPainterEx CreatePrintPainter(long nPosition, int nLength)
	{
		INWLImplementationObject implementationObject = GetImplementationObject(bToModify: false);
		return (IPrintPainterEx)(Options.Singleton.PrintFitMethod switch
		{
			0 => new NWLPosterPrintPainter(implementationObject, this), 
			1 => new NWLScalingPrintPainter(implementationObject, this), 
			_ => new NWLPosterPrintPainter(implementationObject, this), 
		});
	}

	private void PutObjectToClipboard(object obj, string stFormat)
	{
		IArchiveWriter obj2 = APEnvironment.CreateBinaryArchiveWriter();
		Debug.Assert(obj2 != null);
		ChunkedMemoryStream chunkedMemoryStream = new ChunkedMemoryStream();
		obj2.Initialize((Stream)chunkedMemoryStream, Encoding.Unicode);
		IArchivable val = (IArchivable)((obj is IArchivable) ? obj : null);
		Debug.Assert(val != null);
		obj2.Save(val);
		chunkedMemoryStream.Close();
		byte[] data = chunkedMemoryStream.ToArray();
		Clipboard.SetDataObject(new DataObject(stFormat, data), copy: true);
	}

	private object GetObjectFromClipboard(string stFormat)
	{
		if (!(Clipboard.GetDataObject().GetData(stFormat) is byte[] array))
		{
			return null;
		}
		ChunkedMemoryStream chunkedMemoryStream = new ChunkedMemoryStream(array, 0, array.Length);
		IArchiveReader obj = APEnvironment.CreateBinaryArchiveReader();
		Debug.Assert(obj != null);
		obj.Initialize((Stream)chunkedMemoryStream);
		return obj.Load();
	}

	private long GetPositionSequenceCount(long nPosition)
	{
		INWLImplementationObject implementationObject = GetImplementationObject(bToModify: false);
		if (implementationObject != null)
		{
			int num = 0;
			int num2 = -1;
			PositionHelper.SplitPosition(nPosition, out var nPositionId, out var nPositionOffset);
			nPositionId = NWLElementPosition.GetItemId(nPositionId);
			INetwork[] networkList = implementationObject.NetworkList;
			foreach (INetwork obj in networkList)
			{
				num++;
				if (((INWLItem)obj).Id == nPositionId)
				{
					num2 = num;
					break;
				}
			}
			return ((long)num2 << 16) + nPositionOffset;
		}
		return nPosition;
	}

	public int ComparePositions(long nPosition1, long nPosition2)
	{
		INWLImplementationObject implementationObject = GetImplementationObject(bToModify: false);
		string positionText = ((IEmbeddedObject)implementationObject).GetPositionText(nPosition1);
		string positionText2 = ((IEmbeddedObject)implementationObject).GetPositionText(nPosition2);
		int length = "Network ".Length;
		int num3;
		int num2;
		int num;
		int num4 = (num3 = (num2 = (num = -1)));
		if (positionText != null)
		{
			num4 = positionText.IndexOf("Network ");
		}
		if (positionText2 != null)
		{
			num3 = positionText2.IndexOf("Network ");
		}
		if (num4 != -1 && num3 != -1)
		{
			num2 = positionText.IndexOf(" ", num4 + length);
			num = positionText2.IndexOf(" ", num3 + length);
			if (num2 == -1)
			{
				num2 = positionText.Length;
			}
			if (num == -1)
			{
				num = positionText2.Length;
			}
			if (num2 <= positionText.Length && num <= positionText2.Length && int.TryParse(positionText.Substring(num4 + length, num2 - num4 - length), out var result) && int.TryParse(positionText2.Substring(num3 + length, num - num3 - length), out var result2) && result != result2)
			{
				if (result >= result2)
				{
					return 1;
				}
				return -1;
			}
		}
		return string.Compare(positionText, positionText2, StringComparison.InvariantCulture);
	}

	private void ChangeBookmark(BookmarkEventArgs e, bool bValue)
	{
		if (!(e.Bookmark.ObjectGuid == ObjectGuid))
		{
			return;
		}
		foreach (GfxCell cell in _gfxEdControl.Cells)
		{
			if (cell.Tag is long && (long)cell.Tag == e.Bookmark.Position)
			{
				(cell as NWLNetworkCell).HasBookmark = bValue;
				break;
			}
		}
	}

	private void OnBookmarkSet(object sender, BookmarkEventArgs e)
	{
		ChangeBookmark(e, bValue: true);
	}

	private void OnBookmarkCleared(object sender, BookmarkEventArgs e)
	{
		ChangeBookmark(e, bValue: false);
	}

	internal IAutoDeclare[] HandleAutoDeclare(string[] arguments, string stName)
	{
		//IL_003c: Unknown result type (might be due to invalid IL or missing references)
		//IL_005f: Unknown result type (might be due to invalid IL or missing references)
		//IL_0088: Unknown result type (might be due to invalid IL or missing references)
		//IL_0502: Unknown result type (might be due to invalid IL or missing references)
		//IL_032f: Unknown result type (might be due to invalid IL or missing references)
		//IL_035b: Unknown result type (might be due to invalid IL or missing references)
		//IL_0369: Unknown result type (might be due to invalid IL or missing references)
		//IL_0397: Unknown result type (might be due to invalid IL or missing references)
		INWLImplementationObject implementationObject = GetImplementationObject(bToModify: false);
		bool flag = false;
		if (implementationObject == null)
		{
			return null;
		}
		IAutoDeclare[] result = null;
		NWLCurrentSelection nWLCurrentSelection = new NWLCurrentSelection(arguments, 1, implementationObject, bCloneNetwork: true);
		if (nWLCurrentSelection.IndexCurrentNetwork == -1)
		{
			return null;
		}
		ISignature2 val = null;
		if (nWLCurrentSelection.Parent is IBoxTreeAssign && ((IBoxTreeAssign)nWLCurrentSelection.Parent).RValue is IBoxTreeBox)
		{
			int projectHandle = ProjectHandle;
			Guid objectGuid = ObjectGuid;
			IBoxTree rValue = ((IBoxTreeAssign)nWLCurrentSelection.Parent).RValue;
			val = Common.FindSignatureByBoxName(projectHandle, objectGuid, ((IBoxTreeBox)((rValue is IBoxTreeBox) ? rValue : null)).BoxType, out var _, out var _, out var _, bForceLoadLibraries: false, bUseAppGuid: false);
			IBoxTree rValue2 = ((IBoxTreeAssign)nWLCurrentSelection.Parent).RValue;
			flag = ((IBoxTreeBox)((rValue2 is IBoxTreeBox) ? rValue2 : null)).BoxType.Equals(Common.EXECUTEBOX_TYPE, StringComparison.InvariantCultureIgnoreCase);
		}
		if (nWLCurrentSelection.WorkObject is IOperand && nWLCurrentSelection.TypeOfFocusedElement == 0L)
		{
			object workObject = nWLCurrentSelection.WorkObject;
			IOperand val2 = (IOperand)((workObject is IOperand) ? workObject : null);
			if (!val2.Flags.Jump && !_bTextChangedByReplaceCommand && SmartCodingOptionsHelper.EnableAutoDeclare)
			{
				try
				{
					_bDuringAutoDeclare = true;
					string text = string.Empty;
					string text2 = string.Empty;
					if (val2 is IOperand2 && ((IOperand2)((val2 is IOperand2) ? val2 : null)).Boolean)
					{
						text = "BOOL";
					}
					else if (nWLCurrentSelection.Parent != null)
					{
						TypeAnalyzer typeAnalyzer = new TypeAnalyzer(nWLCurrentSelection);
						nWLCurrentSelection.Parent.Visit((IBoxTreeVisitor)(object)typeAnalyzer);
						text = typeAnalyzer.Type;
					}
					else if (nWLCurrentSelection.Parent == null)
					{
						text = "BOOL";
					}
					_bUpdateSymbols = false;
					bool bViewportChanged = _bViewportChanged;
					int nVisibleNetworkFirst = _nVisibleNetworkFirst;
					int nVisibleNetworkLast = _nVisibleNetworkLast;
					IBoxTree obj = nWLCurrentSelection.Parent;
					IBoxTreeBox val3 = (IBoxTreeBox)(object)((obj is IBoxTreeBox) ? obj : null);
					IPreCompileContext precompileContext = GetPrecompileContext();
					IPreCompileContext4 val4 = (IPreCompileContext4)(object)((precompileContext is IPreCompileContext4) ? precompileContext : null);
					if (nWLCurrentSelection.Parent is IBoxTreeAssign && !flag && val2 is IOperand2 && !((IOperand2)((val2 is IOperand2) ? val2 : null)).Boolean)
					{
						string snippet = ((ISnippet2)APEnvironment.CreateSnippetHelper()).GetSnippet(nWLCurrentSelection.Parent, false, true, true, false, false);
						try
						{
							IDeclarationInfo[] array = ((IPreCompileContext)val4).ParseForUnknownIdentifiers(snippet, Common.GetPOUName(ProjectHandle, ObjectGuid), string.Empty);
							if (array != null && array.Length != 0)
							{
								for (int i = 0; i < array.Length; i++)
								{
									if (!array[i].Name.Equals(stName))
									{
										continue;
									}
									text = ((object)array[i].DerivedType).ToString();
									ISignature[] array2 = ((IPreCompileContext)val4).FindSignature(((object)array[i].DerivedType).ToString());
									if (array2 == null || array2.Length != 1)
									{
										break;
									}
									ISignature val5 = array2[0];
									IPreCompileContext12 val6 = (IPreCompileContext12)(object)((val4 is IPreCompileContext12) ? val4 : null);
									ILibraryTable libraryTable = ((IPreCompileContext9)val6).LibraryTable;
									ILibraryTable3 val7 = (ILibraryTable3)(object)((libraryTable is ILibraryTable3) ? libraryTable : null);
									string text3 = string.Empty;
									if (val7 != null && !string.IsNullOrEmpty(val5.LibraryPath))
									{
										if (val7.GetQualifiedOnly((IPreCompileContext)(object)val4, val5.LibraryPath))
										{
											text3 = ((ILibraryTable)val7).GetNamespaceOfLibrary(val5.LibraryPath, (IPreCompileContext9)(object)val6);
										}
										if (!string.IsNullOrEmpty(text3))
										{
											text = text3 + "." + ((object)array[i].DerivedType).ToString();
										}
									}
									break;
								}
							}
						}
						catch
						{
						}
					}
					else if (val3 != null && !val3.BoxType.Equals("???", StringComparison.InvariantCultureIgnoreCase) && (int)Common.GetOperator(val3.BoxType) != 0)
					{
						if (Common.IsBooleanOperatorsBoxItem(val3.BoxType))
						{
							text = "BOOL";
						}
						else if (val2 is IOperand4 && !((IOperand4)val2).IsInstance && !((IOperand2)(IOperand4)val2).Boolean)
						{
							string text4 = ((ISnippet2)APEnvironment.CreateSnippetHelper()).GetSnippet(nWLCurrentSelection.Parent, false, true, true, true, false);
							if (val2 is IOperand2 && ((IOperand2)val2).IsLValue)
							{
								text4 = val2.OperandExpr + " := " + text4;
							}
							text2 = text4;
							text = string.Empty;
						}
					}
					if (val4 != null && val != null && !string.IsNullOrEmpty(((ISignature)val).LibraryPath) && !string.IsNullOrEmpty(text))
					{
						IIdentifierInfo[] identifierInfo = ((IPreCompileContext)val4).GetIdentifierInfo(ObjectGuid, text);
						if (identifierInfo != null && identifierInfo.Length != 0 && identifierInfo[0].Signature != null && ((ISignature)val).ObjectGuid != identifierInfo[0].Signature.ObjectGuid)
						{
							IPrecompileLibInfo[] referencedLibraries = val4.ReferencedLibraries;
							if (referencedLibraries != null && referencedLibraries.Length != 0)
							{
								IPrecompileLibInfo[] array3 = referencedLibraries;
								foreach (IPrecompileLibInfo val8 in array3)
								{
									if (val8.Identification == ((ISignature)val).LibraryPath && !text.ToUpperInvariant().StartsWith(val8.Namespace.ToUpperInvariant() + "."))
									{
										text = $"{val8.Namespace}.{text}";
										break;
									}
								}
							}
						}
					}
					IAutoDeclareService val9 = Adapter.CreateAutoDeclareService();
					if (val9 != null)
					{
						if (val9 is IAutoDeclareService4 && text == string.Empty)
						{
							if (string.IsNullOrEmpty(text2))
							{
								text2 = stName;
							}
							text2 = "{implicit on}" + text2;
							result = ((IAutoDeclareService4)val9).Invoke2(Editor.ProjectHandle, Editor.ObjectGuid, text2, false, (string)null, stName);
						}
						else
						{
							if (string.IsNullOrEmpty(text))
							{
								text = "BOOL";
							}
							if (string.IsNullOrEmpty(text2))
							{
								text2 = stName;
							}
							if (val9 is IAutoDeclareService4)
							{
								result = ((IAutoDeclareService4)((val9 is IAutoDeclareService4) ? val9 : null)).Invoke2(_pouEditor.ProjectHandle, _pouEditor.ObjectGuid, text2, false, text, (string)null);
							}
							else
							{
								_adapter.InvokeAutoDeclare(val9, stName, bInvokedByCommand: false, text, stName);
							}
						}
					}
					_bViewportChanged = bViewportChanged;
					_nVisibleNetworkFirst = nVisibleNetworkFirst;
					_nVisibleNetworkLast = nVisibleNetworkLast;
					if (_bUpdateSymbols)
					{
						UpdateEditorContent(-1, -1L, (NetworkOperation)0);
						_bUpdateSymbols = false;
					}
				}
				finally
				{
					_bDuringAutoDeclare = false;
				}
			}
		}
		else if (nWLCurrentSelection.WorkObject is IILStatement)
		{
			try
			{
				_bDuringAutoDeclare = true;
				IAutoDeclareService4 obj3 = APEnvironment.CreateAutoDeclareService();
				Debug.Assert(obj3 != null);
				string text5 = "BOOL";
				((IAutoDeclareService)obj3).Invoke(Editor.ProjectHandle, Editor.ObjectGuid, stName, false, text5);
			}
			finally
			{
				_bDuringAutoDeclare = false;
			}
		}
		return result;
	}

	public void UnmarkAll(object tag)
	{
	}

	public void Mark(long nPosition, int nLength, object tag)
	{
	}

	internal static bool IsAllowedExpression(IExpression expr)
	{
		//IL_003b: Unknown result type (might be due to invalid IL or missing references)
		if (expr is ILiteralExpression || expr is IAddressExpression || expr is IVariableExpression || expr is ICompoAccessExpression || expr is IDeRefAccessExpression || expr is IGlobalScopeExpression)
		{
			return true;
		}
		if (expr is IIndexAccessExpression)
		{
			IExpression[] accesses = ((IIndexAccessExpression)expr).Accesses;
			for (int i = 0; i < accesses.Length; i++)
			{
				if (!IsAllowedExpression(accesses[i]))
				{
					return false;
				}
			}
			return true;
		}
		return false;
	}

	private void RemoveToolTip()
	{
		if (_win32windowEdControl != null && !_gfxEdControl.IsDisposed)
		{
			_controlToolTip.Hide(_win32windowEdControl);
		}
		_stToolTip = null;
	}

	private void NewToolTipPos(int xPos, int yPos)
	{
		if (_xPosToolTip != xPos || _yPosToolTip != yPos)
		{
			_xPosToolTip = xPos;
			_yPosToolTip = yPos;
			_iToolTipState = 0;
		}
	}

	private void ShowToolTip(string stText, int xPos, int yPos)
	{
		_stToolTip = stText;
		_xPosToolTip = xPos;
		_yPosToolTip = yPos;
		_iToolTipState = 0;
	}

	private void OnControlMouseDown(object sender, MouseEventArgs e)
	{
		switch (e.Button)
		{
		case MouseButtons.Right:
			((IEngine)APEnvironment.Engine).Frame.DisplayContextMenu(Guid.Empty, (Guid[])null, (ContextMenuFilterCallback)null, (Control)_gfxEdControl, new Point(e.X, e.Y));
			break;
		case MouseButtons.Left:
			_gfxEdControl.PointToCanvas(new Point(e.X, e.Y));
			if (_gfxEdControl.HoveredCell != null)
			{
				_dragLimitRect = new Rectangle(e.X - SystemInformation.DragSize.Width / 2, e.Y - SystemInformation.DragSize.Height / 2, SystemInformation.DragSize.Width, SystemInformation.DragSize.Height);
			}
			else
			{
				_dragLimitRect = Rectangle.Empty;
			}
			break;
		}
	}

	private void OnControlMouseLeave(object sender, EventArgs e)
	{
		if (_cellLastHover != null)
		{
			RemoveToolTip();
			_cellLastHover.Invalidate();
			_cellLastHover = null;
		}
	}

	private void PerformAction(IUndoableAction action)
	{
		action.Redo();
		_undoMgr.AddAction(action);
	}

	internal void UpdateElementContent(int iNetwork, long id)
	{
		INWLImplementationObject implementationObject = GetImplementationObject(bToModify: false);
		Debug.Assert(implementationObject != null);
		INetwork[] networkList = implementationObject.NetworkList;
		GfxCellCollection cells = _gfxEdControl.Cells;
		Debug.Assert(networkList.Length == cells.Count);
		for (int i = 0; i < networkList.Length; i++)
		{
			INetwork val = networkList[i];
			NWLNetworkCell nWLNetworkCell = cells[i] as NWLNetworkCell;
			Debug.Assert(nWLNetworkCell.Tag is long);
			Debug.Assert((long)nWLNetworkCell.Tag == NWLElementPosition.Combine(((INWLItem)val).Id, 0L));
			if (iNetwork != -1 && i != iNetwork)
			{
				continue;
			}
			LDictionary<long, NWLTextCell> lDictionary = new LDictionary<long, NWLTextCell>();
			for (int j = 0; j < nWLNetworkCell.Cells.Count; j++)
			{
				GfxCell gfxCell = nWLNetworkCell.Cells[j];
				if (gfxCell is NWLTextCell && gfxCell.Tag is long)
				{
					lDictionary.Add((long)gfxCell.Tag, gfxCell as NWLTextCell);
				}
				else
				{
					if (!(gfxCell is NWLBoxCell) && !(gfxCell is GfxContainerCell))
					{
						continue;
					}
					for (int k = 0; k < gfxCell.Cells.Count; k++)
					{
						GfxCell gfxCell2 = gfxCell.Cells[k];
						if (gfxCell2 is NWLTextCell && gfxCell2.Tag is long)
						{
							lDictionary.Add((long)gfxCell2.Tag, gfxCell2 as NWLTextCell);
						}
					}
				}
			}
			NWLTextCell value;
			if (id == -1 || id == ((INWLItem)val).Id)
			{
				if (lDictionary.TryGetValue(NWLElementPosition.Combine(((INWLItem)val).Id, 17592186044416L), out value))
				{
					value.Text = val.Title;
				}
				else if (lDictionary.TryGetValue(NWLElementPosition.Combine(((INWLItem)val).Id, 123145302310912L), out value))
				{
					value.Text = val.Comment;
				}
				else if (lDictionary.TryGetValue(NWLElementPosition.Combine(((INWLItem)val).Id, 35184372088832L), out value))
				{
					if (val.Label != null && val.Label != "")
					{
						if (val.Label.Trim().EndsWith("}"))
						{
							value.Text = val.Label;
						}
						else
						{
							value.Text = val.Label + ":";
						}
					}
					else
					{
						value.Text = "";
					}
				}
			}
			INetworkWithIL val2 = (INetworkWithIL)(object)((val is INetworkWithIL) ? val : null);
			if (val2 != null && val2.ILActive)
			{
				for (int l = 0; l < val2.ILLineCount; l++)
				{
					IILStatement iLLine = val2.GetILLine(l);
					if ((id == -1 || id == ((INWLItem)iLLine).Id) && lDictionary.TryGetValue(NWLElementPosition.Combine(((INWLItem)iLLine).Id, 0L), out value))
					{
						value.Text = iLLine.Operator + iLLine.PreFix;
						if (iLLine.PreFix == ":=" || iLLine.PreFix == "=>")
						{
							value.Alignment = StringAlignment.Far;
							value.Attributes = Attrs.Operand;
						}
						else
						{
							value.Attributes = Attrs.Operator;
							value.Alignment = StringAlignment.Near;
						}
					}
					if (id == -1 || id == ((INWLItem)iLLine.Operand).Id)
					{
						if (lDictionary.TryGetValue(NWLElementPosition.Combine(((INWLItem)iLLine.Operand).Id, 0L), out value))
						{
							value.Text = iLLine.Operand.OperandExpr + iLLine.PostFix;
						}
						else if (lDictionary.TryGetValue(NWLElementPosition.Combine(((INWLItem)iLLine.Operand).Id, 123145302310912L), out value))
						{
							value.Text = iLLine.Operand.Comment;
						}
						else if (lDictionary.TryGetValue(NWLElementPosition.Combine(((INWLItem)iLLine.Operand).Id, 158329674399744L), out value))
						{
							value.Text = ((iLLine.Operand is IOperand5) ? ((IOperand5)/*isinst with value type is only supported in some contexts*/).TheAddress : iLLine.Operand.Address);
						}
						else if (lDictionary.TryGetValue(NWLElementPosition.Combine(((INWLItem)iLLine.Operand).Id, 140737488355328L), out value))
						{
							value.Text = ((iLLine.Operand is IOperand5) ? ((IOperand5)/*isinst with value type is only supported in some contexts*/).TheSymbolComment : iLLine.Operand.SymbolComment);
						}
					}
				}
			}
			else
			{
				for (int m = 0; m < val.NetworkItemCount; m++)
				{
					IBoxTree tree = val.GetTree(m);
					if (tree != null)
					{
						BoxTreeElementUpdater boxTreeElementUpdater = new BoxTreeElementUpdater(id, lDictionary);
						tree.Visit((IBoxTreeVisitor)(object)boxTreeElementUpdater);
					}
				}
			}
			nWLNetworkCell.Invalidate();
		}
	}

	internal void MoveLeft()
	{
		//IL_000e: Unknown result type (might be due to invalid IL or missing references)
		//IL_0014: Invalid comparison between Unknown and I4
		if (_gfxEdControl.FocusedCell == null)
		{
			return;
		}
		if ((int)_dmView == 2)
		{
			if (_gfxEdControl.FocusedCell.Parent is NWLNetworkCell nWLNetworkCell)
			{
				int num = nWLNetworkCell.Cells.IndexOf(_gfxEdControl.FocusedCell);
				if (num > 0)
				{
					MoveToCell(nWLNetworkCell.Cells[num - 1]);
				}
				else
				{
					MoveToCell(nWLNetworkCell);
				}
			}
		}
		else
		{
			MoveToCell(_gfxEdControl.GetSelectableLeftNeighborCell(_gfxEdControl.FocusedCell));
		}
	}

	internal void MoveRight()
	{
		//IL_0011: Unknown result type (might be due to invalid IL or missing references)
		//IL_0017: Invalid comparison between Unknown and I4
		if (_gfxEdControl.FocusedCell == null)
		{
			return;
		}
		if ((int)_dmView == 2 && _gfxEdControl.FocusedCell.Parent is NWLNetworkCell)
		{
			NWLNetworkCell nWLNetworkCell = _gfxEdControl.FocusedCell.Parent as NWLNetworkCell;
			int num = nWLNetworkCell.Cells.IndexOf(_gfxEdControl.FocusedCell);
			if (num != nWLNetworkCell.Cells.Count - 1 && num >= 0)
			{
				MoveToCell(nWLNetworkCell.Cells[num + 1]);
			}
			else
			{
				MoveToCell(nWLNetworkCell);
			}
		}
		else
		{
			GfxCell selectableRightNeighborCell = _gfxEdControl.GetSelectableRightNeighborCell(_gfxEdControl.FocusedCell);
			if (selectableRightNeighborCell != null && selectableRightNeighborCell.TopLevelParent == _gfxEdControl.FocusedCell.TopLevelParent)
			{
				MoveToCell(selectableRightNeighborCell);
			}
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
		if (!CellSelectionHandler(_gfxEdControl.FocusedCell, cell, flag, flag2, GfxSelectionEvent.MouseDown))
		{
			if (!flag && !flag2)
			{
				_gfxEdControl.DeselectAll();
			}
			_gfxEdControl.FocusedCell = cell;
			_gfxEdControl.FocusedCell.Selected = true;
		}
		if (cell is NWLTextCell)
		{
			if (cell is NWLILTextCell)
			{
				((NWLTextCell)cell).BeginEdit();
			}
			else
			{
				cell.Focus();
			}
		}
		else
		{
			_gfxEdControl.EnsureVisible(cell.AbsoluteBounds);
		}
	}

	private void SelectILLine(int nIndexNetwork, long idILLine, bool bOpenForEdit)
	{
		GfxCellCollection cells = _gfxEdControl.Cells;
		for (int i = 0; i < cells.Count; i++)
		{
			if (!(cells[i] is NWLNetworkCell nWLNetworkCell) || nWLNetworkCell.Number != nIndexNetwork + 1)
			{
				continue;
			}
			if (!(FindCell(idILLine, nWLNetworkCell) is NWLTextCell nWLTextCell))
			{
				break;
			}
			INetwork network = GetImplementationObject(bToModify: false).GetNetwork(nIndexNetwork);
			INetworkWithIL val = (INetworkWithIL)(object)((network is INetworkWithIL) ? network : null);
			IILStatement val2 = null;
			if (val != null)
			{
				for (int j = 0; j < val.ILLineCount; j++)
				{
					IILStatement iLLine = val.GetILLine(j);
					if (((INWLItem)iLLine).Id == idILLine || (iLLine.Operand != null && ((INWLItem)iLLine.Operand).Id == idILLine))
					{
						val2 = iLLine;
						break;
					}
				}
			}
			if (val2 != null)
			{
				SelectCellsOfILLine(nWLNetworkCell, val2, bNewState: true);
			}
			else
			{
				_gfxEdControl.DeselectAll();
				nWLTextCell.Selected = true;
			}
			_gfxEdControl.Focus();
			_gfxEdControl.FocusedCell = nWLTextCell;
			if (bOpenForEdit)
			{
				nWLTextCell.BeginEdit();
			}
			break;
		}
	}

	internal void ToggleNetworkOutCommentState(string[] arguments)
	{
		INWLImplementationObject implementationObject = GetImplementationObject(bToModify: false);
		if (implementationObject != null)
		{
			NWLCurrentSelection nWLCurrentSelection = new NWLCurrentSelection(arguments, 0, implementationObject, bCloneNetwork: true);
			if (nWLCurrentSelection.IndexCurrentNetwork != -1)
			{
				nWLCurrentSelection.CurrentNetwork.OutCommented = !nWLCurrentSelection.CurrentNetwork.OutCommented;
				PerformAction((IUndoableAction)(object)new ReplaceNetworkAction(this, nWLCurrentSelection.IndexCurrentNetwork, nWLCurrentSelection.CurrentNetwork));
				Select(Convert.ToInt64(arguments[0]), 0);
			}
		}
	}

	internal bool ExecuteCommand(Guid guidCommand, params string[] stArguments)
	{
		LList<string> lList = new LList<string>();
		ICommandManager commandManager = ((IEngine)APEnvironment.Engine).CommandManager;
		ICommandManager2 val = (ICommandManager2)(object)((commandManager is ICommandManager2) ? commandManager : null);
		Debug.Assert(val != null);
		foreach (string text in stArguments)
		{
			if (text == null)
			{
				break;
			}
			lList.Add(text);
		}
		val.ExecuteCommand(guidCommand, GetSelectionAsArgument(lList));
		return true;
	}

	internal int SmartAppend(IBoxTreeBox ibtbFirst, IBoxTreeBox ibtbSecond)
	{
		if (ibtbFirst != null && ibtbFirst.BoxType.Length > 3 && ibtbFirst.BoxType.Substring(0, 3) == "SF_" && ibtbSecond != null && ibtbSecond.BoxType.Length > 3 && ibtbSecond.BoxType.Substring(0, 3) == "SF_")
		{
			return 2;
		}
		return 0;
	}

	private void CheckInputsForEmptyPin(IBoxTreeBox ibtb)
	{
		if (!Ad.IsSafetyEditor)
		{
			return;
		}
		IBoxTree[] inputItemList = ibtb.InputItemList;
		foreach (IBoxTree val in inputItemList)
		{
			if (val is IBoxTreeOperand)
			{
				IOperand operand = ((IBoxTreeOperand)((val is IBoxTreeOperand) ? val : null)).Operand;
				if (ibtb.Instance.OperandExpr == null)
				{
					Adapter.SetOperandEmptyPin(operand, value: false);
				}
				else if (string.Empty == operand.OperandExpr)
				{
					Adapter.SetOperandEmptyPin(operand, value: true);
				}
			}
		}
	}

	internal void UpdateFBParams(string[] arguments)
	{
		INWLImplementationObject implementationObject = GetImplementationObject(bToModify: false);
		if (implementationObject != null)
		{
			object workObject = new NWLCurrentSelection(arguments, 0, implementationObject, bCloneNetwork: false).WorkObject;
			IBoxTreeBox val = (IBoxTreeBox)((workObject is IBoxTreeBox) ? workObject : null);
			if (val != null)
			{
				string[] array = new string[arguments.Length + 4];
				array[0] = val.BoxType;
				array[1] = string.Empty;
				array[2] = "-2";
				array[3] = Pos.Inside.ToString();
				arguments.CopyTo(array, 4);
				InsertBox(array);
			}
		}
	}

	internal void RemoveUnusedFBParams(string[] arguments)
	{
		//IL_0058: Unknown result type (might be due to invalid IL or missing references)
		//IL_005f: Invalid comparison between Unknown and I4
		//IL_0062: Unknown result type (might be due to invalid IL or missing references)
		//IL_0069: Invalid comparison between Unknown and I4
		//IL_006c: Unknown result type (might be due to invalid IL or missing references)
		//IL_0073: Invalid comparison between Unknown and I4
		//IL_012b: Unknown result type (might be due to invalid IL or missing references)
		//IL_0294: Unknown result type (might be due to invalid IL or missing references)
		//IL_029b: Invalid comparison between Unknown and I4
		//IL_014b: Unknown result type (might be due to invalid IL or missing references)
		//IL_029e: Unknown result type (might be due to invalid IL or missing references)
		//IL_02a5: Invalid comparison between Unknown and I4
		//IL_02ad: Unknown result type (might be due to invalid IL or missing references)
		INWLImplementationObject implementationObject = GetImplementationObject(bToModify: false);
		if (implementationObject == null)
		{
			return;
		}
		NWLCurrentSelection nWLCurrentSelection = new NWLCurrentSelection(arguments, 0, implementationObject, bCloneNetwork: true);
		object workObject = nWLCurrentSelection.WorkObject;
		IBoxTreeBox2 val = (IBoxTreeBox2)((workObject is IBoxTreeBox2) ? workObject : null);
		if (val == null)
		{
			return;
		}
		IOperand[] list = ((IBoxTreeBox)val).Outputs.List;
		bool enByPropertyOrParam = Common.GetEnByPropertyOrParam((IBoxTreeBox)(object)val);
		bool enoByPropertyOrParam = Common.GetEnoByPropertyOrParam((IBoxTreeBox)(object)val);
		int num = val.MinInputPinCount;
		int num2 = 0;
		if (enByPropertyOrParam)
		{
			num++;
		}
		if ((int)((IBoxTreeBox)val).CallType != 88 && (int)((IBoxTreeBox)val).CallType != 93 && (int)((IBoxTreeBox)val).CallType != 60)
		{
			num2 = 1;
			if (enoByPropertyOrParam)
			{
				num2++;
			}
		}
		int num3 = list.Length - 1;
		while (num3 >= 0 && ((IBoxTreeBox)val).Outputs.List.Length > num2)
		{
			if (list[num3] != null && (list[num3].OperandExpr.Trim().Length == 0 || list[num3].OperandExpr == "???"))
			{
				((IBoxTreeBox)val).Outputs.RemoveOutputItem(num3);
				if (((IBoxTreeBox)val).OutputParams.Names.Length > num3)
				{
					((IBoxTreeBox)val).OutputParams.RemoveParam(num3);
				}
			}
			num3--;
		}
		IBoxTree[] inputItemList = ((IBoxTreeBox)val).InputItemList;
		int num4 = inputItemList.Length - 1;
		while (num4 >= num && ((IBoxTreeBox)val).InputItemList.Length > num)
		{
			if (inputItemList[num4] is IBoxTreeOperand && (((IBoxTreeOperand)inputItemList[num4]).Operand.OperandExpr.Trim().Length == 0 || ((IBoxTreeOperand)inputItemList[num4]).Operand.OperandExpr == "???"))
			{
				bool flag = true;
				if (((IBoxTreeBox)val).InputParams.Names.Length > num4)
				{
					if (((IBoxTreeBox)val).InputParams.Types[num4].EndsWith("[REF]"))
					{
						flag = false;
					}
					else
					{
						((IBoxTreeBox)val).InputParams.RemoveParam(num4);
					}
				}
				if (flag)
				{
					((IBoxTreeBox)val).RemoveInputItem(num4);
				}
			}
			num4--;
		}
		IBoxTree tree = nWLCurrentSelection.CurrentNetwork.GetTree(nWLCurrentSelection.IndexNetworkItem);
		if (tree is IBoxTreeAssign)
		{
			IBoxTreeAssign val2 = (IBoxTreeAssign)(object)((tree is IBoxTreeAssign) ? tree : null);
			if (((INWLItem)val2.RValue).Id == ((INWLItem)val).Id && val2.Outputs.List.Length == 1)
			{
				IOperand val3 = val2.Outputs.List[0];
				if (!val3.Flags.Jump && !val3.Flags.Return && val3.OperandExpr == "???")
				{
					nWLCurrentSelection.CurrentNetwork.SetTree(nWLCurrentSelection.IndexNetworkItem, (IBoxTree)(object)val);
				}
			}
		}
		tree = nWLCurrentSelection.CurrentNetwork.GetTree(nWLCurrentSelection.IndexNetworkItem);
		if (tree is IBoxTreeBox && ((INWLItem)tree).Id == ((INWLItem)val).Id && (int)((IBoxTreeBox)val).CallType != 87 && (int)((IBoxTreeBox)val).CallType != 118 && (int)Common.GetOperator(((IBoxTreeBox)val).BoxType) == 0 && !enoByPropertyOrParam)
		{
			int? boxMainOutputIndex = Common.GetBoxMainOutputIndex((IBoxTreeBox)(object)val);
			if (boxMainOutputIndex.HasValue)
			{
				((IBoxTreeBox)val).Outputs.RemoveOutputItem(boxMainOutputIndex.Value);
				if (((IBoxTreeBox)val).OutputParams.Names.Length > boxMainOutputIndex.Value)
				{
					((IBoxTreeBox)val).OutputParams.RemoveParam(boxMainOutputIndex.Value);
				}
			}
		}
		PerformAction((IUndoableAction)(object)new ReplaceNetworkAction(this, nWLCurrentSelection.IndexCurrentNetwork, nWLCurrentSelection.CurrentNetwork));
		Select(PositionHelper.CombinePosition(NWLElementPosition.Combine(((INWLItem)val).Id, 105553116266496L), 0), -1);
	}

	internal void SetOutput(string[] arguments)
	{
		INWLImplementationObject implementationObject = GetImplementationObject(bToModify: false);
		if (implementationObject == null)
		{
			return;
		}
		NWLCurrentSelection nWLCurrentSelection = new NWLCurrentSelection(arguments, 0, implementationObject, bCloneNetwork: true);
		if (nWLCurrentSelection.IndexCurrentNetwork == -1 || nWLCurrentSelection.WorkObject == null)
		{
			return;
		}
		object workObject = nWLCurrentSelection.WorkObject;
		IOperand val = (IOperand)((workObject is IOperand) ? workObject : null);
		if (val != null)
		{
			IBoxTree obj = nWLCurrentSelection.Parent;
			IBoxTreeBox val2 = (IBoxTreeBox)(object)((obj is IBoxTreeBox) ? obj : null);
			if (val2 != null)
			{
				Common.ChangeBoxMainOutputIndex(val2, val, nWLCurrentSelection.IndexInParent);
				PerformAction((IUndoableAction)(object)new ReplaceNetworkAction(this, nWLCurrentSelection.IndexCurrentNetwork, nWLCurrentSelection.CurrentNetwork));
				RestoreSelection(arguments);
			}
		}
	}

	internal void NormalizeNetworks(string[] arguments)
	{
		INWLImplementationObject implementationObject = GetImplementationObject(bToModify: false);
		NWLCurrentSelection nWLCurrentSelection = new NWLCurrentSelection(arguments, 0, implementationObject, bCloneNetwork: false);
		if (nWLCurrentSelection.WorkObject != null || nWLCurrentSelection.IndexCurrentNetwork == -1)
		{
			return;
		}
		INetwork[] networkList = implementationObject.NetworkList;
		bool flag = false;
		try
		{
			_undoMgr.BeginCompoundAction(string.Empty);
			for (int i = 0; i < networkList.Length; i++)
			{
				INetwork val = networkList[i];
				INetwork inw = null;
				for (int j = 0; j < nWLCurrentSelection.SelectedItems.Length; j++)
				{
					if (nWLCurrentSelection.SelectedItems[j] is INetwork && ((INWLItem)val).Id == nWLCurrentSelection.SelectedItems[j].Id)
					{
						if (val is ICloneable cloneable)
						{
							object obj = cloneable.Clone();
							inw = (INetwork)((obj is INetwork) ? obj : null);
						}
						NormalizeNetwork(inw);
						PerformAction((IUndoableAction)(object)new ReplaceNetworkAction(this, i, inw));
					}
				}
			}
			flag = true;
		}
		finally
		{
			_undoMgr.EndCompoundAction();
			if (!flag)
			{
				_undoMgr.Undo();
			}
		}
		RestoreSelection(arguments);
	}

	private void GetVisibleNetworks(Point pScrollOffset, out int iStart, out int iEnd)
	{
		iStart = -1;
		iEnd = -1;
		GfxCellCollection cells = _gfxEdControl.Cells;
		Rectangle rect = _gfxEdControl.RectangleToCanvas(_gfxEdControl.ClientRectangle);
		rect.Offset(pScrollOffset);
		for (int i = 0; i < cells.Count; i++)
		{
			if (cells[i].AbsoluteBounds.IntersectsWith(rect))
			{
				if (iStart == -1)
				{
					iStart = i;
				}
				iEnd = i;
			}
			else if (iStart != -1)
			{
				break;
			}
		}
	}

	internal void BeginOfDocument()
	{
		_gfxEdControl.AutoScrollPosition = new Point(0, 0);
		_gfxEdControl.DeselectAll();
		if (_gfxEdControl.Cells.Count != 0)
		{
			_gfxEdControl.Cells[0].Selected = true;
			_gfxEdControl.Cells[0].Focus();
		}
	}

	internal void EndOfDocument()
	{
		_gfxEdControl.AutoScrollPosition = new Point(0, _gfxEdControl.AutoScrollMinSize.Height);
		_gfxEdControl.DeselectAll();
		int count = _gfxEdControl.Cells.Count;
		if (count != 0)
		{
			_gfxEdControl.Cells[count - 1].Selected = true;
			_gfxEdControl.Cells[count - 1].Focus();
		}
	}

	internal void PageUp()
	{
		int num = _gfxEdControl.ClientSize.Height - 2 * SystemInformation.HorizontalScrollBarHeight;
		int num2 = Math.Abs(_gfxEdControl.AutoScrollPosition.Y) - num;
		int count = _gfxEdControl.Cells.Count;
		_gfxEdControl.DeselectAll();
		if (num2 <= 0)
		{
			_gfxEdControl.AutoScrollPosition = new Point(0, 0);
			if (count != 0)
			{
				_gfxEdControl.Cells[0].Selected = true;
				_gfxEdControl.Cells[0].Focus();
			}
			return;
		}
		_gfxEdControl.AutoScrollPosition = new Point(0, num2);
		GfxCellCollection cells = _gfxEdControl.Cells;
		for (int i = 0; i < count; i++)
		{
			if ((cells[i].AbsoluteBounds.Top < num2 && cells[i].AbsoluteBounds.Bottom > num2 + num) || cells[i].AbsoluteBounds.Top > num2)
			{
				_gfxEdControl.Cells[i].Selected = true;
				_gfxEdControl.Cells[i].Focus();
				break;
			}
		}
	}

	internal void PageDown()
	{
		int num = _gfxEdControl.ClientSize.Height - 2 * SystemInformation.HorizontalScrollBarHeight;
		int num2 = Math.Abs(_gfxEdControl.AutoScrollPosition.Y) + num;
		int count = _gfxEdControl.Cells.Count;
		_gfxEdControl.DeselectAll();
		if (num2 + num >= _gfxEdControl.AutoScrollMinSize.Height)
		{
			num2 = _gfxEdControl.AutoScrollMinSize.Height;
			_gfxEdControl.AutoScrollPosition = new Point(0, num2);
			if (count != 0)
			{
				_gfxEdControl.Cells[count - 1].Selected = true;
				_gfxEdControl.Cells[count - 1].Focus();
			}
			return;
		}
		_gfxEdControl.AutoScrollPosition = new Point(0, num2);
		GfxCellCollection cells = _gfxEdControl.Cells;
		for (int i = 0; i < count; i++)
		{
			if ((cells[i].AbsoluteBounds.Top < num2 && cells[i].AbsoluteBounds.Bottom > num2 + num) || cells[i].AbsoluteBounds.Top > num2)
			{
				_gfxEdControl.Cells[i].Selected = true;
				_gfxEdControl.Cells[i].Focus();
				break;
			}
		}
	}

	private void OnKeyDown(object sender, KeyEventArgs e)
	{
		if (e.KeyCode == Keys.Return && e.Control)
		{
			GeneralActionsBeforeCommand();
			Focus();
			_adapter.ExecuteCommandInsertILLine(Pos.Down.ToString(), null);
			e.Handled = true;
		}
		else if (e.KeyCode == Keys.Down)
		{
			GeneralActionsBeforeCommand();
			MoveDown();
			e.Handled = true;
		}
		else if (e.KeyCode == Keys.Up)
		{
			GeneralActionsBeforeCommand();
			MoveUp();
			e.Handled = true;
		}
		else if ((e.KeyCode == Keys.Tab && !e.Shift) || e.KeyCode == Keys.Right)
		{
			GeneralActionsBeforeCommand();
			MoveRight();
			e.Handled = true;
		}
		else if ((e.KeyCode == Keys.Tab && e.Shift) || e.KeyCode == Keys.Left)
		{
			GeneralActionsBeforeCommand();
			MoveLeft();
			e.Handled = true;
		}
		else if (e.KeyCode == Keys.Prior && !e.Shift && !e.Control)
		{
			PageUp();
			e.Handled = true;
		}
		else if (e.KeyCode == Keys.Next && !e.Shift && !e.Control)
		{
			PageDown();
			e.Handled = true;
		}
		else if (e.KeyCode == Keys.Home)
		{
			if (!e.Shift && !e.Control)
			{
				if (_gfxEdControl.FocusedCell != null && _gfxEdControl.FocusedCell.TopLevelParent is NWLNetworkCell)
				{
					MoveToCell((_gfxEdControl.FocusedCell.TopLevelParent as NWLNetworkCell).NavigationFirstCell);
				}
			}
			else if (!e.Shift && e.Control)
			{
				BeginOfDocument();
				e.Handled = true;
			}
		}
		else if (e.KeyCode == Keys.End)
		{
			if (!e.Shift && !e.Control)
			{
				if (_gfxEdControl.FocusedCell != null && _gfxEdControl.FocusedCell.TopLevelParent is NWLNetworkCell)
				{
					MoveToCell((_gfxEdControl.FocusedCell.TopLevelParent as NWLNetworkCell).NavigationLastCell);
				}
			}
			else if (!e.Shift && e.Control)
			{
				EndOfDocument();
				e.Handled = true;
			}
		}
		else if (e.KeyCode == Keys.Escape)
		{
			INWLImplementationObject implementationObject = GetImplementationObject(bToModify: false);
			if (implementationObject != null)
			{
				if (_startPointSel != null)
				{
					int indexCurrentNetwork = _startPointSel.IndexCurrentNetwork;
					_startPointSel = null;
					UpdateNetwork(implementationObject, indexCurrentNetwork);
				}
				else
				{
					UpdateEditorContent(-1, -1L, (NetworkOperation)0);
				}
				e.Handled = true;
			}
		}
		else
		{
			e.Handled = false;
		}
	}

	internal long SetBranchPoint(string[] arguments)
	{
		INWLImplementationObject implementationObject = GetImplementationObject(bToModify: false);
		if (implementationObject != null)
		{
			NWLCurrentSelection nWLCurrentSelection = new NWLCurrentSelection(arguments, 1, implementationObject, bCloneNetwork: true);
			if (nWLCurrentSelection.IndexCurrentNetwork != -1 && nWLCurrentSelection.WorkObject != null)
			{
				if (_startPointSel != null)
				{
					return InsertParallelBranch(_startPointSel, nWLCurrentSelection, Pos.Down);
				}
				_startPointSel = nWLCurrentSelection;
				UpdateNetwork(implementationObject, nWLCurrentSelection.IndexCurrentNetwork);
			}
		}
		return -1L;
	}

	public void FinishBranchInsertion()
	{
		LList<string> lList = new LList<string>();
		lList.Add(Pos.Down.ToString());
		string[] selectionAsArgument = GetSelectionAsArgument(lList);
		long num = SetBranchPoint(selectionAsArgument);
		if (num != -1)
		{
			_bUpdate = true;
			Select(num, -1);
		}
	}

	public void DeclareAutoname()
	{
		LList<string> lList = new LList<string>();
		GetSelectionAsArgument(lList);
		lList.Insert(0, LastAutoName);
		string[] array = lList.ToArray();
		IAutoDeclare[] array2 = HandleAutoDeclare(array, LastAutoName);
		if (array2 != null && array2.Length == 1)
		{
			if (array2[0].Name != LastAutoName)
			{
				array[0] = array2[0].Name;
				ChangeText(array, bSuppressAutoDeclare: true);
			}
		}
		else
		{
			if (!string.IsNullOrEmpty(LastAutoName))
			{
				array[0] = "???";
			}
			ChangeText(array, bSuppressAutoDeclare: true);
		}
		LastAutoName = string.Empty;
	}

	internal void InsertILLine(string[] arguments)
	{
		//IL_0001: Unknown result type (might be due to invalid IL or missing references)
		//IL_0007: Invalid comparison between Unknown and I4
		if ((int)_dmView != 2)
		{
			return;
		}
		bool flag = Common.ToPosition(arguments[0]) == Pos.Down;
		INWLImplementationObject implementationObject = GetImplementationObject(bToModify: false);
		if (implementationObject == null)
		{
			return;
		}
		NWLCurrentSelection nWLCurrentSelection = new NWLCurrentSelection(arguments, 1, implementationObject, bCloneNetwork: false);
		if (nWLCurrentSelection.CurrentNetwork == null)
		{
			return;
		}
		INetwork currentNetwork = nWLCurrentSelection.CurrentNetwork;
		INetworkWithIL val = (INetworkWithIL)(object)((currentNetwork is INetworkWithIL) ? currentNetwork : null);
		if (val != null && val.ILActive)
		{
			int num = nWLCurrentSelection.IndexInParent;
			if (num == -1 || num > val.ILLineCount)
			{
				num = val.ILLineCount;
			}
			else if (flag)
			{
				num++;
			}
			LList<IILStatement> lList = new LList<IILStatement>();
			IILStatement val2 = APEnvironment.CreateILStatement();
			((INWLItem)val2).Id = -1L;
			val2.Operand = APEnvironment.CreateOperand();
			val2.Operand.OperandExpr = "";
			val2.PostFix = "";
			val2.PreFix = "";
			val2.Operator = "";
			lList.Add(val2);
			PerformAction((IUndoableAction)(object)new InsertILLinesAction(this, nWLCurrentSelection.IndexCurrentNetwork, num, lList));
			SelectILLine(nWLCurrentSelection.IndexCurrentNetwork, ((INWLItem)val2).Id, bOpenForEdit: true);
		}
	}

	internal void DeleteILLine(string[] arguments)
	{
		INWLImplementationObject implementationObject = GetImplementationObject(bToModify: false);
		if (implementationObject == null)
		{
			return;
		}
		NWLCurrentSelection nWLCurrentSelection = new NWLCurrentSelection(arguments, 0, implementationObject, bCloneNetwork: false);
		if (nWLCurrentSelection.CurrentNetwork == null)
		{
			return;
		}
		INetwork currentNetwork = nWLCurrentSelection.CurrentNetwork;
		INetworkWithIL val = (INetworkWithIL)(object)((currentNetwork is INetworkWithIL) ? currentNetwork : null);
		if (val == null || !val.ILActive)
		{
			return;
		}
		int num = nWLCurrentSelection.IndexInParent;
		if (num == -1)
		{
			num = val.ILLineCount - 1;
		}
		if (num != -1)
		{
			PerformAction((IUndoableAction)(object)new RemoveILLinesAction(this, nWLCurrentSelection.IndexCurrentNetwork, num, 1));
			if (val.ILLineCount > num)
			{
				SelectILLine(nWLCurrentSelection.IndexCurrentNetwork, ((INWLItem)val.GetILLine(num)).Id, bOpenForEdit: true);
			}
			else if (val.ILLineCount > 1)
			{
				SelectILLine(nWLCurrentSelection.IndexCurrentNetwork, ((INWLItem)val.GetILLine(val.ILLineCount - 1)).Id, bOpenForEdit: true);
			}
		}
	}

	private void FindILLineById(INetworkWithIL inwil, long id, ref IILStatement illine, ref int iIndex)
	{
		illine = null;
		iIndex = -1;
		long itemId = NWLElementPosition.GetItemId(id);
		for (int i = 0; i < inwil.ILLineCount; i++)
		{
			IILStatement iLLine = inwil.GetILLine(i);
			if (itemId == ((INWLItem)iLLine).Id || (iLLine.Operand != null && itemId == ((INWLItem)iLLine.Operand).Id))
			{
				illine = iLLine;
				iIndex = i;
				break;
			}
		}
	}

	private static bool _IsExcludedFromBuild(IMetaObject metaObject)
	{
		return ((ILanguageModelManager21)APEnvironment.LanguageModelMgr).IsExcludedFromBuild(metaObject.ProjectHandle, metaObject.ObjectGuid);
	}

	private void AdaptBoxConnectionsByAttributeAndType(IBoxTreeBox inputBox, IBoxTreeBox boxToBeInserted, bool bAdaptMainOutput)
	{
		Common.GetIndicesToConnect(boxToBeInserted, inputBox, ProjectHandle, ObjectGuid, GetImplementationObject(bToModify: false), out var nIndexToInsert, out var nIndexInInput);
		if (bAdaptMainOutput)
		{
			int? boxMainOutputIndex = Common.GetBoxMainOutputIndex(inputBox);
			if (boxMainOutputIndex.HasValue && boxMainOutputIndex.Value != nIndexInInput)
			{
				IOperand iop = APEnvironment.CreateOperand();
				Common.ChangeBoxMainOutputIndex(inputBox, iop, nIndexInInput);
			}
		}
		if (!boxToBeInserted.InputItemList.Contains((IBoxTree)(object)inputBox))
		{
			Common.ReplaceBoxInput(boxToBeInserted, nIndexToInsert, (IBoxTree)(object)inputBox);
		}
	}

	private static bool ChangeForceValueServiceInvoke(IChangeForceValueService cfs, string stExpression, ICompiledType cType, string stCurrentValue, ref object oPreparedValue, bool bForced, Guid application)
	{
		//IL_0009: Unknown result type (might be due to invalid IL or missing references)
		if (cfs is IChangeForceValueService2)
		{
			return ((IChangeForceValueService2)cfs).Invoke(stExpression, cType, stCurrentValue, ref oPreparedValue, bForced, application);
		}
		return cfs.Invoke(stExpression, ((object)cType).ToString(), stCurrentValue, ref oPreparedValue, bForced);
	}

	internal void PrepareValue(IHasOnlineValue cellOnline)
	{
		//IL_00df: Unknown result type (might be due to invalid IL or missing references)
		//IL_00e6: Invalid comparison between Unknown and I4
		//IL_012a: Unknown result type (might be due to invalid IL or missing references)
		//IL_0151: Unknown result type (might be due to invalid IL or missing references)
		//IL_0163: Unknown result type (might be due to invalid IL or missing references)
		//IL_0169: Invalid comparison between Unknown and I4
		Debug.Assert(cellOnline.Online != null);
		IOnlineVarRef val = null;
		IVarRef val2 = null;
		if (cellOnline.Online is NWLVarRefOnlineValue nWLVarRefOnlineValue)
		{
			val = nWLVarRefOnlineValue.OnlineVarRef;
			val2 = nWLVarRefOnlineValue.VarRef;
		}
		else if (cellOnline.Online is NWLNegatedOnlineValue && (cellOnline.Online as NWLNegatedOnlineValue).OriginalValue is NWLVarRefOnlineValue nWLVarRefOnlineValue2)
		{
			val = nWLVarRefOnlineValue2.OnlineVarRef;
			val2 = nWLVarRefOnlineValue2.VarRef;
		}
		if (val == null || val.Expression == null || val.Expression.Type == null || val2.AddressInfo is IComplexAddressInfo)
		{
			return;
		}
		if (val is IOnlineVarRef6 && ((IOnlineVarRef5)((val is IOnlineVarRef6) ? val : null)).FlowControl)
		{
			((IEngine)APEnvironment.Engine).MessageService.Error(Strings.NWLErrCouldNotPrepareOrForceFlow);
			return;
		}
		if (val2.GetFlag((VarRefFlag)1))
		{
			((IEngine)APEnvironment.Engine).MessageService.Error(Strings.NWLErrCouldNotPrepareOrForceConstants);
			return;
		}
		if ((int)((IType)val.Expression.Type).Class == 25 && val is IOnlineVarRef6)
		{
			IMonitoringExpression monitoringExpression = (IMonitoringExpression)(object)((IOnlineVarRef6)((val is IOnlineVarRef6) ? val : null)).GetMonitoringExpression();
			if (monitoringExpression != null && monitoringExpression.VarRef != null && monitoringExpression.VarRef.ConstantValue != null)
			{
				((IEngine)APEnvironment.Engine).MessageService.Information(Strings.NWLErrCouldNotForceEnum);
				return;
			}
		}
		if ((int)val.State != 0)
		{
			((IEngine)APEnvironment.Engine).MessageService.Information(Strings.NWLErrCouldNotForceInvalid);
			return;
		}
		if ((int)((IType)val.Expression.Type).Class == 0 || (int)((IType)val.Expression.Type).Class == 1)
		{
			if (val.Forced)
			{
				IChangeForceValueService obj = APEnvironment.CreateChangeForceValueService();
				Debug.Assert(obj != null);
				object oPreparedValue = val.PreparedValue;
				if (ChangeForceValueServiceInvoke(obj, ((IExprement)val.Expression).ToString(), val.Expression.Type, val.Value.ToString(), ref oPreparedValue, val.Forced, _onlineState.OnlineApplication))
				{
					val.PreparedValue = oPreparedValue;
				}
				return;
			}
			bool num = (bool)val.Value;
			bool? flag = null;
			if (val.PreparedValue != null)
			{
				if (val.PreparedValue == PreparedValues.Unforce || val.PreparedValue == PreparedValues.UnforceAndRestore)
				{
					flag = null;
				}
				else if (val.PreparedValue is bool)
				{
					flag = (bool)val.PreparedValue;
				}
			}
			flag = (num ? ((!flag.HasValue) ? new bool?(false) : ((!flag.Value) ? new bool?(true) : null)) : ((!flag.HasValue) ? new bool?(true) : ((!flag.Value) ? null : new bool?(false))));
			val.PreparedValue = flag;
			return;
		}
		IChangeForceValueService val3 = APEnvironment.CreateChangeForceValueService();
		Debug.Assert(val3 != null);
		object oPreparedValue2 = val.PreparedValue;
		while (ChangeForceValueServiceInvoke(val3, ((IExprement)val.Expression).ToString(), val.Expression.Type, val.Value.ToString(), ref oPreparedValue2, val.Forced, _onlineState.OnlineApplication))
		{
			try
			{
				val.PreparedValue = oPreparedValue2;
				break;
			}
			catch
			{
				string text = string.Format(Strings.WrongValueType, val.Expression.Type);
				((IEngine)APEnvironment.Engine).MessageService.Error(text);
			}
		}
	}

	internal void RemoveElementInParallelBranch(NWLCurrentSelection nwlcursel)
	{
		IBoxTree obj = nwlcursel.Parent;
		IBoxTreeParallel val = (IBoxTreeParallel)(object)((obj is IBoxTreeParallel) ? obj : null);
		int indexInParent = nwlcursel.IndexInParent;
		if (val == null)
		{
			return;
		}
		if (indexInParent == -1)
		{
			((IBoxTree)val).SetInputTree(0, (IBoxTree)null);
			PerformAction((IUndoableAction)(object)new ReplaceNetworkAction(this, nwlcursel.IndexCurrentNetwork, nwlcursel.CurrentNetwork));
			Select(PositionHelper.CombinePosition(NWLElementPosition.Combine(((INWLItem)val).Id, 0L), 0), -1);
			return;
		}
		ParallelBranchParentFinder parallelBranchParentFinder = new ParallelBranchParentFinder(val, indexInParent);
		_ = parallelBranchParentFinder.Parent;
		_ = parallelBranchParentFinder.LastElement;
		IBoxTree val2 = val.Trees[indexInParent];
		if (nwlcursel.WorkObject is IBoxTreeBox)
		{
			object workObject = nwlcursel.WorkObject;
			IBoxTreeBox val3 = (IBoxTreeBox)((workObject is IBoxTreeBox) ? workObject : null);
			if (val3.InputItemList.Length != 0)
			{
				if (val3.InputItemList[0] is IBoxTreeTerminator)
				{
					val.Remove(indexInParent);
				}
				else
				{
					val.Set(indexInParent, val3.InputItemList[0]);
				}
			}
		}
		else if (nwlcursel.WorkObject is IBoxTreeOperand)
		{
			val.Remove(indexInParent);
		}
		if (val.Trees.Length == 1)
		{
			IBoxTree val4 = val.Input;
			if (val4 == null)
			{
				IBoxTreeTerminator obj2 = APEnvironment.CreateBoxTreeTerminator();
				((IBoxTree)obj2).SetInputTree(0, (IBoxTree)null);
				val4 = (IBoxTree)(object)obj2;
			}
			val2 = val.Trees[0];
			ParallelBranchParentFinder parallelBranchParentFinder2 = new ParallelBranchParentFinder(val, 0);
			IBoxTree val5 = parallelBranchParentFinder2.Parent;
			IBoxTree lastElement = parallelBranchParentFinder2.LastElement;
			if (val5 is IBoxTreeBox)
			{
				if (lastElement is IBoxTreeOperand)
				{
					IBoxTreeBox val6 = (IBoxTreeBox)(object)APEnvironment.CreateBoxTreeBox();
					val6.BoxType = "AND";
					val6.CallType = (Operator)127;
					val6.AppendInputItem(val4);
					val6.AppendInputItem(lastElement);
					val5.SetInputTree(0, (IBoxTree)(object)val6);
				}
				else if (lastElement is IBoxTreeTerminator)
				{
					val5.SetInputTree(0, val4);
				}
			}
			else if (val5 is IBoxTreeParallel)
			{
				if (lastElement is IBoxTreeOperand)
				{
					IBoxTreeBox val7 = (IBoxTreeBox)(object)APEnvironment.CreateBoxTreeBox();
					val7.BoxType = "AND";
					val7.CallType = (Operator)127;
					val7.AppendInputItem(val4);
					val7.AppendInputItem(lastElement);
					val5.SetInputTree(0, (IBoxTree)(object)val7);
				}
				else if (lastElement is IBoxTreeTerminator)
				{
					val5.SetInputTree(0, val4);
				}
			}
			else if (val5 == null && lastElement is IBoxTreeOperand)
			{
				IBoxTreeBox2 obj3 = APEnvironment.CreateBoxTreeBox();
				((IBoxTreeBox)obj3).BoxType = "AND";
				((IBoxTreeBox)obj3).CallType = (Operator)127;
				((IBoxTreeBox)obj3).AppendInputItem(val4);
				((IBoxTreeBox)obj3).AppendInputItem(lastElement);
				val2 = (IBoxTree)(object)obj3;
			}
			val2 = NormalizeBoxTree(val2);
			if (nwlcursel.ParentParent != null)
			{
				if (nwlcursel.ParentParent is IBoxTreeParallel && nwlcursel.IndexInParentParent > -1)
				{
					IBoxTree parentParent = nwlcursel.ParentParent;
					((IBoxTreeParallel)((parentParent is IBoxTreeParallel) ? parentParent : null)).Set(nwlcursel.IndexInParentParent, val2);
				}
				else
				{
					nwlcursel.ParentParent.SetInputTree(nwlcursel.IndexInParentParent, val2);
				}
			}
			else
			{
				nwlcursel.CurrentNetwork.SetTree(nwlcursel.IndexNetworkItem, val2);
			}
		}
		PerformAction((IUndoableAction)(object)new ReplaceNetworkAction(this, nwlcursel.IndexCurrentNetwork, nwlcursel.CurrentNetwork));
		Select(PositionHelper.CombinePosition(NWLElementPosition.Combine(((INWLItem)val2).Id, 0L), 0), -1);
	}

	internal bool ChangeText(string[] arguments, bool bSuppressAutoDeclare = false)
	{
		//IL_06b0: Unknown result type (might be due to invalid IL or missing references)
		//IL_0935: Unknown result type (might be due to invalid IL or missing references)
		//IL_093f: Unknown result type (might be due to invalid IL or missing references)
		//IL_0947: Unknown result type (might be due to invalid IL or missing references)
		//IL_094e: Invalid comparison between Unknown and I4
		//IL_097c: Unknown result type (might be due to invalid IL or missing references)
		//IL_0983: Invalid comparison between Unknown and I4
		//IL_0952: Unknown result type (might be due to invalid IL or missing references)
		//IL_0959: Invalid comparison between Unknown and I4
		//IL_09f7: Unknown result type (might be due to invalid IL or missing references)
		//IL_0987: Unknown result type (might be due to invalid IL or missing references)
		//IL_098e: Invalid comparison between Unknown and I4
		//IL_0962: Unknown result type (might be due to invalid IL or missing references)
		//IL_096c: Invalid comparison between Unknown and I4
		//IL_0a20: Unknown result type (might be due to invalid IL or missing references)
		//IL_0a27: Invalid comparison between Unknown and I4
		//IL_0994: Unknown result type (might be due to invalid IL or missing references)
		//IL_099e: Invalid comparison between Unknown and I4
		//IL_0a2d: Unknown result type (might be due to invalid IL or missing references)
		//IL_0a37: Invalid comparison between Unknown and I4
		//IL_09a4: Unknown result type (might be due to invalid IL or missing references)
		//IL_09ae: Invalid comparison between Unknown and I4
		//IL_0271: Unknown result type (might be due to invalid IL or missing references)
		//IL_0278: Invalid comparison between Unknown and I4
		//IL_0ab9: Unknown result type (might be due to invalid IL or missing references)
		//IL_0ac0: Invalid comparison between Unknown and I4
		//IL_0a90: Unknown result type (might be due to invalid IL or missing references)
		//IL_0a3d: Unknown result type (might be due to invalid IL or missing references)
		//IL_0a47: Invalid comparison between Unknown and I4
		//IL_09b4: Unknown result type (might be due to invalid IL or missing references)
		//IL_09be: Invalid comparison between Unknown and I4
		//IL_0a4d: Unknown result type (might be due to invalid IL or missing references)
		//IL_0a57: Invalid comparison between Unknown and I4
		//IL_09c4: Unknown result type (might be due to invalid IL or missing references)
		//IL_09ce: Invalid comparison between Unknown and I4
		//IL_0aeb: Unknown result type (might be due to invalid IL or missing references)
		//IL_0af2: Invalid comparison between Unknown and I4
		//IL_0a5d: Unknown result type (might be due to invalid IL or missing references)
		//IL_0a67: Invalid comparison between Unknown and I4
		//IL_0af6: Unknown result type (might be due to invalid IL or missing references)
		//IL_0afc: Invalid comparison between Unknown and I4
		//IL_0624: Unknown result type (might be due to invalid IL or missing references)
		//IL_0b00: Unknown result type (might be due to invalid IL or missing references)
		//IL_0b07: Invalid comparison between Unknown and I4
		//IL_0639: Unknown result type (might be due to invalid IL or missing references)
		//IL_0ae3: Unknown result type (might be due to invalid IL or missing references)
		//IL_0b0d: Unknown result type (might be due to invalid IL or missing references)
		//IL_0b17: Invalid comparison between Unknown and I4
		//IL_0b1d: Unknown result type (might be due to invalid IL or missing references)
		//IL_0b27: Invalid comparison between Unknown and I4
		//IL_0bd4: Unknown result type (might be due to invalid IL or missing references)
		//IL_0bdb: Invalid comparison between Unknown and I4
		//IL_0b2d: Unknown result type (might be due to invalid IL or missing references)
		//IL_0b37: Invalid comparison between Unknown and I4
		//IL_0c05: Unknown result type (might be due to invalid IL or missing references)
		//IL_0c0b: Invalid comparison between Unknown and I4
		//IL_0bdf: Unknown result type (might be due to invalid IL or missing references)
		//IL_0be5: Invalid comparison between Unknown and I4
		//IL_0bcc: Unknown result type (might be due to invalid IL or missing references)
		INWLImplementationObject implementationObject = GetImplementationObject(bToModify: false);
		if (implementationObject != null)
		{
			NWLCurrentSelection nWLCurrentSelection = new NWLCurrentSelection(arguments, 1, implementationObject, bCloneNetwork: true);
			if (nWLCurrentSelection.IndexCurrentNetwork == -1)
			{
				return false;
			}
			if (GetImplementationObject(bToModify: true) == null)
			{
				GeneralActionsBeforeCommand();
				UpdateElementContent(nWLCurrentSelection.IndexCurrentNetwork, -1L);
				return false;
			}
			if (nWLCurrentSelection.WorkObject == null && nWLCurrentSelection.CurrentNetwork != null)
			{
				switch (nWLCurrentSelection.TypeOfFocusedElement)
				{
				case 123145302310912L:
					PerformAction((IUndoableAction)(object)new ChangeTextAction(this, nWLCurrentSelection.IndexCurrentNetwork, ((INWLItem)nWLCurrentSelection.CurrentNetwork).Id, NWLTextType.NetworkComment, arguments[0]));
					break;
				case 35184372088832L:
				{
					string text = arguments[0].Trim();
					text = text.TrimEnd(':');
					PerformAction((IUndoableAction)(object)new ChangeTextAction(this, nWLCurrentSelection.IndexCurrentNetwork, ((INWLItem)nWLCurrentSelection.CurrentNetwork).Id, NWLTextType.Label, text));
					break;
				}
				case 17592186044416L:
					PerformAction((IUndoableAction)(object)new ChangeTextAction(this, nWLCurrentSelection.IndexCurrentNetwork, ((INWLItem)nWLCurrentSelection.CurrentNetwork).Id, NWLTextType.Title, arguments[0]));
					break;
				}
			}
			else if (nWLCurrentSelection.WorkObject is IOperand)
			{
				object workObject = nWLCurrentSelection.WorkObject;
				IOperand val = (IOperand)((workObject is IOperand) ? workObject : null);
				IBoxTree obj = nWLCurrentSelection.Parent;
				IBoxTreeBox val2 = (IBoxTreeBox)(object)((obj is IBoxTreeBox) ? obj : null);
				string text2;
				IILStatement illine;
				string text3;
				IAutoDeclare[] array2;
				IAutoDeclare[] array3;
				switch (nWLCurrentSelection.TypeOfFocusedElement)
				{
				case 123145302310912L:
					PerformAction((IUndoableAction)(object)new ChangeTextAction(this, nWLCurrentSelection.IndexCurrentNetwork, ((INWLItem)val).Id, NWLTextType.OperandComment, arguments[0]));
					break;
				case 0L:
					{
						text2 = arguments[0].Trim();
						if (text2.ToUpperInvariant() == "TRUE")
						{
							text2 = "TRUE";
						}
						else if (text2.ToUpperInvariant() == "FALSE")
						{
							text2 = "FALSE";
						}
						if (Ad.IsSafetyEditor && val2 != null && val2.Instance != null && val2.Instance.OperandExpr != null && val2.Instance == val && string.Empty == text2)
						{
							text2 = NWLOptions.UnknownItem;
						}
						if (val2 != null && ((INWLItem)val2.Instance).Id == ((INWLItem)val).Id && val2.BoxType == "???")
						{
							IPreCompileContext precom = null;
							Common.FindSignature(ObjectGuid, out precom, bForceLoadLibraries: true);
							if (precom != null)
							{
								ISignature signature;
								IVariable val3 = Common.FindVariableByExpressionText(ObjectGuid, precom, text2, out signature);
								if (val3 != null)
								{
									string empty = string.Empty;
									empty = (((int)val3.Type.Class != 26) ? ((object)val3.Type).ToString() : ((object)val3.OriginalType.BaseType).ToString());
									if (val2.BoxType == "???")
									{
										val2.BoxType = empty;
									}
									string[] array = new string[arguments.Length + 3];
									array[0] = empty;
									array[1] = string.Empty;
									array[2] = "-1";
									array[3] = "1";
									for (int i = 1; i < arguments.Length; i++)
									{
										array[i + 3] = arguments[i];
									}
									array[5] = ((INWLItem)val2).Id + "," + Pos.None;
									PerformAction((IUndoableAction)(object)new ChangeTextAction(this, nWLCurrentSelection.IndexCurrentNetwork, ((INWLItem)val).Id, NWLTextType.Operand, text2));
									InsertBox(array);
								}
								else
								{
									PerformAction((IUndoableAction)(object)new ChangeTextAction(this, nWLCurrentSelection.IndexCurrentNetwork, ((INWLItem)val).Id, NWLTextType.Operand, text2));
									if (!_bTextChangedByReplaceCommand)
									{
										Select(PositionHelper.CombinePosition(NWLElementPosition.Combine(((INWLItem)val2).Id, 0L), 0), 3);
									}
								}
								_bSetSelectionOnText = false;
								return true;
							}
						}
						illine = null;
						int iIndex = -1;
						INetwork currentNetwork = nWLCurrentSelection.CurrentNetwork;
						INetworkWithIL val4 = (INetworkWithIL)(object)((currentNetwork is INetworkWithIL) ? currentNetwork : null);
						if (val4 != null && val4.ILActive)
						{
							FindILLineById(val4, ((INWLItem)val).Id, ref illine, ref iIndex);
						}
						text3 = null;
						if (illine != null)
						{
							if (text2.Length > 2 && (text3 = text2.Substring(text2.Length - 2)) == "()")
							{
								text2 = text2.Substring(0, text2.Length - 2);
							}
							else
							{
								if (text2.Length <= 1)
								{
									goto IL_0474;
								}
								text3 = text2.Substring(text2.Length - 1);
								switch (text3)
								{
								case ",":
								case "(":
								case ")":
									break;
								default:
									goto IL_0474;
								}
								text2 = text2.Substring(0, text2.Length - 1);
							}
							goto IL_047b;
						}
						goto IL_05b5;
					}
					IL_0474:
					text3 = "";
					goto IL_047b;
					IL_05b5:
					if (illine != null)
					{
						PerformAction((IUndoableAction)(object)new ChangeTextAction(this, nWLCurrentSelection.IndexCurrentNetwork, ((INWLItem)illine).Id, NWLTextType.ILPostFix, text3));
					}
					PerformAction((IUndoableAction)(object)new ChangeTextAction(this, nWLCurrentSelection.IndexCurrentNetwork, ((INWLItem)val).Id, NWLTextType.Operand, text2));
					if (bSuppressAutoDeclare)
					{
						break;
					}
					array2 = HandleAutoDeclare(arguments, text2);
					if (array2 == null)
					{
						break;
					}
					array3 = array2;
					foreach (IAutoDeclare val5 in array3)
					{
						if (val5 is IAutoDeclare5 && !string.IsNullOrEmpty(((IAutoDeclare5)val5).OriginalName))
						{
							text2 = text2.Replace(((IAutoDeclare5)val5).OriginalName, val5.Name);
						}
					}
					PerformAction((IUndoableAction)(object)new ChangeTextAction(this, nWLCurrentSelection.IndexCurrentNetwork, ((INWLItem)val).Id, NWLTextType.Operand, text2));
					break;
					IL_047b:
					switch (illine.Operator.ToUpperInvariant())
					{
					case "RET":
					case "RETC":
					case "RETCN":
					case "JMP":
					case "JMPC":
					case "JMPCN":
					case "CAL":
					case "CALC":
					case "CALCN":
						bSuppressAutoDeclare = true;
						break;
					}
					goto IL_05b5;
				}
			}
			else if (nWLCurrentSelection.WorkObject is IBoxTreeBox)
			{
				object workObject2 = nWLCurrentSelection.WorkObject;
				IBoxTreeBox val6 = (IBoxTreeBox)((workObject2 is IBoxTreeBox) ? workObject2 : null);
				bool flag = nWLCurrentSelection.WorkObject is IBoxTreeBox8 && ((IBoxTreeBox8)nWLCurrentSelection.WorkObject).ProvidesSTSnippet && arguments[0].Equals(Common.EXECUTEBOX_TYPE, StringComparison.InvariantCultureIgnoreCase);
				string[] array4 = new string[arguments.Length + 3];
				array4[0] = arguments[0];
				array4[1] = string.Empty;
				array4[2] = "-1";
				array4[3] = "1";
				if (flag)
				{
					array4[4] = arguments[arguments.Length - 1];
				}
				for (int k = 1; k < (flag ? (arguments.Length - 1) : arguments.Length); k++)
				{
					array4[k + (flag ? 4 : 3)] = arguments[k];
				}
				InsertBox(array4);
				if (val6.Instance != null && val6.Instance.OperandExpr != null && val6.BoxType == "???")
				{
					implementationObject = GetImplementationObject(bToModify: false);
					nWLCurrentSelection = new NWLCurrentSelection(GetSelectionAsArgument(new LList<string>()), 0, implementationObject, bCloneNetwork: false);
					object workObject3 = nWLCurrentSelection.WorkObject;
					IBoxTreeBox val7 = (IBoxTreeBox)((workObject3 is IBoxTreeBox) ? workObject3 : null);
					if (val7 != null && val7.Instance != null)
					{
						Select(PositionHelper.CombinePosition(NWLElementPosition.Combine(((INWLItem)val7.Instance).Id, 0L), 0), 0);
						LList<string> lList = new LList<string>();
						GetSelectionAsArgument(lList);
						lList.Insert(0, "-1");
						string[] arguments2 = lList.ToArray();
						Select(PositionHelper.CombinePosition(NWLElementPosition.Combine(((INWLItem)val7).Id, 105553116266496L), 0), 0);
						HandleAutoDeclare(arguments2, val7.Instance.OperandExpr);
						Select(PositionHelper.CombinePosition(NWLElementPosition.Combine(((INWLItem)val7).Id, 105553116266496L), 0), 0);
					}
				}
				_bSetSelectionOnText = false;
			}
			else if (nWLCurrentSelection.WorkObject is ISTSnippet)
			{
				string[] array5 = new string[arguments.Length + 3];
				array5[0] = arguments[0];
				array5[1] = string.Empty;
				array5[2] = "-1";
				array5[3] = "1";
				array5[4] = arguments[arguments.Length - 1];
				for (int l = 1; l < arguments.Length - 1; l++)
				{
					array5[l + 4] = arguments[l];
				}
				InsertBox(array5);
			}
			else if (nWLCurrentSelection.WorkObject is IILStatement)
			{
				string text4 = arguments[0];
				object workObject4 = nWLCurrentSelection.WorkObject;
				IILStatement val8 = (IILStatement)((workObject4 is IILStatement) ? workObject4 : null);
				if (val8.PostFix == null)
				{
					val8.PostFix = "";
				}
				if (val8.PreFix == null)
				{
					val8.PreFix = "";
				}
				IScanner val9 = ((ILanguageModelManager21)APEnvironment.LanguageModelMgr).CreateScanner(text4, true, false, false, false);
				IToken val10 = default(IToken);
				val9.GetNext(ref val10);
				IToken val11 = default(IToken);
				val9.GetNext(ref val11);
				if ((int)val11.Type != 21 || ((int)val10.Type == 15 && (int)val9.GetOperator(val10) == 168))
				{
					val9.SetPosition(val11);
					if ((int)val10.Type == 13 || ((int)val10.Type == 15 && (int)val9.GetOperator(val10) != 168 && (int)val9.GetOperator(val10) != 167 && (int)val9.GetOperator(val10) != 164 && (int)val9.GetOperator(val10) != 174))
					{
						PerformAction((IUndoableAction)(object)new ChangeTextAction(this, nWLCurrentSelection.IndexCurrentNetwork, ((INWLItem)val8).Id, NWLTextType.ILOperator, val9.GetTokenText(val10)));
						val9.GetNext(ref val10);
					}
					else
					{
						PerformAction((IUndoableAction)(object)new ChangeTextAction(this, nWLCurrentSelection.IndexCurrentNetwork, ((INWLItem)val8).Id, NWLTextType.ILOperator, ""));
					}
					if ((int)val10.Type == 15 && ((int)val9.GetOperator(val10) == 168 || (int)val9.GetOperator(val10) == 167 || (int)val9.GetOperator(val10) == 164 || (int)val9.GetOperator(val10) == 174))
					{
						PerformAction((IUndoableAction)(object)new ChangeTextAction(this, nWLCurrentSelection.IndexCurrentNetwork, ((INWLItem)val8).Id, NWLTextType.ILPreFix, val9.GetTokenText(val10)));
						val9.GetNext(ref val10);
					}
					else
					{
						PerformAction((IUndoableAction)(object)new ChangeTextAction(this, nWLCurrentSelection.IndexCurrentNetwork, ((INWLItem)val8).Id, NWLTextType.ILPreFix, ""));
					}
					if ((int)val10.Type == 21)
					{
						return true;
					}
					string text5 = "";
					while ((int)val10.Type != 21 && (int)val10.Type != 2 && ((int)val10.Type != 15 || ((int)val9.GetOperator(val10) != 168 && (int)val9.GetOperator(val10) != 167 && (int)val9.GetOperator(val10) != 171)))
					{
						text5 += val9.GetTokenText(val10);
						val9.GetNext(ref val10);
					}
					PerformAction((IUndoableAction)(object)new ChangeTextAction(this, nWLCurrentSelection.IndexCurrentNetwork, ((INWLItem)val8.Operand).Id, NWLTextType.Operand, text5));
					IAutoDeclare[] array6 = HandleAutoDeclare(arguments, text5);
					IAutoDeclare val12 = ((array6 != null) ? array6[0] : null);
					if (val12 != null && !val12.Name.Equals(text5, StringComparison.InvariantCultureIgnoreCase))
					{
						PerformAction((IUndoableAction)(object)new ChangeTextAction(this, nWLCurrentSelection.IndexCurrentNetwork, ((INWLItem)val8.Operand).Id, NWLTextType.Operand, val12.Name));
					}
					string text6 = "";
					while ((int)val10.Type != 21 && (int)val10.Type != 2)
					{
						text6 += val9.GetTokenText(val10);
						val9.GetNext(ref val10);
					}
					PerformAction((IUndoableAction)(object)new ChangeTextAction(this, nWLCurrentSelection.IndexCurrentNetwork, ((INWLItem)val8).Id, NWLTextType.ILPostFix, text6));
					if ((int)val10.Type == 2)
					{
						PerformAction((IUndoableAction)(object)new ChangeTextAction(this, nWLCurrentSelection.IndexCurrentNetwork, ((INWLItem)val8.Operand).Id, NWLTextType.OperandComment, val9.GetComment(val10)));
					}
					SelectILLine(nWLCurrentSelection.IndexCurrentNetwork, ((INWLItem)val8).Id, bOpenForEdit: false);
				}
				else
				{
					PerformAction((IUndoableAction)(object)new ChangeTextAction(this, nWLCurrentSelection.IndexCurrentNetwork, ((INWLItem)val8).Id, NWLTextType.ILOperator, text4));
					if (val8.PreFix.Length != 0)
					{
						PerformAction((IUndoableAction)(object)new ChangeTextAction(this, nWLCurrentSelection.IndexCurrentNetwork, ((INWLItem)val8).Id, NWLTextType.ILPreFix, ""));
					}
				}
			}
			return true;
		}
		return false;
	}

	private GfxCell HandleNeighborCell(GfxCell cell, GfxDirection direction, bool bAlternative)
	{
		if (_bNeighborHandlerRecursion)
		{
			return null;
		}
		INeighborCells neighborCells = cell as INeighborCells;
		GfxCell gfxCell = null;
		if (neighborCells != null)
		{
			switch (direction)
			{
			case GfxDirection.Left:
				if (neighborCells.LeftCell != null)
				{
					gfxCell = neighborCells.LeftCell;
				}
				if (_startPointSel != null && gfxCell != null && !(gfxCell is AbstractNWLConnectorCell) && gfxCell is INeighborCells)
				{
					gfxCell = (gfxCell as INeighborCells).LeftCell;
				}
				break;
			case GfxDirection.Right:
				if (neighborCells.RightCell != null)
				{
					gfxCell = neighborCells.RightCell;
				}
				if (_startPointSel != null && gfxCell != null && !(gfxCell is AbstractNWLConnectorCell) && gfxCell is INeighborCells)
				{
					gfxCell = (gfxCell as INeighborCells).RightCell;
				}
				break;
			case GfxDirection.Up:
				if (neighborCells.UpperCell != null)
				{
					gfxCell = neighborCells.UpperCell;
				}
				break;
			case GfxDirection.Down:
				if (neighborCells.LowerCell != null)
				{
					gfxCell = neighborCells.LowerCell;
				}
				break;
			}
		}
		if (gfxCell != null)
		{
			if (gfxCell is NWLBraceConnectorCell && (gfxCell as NWLBraceConnectorCell).Size.IsEmpty)
			{
				switch (direction)
				{
				case GfxDirection.Left:
					if ((gfxCell as INeighborCells).LeftCell is NWLBraceConnectorCell)
					{
						return (gfxCell as INeighborCells).LeftCell;
					}
					break;
				case GfxDirection.Right:
					return (gfxCell as INeighborCells).RightCell;
				}
			}
			return gfxCell;
		}
		if (cell.Parent is NWLNetworkCell && direction == GfxDirection.Right)
		{
			GfxCell result = null;
			GfxCell gfxCell2 = null;
			int left = cell.AbsoluteBounds.Left;
			int num = int.MaxValue;
			int num2 = int.MaxValue;
			foreach (GfxCell cell2 in cell.Parent.Cells)
			{
				if (cell2.UserCanSelect && cell2.UserCanSelectByKeyboard && cell2.Enabled && cell2.AbsoluteBounds.Left - left > 0)
				{
					if ((cell2.AbsoluteBounds.Top + cell2.AbsoluteBounds.Bottom) / 2 == (cell.AbsoluteBounds.Top + cell.AbsoluteBounds.Bottom) / 2 && cell2.AbsoluteBounds.Left - left < num2)
					{
						gfxCell2 = cell2;
						num2 = (num = cell2.AbsoluteBounds.Left - left);
					}
					else if (cell2.AbsoluteBounds.Left - left < num)
					{
						result = cell2;
						num = cell2.AbsoluteBounds.Left - left;
					}
				}
			}
			if (gfxCell2 == null)
			{
				return result;
			}
			return gfxCell2;
		}
		if (cell is NWLNetworkCell && direction == GfxDirection.Right)
		{
			int left2 = cell.Width;
			GfxCell result2 = null;
			GfxCellCollection cells = cell.Cells;
			for (int i = 0; i < cells.Count; i++)
			{
				if (cells[i].UserCanSelect && cells[i].UserCanSelectByKeyboard && cells[i].Enabled && cells[i].Left < left2)
				{
					left2 = cells[i].Left;
					result2 = cells[i];
				}
			}
			return result2;
		}
		if (cell is NWLBoxCell && direction == GfxDirection.Up)
		{
			GfxCellCollection cells2 = cell.Cells;
			for (int j = 0; j < cells2.Count; j++)
			{
				if (cells2[j].UserCanSelect && cells2[j].UserCanSelectByKeyboard && cells2[j].Enabled)
				{
					return cells2[j];
				}
			}
			return null;
		}
		if (cell != null && direction == GfxDirection.Left)
		{
			_bNeighborHandlerRecursion = true;
			GfxCell selectableLeftNeighborCell = _gfxEdControl.GetSelectableLeftNeighborCell(cell);
			_bNeighborHandlerRecursion = false;
			if (selectableLeftNeighborCell == null)
			{
				return cell.TopLevelParent;
			}
			return null;
		}
		if (cell != null && direction == GfxDirection.Down)
		{
			_bNeighborHandlerRecursion = true;
			GfxCell selectableBottomNeighborCell = _gfxEdControl.GetSelectableBottomNeighborCell(cell);
			_bNeighborHandlerRecursion = false;
			return selectableBottomNeighborCell;
		}
		if (cell != null && direction == GfxDirection.Up)
		{
			_bNeighborHandlerRecursion = true;
			GfxCell selectableTopNeighborCell = _gfxEdControl.GetSelectableTopNeighborCell(cell);
			_bNeighborHandlerRecursion = false;
			return selectableTopNeighborCell;
		}
		return null;
	}

	private void OnDragEnter(object sender, DragEventArgs e)
	{
		SetDragDropEffects(e);
	}

	private void OnDragOver(object sender, DragEventArgs e)
	{
		SetDragDropEffects(e);
	}

	private void SetDragDropEffects(DragEventArgs e)
	{
		e.Effect = DragDropEffects.None;
		if (_onlineState.OnlineApplication != Guid.Empty)
		{
			return;
		}
		if (_gfxEdControl.Cells.Count == 0 && Tools.ToolBoxItemFromDataObject(e.Data) == NWLToolBoxItem.Network)
		{
			e.Effect = DragDropEffects.Copy;
			return;
		}
		foreach (NWLNetworkCell cell in _gfxEdControl.Cells)
		{
			cell.SetDropContext(e);
		}
	}

	private void OnDragLeave(object sender, EventArgs e)
	{
		foreach (NWLNetworkCell cell in _gfxEdControl.Cells)
		{
			cell.SetDropContext(null);
		}
	}

	private void OnDragDrop(object sender, DragEventArgs e)
	{
		//IL_0ac6: Unknown result type (might be due to invalid IL or missing references)
		//IL_0627: Unknown result type (might be due to invalid IL or missing references)
		//IL_05a3: Unknown result type (might be due to invalid IL or missing references)
		//IL_06d0: Unknown result type (might be due to invalid IL or missing references)
		//IL_060b: Unknown result type (might be due to invalid IL or missing references)
		//IL_1600: Unknown result type (might be due to invalid IL or missing references)
		//IL_1607: Invalid comparison between Unknown and I4
		//IL_16a0: Unknown result type (might be due to invalid IL or missing references)
		//IL_0710: Unknown result type (might be due to invalid IL or missing references)
		//IL_0661: Unknown result type (might be due to invalid IL or missing references)
		//IL_067e: Unknown result type (might be due to invalid IL or missing references)
		object obj = null;
		LList<string> args = new LList<string>();
		IBoxTreeBox val = null;
		INetwork val2 = null;
		try
		{
			DuringDragAndDrop = true;
			if (e == null)
			{
				return;
			}
			if (_guidBeginDragObj == ObjectGuid)
			{
				_gfxEdControl.BeginUpdate();
			}
			INWLImplementationObject implObjDisplay = GetImplementationObject(bToModify: false);
			if (implObjDisplay == null)
			{
				return;
			}
			Point point = _gfxEdControl.PointToCanvas(_gfxEdControl.PointToClient(new Point(e.X, e.Y)));
			GfxCell gfxCell = null;
			GfxCellCollection allCellsAt = _gfxEdControl.GetAllCellsAt(point);
			bool flag = false;
			obj = Tools.ToolBoxItemFromDataObject(e.Data);
			if (obj != null && obj == NWLToolBoxItem.LDBranchPoint)
			{
				flag = true;
			}
			foreach (GfxCell item in allCellsAt)
			{
				if (flag && item is NWLNavigationConnectorCell)
				{
					gfxCell = item as AbstractNWLConnectorCell;
					break;
				}
				if (item is NWLContactCell && !flag)
				{
					gfxCell = item as NWLContactCell;
					break;
				}
			}
			if (gfxCell == null)
			{
				for (int i = 0; i < allCellsAt.Count; i++)
				{
					GfxCell gfxCell2 = allCellsAt[i];
					if (gfxCell2 is INWLDropCell && !(gfxCell2 is NWLNavigationConnectorCell))
					{
						gfxCell = gfxCell2;
						break;
					}
				}
			}
			if (gfxCell is NWLUnselectableTextCell && gfxCell.Parent is NWLBoxCell)
			{
				gfxCell = gfxCell.Parent;
			}
			INWLDropCell iNWLDropCell = gfxCell as INWLDropCell;
			Pos pos = Pos.None;
			bool flag2 = (iNWLDropCell is NWLContactCell && (iNWLDropCell as NWLContactCell).Coil) || iNWLDropCell is NWLExecutionControlCell;
			_gfxEdControl.DeselectAll();
			if (gfxCell != null)
			{
				gfxCell.Selected = true;
				_gfxEdControl.FocusedCell = gfxCell;
			}
			Focus();
			_gfxEdControl.Focus();
			if (gfxCell != null)
			{
				NWLNetworkCell nWLNetworkCell = gfxCell.TopLevelParent as NWLNetworkCell;
				val2 = implObjDisplay.GetNetwork(nWLNetworkCell.Number - 1);
				GetSelectionAsArgument(args);
				if (gfxCell.Tag != null && gfxCell.Tag is long && (NWLElementPosition.GetPositionType((long)gfxCell.Tag) == 140737488355328L || NWLElementPosition.GetPositionType((long)gfxCell.Tag) == 158329674399744L))
				{
					long itemId = NWLElementPosition.GetItemId((long)gfxCell.Tag);
					INWLItem itemById = val2.GetItemById(NWLElementPosition.GetItemId(itemId));
					val = (IBoxTreeBox)(object)((itemById is IBoxTreeBox) ? itemById : null);
				}
			}
			foreach (NWLNetworkCell cell in _gfxEdControl.Cells)
			{
				cell.SetDropContext(null);
			}
			if (e.Data.GetDataPresent("DragNWLTree"))
			{
				obj = e.Data.GetData("DragNWLTree");
				Debug.Assert(obj != null);
				if (iNWLDropCell != null)
				{
					pos = iNWLDropCell.GetDropPosition(obj, point);
				}
				CreateNewNetworkIfNecessary(ref args, ref implObjDisplay, gfxCell, pos, obj);
				if (gfxCell is NWLNetworkCell && (pos == Pos.Up || pos == Pos.Down))
				{
					pos = Pos.Begin;
				}
				string[] array = new string[args.Count];
				args.CopyTo(array);
				NWLCurrentSelection nWLCurrentSelection = new NWLCurrentSelection(array, 0, implObjDisplay, bCloneNetwork: true);
				if (iNWLDropCell is NWLDropTargetConnectorCell)
				{
					pos = Pos.Right;
				}
				ICloneable obj2 = obj as ICloneable;
				Debug.Assert(obj2 != null);
				object obj3 = obj2.Clone();
				IBoxTree val3 = (IBoxTree)((obj3 is IBoxTree) ? obj3 : null);
				val3.ClearID();
				if (obj is IBoxTreeOperand && ((nWLCurrentSelection.TypeOfFocusedElement == 87960930222080L && pos == Pos.Right) || (flag2 && nWLCurrentSelection.WorkObject is IOperand && nWLCurrentSelection.TypeOfFocusedElement == 105553116266496L && pos == Pos.Up) || (nWLCurrentSelection.WorkObject == null && nWLCurrentSelection.TypeOfFocusedElement == 0L && pos == Pos.End)))
				{
					IBoxTreeOperand val4 = (IBoxTreeOperand)((obj is IBoxTreeOperand) ? obj : null);
					string operandExpr = val4.Operand.OperandExpr;
					ExecuteCommand(Common.GUID_COMMANDINSERTASSIGN, "assign", operandExpr, pos.ToString());
					if (Common.IsNegated(((IBoxTree)val4).Flags))
					{
						_adapter.ExecuteCommandNegate();
					}
					else if (((IBoxTree)val4).Flags.Rtrig)
					{
						_adapter.ExecuteCommandSetReset("2");
					}
					else if (((IBoxTree)val4).Flags.Ftrig)
					{
						_adapter.ExecuteCommandSetReset("3");
					}
				}
				else if (obj is IBoxTreeOperand && (val != null || nWLCurrentSelection.TypeOfFocusedElement == 123145302310912L))
				{
					IBoxTreeOperand val5 = (IBoxTreeOperand)((obj is IBoxTreeOperand) ? obj : null);
					_adapter.ExecuteCommandInsertContact(Common.IsNegated(((IBoxTree)val5).Flags) ? "1" : "0", val5.Operand.OperandExpr, pos.ToString());
					if (((IBoxTree)val5).Flags.Rtrig)
					{
						_adapter.ExecuteCommandTrigger("2");
					}
					else if (((IBoxTree)val5).Flags.Ftrig)
					{
						_adapter.ExecuteCommandTrigger("3");
					}
				}
				else
				{
					if (!(obj is IBoxTree))
					{
						return;
					}
					if (nWLCurrentSelection.WorkObject == null)
					{
						if (pos == Pos.Begin)
						{
							nWLCurrentSelection.CurrentNetwork.AppendTree(val3);
							PerformAction((IUndoableAction)(object)new ReplaceNetworkAction(this, nWLCurrentSelection.IndexCurrentNetwork, nWLCurrentSelection.CurrentNetwork));
							Select(PositionHelper.CombinePosition(Common.GetElementPos(val3, _dmView), 0), -1);
						}
					}
					else if (nWLCurrentSelection.WorkObject is IBoxTreeTerminator)
					{
						if (nWLCurrentSelection.Parent != null)
						{
							nWLCurrentSelection.Parent.SetInputTree(nWLCurrentSelection.IndexInParent, val3);
							PerformAction((IUndoableAction)(object)new ReplaceNetworkAction(this, nWLCurrentSelection.IndexCurrentNetwork, nWLCurrentSelection.CurrentNetwork));
							Select(PositionHelper.CombinePosition(Common.GetElementPos(val3, _dmView), 0), -1);
						}
					}
					else if ((int)_dmView == 0 && DraggedCell is NWLContactCell && obj is IBoxTreeOperand && pos == Pos.Inside)
					{
						IBoxTreeOperand val6 = APEnvironment.CreateBoxTreeOperand();
						val6.Operand.OperandExpr = ((IBoxTreeOperand)obj).Operand.OperandExpr;
						CopyFlags(((IBoxTree)val6).Flags, ((IBoxTreeOperand)obj).Operand.Flags);
						if (nWLCurrentSelection.Parent != null)
						{
							nWLCurrentSelection.Parent.SetInputTree(nWLCurrentSelection.IndexInParent, (IBoxTree)(object)val6);
						}
						PerformAction((IUndoableAction)(object)new ReplaceNetworkAction(this, nWLCurrentSelection.IndexCurrentNetwork, nWLCurrentSelection.CurrentNetwork));
					}
					else if ((int)_dmView == 0 && !(DraggedCell is NWLBoxConnectorCell) && PasteIfPossible(nWLCurrentSelection, val3, pos))
					{
						PerformAction((IUndoableAction)(object)new ReplaceNetworkAction(this, nWLCurrentSelection.IndexCurrentNetwork, nWLCurrentSelection.CurrentNetwork));
						Select(PositionHelper.CombinePosition(Common.GetElementPos(val3, _dmView), 0), -1);
					}
					else if (DraggedCell is NWLBoxConnectorCell && nWLCurrentSelection.Parent is IBoxTreeBox)
					{
						NWLBoxConnectorCell nWLBoxConnectorCell = DraggedCell as NWLBoxConnectorCell;
						if (nWLBoxConnectorCell.Input)
						{
							IBoxTree obj4 = nWLCurrentSelection.Parent;
							Common.ReplaceBoxInput((IBoxTreeBox)(object)((obj4 is IBoxTreeBox) ? obj4 : null), nWLBoxConnectorCell.Index, (IBoxTree)(object)APEnvironment.CreateBoxTreeOperand());
							IBoxTree obj5 = nWLCurrentSelection.Parent;
							Common.ReplaceBoxInput((IBoxTreeBox)(object)((obj5 is IBoxTreeBox) ? obj5 : null), nWLCurrentSelection.IndexInParent, (IBoxTree)((obj is IBoxTree) ? obj : null));
						}
						else
						{
							IBoxTree obj6 = nWLCurrentSelection.Parent;
							IBoxTree obj7 = ((obj6 is IBoxTreeBox) ? obj6 : null);
							Common.ChangeBoxMainOutputIndex((IBoxTreeBox)(object)obj7, null, nWLCurrentSelection.IndexInParent);
							((IBoxTreeBox)obj7).Outputs.RemoveOutputItem(nWLBoxConnectorCell.Index);
							((IBoxTreeBox)obj7).Outputs.InsertOutputItem(nWLBoxConnectorCell.Index, APEnvironment.CreateOperand());
						}
						PerformAction((IUndoableAction)(object)new ReplaceNetworkAction(this, nWLCurrentSelection.IndexCurrentNetwork, nWLCurrentSelection.CurrentNetwork));
					}
					else
					{
						e.Effect = DragDropEffects.None;
					}
				}
				return;
			}
			if (e.Data.GetDataPresent("DragNWLNetworks"))
			{
				obj = e.Data.GetData("DragNWLNetworks");
				Debug.Assert(obj != null);
				if (iNWLDropCell != null)
				{
					pos = iNWLDropCell.GetDropPosition(obj, point);
				}
				if (!(obj is INetwork[]))
				{
					return;
				}
				string[] array2 = new string[args.Count];
				args.CopyTo(array2);
				NWLCurrentSelection nWLCurrentSelection2 = new NWLCurrentSelection(array2, 0, implObjDisplay, bCloneNetwork: true);
				LList<INetwork> lList = new LList<INetwork>();
				INetwork[] array3 = obj as INetwork[];
				foreach (INetwork val7 in array3)
				{
					if (val7 == null)
					{
						continue;
					}
					ICloneable obj8 = val7 as ICloneable;
					Debug.Assert(obj8 != null);
					object obj9 = obj8.Clone();
					INetwork val8 = (INetwork)((obj9 is INetwork) ? obj9 : null);
					((INWLItem)val8).Id = -1L;
					for (int k = 0; k < val8.NetworkItemCount; k++)
					{
						IBoxTree tree = val8.GetTree(k);
						if (tree != null)
						{
							tree.ClearID();
						}
					}
					INetworkWithIL val9 = (INetworkWithIL)(object)((val8 is INetworkWithIL) ? val8 : null);
					if (val9 != null)
					{
						for (int l = 0; l < val9.ILLineCount; l++)
						{
							IILStatement iLLine = val9.GetILLine(l);
							((INWLItem)iLLine).Id = -1L;
							((INWLItem)iLLine.Operand).Id = -1L;
						}
					}
					lList.Add(val8);
				}
				if (pos == Pos.Down)
				{
					PerformAction((IUndoableAction)(object)new InsertMultipleNetworksAction(this, nWLCurrentSelection2.IndexCurrentNetwork + 1, lList));
				}
				else
				{
					PerformAction((IUndoableAction)(object)new InsertMultipleNetworksAction(this, nWLCurrentSelection2.IndexCurrentNetwork, lList));
				}
				if (lList.Count > 0 && lList[0] != null)
				{
					Select(PositionHelper.CombinePosition(NWLElementPosition.Combine(((INWLItem)lList[0]).Id, 0L), 0), -1);
				}
				return;
			}
			if (e.Data.GetDataPresent("DragNWLBox"))
			{
				obj = e.Data.GetData("DragNWLBox");
				Debug.Assert(obj != null);
				if (iNWLDropCell != null)
				{
					pos = iNWLDropCell.GetDropPosition(obj, point);
				}
				if (!(obj is IBoxTreeBox))
				{
					return;
				}
				ICloneable obj10 = obj as ICloneable;
				Debug.Assert(obj10 != null);
				object obj11 = obj10.Clone();
				IBoxTreeBox val10 = (IBoxTreeBox)((obj11 is IBoxTreeBox) ? obj11 : null);
				((IBoxTree)val10).ClearID();
				CreateNewNetworkIfNecessary(ref args, ref implObjDisplay, gfxCell, pos, obj);
				string[] array4 = new string[args.Count];
				args.CopyTo(array4);
				NWLCurrentSelection nWLCurrentSelection3 = new NWLCurrentSelection(array4, 0, implObjDisplay, bCloneNetwork: true);
				if (val10.InputItemList.Length > 0)
				{
					IBoxTree val11 = val10.InputItemList[0];
					IBoxTreeOperand val12 = APEnvironment.CreateBoxTreeOperand();
					if (val11 is IBoxTreeOperand && pos != Pos.Left)
					{
						if (implObjDisplay.DefaultViewMode == "Fbd")
						{
							_bKeepInputOperand = true;
						}
					}
					else
					{
						INWLTypeProvider val13 = APEnvironment.CreateTypeProvider();
						if (val13 != null)
						{
							val13.Initialize(ProjectHandle, ObjectGuid);
							if (val13.IsPureLadder(val11, _dmView, (TypeHandlingMode)1, true, (string[])null))
							{
								val12.Operand.Type = "BOOL";
								val12.Operand.OperandExpr = "TRUE";
								IOperand operand = val12.Operand;
								((IOperand2)((operand is IOperand2) ? operand : null)).Boolean = true;
							}
						}
						Common.ReplaceBoxInput(val10, 0, (IBoxTree)(object)val12);
					}
				}
				if (pos == Pos.Inside)
				{
					object workObject = nWLCurrentSelection3.WorkObject;
					IBoxTreeBox val14 = (IBoxTreeBox)((workObject is IBoxTreeBox) ? workObject : null);
					if (nWLCurrentSelection3.TypeOfFocusedElement == 35184372088832L || nWLCurrentSelection3.TypeOfFocusedElement == 17592186044416L)
					{
						val14 = null;
					}
					if (val14 != null)
					{
						bool enByPropertyOrParam = Common.GetEnByPropertyOrParam(val14);
						bool enoByPropertyOrParam = Common.GetEnoByPropertyOrParam(val14);
						bool enByPropertyOrParam2 = Common.GetEnByPropertyOrParam(val10);
						bool enoByPropertyOrParam2 = Common.GetEnoByPropertyOrParam(val10);
						if (!enByPropertyOrParam && enByPropertyOrParam2)
						{
							val10.RemoveInputItem(0);
							val10.InputParams.RemoveParam(0);
							if (val10 is IBoxTreeBox5)
							{
								((IBoxTreeBox5)((val10 is IBoxTreeBox5) ? val10 : null)).En = false;
							}
						}
						if (!enoByPropertyOrParam && enoByPropertyOrParam2)
						{
							val10.Outputs.RemoveOutputItem(0);
							val10.OutputParams.RemoveParam(0);
							if (val10 is IBoxTreeBox5)
							{
								((IBoxTreeBox5)((val10 is IBoxTreeBox5) ? val10 : null)).Eno = false;
							}
						}
						if (enByPropertyOrParam && !enByPropertyOrParam2)
						{
							val10.InsertInputItem(0, (IBoxTree)(object)APEnvironment.CreateBoxTreeOperand());
							val10.InputParams.InsertParam(0, "EN", "BOOL");
							if (val10 is IBoxTreeBox5)
							{
								((IBoxTreeBox5)((val10 is IBoxTreeBox5) ? val10 : null)).En = true;
							}
						}
						if (enoByPropertyOrParam && !enoByPropertyOrParam2)
						{
							IOperand[] list = val10.Outputs.List;
							for (int m = 0; m < list.Length; m++)
							{
								if (list[m] == null)
								{
									val10.Outputs.RemoveOutputItem(m);
									val10.Outputs.InsertOutputItem(m, APEnvironment.CreateOperand());
								}
							}
							val10.Outputs.InsertOutputItem(0, (IOperand)null);
							val10.OutputParams.InsertParam(0, "ENO", "BOOL");
							if (val10 is IBoxTreeBox5)
							{
								((IBoxTreeBox5)((val10 is IBoxTreeBox5) ? val10 : null)).Eno = true;
							}
						}
					}
				}
				InsertBox(nWLCurrentSelection3, val10, pos, -1, bInsertEnEnoCommand: false, bDragDropOperation: true, bUnknownBox: false);
				return;
			}
			if (e.Data.GetDataPresent("DragNWLOutput"))
			{
				obj = e.Data.GetData("DragNWLOutput");
				Debug.Assert(obj != null);
				if (iNWLDropCell != null)
				{
					pos = iNWLDropCell.GetDropPosition(obj, point);
				}
				CreateNewNetworkIfNecessary(ref args, ref implObjDisplay, gfxCell, pos, obj);
				if (!(obj is IOperand))
				{
					return;
				}
				string[] array5 = new string[args.Count];
				args.CopyTo(array5);
				NWLCurrentSelection nWLCurrentSelection4 = new NWLCurrentSelection(array5, 0, implObjDisplay, bCloneNetwork: true);
				object obj12 = ((obj is IOperand) ? obj : null);
				IFlags flags = ((IOperand)obj12).Flags;
				IFlags2 val15 = (IFlags2)(object)((flags is IFlags2) ? flags : null);
				Debug.Assert(val15 != null);
				string operandExpr2 = ((IOperand)obj12).OperandExpr;
				if ((nWLCurrentSelection4.WorkObject == null && iNWLDropCell is NWLNetworkCell && pos == Pos.End) || (nWLCurrentSelection4.TypeOfFocusedElement == 87960930222080L && pos == Pos.Right) || nWLCurrentSelection4.TypeOfFocusedElement == 123145302310912L || pos == Pos.Down || pos == Pos.Up)
				{
					if (gfxCell is NWLNetworkCell && (pos == Pos.Down || pos == Pos.Up))
					{
						pos = Pos.Begin;
					}
					if (((IFlags)val15).Return)
					{
						ExecuteCommand(Common.GUID_COMMANDINSERTRETURN, "return", operandExpr2, pos.ToString());
						return;
					}
					if (((IFlags)val15).Jump)
					{
						ExecuteCommand(Common.GUID_COMMANDINSERTJUMP, "jump", operandExpr2, pos.ToString());
						return;
					}
					if (val15.Reset)
					{
						ExecuteCommand(Common.GUID_COMMANDINSERTASSIGN, "resetLD", operandExpr2, pos.ToString());
						return;
					}
					if (val15.Set2)
					{
						ExecuteCommand(Common.GUID_COMMANDINSERTASSIGN, "setLD", operandExpr2, pos.ToString());
						return;
					}
					ExecuteCommand(Common.GUID_COMMANDINSERTASSIGN, "assignLD", operandExpr2, pos.ToString());
					if (val15.Negation2)
					{
						_adapter.ExecuteCommandNegate();
					}
				}
				else if (nWLCurrentSelection4.WorkObject == null && iNWLDropCell is NWLNetworkCell && pos == Pos.Begin)
				{
					_adapter.ExecuteCommandInsertContact("0", operandExpr2, pos.ToString());
					if (val15.Reset)
					{
						_adapter.ExecuteCommandTrigger("3");
					}
					else if (val15.Set2)
					{
						_adapter.ExecuteCommandTrigger("2");
					}
					else if (val15.Negation2)
					{
						_adapter.ExecuteCommandNegate();
					}
				}
				else if (nWLCurrentSelection4.WorkObject is IOperand && (iNWLDropCell is NWLContactCell || iNWLDropCell is NWLExecutionControlCell))
				{
					Debug.Assert((iNWLDropCell is NWLContactCell && (iNWLDropCell as NWLContactCell).Coil) || iNWLDropCell is NWLExecutionControlCell);
					if (((IFlags)val15).Return)
					{
						ExecuteCommand(Common.GUID_COMMANDINSERTRETURN, "return", operandExpr2, pos.ToString());
						return;
					}
					if (((IFlags)val15).Jump)
					{
						ExecuteCommand(Common.GUID_COMMANDINSERTJUMP, "jump", operandExpr2, pos.ToString());
						return;
					}
					if (val15.Reset)
					{
						ExecuteCommand(Common.GUID_COMMANDINSERTASSIGN, "resetLD", operandExpr2, pos.ToString());
						return;
					}
					if (val15.Set2)
					{
						ExecuteCommand(Common.GUID_COMMANDINSERTASSIGN, "setLD", operandExpr2, pos.ToString());
						return;
					}
					ExecuteCommand(Common.GUID_COMMANDINSERTASSIGN, "assignLD", operandExpr2, pos.ToString());
					if (val15.Negation2)
					{
						_adapter.ExecuteCommandNegate();
					}
				}
				else if (obj is IOperand && val != null)
				{
					_adapter.ExecuteCommandInsertContact("0", operandExpr2, pos.ToString());
					if (val15.Reset)
					{
						_adapter.ExecuteCommandTrigger("3");
					}
					else if (val15.Set2)
					{
						_adapter.ExecuteCommandTrigger("2");
					}
					else if (val15.Negation2)
					{
						_adapter.ExecuteCommandNegate();
					}
				}
				else if (nWLCurrentSelection4.WorkObject is IBoxTreeOperand)
				{
					string[] args2 = new string[3]
					{
						"0",
						operandExpr2,
						pos.ToString()
					};
					if (pos == Pos.Left || pos == Pos.Right)
					{
						_adapter.ExecuteCommandInsertContact(args2);
					}
					else
					{
						_adapter.ExecuteCommandInsertContactParallel(args2);
					}
					if (val15.Reset)
					{
						_adapter.ExecuteCommandTrigger("3");
					}
					else if (val15.Set2)
					{
						_adapter.ExecuteCommandTrigger("2");
					}
					else if (val15.Negation2)
					{
						_adapter.ExecuteCommandNegate();
					}
				}
				else if (nWLCurrentSelection4.WorkObject is IBoxTreeAssign)
				{
					if (nWLCurrentSelection4.TypeOfFocusedElement != 87960930222080L)
					{
						return;
					}
					switch (pos)
					{
					case Pos.Left:
						_adapter.ExecuteCommandInsertContact("0", operandExpr2, pos.ToString());
						if (val15.Reset)
						{
							_adapter.ExecuteCommandTrigger("3");
						}
						else if (val15.Set2)
						{
							_adapter.ExecuteCommandTrigger("2");
						}
						else if (val15.Negation2)
						{
							_adapter.ExecuteCommandNegate();
						}
						break;
					case Pos.Right:
						if (((IFlags)val15).Return)
						{
							ExecuteCommand(Common.GUID_COMMANDINSERTRETURN, "return", operandExpr2, pos.ToString());
							break;
						}
						if (((IFlags)val15).Jump)
						{
							ExecuteCommand(Common.GUID_COMMANDINSERTJUMP, "jump", operandExpr2, pos.ToString());
							break;
						}
						if (val15.Reset)
						{
							ExecuteCommand(Common.GUID_COMMANDINSERTASSIGN, "resetLD", operandExpr2, pos.ToString());
							break;
						}
						if (val15.Set2)
						{
							ExecuteCommand(Common.GUID_COMMANDINSERTASSIGN, "setLD", operandExpr2, pos.ToString());
							break;
						}
						ExecuteCommand(Common.GUID_COMMANDINSERTASSIGN, "assignLD", operandExpr2, pos.ToString());
						if (val15.Negation2)
						{
							_adapter.ExecuteCommandNegate();
						}
						break;
					}
				}
				else
				{
					e.Effect = DragDropEffects.None;
				}
				return;
			}
			if (e.Data.GetDataPresent("System.String"))
			{
				obj = e.Data.GetData("System.String");
				if (!(obj is string))
				{
					return;
				}
				string[] array6 = new string[args.Count];
				args.CopyTo(array6);
				NWLCurrentSelection nWLCurrentSelection5 = new NWLCurrentSelection(array6, 0, implObjDisplay, bCloneNetwork: true);
				if (iNWLDropCell != null)
				{
					pos = iNWLDropCell.GetDropPosition(obj, point);
				}
				string text = (obj as string).Trim();
				if (string.IsNullOrEmpty(text))
				{
					return;
				}
				int num = text.IndexOf("\r\n");
				if (num != -1)
				{
					text = text.Substring(0, num);
				}
				e.Effect = DragDropEffects.None;
				_gfxEdControl.EndUpdate();
				IType type;
				string variableToDeclare = Common.GetVariableToDeclare(ObjectGuid, text, out type);
				if (!string.IsNullOrEmpty(variableToDeclare) && type != null && !(gfxCell is NWLTextCell))
				{
					if ((int)type.Class == 28)
					{
						if ((nWLCurrentSelection5.WorkObject == null && pos == Pos.Begin) || (nWLCurrentSelection5.WorkObject is IBoxTreeBox && pos == Pos.Inside) || (nWLCurrentSelection5.WorkObject is IBoxTreeOperand && pos == Pos.Inside) || (nWLCurrentSelection5.TypeOfFocusedElement == 87960930222080L && pos == Pos.Left))
						{
							ExecuteCommand(Common.GUID_COMMANDINSERTBOX, ((object)type).ToString(), variableToDeclare, "-1", pos.ToString());
						}
					}
					else if ((int)type.Class == 0)
					{
						if ((nWLCurrentSelection5.TypeOfFocusedElement == 87960930222080L && pos == Pos.Right) || (nWLCurrentSelection5.WorkObject is IOperand && nWLCurrentSelection5.Parent is IBoxTreeAssign && pos == Pos.Up))
						{
							ExecuteCommand(Common.GUID_COMMANDINSERTASSIGN, "assign", variableToDeclare, pos.ToString());
							return;
						}
						string[] args3 = new string[3]
						{
							"0",
							variableToDeclare,
							pos.ToString()
						};
						if (pos == Pos.Left || pos == Pos.Right || pos == Pos.Inside)
						{
							_adapter.ExecuteCommandInsertContact(args3);
						}
						else
						{
							_adapter.ExecuteCommandInsertContactParallel(args3);
						}
					}
					else if (nWLCurrentSelection5.TypeOfFocusedElement == 0L && pos == Pos.Begin)
					{
						_adapter.ExecuteCommandInsertContact("0", variableToDeclare, pos.ToString());
					}
					return;
				}
				IScanner val16 = ((ILanguageModelManager21)APEnvironment.LanguageModelMgr).CreateScanner(text, false, false, false, false);
				IParser obj13 = ((ILanguageModelManager21)APEnvironment.LanguageModelMgr).CreateParser(val16);
				IParser2 val17 = (IParser2)(object)((obj13 is IParser2) ? obj13 : null);
				if (val17 == null)
				{
					return;
				}
				IExpression val18 = val17.ParseExpression();
				if (val18 != null && (val18 is IVariableExpression || val18 is ICompoAccessExpression || val18 is IIndexAccessExpression))
				{
					LList<string> lList2 = new LList<string>();
					GetSelectionAsArgument(lList2);
					lList2.Insert(0, ((IExprement)val18).ToString());
					ChangeText(lList2.ToArray());
					if (gfxCell.Tag != null && gfxCell.Tag is long)
					{
						Select(PositionHelper.CombinePosition(NWLElementPosition.Combine((long)gfxCell.Tag, 0L), 0), -1);
					}
				}
				return;
			}
			obj = Tools.ToolBoxItemFromDataObject(e.Data);
			if (iNWLDropCell != null)
			{
				pos = iNWLDropCell.GetDropPosition(obj, point);
			}
			CreateNewNetworkIfNecessary(ref args, ref implObjDisplay, gfxCell, pos, obj);
			string text2 = pos.ToString();
			if (obj != null)
			{
				if (!Tools.Singleton.MaybeExecuteStandardSpecificCommand(this, obj, text2))
				{
					if (obj == NWLToolBoxItem.Network)
					{
						ExecuteCommand(Common.GUID_COMMANDINSERTNETWORK, text2);
					}
					else if (obj == NWLToolBoxItem.Input)
					{
						ExecuteCommand(Common.GUID_COMMANDINSERTINPUT);
					}
					else if (obj == NWLToolBoxItem.And2)
					{
						_bDoNotConsiderAdditionalInputs = true;
						ExecuteCommand(Common.GUID_COMMANDINSERTBOX, "AND", "", "2", text2);
					}
					else if (obj == NWLToolBoxItem.And3)
					{
						_bDoNotConsiderAdditionalInputs = true;
						ExecuteCommand(Common.GUID_COMMANDINSERTBOX, "AND", "", "3", text2);
					}
					else if (obj == NWLToolBoxItem.Or2)
					{
						_bDoNotConsiderAdditionalInputs = true;
						ExecuteCommand(Common.GUID_COMMANDINSERTBOX, "OR", "", "2", text2);
					}
					else if (obj == NWLToolBoxItem.Or3)
					{
						_bDoNotConsiderAdditionalInputs = true;
						ExecuteCommand(Common.GUID_COMMANDINSERTBOX, "OR", "", "3", text2);
					}
					else if (obj == NWLToolBoxItem.Xor2)
					{
						ExecuteCommand(Common.GUID_COMMANDINSERTBOX, "XOR", "", "2", text2);
					}
					else if (obj == NWLToolBoxItem.Add2)
					{
						_bDoNotConsiderAdditionalInputs = true;
						ExecuteCommand(Common.GUID_COMMANDINSERTBOX, "ADD", "", "2", text2);
					}
					else if (obj == NWLToolBoxItem.Add3)
					{
						_bDoNotConsiderAdditionalInputs = true;
						ExecuteCommand(Common.GUID_COMMANDINSERTBOX, "ADD", "", "3", text2);
					}
					else if (obj == NWLToolBoxItem.Sub)
					{
						ExecuteCommand(Common.GUID_COMMANDINSERTBOX, "SUB", "", "2", text2);
					}
					else if (obj == NWLToolBoxItem.Mul)
					{
						ExecuteCommand(Common.GUID_COMMANDINSERTBOX, "MUL", "", "2", text2);
					}
					else if (obj == NWLToolBoxItem.Div)
					{
						ExecuteCommand(Common.GUID_COMMANDINSERTBOX, "DIV", "", "2", text2);
					}
					else if (obj == NWLToolBoxItem.Eq)
					{
						ExecuteCommand(Common.GUID_COMMANDINSERTBOX, "EQ", "", "2", text2);
					}
					else if (obj == NWLToolBoxItem.Ne)
					{
						ExecuteCommand(Common.GUID_COMMANDINSERTBOX, "NE", "", "2", text2);
					}
					else if (obj == NWLToolBoxItem.Lt)
					{
						ExecuteCommand(Common.GUID_COMMANDINSERTBOX, "LT", "", "2", text2);
					}
					else if (obj == NWLToolBoxItem.Le)
					{
						ExecuteCommand(Common.GUID_COMMANDINSERTBOX, "LE", "", "2", text2);
					}
					else if (obj == NWLToolBoxItem.Gt)
					{
						ExecuteCommand(Common.GUID_COMMANDINSERTBOX, "GT", "", "2", text2);
					}
					else if (obj == NWLToolBoxItem.Ge)
					{
						ExecuteCommand(Common.GUID_COMMANDINSERTBOX, "GE", "", "2", text2);
					}
					else if (obj == NWLToolBoxItem.Rtrig)
					{
						ExecuteCommand(Common.GUID_COMMANDINSERTBOX, "R_TRIG", "???", "-1", text2);
					}
					else if (obj == NWLToolBoxItem.Ftrig)
					{
						ExecuteCommand(Common.GUID_COMMANDINSERTBOX, "F_TRIG", "???", "-1", text2);
					}
					else if (obj == NWLToolBoxItem.Rs)
					{
						ExecuteCommand(Common.GUID_COMMANDINSERTBOX, "RS", "???", "-1", text2);
					}
					else if (obj == NWLToolBoxItem.Sr)
					{
						ExecuteCommand(Common.GUID_COMMANDINSERTBOX, "SR", "???", "-1", text2);
					}
					else if (obj == NWLToolBoxItem.Ton)
					{
						ExecuteCommand(Common.GUID_COMMANDINSERTBOX, "TON", "???", "-1", text2);
					}
					else if (obj == NWLToolBoxItem.Tof)
					{
						ExecuteCommand(Common.GUID_COMMANDINSERTBOX, "TOF", "???", "-1", text2);
					}
					else if (obj == NWLToolBoxItem.LDCtu || obj == NWLToolBoxItem.Ctu)
					{
						ExecuteCommand(Common.GUID_COMMANDINSERTBOX, "CTU", "???", "-1", text2);
					}
					else if (obj == NWLToolBoxItem.LDCtd || obj == NWLToolBoxItem.Ctd)
					{
						ExecuteCommand(Common.GUID_COMMANDINSERTBOX, "CTD", "???", "-1", text2);
					}
					else if (obj == NWLToolBoxItem.LDMove || obj == NWLToolBoxItem.Move)
					{
						ExecuteCommand(Common.GUID_COMMANDINSERTBOX, "MOVE", "", "-1", text2);
					}
					else if (obj == NWLToolBoxItem.Sel)
					{
						ExecuteCommand(Common.GUID_COMMANDINSERTBOX, "SEL", "", "3", text2);
					}
					else if (obj == NWLToolBoxItem.Mux)
					{
						ExecuteCommand(Common.GUID_COMMANDINSERTBOX, "MUX", "", "3", text2);
					}
					else if (obj == NWLToolBoxItem.Not)
					{
						ExecuteCommand(Common.GUID_COMMANDINSERTBOX, "NOT", "", "1", text2);
					}
					else if (obj == NWLToolBoxItem.Limit)
					{
						ExecuteCommand(Common.GUID_COMMANDINSERTBOX, "LIMIT", "", "3", text2);
					}
					else if (obj == NWLToolBoxItem.Assignment)
					{
						ExecuteCommand(Common.GUID_COMMANDINSERTASSIGN, "assign", "", text2);
					}
					else if (obj == NWLToolBoxItem.Coil)
					{
						ExecuteCommand(Common.GUID_COMMANDINSERTASSIGN, "assignLD", "", text2);
					}
					else if (obj == NWLToolBoxItem.CoilSet)
					{
						ExecuteCommand(Common.GUID_COMMANDINSERTASSIGN, "setLD", "", text2);
					}
					else if (obj == NWLToolBoxItem.CoilReset)
					{
						ExecuteCommand(Common.GUID_COMMANDINSERTASSIGN, "resetLD", "", text2);
					}
					else if (obj == NWLToolBoxItem.Jump)
					{
						ExecuteCommand(Common.GUID_COMMANDINSERTJUMP, "jump", "", text2);
					}
					else if (obj == NWLToolBoxItem.Return)
					{
						ExecuteCommand(Common.GUID_COMMANDINSERTRETURN, "return", "", text2);
					}
					else if (obj == NWLToolBoxItem.SF_Antivalent)
					{
						ExecuteCommand(Common.GUID_COMMANDINSERTBOX, "SF_Antivalent", "???", "-1", text2);
					}
					else if (obj == NWLToolBoxItem.SF_EDM)
					{
						ExecuteCommand(Common.GUID_COMMANDINSERTBOX, "SF_EDM", "???", "-1", text2);
					}
					else if (obj == NWLToolBoxItem.SF_EmergencyStop)
					{
						ExecuteCommand(Common.GUID_COMMANDINSERTBOX, "SF_EmergencyStop", "???", "-1", text2);
					}
					else if (obj == NWLToolBoxItem.SF_EnableSwitch)
					{
						ExecuteCommand(Common.GUID_COMMANDINSERTBOX, "SF_EnableSwitch", "???", "-1", text2);
					}
					else if (obj == NWLToolBoxItem.SF_Equivalent)
					{
						ExecuteCommand(Common.GUID_COMMANDINSERTBOX, "SF_Equivalent", "???", "-1", text2);
					}
					else if (obj == NWLToolBoxItem.SF_ESPE)
					{
						ExecuteCommand(Common.GUID_COMMANDINSERTBOX, "SF_ESPE", "???", "-1", text2);
					}
					else if (obj == NWLToolBoxItem.SF_GuardLocking)
					{
						ExecuteCommand(Common.GUID_COMMANDINSERTBOX, "SF_GuardLocking", "???", "-1", text2);
					}
					else if (obj == NWLToolBoxItem.SF_GuardMonitoring)
					{
						ExecuteCommand(Common.GUID_COMMANDINSERTBOX, "SF_GuardMonitoring", "???", "-1", text2);
					}
					else if (obj == NWLToolBoxItem.SF_ModeSelector)
					{
						ExecuteCommand(Common.GUID_COMMANDINSERTBOX, "SF_ModeSelector", "???", "-1", text2);
					}
					else if (obj == NWLToolBoxItem.SF_MutingPar)
					{
						ExecuteCommand(Common.GUID_COMMANDINSERTBOX, "SF_MutingPar", "???", "-1", text2);
					}
					else if (obj == NWLToolBoxItem.SF_MutingPar_2Sensor)
					{
						ExecuteCommand(Common.GUID_COMMANDINSERTBOX, "SF_MutingPar_2Sensor", "???", "-1", text2);
					}
					else if (obj == NWLToolBoxItem.SF_MutingSeq)
					{
						ExecuteCommand(Common.GUID_COMMANDINSERTBOX, "SF_MutingSeq", "???", "-1", text2);
					}
					else if (obj == NWLToolBoxItem.SF_OutControl)
					{
						ExecuteCommand(Common.GUID_COMMANDINSERTBOX, "SF_OutControl", "???", "-1", text2);
					}
					else if (obj == NWLToolBoxItem.SF_SafetyRequest)
					{
						ExecuteCommand(Common.GUID_COMMANDINSERTBOX, "SF_SafetyRequest", "???", "-1", text2);
					}
					else if (obj == NWLToolBoxItem.SF_TestableSafetySensor)
					{
						ExecuteCommand(Common.GUID_COMMANDINSERTBOX, "SF_TestableSafetySensor", "???", "-1", text2);
					}
					else if (obj == NWLToolBoxItem.SF_TwoHandControlTypeII)
					{
						ExecuteCommand(Common.GUID_COMMANDINSERTBOX, "SF_TwoHandControlTypeII", "???", "-1", text2);
					}
					else if (obj == NWLToolBoxItem.SF_TwoHandControlTypeIII)
					{
						ExecuteCommand(Common.GUID_COMMANDINSERTBOX, "SF_TwoHandControlTypeIII", "???", "-1", text2);
					}
					else if (obj == NWLToolBoxItem.SF_RS)
					{
						ExecuteCommand(Common.GUID_COMMANDINSERTBOX, "SF_RS", "???", "-1", text2);
					}
					else if (obj == NWLToolBoxItem.SF_SR)
					{
						ExecuteCommand(Common.GUID_COMMANDINSERTBOX, "SF_SR", "???", "-1", text2);
					}
					else if (obj == NWLToolBoxItem.SF_CTD)
					{
						ExecuteCommand(Common.GUID_COMMANDINSERTBOX, "SF_CTD", "???", "-1", text2);
					}
					else if (obj == NWLToolBoxItem.SF_CTUD)
					{
						ExecuteCommand(Common.GUID_COMMANDINSERTBOX, "SF_CTUD", "???", "-1", text2);
					}
					else if (obj == NWLToolBoxItem.SF_CTU)
					{
						ExecuteCommand(Common.GUID_COMMANDINSERTBOX, "SF_CTU", "???", "-1", text2);
					}
					else if (obj == NWLToolBoxItem.SF_TOF)
					{
						ExecuteCommand(Common.GUID_COMMANDINSERTBOX, "SF_TOF", "???", "-1", text2);
					}
					else if (obj == NWLToolBoxItem.SF_TON)
					{
						ExecuteCommand(Common.GUID_COMMANDINSERTBOX, "SF_TON", "???", "-1", text2);
					}
					else if (obj == NWLToolBoxItem.SF_TP)
					{
						ExecuteCommand(Common.GUID_COMMANDINSERTBOX, "SF_TP", "???", "-1", text2);
					}
					else if (obj == NWLToolBoxItem.SF_F_TRIG)
					{
						ExecuteCommand(Common.GUID_COMMANDINSERTBOX, "SF_F_TRIG", "???", "-1", text2);
					}
					else if (obj == NWLToolBoxItem.SF_R_TRIG)
					{
						ExecuteCommand(Common.GUID_COMMANDINSERTBOX, "SF_R_TRIG", "???", "-1", text2);
					}
					else
					{
						e.Effect = DragDropEffects.None;
					}
				}
				_bDoNotConsiderAdditionalInputs = false;
			}
			else
			{
				object dragInfo = GetDragInfo(e.Data);
				ISequenceStatement val19 = (ISequenceStatement)((dragInfo is ISequenceStatement) ? dragInfo : null);
				if (val19 != null)
				{
					e.Effect = DragDropEffects.Copy;
					if (implObjDisplay != null)
					{
						string[] array7 = new string[args.Count];
						args.CopyTo(array7);
						NWLCurrentSelection nWLCurrentSelection6 = new NWLCurrentSelection(array7, 0, implObjDisplay, bCloneNetwork: false);
						INetwork val20 = APEnvironment.CreateNetwork();
						val20.SetStatement((IStatement)(object)val19, _pouEditor.ObjectGuid);
						PerformAction((IUndoableAction)(object)new InsertNetworkAction(this, nWLCurrentSelection6.IndexCurrentNetwork, val20));
						Focus();
					}
				}
				else
				{
					e.Effect = DragDropEffects.None;
				}
			}
			_gfxEdControl.EndUpdate();
		}
		catch (Exception ex)
		{
			_gfxEdControl.EndUpdate();
			throw ex;
		}
		finally
		{
			DuringDragAndDrop = false;
		}
	}

	internal void UpdateNetwork(INWLImplementationObject implObjDisplay, int nNetwork)
	{
		GetSelection(out var nPosition, out var nLength);
		using (Graphics gMeasure = _gfxEdControl.CreateGraphics())
		{
			UpdateEditorContent(implObjDisplay, null, _gfxEdControl, nNetwork, (NetworkOperation)0, _xWindowWidth, 32768, gMeasure, bPrint: false, bMarkEverythingAsChanged: false);
		}
		Select(nPosition, nLength);
	}

	public string GetOnlineHelpKeyword()
	{
		return _adapter.GetOnlineHelpKeyword();
	}

	public string GetOnlineHelpUrl()
	{
		return _adapter.GetOnlineHelpUrl();
	}

	public void GeneralActionsBeforeCommand()
	{
		if (_gfxEdControl == null)
		{
			return;
		}
		NWLTextCell nWLTextCell = _gfxEdControl.FocusedCell as NWLTextCell;
		RemoveToolTip();
		if (nWLTextCell == null)
		{
			return;
		}
		if (nWLTextCell.AutoTextPrepared)
		{
			if (!MessageIndicationController.DuringUpdateLanguageModel)
			{
				nWLTextCell.EndEdit(bCancel: true);
			}
		}
		else if (!(nWLTextCell is NWLSTSnippetCell) || !nWLTextCell.IsInEditMode || _bDuringResize)
		{
			nWLTextCell.EndEdit(bCancel: false);
		}
	}

	private void OnSizeChanged(object sender, EventArgs e)
	{
		//IL_010d: Unknown result type (might be due to invalid IL or missing references)
		if (!base.IsHandleCreated || !_bVisible || !_bViewOpened)
		{
			return;
		}
		INWLImplementationObject implementationObject = GetImplementationObject(bToModify: false);
		if (implementationObject != null && (implementationObject.DefaultViewMode == "Ld" || (implementationObject.DefaultViewMode == "Fbd" && Options.Singleton.NetworkLinebreaksFBD)))
		{
			int num = _gfxEdControl.Right - SystemInformation.VerticalScrollBarWidth;
			if (num < 500)
			{
				num = 500;
			}
			if (_xWindowWidth != num)
			{
				string[] selectionAsArgument = GetSelectionAsArgument(new LList<string>());
				_bDuringResize = true;
				GeneralActionsBeforeCommand();
				UpdateEditorContent(-1, -1L, (NetworkOperation)4);
				RestoreSelection(selectionAsArgument);
				_bUpdate = false;
				_bSelectionChangedWhileUpdating = false;
				if (_nPositionDeferred != -1)
				{
					Select(_nPositionDeferred, _nLengthDeferred);
				}
				_nPositionDeferred = -1L;
				_nLengthDeferred = -1;
				_nVisibleNetworkFirst = -1;
				_nVisibleNetworkLast = -1;
			}
			_bDuringResize = false;
		}
		_bViewportChanged = true;
		_adapter.ApplyOnlineStateForSTSnippets(_onlineState, _bVisible);
	}

	private IPreCompileContext GetPrecompileContext()
	{
		Guid guid = Guid.Empty;
		Guid guid2 = Editor.ObjectGuid;
		while (guid2 != Guid.Empty)
		{
			IMetaObjectStub metaObjectStub = ((IObjectManager)APEnvironment.ObjectMgr).GetMetaObjectStub(Editor.ProjectHandle, guid2);
			Debug.Assert(metaObjectStub != null);
			if (typeof(IApplicationObject).IsAssignableFrom(metaObjectStub.ObjectType))
			{
				guid = guid2;
				break;
			}
			guid2 = metaObjectStub.ParentObjectGuid;
		}
		return ((ILanguageModelManager21)APEnvironment.LanguageModelMgr).GetPrecompileContext(guid);
	}

	private void OnControlMouseMove(object sender, MouseEventArgs e)
	{
		//IL_0246: Unknown result type (might be due to invalid IL or missing references)
		//IL_0568: Unknown result type (might be due to invalid IL or missing references)
		Point p = _gfxEdControl.PointToCanvas(new Point(e.X, e.Y));
		GfxCell gfxCell = _gfxEdControl.HoveredCell;
		if (e.Button == MouseButtons.Left && gfxCell != null && gfxCell.Selected && gfxCell is INWLDragCell && (gfxCell as INWLDragCell).CanBeginDrag(p) && _dragLimitRect != Rectangle.Empty && !_dragLimitRect.Contains(e.X, e.Y))
		{
			DragAndDrop(gfxCell);
		}
		if (gfxCell is NWLNetworkCell)
		{
			gfxCell = null;
		}
		if (gfxCell != _cellLastHover)
		{
			if (_cellLastHover != null)
			{
				RemoveToolTip();
				_cellLastHover.Invalidate();
				_cellLastHover = null;
			}
			if (gfxCell != null)
			{
				_cellLastHover = gfxCell;
				gfxCell.Invalidate();
				gfxCell.Update();
				RemoveToolTip();
			}
			if (_cellLastHover != null)
			{
				if (_cellLastHover is NWLUnselectableTextCell && _cellLastHover.Tag is string)
				{
					string text = BuildToolTipForParameter(_cellLastHover as NWLUnselectableTextCell);
					if (string.IsNullOrEmpty(text) && !string.IsNullOrEmpty(_cellLastHover.Text))
					{
						text = _cellLastHover.Text + " : " + (string)_cellLastHover.Tag;
					}
					ShowToolTip(text, e.X, e.Y + 22);
				}
				else if (_cellLastHover is NWLInformationCell)
				{
					ShowToolTip(_cellLastHover.Text, e.X, e.Y + 22);
				}
				else if (_cellLastHover is AbstractNWLConnectorCell && (_cellLastHover as AbstractNWLConnectorCell).StartPoint)
				{
					ShowToolTip(Strings.HintStartPointDefined, e.X, e.Y + 22);
				}
				else if (_cellLastHover is AbstractNWLConnectorCell && (_cellLastHover as AbstractNWLConnectorCell).PossibleEndPoint)
				{
					ShowToolTip(Strings.HintSelectEndBranchPosition, e.X, e.Y + 22);
				}
				else if (_cellLastHover is NWLDropTargetConnectorCell)
				{
					ShowToolTip(Strings.HintHelpCell, e.X, e.Y + 22);
				}
				else if (_cellLastHover is NWLBoxConnectorCell && OnlineState.InstancePath == null)
				{
					ShowToolTip(Strings.HintDnDWiring, e.X, e.Y);
				}
				else
				{
					if (_cellLastHover is IHasOnlineValue)
					{
						if (_cellLastHover is NWLMonitoringTextCell && (_cellLastHover as NWLMonitoringTextCell).Shortened)
						{
							try
							{
								if ((_cellLastHover as IHasOnlineValue).Online is NWLVarRefOnlineValue { OnlineVarRef: { } onlineVarRef } nWLVarRefOnlineValue && onlineVarRef.Expression != null)
								{
									string stText = BuildOnlineTooltip(nWLVarRefOnlineValue, onlineVarRef);
									ShowToolTip(stText, e.X, e.Y + 22);
								}
								return;
							}
							catch
							{
								return;
							}
						}
						if (_cellLastHover is NWLMonitoringTextCell && (_cellLastHover as NWLMonitoringTextCell).ReachedOnly)
						{
							return;
						}
						try
						{
							if ((_cellLastHover as IHasOnlineValue).Online is NWLVarRefOnlineValue nWLVarRefOnlineValue2)
							{
								ShowToolTip(BuildSymbolInfoTooltip(((IExprement)nWLVarRefOnlineValue2.VarRef.WatchExpression).ToString()), e.X, e.Y + 22);
							}
							else if ((_cellLastHover as IHasOnlineValue).Online is NWLNegatedOnlineValue)
							{
								NWLNegatedOnlineValue nWLNegatedOnlineValue = (_cellLastHover as IHasOnlineValue).Online as NWLNegatedOnlineValue;
								ShowToolTip(BuildSymbolInfoTooltip(((IExprement)nWLNegatedOnlineValue.OriginalValue.VarRef.WatchExpression).ToString()), e.X, e.Y + 22);
							}
							return;
						}
						catch
						{
							return;
						}
					}
					if (_cellLastHover is IHasRelatedMonitoringCell && (_cellLastHover as IHasRelatedMonitoringCell).MonitoringCell != null)
					{
						if ((_cellLastHover as IHasRelatedMonitoringCell).MonitoringCell != null && ((IHasOnlineValue)(_cellLastHover as IHasRelatedMonitoringCell).MonitoringCell).Online != null)
						{
							if (((IHasOnlineValue)(_cellLastHover as IHasRelatedMonitoringCell).MonitoringCell).Online is NWLVarRefOnlineValue nWLVarRefOnlineValue3 && nWLVarRefOnlineValue3.VarRef.WatchExpression is IVariableExpression)
							{
								ShowToolTip(BuildSymbolInfoTooltip(((IExprement)nWLVarRefOnlineValue3.VarRef.WatchExpression).ToString()), e.X, e.Y + 22);
							}
							else if (_cellLastHover is NWLTextCell)
							{
								ShowToolTip(BuildSymbolInfoTooltip(((NWLTextCell)_cellLastHover).Text), e.X, e.Y + 22);
							}
						}
					}
					else if (_cellLastHover.Tag is long && _cellLastHover.TopLevelParent is NWLNetworkCell)
					{
						INWLImplementationObject implementationObject = GetImplementationObject(bToModify: false);
						if (implementationObject == null)
						{
							RemoveToolTip();
							return;
						}
						NWLNetworkCell nWLNetworkCell = gfxCell.TopLevelParent as NWLNetworkCell;
						INetwork network = implementationObject.GetNetwork(nWLNetworkCell.Number - 1);
						if (network == null)
						{
							return;
						}
						INWLItem inwlItem = network.GetItemById(NWLElementPosition.GetItemId((long)gfxCell.Tag));
						INWLItem obj3 = inwlItem;
						IOperand val = (IOperand)(object)((obj3 is IOperand) ? obj3 : null);
						if (val == null && inwlItem is IBoxTreeOperand)
						{
							val = ((IBoxTreeOperand)inwlItem).Operand;
						}
						string empty = string.Empty;
						if (inwlItem != null)
						{
							IEnumerable<MessageIndication> messageIndications = MessageIndicationController.GetMessageIndications((MessageIndication mi) => mi.ItemId == inwlItem.Id);
							if (!messageIndications.Any())
							{
								messageIndications = MessageIndicationController.GetMessageIndications((MessageIndication mi) => mi.ItemId == (long)_cellLastHover.Tag);
							}
							if (!messageIndications.Any() && gfxCell is NWLSTSnippetCell)
							{
								IList<long> associatedPositions = Common.CellAffectedPositions(gfxCell as NWLSTSnippetCell);
								if (associatedPositions != null)
								{
									messageIndications = MessageIndicationController.GetMessageIndications((MessageIndication q) => associatedPositions.Contains(q.ItemId));
								}
							}
							if (messageIndications.Any())
							{
								StringBuilder stringBuilder = new StringBuilder();
								foreach (MessageIndication item in messageIndications)
								{
									stringBuilder.AppendLine(item.Text);
								}
								ShowToolTip(stringBuilder.ToString(), e.X, e.Y + 22);
								return;
							}
						}
						if (val != null && !string.IsNullOrEmpty(val.OperandExpr) && !val.Flags.Jump && !val.Flags.Return)
						{
							empty = BuildSymbolInfoTooltip(val.OperandExpr);
							if (s_bShowCellRects)
							{
								string text2 = "bounds = {left=";
								text2 = text2 + gfxCell.Left + ", top=";
								text2 = text2 + gfxCell.Top + ", right=";
								text2 = text2 + gfxCell.Right + ", bottom=";
								text2 = text2 + gfxCell.Bottom + "}";
								empty = empty + "\r\n\r\n" + text2;
							}
							ShowToolTip(empty, e.X, e.Y + 22);
						}
						else if (s_bShowCellRects && !(gfxCell is NWLNetworkCell))
						{
							string text3 = "bounds = {left=";
							text3 = text3 + gfxCell.Left + ", top=";
							text3 = text3 + gfxCell.Top + ", right=";
							text3 = text3 + gfxCell.Right + ", bottom=";
							text3 = text3 + gfxCell.Bottom + "}";
							ShowToolTip(text3, e.X, e.Y + 22);
						}
						else if (inwlItem is IBoxTreeTerminator)
						{
							ShowToolTip("TRUE", e.X, e.Y + 22);
						}
						else
						{
							RemoveToolTip();
						}
					}
					else if (_cellLastHover is NWLMonitoringTextCell)
					{
						NWLMonitoringTextCell nWLMonitoringTextCell = _cellLastHover as NWLMonitoringTextCell;
						if (nWLMonitoringTextCell.ILAccu && nWLMonitoringTextCell.Online != null && nWLMonitoringTextCell.Online.VarRef != null)
						{
							string text4 = Strings.Accu + ":\r\n";
							text4 += ((object)nWLMonitoringTextCell.Online.VarRef).ToString();
							ShowToolTip(text4, e.X, e.Y + 22);
						}
					}
				}
			}
			else
			{
				RemoveToolTip();
			}
		}
		else if (gfxCell != null)
		{
			NewToolTipPos(e.X, e.Y + 22);
		}
	}

	private void DragAndDrop(GfxCell cell)
	{
		//IL_021f: Unknown result type (might be due to invalid IL or missing references)
		//IL_0226: Expected O, but got Unknown
		//IL_0071: Unknown result type (might be due to invalid IL or missing references)
		//IL_0136: Unknown result type (might be due to invalid IL or missing references)
		//IL_017b: Unknown result type (might be due to invalid IL or missing references)
		INWLImplementationObject implementationObject = GetImplementationObject(bToModify: false);
		if (implementationObject == null)
		{
			return;
		}
		_guidBeginDragObj = ObjectGuid;
		DraggedCell = cell;
		string[] selectionAsArgument = GetSelectionAsArgument(new LList<string>());
		NWLCurrentSelection nWLCurrentSelection = new NWLCurrentSelection(selectionAsArgument, 0, implementationObject, bCloneNetwork: false);
		IDataObject dataObject = null;
		bool flag = cell is NWLTextCell;
		if (nWLCurrentSelection.CurrentNetwork != null)
		{
			if (nWLCurrentSelection.WorkObject != null)
			{
				if (nWLCurrentSelection.SelectedItems.Length > 1 && !flag)
				{
					RangeCreator rangeCreator = new RangeCreator(nWLCurrentSelection, Adapter, _dmView);
					if (rangeCreator.NetworkRange == null && rangeCreator.TreeRange != null)
					{
						dataObject = new DataObject("DragNWLTree", rangeCreator.TreeRange);
					}
				}
				else if (dataObject == null)
				{
					if (nWLCurrentSelection.WorkObject is IBoxTree)
					{
						if (nWLCurrentSelection.WorkObject is IBoxTreeBox && nWLCurrentSelection.TypeOfFocusedElement == 105553116266496L)
						{
							dataObject = new DataObject("DragNWLBox", nWLCurrentSelection.WorkObject);
							dataObject.SetData("AP_EditorSelectionData", CreateEditorSelectionDataObjectString());
						}
						else
						{
							dataObject = new DataObject("DragNWLTree", nWLCurrentSelection.WorkObject);
						}
					}
					else if (nWLCurrentSelection.WorkObject is IOperand)
					{
						if (cell is NWLTextCell)
						{
							if (OnlineState.OnlineApplication != Guid.Empty)
							{
								IPreCompileContext precompileContext = GetPrecompileContext();
								if (precompileContext != null && Common.FindVariableByExpressionText(ObjectGuid, precompileContext, cell.Text, out var _) != null)
								{
									string data = $"{OnlineState.InstancePath}.{cell.Text}";
									dataObject = new DataObject("AP_EditorExpressionData", data);
									_gfxEdControl.DoDragDrop(dataObject, DragDropEffects.All);
									return;
								}
							}
							else
							{
								dataObject = new DataObject("AP_EditorSelectionData", CreateEditorSelectionDataObjectString());
								_gfxEdControl.DoDragDrop(dataObject, DragDropEffects.All);
							}
						}
						else if (nWLCurrentSelection.Parent is IBoxTreeAssign && nWLCurrentSelection.TypeOfFocusedElement == 105553116266496L)
						{
							dataObject = new DataObject("DragNWLOutput", nWLCurrentSelection.WorkObject);
						}
					}
				}
			}
			else
			{
				INWLImplementationObject val = (INWLImplementationObject)_adapter.CreateNWLImplementationObject();
				INetwork[] networkList = implementationObject.NetworkList;
				foreach (INetwork val2 in networkList)
				{
					for (int num = nWLCurrentSelection.SelectedItems.Length - 1; num >= 0; num--)
					{
						if (((INWLItem)val2).Id == nWLCurrentSelection.SelectedItems[num].Id)
						{
							_adapter.AppendNetworkWithoutUpdate(val, val2);
						}
					}
				}
				dataObject = new DataObject("DragNWLNetworks", val.NetworkList);
			}
		}
		if (dataObject == null)
		{
			return;
		}
		try
		{
			_undoMgr.BeginCompoundAction(string.Empty);
			if (_gfxEdControl.DoDragDrop(dataObject, DragDropEffects.All) == DragDropEffects.Move && !(DraggedCell is NWLBoxConnectorCell))
			{
				string[] selectionAsArgument2 = GetSelectionAsArgument(new LList<string>());
				RestoreSelection(selectionAsArgument);
				ExecuteStandardCommand(Common.GUID_EDITDELETE);
				RestoreSelection(selectionAsArgument2);
			}
		}
		catch
		{
		}
		finally
		{
			_undoMgr.EndCompoundAction();
			_gfxEdControl.EndUpdate();
			DraggedCell = null;
			_bKeepInputOperand = false;
		}
	}

	private string CreateEditorSelectionDataObjectString()
	{
		GetSelection(out var nPosition, out var nLength);
		return string.Format("{0};{1};{2};{3};{4};{5}", ProjectHandle, ObjectGuid, nPosition, nLength, _onlineState.OnlineApplication, _onlineState.InstancePath ?? "(null)");
	}

	private void OnLeaveFocus(object sender, EventArgs e)
	{
		MethodInvoker method = GeneralActionsBeforeCommand;
		BeginInvoke(method);
	}

	private void OnSelectionChanged(object sender, EventArgs e)
	{
		_curSel = null;
		_cachedSelection = null;
	}

	private void OnControlMouseUp(object sender, MouseEventArgs e)
	{
		_dragLimitRect = Rectangle.Empty;
	}

	private void OnGfxEdControlClick(object sender, EventArgs e)
	{
		_gfxEdControl.Focus();
		_gfxEdControl.ActiveControl = null;
	}

	private void OnCompilerVersionChanged(object sender, CompilerVersionChangedEventArgs args)
	{
		INWLImplementationObject implementationObject = GetImplementationObject(bToModify: false);
		if (implementationObject != null)
		{
			INetwork[] networkList = implementationObject.NetworkList;
			foreach (INetwork obj in networkList)
			{
				INetworkWithIL val = (INetworkWithIL)(object)((obj is INetworkWithIL) ? obj : null);
				if (val != null)
				{
					val.FBDValid = false;
					val.ILValid = false;
				}
			}
		}
		InvalidateEditorContent(bImmediateUpdate: true);
	}

	private void OnKeyPress(object sender, KeyPressEventArgs e)
	{
		if (_gfxEdControl.FocusedCell is NWLContactCell)
		{
			NWLContactCell nWLContactCell = _gfxEdControl.FocusedCell as NWLContactCell;
			if (e.KeyChar == '/')
			{
				GeneralActionsBeforeCommand();
				_adapter.ExecuteCommandNegate(null, null);
			}
			else if (nWLContactCell.Coil)
			{
				if (e.KeyChar == 'r' || e.KeyChar == 'R')
				{
					GeneralActionsBeforeCommand();
					_adapter.ExecuteCommandSetReset("3", null);
				}
				else if (e.KeyChar == 's' || e.KeyChar == 'S')
				{
					GeneralActionsBeforeCommand();
					_adapter.ExecuteCommandSetReset("2", null);
				}
				else if (e.KeyChar == ' ')
				{
					GeneralActionsBeforeCommand();
					_adapter.ExecuteCommandSetReset("0", null);
				}
			}
			else if (!nWLContactCell.Coil)
			{
				if (e.KeyChar == 'P' || e.KeyChar == 'p')
				{
					GeneralActionsBeforeCommand();
					_adapter.ExecuteCommandTrigger("2", null);
				}
				else if (e.KeyChar == 'N' || e.KeyChar == 'n')
				{
					GeneralActionsBeforeCommand();
					_adapter.ExecuteCommandTrigger("3", null);
				}
				else if (e.KeyChar == ' ')
				{
					GeneralActionsBeforeCommand();
					_adapter.ExecuteCommandTrigger("0", null);
				}
			}
		}
		else if (_gfxEdControl.FocusedCell is NWLTextCell)
		{
			NWLTextCell nWLTextCell = _gfxEdControl.FocusedCell as NWLTextCell;
			if (nWLTextCell is NWLSTSnippetCell && e.KeyChar != '\r')
			{
				return;
			}
			if (nWLTextCell is NWLILTextCell)
			{
				e.Handled = true;
			}
			else if (nWLTextCell.Editable)
			{
				GeneralActionsBeforeCommand();
				if (e.KeyChar == '\r' || e.KeyChar == ' ')
				{
					_gfxEdControl.FocusedCell = nWLTextCell;
					_gfxEdControl.FocusedCell.Selected = true;
					nWLTextCell.Focus();
					nWLTextCell.BeginEdit();
				}
				else if (char.IsLetterOrDigit(e.KeyChar) || char.IsPunctuation(e.KeyChar) || char.IsSymbol(e.KeyChar))
				{
					nWLTextCell.BeginEdit(e.KeyChar);
				}
				e.Handled = true;
			}
		}
		else if (_gfxEdControl.FocusedCell is AbstractNWLConnectorCell && e.KeyChar == ' ')
		{
			e.Handled = true;
			if (_startPointSel == null || (_gfxEdControl.FocusedCell as AbstractNWLConnectorCell).PossibleEndPoint)
			{
				LList<string> lList = new LList<string>();
				lList.Add(Pos.Down.ToString());
				string[] selectionAsArgument = GetSelectionAsArgument(lList);
				SetBranchPoint(selectionAsArgument);
			}
		}
	}

	private void OnZoomFactorChanged(object sender, EventArgs e)
	{
		float zoomFactor = _gfxEdControl.ZoomFactor;
		OptionsEditorView.SetZoomFactor(ObjectGuid, zoomFactor);
	}

	private void OnOptionChanged(object sender, OptionEventArgs e)
	{
		if (e.OptionKey != null && base.IsHandleCreated && _bVisible && (e.OptionKey.Name == Options.IEC_TEXTEDIT_SUB_KEY || (e.OptionKey.Name == OnlineOptionsHelper.SUB_KEY && IsOnline) || e.OptionKey.Name == Options.NWL_SUB_KEY || e.OptionKey.Name == Options.SAFEFBD_SUB_KEY))
		{
			GetSelection(out _nPositionDeferred, out _nLengthDeferred);
			GeneralActionsBeforeCommand();
			Attrs.Update();
			InvalidateEditorContent(bImmediateUpdate: true);
		}
	}

	private void OnFrameViewOpened(object sender, ViewEventArgs e)
	{
		//IL_003d: Unknown result type (might be due to invalid IL or missing references)
		//IL_0047: Expected O, but got Unknown
		if (e == null)
		{
			throw new ArgumentNullException("e");
		}
		if (e.View == null)
		{
			throw new ArgumentException("e.View is null.");
		}
		if (e.View is IToolBoxView && _toolBoxView == null)
		{
			_toolBoxView = (IToolBoxView)e.View;
		}
		if (e.View == _pouEditor)
		{
			_bViewOpened = (_bVisible = true);
		}
	}

	private void OnFrameViewClosed(object sender, ViewEventArgs e)
	{
		if (e == null)
		{
			throw new ArgumentNullException("e");
		}
		if (e.View == null)
		{
			throw new ArgumentException("e.View is null.");
		}
		if (e.View == _toolBoxView)
		{
			_toolBoxView = null;
		}
	}

	private void OnPaintOverlay(object sender, PaintEventArgs e)
	{
		//IL_0001: Unknown result type (might be due to invalid IL or missing references)
		if ((int)View == 0 && !_adapter.AllLibrariesLoaded)
		{
			e.Graphics.FillRectangle(Brushes.White, Control.Bounds);
			e.Graphics.DrawString(Strings.NWLNotAllTypesLoadedInfoText, Font, Brushes.Blue, new Point(10, 7));
		}
	}

	private void OnScroll(object sender, ScrollEventArgs e)
	{
		if (e.Type == ScrollEventType.LargeDecrement || e.Type == ScrollEventType.LargeIncrement)
		{
			OnUpdateTick(null, null);
		}
	}

	private void OnTransactionCompleted(object sender, PSChangedEventArgs e)
	{
		//IL_0059: Unknown result type (might be due to invalid IL or missing references)
		//IL_005f: Invalid comparison between Unknown and I4
		//IL_00c3: Unknown result type (might be due to invalid IL or missing references)
		//IL_00cc: Unknown result type (might be due to invalid IL or missing references)
		//IL_00d2: Invalid comparison between Unknown and I4
		//IL_00d6: Unknown result type (might be due to invalid IL or missing references)
		//IL_00dc: Invalid comparison between Unknown and I4
		if (e == null)
		{
			throw new ArgumentNullException("e");
		}
		if (e.Changes == null)
		{
			return;
		}
		if (!MessageIndicationController.DuringUpdateLanguageModel && (Options.Singleton.ShowSymbolComment || Options.Singleton.ShowOperandComment))
		{
			_bUpdateSymbols = true;
		}
		bool flag = false;
		IPSChange[] changes = e.Changes;
		foreach (IPSChange val in changes)
		{
			if ((int)val.Action != 1)
			{
				continue;
			}
			Type[] embeddedObjectTypes = val.AffectedNode.EmbeddedObjectTypes;
			if (embeddedObjectTypes == null)
			{
				continue;
			}
			for (int num = embeddedObjectTypes.Length - 1; num >= 0; num--)
			{
				if (typeof(INWLImplementationObject).IsAssignableFrom(embeddedObjectTypes[num]))
				{
					flag = true;
					break;
				}
			}
			if (flag)
			{
				break;
			}
		}
		bool flag2 = false;
		changes = e.Changes;
		foreach (IPSChange val2 in changes)
		{
			if ((int)val2.Action == 0 || (int)val2.Action == 1 || (int)val2.Action == 3)
			{
				flag2 = true;
				break;
			}
		}
		if (flag2)
		{
			InvalidateToolBoxItems();
		}
		if (!flag)
		{
			return;
		}
		Guid[] getAllObjectsWithPinGroups = PinGroupStateOption.GetAllObjectsWithPinGroups;
		foreach (Guid guid in getAllObjectsWithPinGroups)
		{
			if (!((IObjectManager)APEnvironment.ObjectMgr).ExistsObject(Editor.ProjectHandle, guid))
			{
				PinGroupStateOption.RemoveObject(guid);
			}
		}
		getAllObjectsWithPinGroups = OptionsEditorView.GetAllEditorViews;
		foreach (Guid guid2 in getAllObjectsWithPinGroups)
		{
			if (!((IObjectManager)APEnvironment.ObjectMgr).ExistsObject(Editor.ProjectHandle, guid2))
			{
				OptionsEditorView.RemoveObject(guid2);
			}
		}
	}

	private void OnTextChanged(object sender, GfxCellTextChangedEventArgs e)
	{
		if (_bInTextChange)
		{
			return;
		}
		_bInTextChange = true;
		GetSelection(out var nPosition, out var _);
		_gfxEdControl.FocusedCell = sender as GfxCell;
		_bSetSelectionOnText = true;
		LList<string> lList = new LList<string>();
		GetSelectionAsArgument(lList);
		if (sender is NWLSTSnippetCell && (sender as NWLSTSnippetCell).Parent is NWLBoxCell)
		{
			if ((sender as GfxCell).Parent is NWLBoxCell nWLBoxCell)
			{
				INWLItem obj = Common.FindItem(GetImplementationObject(bToModify: false), nWLBoxCell.GetItemId);
				IBoxTreeBox val = (IBoxTreeBox)(object)((obj is IBoxTreeBox) ? obj : null);
				if (val != null)
				{
					lList.Insert(0, val.BoxType);
					lList.Add(((GfxCell)sender).Text);
				}
				else
				{
					lList.Insert(0, ((GfxCell)sender).Text);
				}
			}
			else
			{
				lList.Insert(0, ((GfxCell)sender).Text);
			}
		}
		else
		{
			lList.Insert(0, ((GfxCell)sender).Text);
		}
		ChangeText(lList.ToArray());
		if (_bSetSelectionOnText)
		{
			Select(nPosition, -1);
		}
		MessageIndicationController.SetUpdateLanguageModelRequired();
		_bInTextChange = false;
	}

	private void OnCellDoubleClick(object sender, EventArgs e)
	{
		//IL_0037: Unknown result type (might be due to invalid IL or missing references)
		//IL_0182: Unknown result type (might be due to invalid IL or missing references)
		ISignature2 val = null;
		if (!(sender is NWLBoxCell) || _curSel == null)
		{
			return;
		}
		object workObject = _curSel.WorkObject;
		IBoxTreeBox val2 = (IBoxTreeBox)((workObject is IBoxTreeBox) ? workObject : null);
		if (val2 == null)
		{
			return;
		}
		string boxType = val2.BoxType;
		if ((int)Common.GetOperator(boxType) != 0)
		{
			return;
		}
		val = Common.FindSignatureByBoxName(ProjectHandle, ObjectGuid, boxType, out var _, out var _, out var _, bForceLoadLibraries: false, bUseAppGuid: false);
		if (val == null)
		{
			return;
		}
		IProject projectByLibraryId = LibManHelper.GetProjectByLibraryId(((ISignature)val).LibraryPath);
		int handle = ((IEngine)APEnvironment.Engine).Projects.PrimaryProject.Handle;
		if (projectByLibraryId != null)
		{
			handle = projectByLibraryId.Handle;
		}
		IMetaObjectStub val3 = null;
		val3 = ((IObjectManager)APEnvironment.ObjectMgr).GetMetaObjectStub(handle, ((ISignature)val).ObjectGuid);
		if (val3 == null || ((IEngine)APEnvironment.Engine).Frame.OpenEditorView(val3, Guid.Empty, (string)null) != null || projectByLibraryId == null || !projectByLibraryId.HasAttribute(ProjectAttributes.CompiledLibrary))
		{
			return;
		}
		int handle2 = ((IEngine)APEnvironment.Engine).Projects.PrimaryProject.Handle;
		Guid guid = Guid.Empty;
		if (((IObjectManager)APEnvironment.ObjectMgr).ExistsObject(handle2, ObjectGuid))
		{
			guid = LibManHelper.FindLibMan(projectByLibraryId, bRecursiv: false);
		}
		if (guid == Guid.Empty)
		{
			guid = LibManHelper.FindLibMan(projectByLibraryId, bRecursiv: true);
		}
		if (!(guid != Guid.Empty))
		{
			return;
		}
		IMetaObjectStub metaObjectStub = ((IObjectManager)APEnvironment.ObjectMgr).GetMetaObjectStub(handle2, guid);
		if (metaObjectStub != null)
		{
			IEditorView obj = ((IEngine)APEnvironment.Engine).Frame.OpenEditorView(metaObjectStub, Guid.Empty, (string)null);
			ILibManEditor val4 = (ILibManEditor)(object)((obj is ILibManEditor) ? obj : null);
			if (val4 is ILibManEditor2)
			{
				((ILibManEditor2)val4).SelectObject(val3.ProjectHandle, val3.ObjectGuid);
			}
		}
	}

	private void OnBoxPinGroupStateToggled(object sender, BoxPinGroupEventArgs e)
	{
		PinGroupStateOption.SetExpanded(ObjectGuid, e.BoxId, e.Name, e.State == GroupState.Expanded);
		INWLImplementationObject implementationObject = GetImplementationObject(bToModify: false);
		if (implementationObject != null)
		{
			if (_curSel == null)
			{
				string[] selectionAsArgument = GetSelectionAsArgument(new LList<string>());
				_curSel = new NWLCurrentSelection(selectionAsArgument, 0, implementationObject, bCloneNetwork: false);
			}
			int indexCurrentNetwork = _curSel.IndexCurrentNetwork;
			using Graphics gMeasure = _gfxEdControl.CreateGraphics();
			UpdateEditorContent(implementationObject, null, _gfxEdControl, indexCurrentNetwork, (NetworkOperation)0, _xWindowWidth, 32768, gMeasure, bPrint: false, bMarkEverythingAsChanged: false);
		}
		RefreshPinGroups(ObjectGuid);
	}

	private void RefreshPinGroups(Guid objGuid)
	{
		long[] allBoxesWithPinGroups = PinGroupStateOption.GetAllBoxesWithPinGroups(objGuid);
		foreach (long num in allBoxesWithPinGroups)
		{
			if (!_pinGroupsOfObject.ContainsKey(num))
			{
				PinGroupStateOption.RemoveAllPinGroupsOfBox(objGuid, num);
			}
		}
	}

	private void SelectCellsOfILLine(NWLNetworkCell nwcell, IILStatement ilLine, bool bNewState)
	{
		foreach (GfxCell cell in nwcell.Cells)
		{
			if (cell.Tag is long)
			{
				long itemId = NWLElementPosition.GetItemId((long)cell.Tag);
				if (itemId == ((INWLItem)ilLine).Id || (ilLine.Operand != null && itemId == ((INWLItem)ilLine.Operand).Id))
				{
					_gfxEdControl.SelectCell(cell, bNewState);
				}
			}
		}
	}

	private void SelectContactsOfBoxTree(IBoxTree ibt, GfxCell cellParent)
	{
		//IL_006a: Unknown result type (might be due to invalid IL or missing references)
		//IL_0084: Unknown result type (might be due to invalid IL or missing references)
		long num = NWLElementPosition.Combine(((INWLItem)ibt).Id, 105553116266496L);
		foreach (GfxCell cell in cellParent.Cells)
		{
			if (cell.Tag is long && (long)cell.Tag == num)
			{
				cell.Selected = true;
			}
		}
		if (ibt is IBoxTreeAssign)
		{
			SelectContactsOfBoxTree(((IBoxTreeAssign)ibt).RValue, cellParent);
		}
		else if (ibt is IBoxTreeBox)
		{
			IBoxTree[] inputItemList = ((IBoxTreeBox)ibt).InputItemList;
			for (int i = 0; i < inputItemList.Length; i++)
			{
				SelectContactsOfBoxTree(inputItemList[i], cellParent);
			}
		}
	}

	private string BuildSymbolInfoTooltip(string stSymbol)
	{
		string empty = string.Empty;
		if (string.IsNullOrEmpty(stSymbol))
		{
			return empty;
		}
		IPreCompileContext precompileContext = GetPrecompileContext();
		IVariable val = null;
		ISignature signature = null;
		if (precompileContext != null)
		{
			val = Common.FindVariableByExpressionText(ObjectGuid, precompileContext, stSymbol.Trim(), out signature);
		}
		IScanner val2 = ((ILanguageModelManager21)APEnvironment.LanguageModelMgr).CreateScanner(stSymbol.Trim(), false, false, false, false);
		Debug.Assert(val2 != null);
		IParser obj = ((ILanguageModelManager21)APEnvironment.LanguageModelMgr).CreateParser(val2);
		IParser obj2 = ((obj is IParser2) ? obj : null);
		Debug.Assert(obj2 != null);
		IExpression val3 = ((IParser2)obj2).ParseExpression();
		if (val3 != null && !IsAllowedExpression(val3))
		{
			return string.Empty;
		}
		return APEnvironment.CreateToolTipService().CreateSymbolInfoToolTip(precompileContext, signature, val);
	}

	private string BuildOnlineTooltip(INWLOnlineValue onlineValue, IOnlineVarRef onlineVarRef)
	{
		//IL_000d: Unknown result type (might be due to invalid IL or missing references)
		string result = null;
		if (onlineVarRef == null)
		{
			return null;
		}
		if (onlineValue == null)
		{
			return null;
		}
		if (!string.IsNullOrEmpty(OnlineState.InstancePath))
		{
			try
			{
				IConverterToIEC converter = ConverterTable.Singleton.GetConverter(onlineVarRef, _onlineState.OnlineApplication);
				bool flag = Common.IsShortened(onlineValue, onlineVarRef.Value, converter);
				string valueDisplay = Common.GetValueDisplay(onlineValue.VarRef, converter, onlineVarRef.Value);
				result = APEnvironment.CreateToolTipService().CreateWatchBoxToolTip(onlineVarRef, onlineValue.VarRef, flag ? valueDisplay : null);
			}
			catch (Exception)
			{
				result = string.Empty;
			}
		}
		return result;
	}

	private string BuildToolTipForParameter(NWLUnselectableTextCell textCell)
	{
		//IL_00fd: Unknown result type (might be due to invalid IL or missing references)
		//IL_01fd: Unknown result type (might be due to invalid IL or missing references)
		//IL_0201: Invalid comparison between Unknown and I4
		if (textCell == null || string.IsNullOrEmpty(textCell.Text))
		{
			return string.Empty;
		}
		string text = string.Empty;
		NWLNetworkCell nWLNetworkCell = textCell.TopLevelParent as NWLNetworkCell;
		long num = -1L;
		if (textCell.Parent is NWLBoxCell)
		{
			NWLBoxCell nWLBoxCell = textCell.Parent as NWLBoxCell;
			if (nWLBoxCell.Tag is long && nWLNetworkCell != null)
			{
				num = NWLElementPosition.GetItemId((long)nWLBoxCell.Tag);
			}
		}
		else if (textCell.Parent is NWLPinGroupCell)
		{
			num = (textCell.Parent as NWLPinGroupCell).PinGroup.IdBox;
		}
		if (num != -1)
		{
			INWLImplementationObject implementationObject = GetImplementationObject(bToModify: false);
			if (implementationObject == null)
			{
				RemoveToolTip();
			}
			else
			{
				INWLItem itemById = implementationObject.GetNetwork(nWLNetworkCell.Number - 1).GetItemById(num);
				IBoxTreeBox val = (IBoxTreeBox)(object)((itemById is IBoxTreeBox) ? itemById : null);
				if (val != null)
				{
					ISignature2 val2 = null;
					val2 = Common.FindSignatureByBoxName(ProjectHandle, ObjectGuid, val.BoxType, out var opCallType, out var opCallTypePOU, out var instance, bForceLoadLibraries: false, bUseAppGuid: false);
					if (val2 == null && (int)Common.GetOperator(val.BoxType) == 0 && IsExcludedFromBuild)
					{
						val2 = Common.FindSignatureByBoxName(ProjectHandle, ObjectGuid, val.BoxType, out opCallType, out opCallTypePOU, out instance, bForceLoadLibraries: false, bUseAppGuid: true);
					}
					string text2 = string.Empty;
					string empty = string.Empty;
					if (val2 != null)
					{
						IVariable val3 = null;
						if (val2 != null)
						{
							IVariable2[] allVariables = ((ILanguageModelManager21)APEnvironment.LanguageModelMgr).GetAllVariables(val2);
							foreach (IVariable2 val4 in allVariables)
							{
								if (string.Equals(textCell.Text, ((IVariable)val4).OrgName, StringComparison.OrdinalIgnoreCase))
								{
									val3 = (IVariable)(object)val4;
									break;
								}
							}
						}
						else
						{
							IVariable[] all = ((ISignature)val2).All;
							foreach (IVariable val5 in all)
							{
								if (string.Equals(textCell.Text, val5.OrgName, StringComparison.OrdinalIgnoreCase))
								{
									val3 = val5;
									break;
								}
							}
						}
						if (val3 != null)
						{
							IPreCompileContext precompileContext = GetPrecompileContext();
							ItemInfo itemInfo = GetItemInfo(precompileContext, (ISignature)(object)val2, val3);
							if (itemInfo != null)
							{
								text2 = itemInfo.Info;
							}
							text += text2;
						}
						if ((int)opCallType == 88)
						{
							empty = Common.GetInstanceInitialization(ObjectGuid, val.Instance.OperandExpr, textCell.Text);
							if (!string.IsNullOrEmpty(empty))
							{
								text = text + "\r\n" + Strings.InitialValueInstance + " : " + empty;
							}
						}
					}
				}
			}
		}
		return text;
	}

	private ItemInfo GetItemInfo(IPreCompileContext pcc, ISignature signature, IVariable variable)
	{
		return new ItemInfo(APEnvironment.CreateToolTipService().CreateSymbolInfoToolTip(pcc, signature, variable).ToString(), (variable != null) ? variable.Type : null);
	}

	private bool PasteIfPossible(NWLCurrentSelection nwlcursel, IBoxTree ibt, Pos pos)
	{
		//IL_08b9: Unknown result type (might be due to invalid IL or missing references)
		//IL_0861: Unknown result type (might be due to invalid IL or missing references)
		//IL_086b: Expected O, but got Unknown
		//IL_0056: Unknown result type (might be due to invalid IL or missing references)
		//IL_0875: Unknown result type (might be due to invalid IL or missing references)
		//IL_087f: Expected O, but got Unknown
		//IL_076a: Unknown result type (might be due to invalid IL or missing references)
		//IL_0096: Unknown result type (might be due to invalid IL or missing references)
		//IL_078b: Unknown result type (might be due to invalid IL or missing references)
		//IL_0777: Unknown result type (might be due to invalid IL or missing references)
		//IL_00a3: Unknown result type (might be due to invalid IL or missing references)
		//IL_043c: Unknown result type (might be due to invalid IL or missing references)
		//IL_0c44: Unknown result type (might be due to invalid IL or missing references)
		//IL_0c55: Unknown result type (might be due to invalid IL or missing references)
		//IL_0be0: Unknown result type (might be due to invalid IL or missing references)
		//IL_092e: Unknown result type (might be due to invalid IL or missing references)
		//IL_0449: Unknown result type (might be due to invalid IL or missing references)
		//IL_0efe: Unknown result type (might be due to invalid IL or missing references)
		//IL_0d04: Unknown result type (might be due to invalid IL or missing references)
		//IL_0d12: Unknown result type (might be due to invalid IL or missing references)
		//IL_0948: Unknown result type (might be due to invalid IL or missing references)
		//IL_093b: Unknown result type (might be due to invalid IL or missing references)
		//IL_0341: Unknown result type (might be due to invalid IL or missing references)
		//IL_0274: Unknown result type (might be due to invalid IL or missing references)
		//IL_00cf: Unknown result type (might be due to invalid IL or missing references)
		//IL_0d5e: Unknown result type (might be due to invalid IL or missing references)
		//IL_0967: Unknown result type (might be due to invalid IL or missing references)
		//IL_0971: Expected O, but got Unknown
		//IL_0641: Unknown result type (might be due to invalid IL or missing references)
		//IL_097b: Unknown result type (might be due to invalid IL or missing references)
		//IL_0985: Expected O, but got Unknown
		//IL_02d7: Unknown result type (might be due to invalid IL or missing references)
		//IL_0aa7: Unknown result type (might be due to invalid IL or missing references)
		//IL_09f5: Unknown result type (might be due to invalid IL or missing references)
		//IL_0b2f: Unknown result type (might be due to invalid IL or missing references)
		//IL_1060: Unknown result type (might be due to invalid IL or missing references)
		//IL_0201: Unknown result type (might be due to invalid IL or missing references)
		//IL_0e52: Unknown result type (might be due to invalid IL or missing references)
		//IL_0591: Unknown result type (might be due to invalid IL or missing references)
		BoxTreeRangeSelection boxTreeRangeSelection = new BoxTreeRangeSelection(nwlcursel);
		if (boxTreeRangeSelection.RangeParent == null)
		{
			if (nwlcursel.Parent is IBoxTreeParallel)
			{
				IBoxTree obj = nwlcursel.Parent;
				IBoxTreeParallel val = (IBoxTreeParallel)(object)((obj is IBoxTreeParallel) ? obj : null);
				IBoxTreeBox val2 = (IBoxTreeBox)(object)APEnvironment.CreateBoxTreeBox();
				if (pos == Pos.Left || pos == Pos.Up)
				{
					val2.AppendInputItem(ibt);
					val2.AppendInputItem((IBoxTree)nwlcursel.WorkObject);
				}
				else
				{
					val2.AppendInputItem((IBoxTree)nwlcursel.WorkObject);
					val2.AppendInputItem(ibt);
				}
				if (nwlcursel.IndexInParent == -1)
				{
					((IBoxTree)val).SetInputTree(0, (IBoxTree)(object)val2);
				}
				else
				{
					val.Set(nwlcursel.IndexInParent, (IBoxTree)(object)val2);
				}
				return true;
			}
			if (ibt is IBoxTreeOperand && (int)_dmView == 0 && ((nwlcursel.CurrentNetwork.GetTree(nwlcursel.IndexNetworkItem) is IBoxTreeOperand && nwlcursel.WorkObject is IBoxTreeOperand) || (nwlcursel.CurrentNetwork.GetTree(nwlcursel.IndexNetworkItem) is IBoxTreeBox && nwlcursel.WorkObject is IBoxTreeBox)))
			{
				IBoxTreeBox val3 = (IBoxTreeBox)(object)APEnvironment.CreateBoxTreeBox();
				string boxType;
				Operator callType;
				if (pos == Pos.Up || pos == Pos.Down)
				{
					boxType = "OR";
					callType = (Operator)129;
				}
				else
				{
					boxType = "AND";
					callType = (Operator)127;
				}
				val3.BoxType = boxType;
				val3.CallType = callType;
				if (pos == Pos.Left || pos == Pos.Up)
				{
					val3.AppendInputItem(ibt);
					val3.AppendInputItem((IBoxTree)nwlcursel.WorkObject);
				}
				else
				{
					val3.AppendInputItem((IBoxTree)nwlcursel.WorkObject);
					val3.AppendInputItem(ibt);
				}
				if (nwlcursel.Parent is IBoxTreeDemux)
				{
					IBoxTree obj2 = nwlcursel.Parent;
					((obj2 is IBoxTreeDemux) ? obj2 : null).SetInputTree(nwlcursel.IndexInParent, (IBoxTree)(object)val3);
				}
				else
				{
					nwlcursel.CurrentNetwork.InsertTree(nwlcursel.IndexNetworkItem, (IBoxTree)(object)val3);
					nwlcursel.CurrentNetwork.RemoveNetworkItem(nwlcursel.IndexNetworkItem + 1);
				}
				PerformAction((IUndoableAction)(object)new ReplaceNetworkAction(this, nwlcursel.IndexCurrentNetwork, nwlcursel.CurrentNetwork));
				Select(PositionHelper.CombinePosition(Common.GetElementPos(ibt, _dmView), 0), -1);
				return true;
			}
			IBoxTree tree = nwlcursel.CurrentNetwork.GetTree(nwlcursel.IndexNetworkItem);
			IBoxTreeAssign val4 = (IBoxTreeAssign)(object)((tree is IBoxTreeAssign) ? tree : null);
			if (val4 != null)
			{
				IBoxTree rValue = val4.RValue;
				if (rValue != null)
				{
					IBoxTree val5 = null;
					UpperLeftBoxExplorer upperLeftBoxExplorer = new UpperLeftBoxExplorer(ibt);
					if (upperLeftBoxExplorer.Result != null)
					{
						int num = Adapter.MainInput(upperLeftBoxExplorer.Result);
						val5 = ibt;
						IBoxTree[] inputItemList = upperLeftBoxExplorer.Result.InputItemList;
						for (int i = 0; i < inputItemList.Length; i++)
						{
							upperLeftBoxExplorer.Result.RemoveInputItem(0);
						}
						for (int j = 0; j < inputItemList.Length; j++)
						{
							if (j == num)
							{
								if ((int)_dmView == 0 && inputItemList[j] is IBoxTreeOperand)
								{
									IBoxTreeBox val6 = (IBoxTreeBox)(object)APEnvironment.CreateBoxTreeBox();
									val6.BoxType = "AND";
									val6.CallType = (Operator)127;
									val6.Instance.OperandExpr = null;
									val6.AppendInputItem(rValue);
									val6.AppendInputItem(inputItemList[j]);
									upperLeftBoxExplorer.Result.AppendInputItem((IBoxTree)(object)val6);
								}
								else
								{
									upperLeftBoxExplorer.Result.AppendInputItem(rValue);
								}
							}
							else if (j != num || !(inputItemList[j] is IBoxTreeOperand) || !string.IsNullOrEmpty(((IBoxTreeOperand)inputItemList[j]).Operand.OperandExpr.Trim()))
							{
								upperLeftBoxExplorer.Result.AppendInputItem(inputItemList[j]);
							}
						}
					}
					else
					{
						IBoxTreeBox2 obj3 = APEnvironment.CreateBoxTreeBox();
						((IBoxTreeBox)obj3).BoxType = "AND";
						((IBoxTreeBox)obj3).CallType = (Operator)127;
						((IBoxTreeBox)obj3).Instance.OperandExpr = null;
						((IBoxTreeBox)obj3).AppendInputItem(rValue);
						((IBoxTreeBox)obj3).AppendInputItem(ibt);
						val5 = (IBoxTree)(object)obj3;
					}
					val4.RValue = val5;
					NormalizeBoxTree(nwlcursel.CurrentNetwork.GetTree(nwlcursel.IndexNetworkItem));
					PerformAction((IUndoableAction)(object)new ReplaceNetworkAction(this, nwlcursel.IndexCurrentNetwork, nwlcursel.CurrentNetwork));
					Select(PositionHelper.CombinePosition(Common.GetElementPos(ibt, _dmView), 0), -1);
					return true;
				}
			}
			if (nwlcursel.WorkObject is IBoxTreeBox && nwlcursel.TypeOfFocusedElement == 35184372088832L && nwlcursel.Parent == null)
			{
				object workObject = nwlcursel.WorkObject;
				IBoxTreeBox val7 = (IBoxTreeBox)((workObject is IBoxTreeBox) ? workObject : null);
				IBoxTree val8 = (IBoxTree)(object)APEnvironment.CreateBoxTreeBox();
				((IBoxTreeBox)val8).BoxType = "AND";
				((IBoxTreeBox)val8).CallType = (Operator)127;
				UpperLeftBoxExplorer expl = new UpperLeftBoxExplorer(ibt);
				if (expl.Result != null)
				{
					LList<IBoxTree> lList = new LList<IBoxTree>();
					for (int k = 0; k < expl.Result.InputItemList.Length; k++)
					{
						lList.Add(expl.Result.InputItemList[k]);
						expl.Result.RemoveInputItem(k);
					}
					expl.Result.AppendInputItem((IBoxTree)(object)val7);
					lList.ForEach(delegate(IBoxTree p)
					{
						expl.Result.AppendInputItem(p);
					});
					val8 = ibt;
				}
				else
				{
					((IBoxTreeBox)val8).AppendInputItem((IBoxTree)(object)val7);
					((IBoxTreeBox)val8).AppendInputItem(ibt);
				}
				nwlcursel.CurrentNetwork.InsertTree(nwlcursel.IndexNetworkItem, val8);
				nwlcursel.CurrentNetwork.RemoveNetworkItem(nwlcursel.IndexNetworkItem + 1);
				PerformAction((IUndoableAction)(object)new ReplaceNetworkAction(this, nwlcursel.IndexCurrentNetwork, nwlcursel.CurrentNetwork));
				Select(PositionHelper.CombinePosition(Common.GetElementPos(ibt, _dmView), 0), -1);
				return true;
			}
			if (nwlcursel.WorkObject is IBoxTreeDemux)
			{
				IBoxTree val9 = null;
				UpperLeftBoxExplorer upperLeftBoxExplorer2 = new UpperLeftBoxExplorer(ibt);
				if (upperLeftBoxExplorer2.Result != null && ibt is IBoxTreeBox)
				{
					IBoxTreeBox result = upperLeftBoxExplorer2.Result;
					IBoxTreeBox obj4 = ((result is IBoxTreeBox8) ? result : null);
					int num2 = ((obj4 != null) ? ((IBoxTreeBox7)obj4).MainInputIndex : null) ?? 0;
					val9 = ibt;
					IBoxTree[] inputItemList2 = upperLeftBoxExplorer2.Result.InputItemList;
					for (int l = 0; l < inputItemList2.Length; l++)
					{
						upperLeftBoxExplorer2.Result.RemoveInputItem(0);
					}
					for (int m = 0; m < inputItemList2.Length + 1; m++)
					{
						if (m == num2)
						{
							_003F val10 = upperLeftBoxExplorer2.Result;
							object workObject2 = nwlcursel.WorkObject;
							((IBoxTreeBox)val10).AppendInputItem((IBoxTree)((workObject2 is IBoxTree) ? workObject2 : null));
						}
						else if (m - 1 != num2 || !(inputItemList2[m - 1] is IBoxTreeOperand) || !string.IsNullOrEmpty(((IBoxTreeOperand)inputItemList2[m - 1]).Operand.OperandExpr.Trim()))
						{
							upperLeftBoxExplorer2.Result.AppendInputItem(inputItemList2[m - 1]);
						}
					}
				}
				else
				{
					IBoxTreeBox2 obj5 = APEnvironment.CreateBoxTreeBox();
					((IBoxTreeBox)obj5).BoxType = "AND";
					((IBoxTreeBox)obj5).CallType = (Operator)127;
					((IBoxTreeBox)obj5).Instance.OperandExpr = null;
					_003F val11 = obj5;
					object workObject3 = nwlcursel.WorkObject;
					((IBoxTreeBox)val11).AppendInputItem((IBoxTree)((workObject3 is IBoxTree) ? workObject3 : null));
					((IBoxTreeBox)obj5).AppendInputItem(ibt);
					val9 = (IBoxTree)(object)obj5;
				}
				nwlcursel.CurrentNetwork.SetTree(nwlcursel.IndexNetworkItem, val9);
				PerformAction((IUndoableAction)(object)new ReplaceNetworkAction(this, nwlcursel.IndexCurrentNetwork, nwlcursel.CurrentNetwork));
				Select(PositionHelper.CombinePosition(Common.GetElementPos(ibt, _dmView), 0), -1);
				return true;
			}
			if (nwlcursel.Parent == null)
			{
				if (ibt is IBoxTreeParallel)
				{
					_003F val12 = ibt;
					INWLItem obj6 = nwlcursel.SelectedItems[0];
					((IBoxTree)val12).SetInputTree(0, (IBoxTree)(object)((obj6 is IBoxTree) ? obj6 : null));
				}
				else
				{
					UpperLeftBoxExplorer upperLeftBoxExplorer3 = new UpperLeftBoxExplorer(ibt);
					if (upperLeftBoxExplorer3.Result != null)
					{
						IBoxTreeBox result2 = upperLeftBoxExplorer3.Result;
						IBoxTreeBox obj7 = ((result2 is IBoxTreeBox8) ? result2 : null);
						int num3 = ((obj7 != null) ? ((IBoxTreeBox7)obj7).MainInputIndex : null) ?? 0;
						IBoxTree val13 = upperLeftBoxExplorer3.Result.InputItemList[num3];
						if (upperLeftBoxExplorer3.Result.InputItemList.Length > num3)
						{
							IBoxTreeOperand val14 = (IBoxTreeOperand)(object)((val13 is IBoxTreeOperand) ? val13 : null);
							if (val14 != null && val14.Operand.Type == "BOOL")
							{
								IBoxTreeBox val15 = (IBoxTreeBox)(object)APEnvironment.CreateBoxTreeBox();
								val15.BoxType = "AND";
								val15.CallType = (Operator)127;
								val15.Instance.OperandExpr = null;
								_003F val16 = val15;
								object workObject4 = nwlcursel.WorkObject;
								((IBoxTreeBox)val16).AppendInputItem((IBoxTree)((workObject4 is IBoxTree) ? workObject4 : null));
								val15.AppendInputItem((IBoxTree)(object)val14);
								((IBoxTree)upperLeftBoxExplorer3.Result).SetInputTree(num3, (IBoxTree)(object)val15);
								nwlcursel.CurrentNetwork.SetTree(nwlcursel.IndexNetworkItem, ibt);
								PerformAction((IUndoableAction)(object)new ReplaceNetworkAction(this, nwlcursel.IndexCurrentNetwork, nwlcursel.CurrentNetwork));
								Select(PositionHelper.CombinePosition(Common.GetElementPos(ibt, _dmView), 0), -1);
								return true;
							}
							((IBoxTree)upperLeftBoxExplorer3.Result).SetInputTree(num3, nwlcursel.CurrentNetwork.GetTree(nwlcursel.IndexNetworkItem));
						}
						if (val13 is IBoxTreeOperand)
						{
							upperLeftBoxExplorer3.Result.AppendInputItem(val13);
						}
					}
				}
				Adapter.ReplaceOrSetTree(nwlcursel, nwlcursel.IndexNetworkItem, ibt);
			}
			return false;
		}
		IBoxTree rangeParent = boxTreeRangeSelection.RangeParent;
		IBoxTreeBox val17 = (IBoxTreeBox)(object)((rangeParent is IBoxTreeBox) ? rangeParent : null);
		if (val17 != null)
		{
			string text = val17.BoxType.ToUpperInvariant().Trim();
			INWLTypeProvider val18 = APEnvironment.CreateTypeProvider();
			bool flag = true;
			if (val18 != null)
			{
				val18.Initialize(ProjectHandle, ObjectGuid);
				flag = val18.IsPureLadder(ibt, _dmView, (TypeHandlingMode)0, false, (string[])null);
			}
			if (text == "AND" || text == "OR")
			{
				string boxType2;
				Operator callType2;
				if (pos == Pos.Up || pos == Pos.Down)
				{
					boxType2 = "OR";
					callType2 = (Operator)129;
				}
				else
				{
					boxType2 = "AND";
					callType2 = (Operator)127;
				}
				if (!flag && boxTreeRangeSelection.StartIndex > 0)
				{
					IBoxTreeBox val19 = (IBoxTreeBox)(object)APEnvironment.CreateBoxTreeBox();
					val19.BoxType = val17.BoxType;
					val19.CallType = val17.CallType;
					val19.Instance.OperandExpr = null;
					val19.AppendInputItem(ibt);
					IBoxTree[] inputItemList3 = val17.InputItemList;
					for (int n = boxTreeRangeSelection.StartIndex; n <= boxTreeRangeSelection.EndIndex; n++)
					{
						val19.AppendInputItem(inputItemList3[n]);
						val17.RemoveInputItem(boxTreeRangeSelection.StartIndex);
					}
					UpperLeftBoxExplorer upperLeftBoxExplorer4 = new UpperLeftBoxExplorer((IBoxTree)(object)val19);
					int num4 = Adapter.MainInput(upperLeftBoxExplorer4.Result);
					IBoxTree[] inputItemList4 = upperLeftBoxExplorer4.Result.InputItemList;
					for (int num5 = 0; num5 < inputItemList4.Length; num5++)
					{
						upperLeftBoxExplorer4.Result.RemoveInputItem(0);
					}
					for (int num6 = 0; num6 < inputItemList4.Length; num6++)
					{
						if (num6 == num4)
						{
							upperLeftBoxExplorer4.Result.AppendInputItem(inputItemList3[Math.Min(0, boxTreeRangeSelection.StartIndex)]);
							IBoxTree obj8 = inputItemList4[num6];
							IBoxTreeOperand val20 = (IBoxTreeOperand)(object)((obj8 is IBoxTreeOperand) ? obj8 : null);
							if (val20 == null || (!string.IsNullOrEmpty(val20.Operand.OperandExpr) && !(val20.Operand.OperandExpr == "???")))
							{
								upperLeftBoxExplorer4.Result.AppendInputItem(inputItemList4[num6]);
							}
						}
						else if (num6 != num4 || !(inputItemList4[num6] is IBoxTreeOperand) || !string.IsNullOrEmpty(((IBoxTreeOperand)inputItemList4[num6]).Operand.OperandExpr.Trim()))
						{
							upperLeftBoxExplorer4.Result.AppendInputItem(inputItemList4[num6]);
						}
					}
					nwlcursel.CurrentNetwork.SetTree(nwlcursel.IndexNetworkItem, (IBoxTree)(object)val19);
				}
				else if (flag)
				{
					IBoxTreeBox val21 = (IBoxTreeBox)(object)APEnvironment.CreateBoxTreeBox();
					val21.BoxType = val17.BoxType;
					val21.CallType = val17.CallType;
					val21.Instance.OperandExpr = null;
					IBoxTree[] inputItemList5 = val17.InputItemList;
					for (int num7 = boxTreeRangeSelection.StartIndex; num7 <= boxTreeRangeSelection.EndIndex; num7++)
					{
						val21.AppendInputItem(inputItemList5[num7]);
						val17.RemoveInputItem(boxTreeRangeSelection.StartIndex);
					}
					IBoxTreeBox val22 = (IBoxTreeBox)(object)APEnvironment.CreateBoxTreeBox();
					val22.BoxType = boxType2;
					val22.CallType = callType2;
					val22.Instance.OperandExpr = null;
					if (pos == Pos.Left || pos == Pos.Up)
					{
						val22.AppendInputItem(ibt);
						val22.AppendInputItem((IBoxTree)(object)val21);
					}
					else
					{
						val22.AppendInputItem((IBoxTree)(object)val21);
						val22.AppendInputItem(ibt);
					}
					val17.InsertInputItem(boxTreeRangeSelection.StartIndex, (IBoxTree)(object)val22);
				}
				else
				{
					IBoxTreeBox val23 = (IBoxTreeBox)(object)APEnvironment.CreateBoxTreeBox();
					val23.BoxType = val17.BoxType;
					val23.CallType = val17.CallType;
					val23.Instance.OperandExpr = null;
					IBoxTree[] inputItemList6 = val17.InputItemList;
					for (int num8 = boxTreeRangeSelection.StartIndex; num8 <= boxTreeRangeSelection.EndIndex; num8++)
					{
						val23.AppendInputItem(inputItemList6[num8]);
						val17.RemoveInputItem(boxTreeRangeSelection.StartIndex);
					}
					UpperLeftBoxExplorer upperLeftBoxExplorer5 = new UpperLeftBoxExplorer(ibt);
					if (upperLeftBoxExplorer5.Result != null)
					{
						int num9 = Adapter.MainInput(upperLeftBoxExplorer5.Result);
						upperLeftBoxExplorer5.Result.InsertInputItem(num9, (IBoxTree)(object)val23);
					}
					val17.InsertInputItem(boxTreeRangeSelection.StartIndex, ibt);
				}
				NormalizeBoxTree(nwlcursel.CurrentNetwork.GetTree(nwlcursel.IndexNetworkItem));
				PerformAction((IUndoableAction)(object)new ReplaceNetworkAction(this, nwlcursel.IndexCurrentNetwork, nwlcursel.CurrentNetwork));
				Select(PositionHelper.CombinePosition(NWLElementPosition.Combine(((INWLItem)ibt).Id, 105553116266496L), 0), 0);
				return true;
			}
			string boxType3;
			Operator callType3;
			if (pos == Pos.Up || pos == Pos.Down)
			{
				boxType3 = "OR";
				callType3 = (Operator)129;
			}
			else
			{
				boxType3 = "AND";
				callType3 = (Operator)127;
			}
			if (!flag || ibt is IBoxTreeParallel)
			{
				if (val17.InputItemList.Length > boxTreeRangeSelection.StartIndex)
				{
					IBoxTree val24 = val17.InputItemList[boxTreeRangeSelection.StartIndex];
					IBoxTreeOperand val25 = (IBoxTreeOperand)(object)((val24 is IBoxTreeOperand) ? val24 : null);
					if (val25 != null && string.Compare(val25.Operand.Type, "BOOL", StringComparison.OrdinalIgnoreCase) != 0)
					{
						return false;
					}
					if (ibt is IBoxTreeParallel)
					{
						ibt.SetInputTree(0, val24);
					}
					else
					{
						UpperLeftBoxExplorer upperLeftBoxExplorer6 = new UpperLeftBoxExplorer(ibt);
						if (upperLeftBoxExplorer6.Result != null)
						{
							int num10 = Adapter.MainInput(upperLeftBoxExplorer6.Result);
							IBoxTree[] inputItemList7 = upperLeftBoxExplorer6.Result.InputItemList;
							for (int num11 = 0; num11 < inputItemList7.Length; num11++)
							{
								upperLeftBoxExplorer6.Result.RemoveInputItem(0);
							}
							for (int num12 = 0; num12 < inputItemList7.Length; num12++)
							{
								if (num12 == num10)
								{
									upperLeftBoxExplorer6.Result.AppendInputItem(val24);
									IBoxTree obj9 = inputItemList7[num12];
									IBoxTreeOperand val26 = (IBoxTreeOperand)(object)((obj9 is IBoxTreeOperand) ? obj9 : null);
									if (val26 == null || (!string.IsNullOrEmpty(val26.Operand.OperandExpr) && !(val26.Operand.OperandExpr == "???")))
									{
										upperLeftBoxExplorer6.Result.AppendInputItem(inputItemList7[num12]);
									}
								}
								else if (num12 != num10 || !(inputItemList7[num12] is IBoxTreeOperand) || !string.IsNullOrEmpty(((IBoxTreeOperand)inputItemList7[num12]).Operand.OperandExpr.Trim()))
								{
									upperLeftBoxExplorer6.Result.AppendInputItem(inputItemList7[num12]);
								}
							}
						}
					}
					Common.ReplaceBoxInput(val17, boxTreeRangeSelection.StartIndex, ibt);
					NormalizeBoxTree(nwlcursel.CurrentNetwork.GetTree(nwlcursel.IndexNetworkItem));
					PerformAction((IUndoableAction)(object)new ReplaceNetworkAction(this, nwlcursel.IndexCurrentNetwork, nwlcursel.CurrentNetwork));
					Select(PositionHelper.CombinePosition(NWLElementPosition.Combine(((INWLItem)ibt).Id, 105553116266496L), 0), 0);
					return true;
				}
			}
			else
			{
				IBoxTreeBox val27 = (IBoxTreeBox)(object)APEnvironment.CreateBoxTreeBox();
				val27.BoxType = boxType3;
				val27.CallType = callType3;
				val27.Instance.OperandExpr = null;
				if (val17.InputItemList.Length > boxTreeRangeSelection.StartIndex)
				{
					IBoxTree val28 = val17.InputItemList[boxTreeRangeSelection.StartIndex];
					IBoxTreeOperand val29 = (IBoxTreeOperand)(object)((val28 is IBoxTreeOperand) ? val28 : null);
					if (val29 != null && string.Compare(val29.Operand.Type, "BOOL", StringComparison.OrdinalIgnoreCase) != 0)
					{
						return false;
					}
					if (pos == Pos.Left || pos == Pos.Up)
					{
						val27.AppendInputItem(ibt);
						val27.AppendInputItem(val28);
					}
					else
					{
						val27.AppendInputItem(val28);
						val27.AppendInputItem(ibt);
					}
					Common.ReplaceBoxInput(val17, boxTreeRangeSelection.StartIndex, (IBoxTree)(object)val27);
					NormalizeBoxTree(nwlcursel.CurrentNetwork.GetTree(nwlcursel.IndexNetworkItem));
					PerformAction((IUndoableAction)(object)new ReplaceNetworkAction(this, nwlcursel.IndexCurrentNetwork, nwlcursel.CurrentNetwork));
					Select(PositionHelper.CombinePosition(NWLElementPosition.Combine(((INWLItem)ibt).Id, 105553116266496L), 0), 0);
					return true;
				}
			}
		}
		else
		{
			IBoxTree rangeParent2 = boxTreeRangeSelection.RangeParent;
			IBoxTreeAssign val30 = (IBoxTreeAssign)(object)((rangeParent2 is IBoxTreeAssign) ? rangeParent2 : null);
			if (val30 != null)
			{
				IBoxTree rValue2 = val30.RValue;
				IBoxTreeOperand val31 = (IBoxTreeOperand)(object)((rValue2 is IBoxTreeOperand) ? rValue2 : null);
				if (val31 != null)
				{
					string boxType4;
					Operator callType4;
					if (pos == Pos.Up || pos == Pos.Down)
					{
						boxType4 = "OR";
						callType4 = (Operator)129;
					}
					else
					{
						boxType4 = "AND";
						callType4 = (Operator)127;
					}
					IBoxTreeBox val32 = (IBoxTreeBox)(object)APEnvironment.CreateBoxTreeBox();
					val32.BoxType = boxType4;
					val32.CallType = callType4;
					val32.Instance.OperandExpr = null;
					if (pos == Pos.Left || pos == Pos.Up)
					{
						val32.AppendInputItem(ibt);
						val32.AppendInputItem((IBoxTree)(object)val31);
					}
					else
					{
						val32.AppendInputItem((IBoxTree)(object)val31);
						val32.AppendInputItem(ibt);
					}
					val30.RValue = (IBoxTree)(object)val32;
					NormalizeBoxTree(nwlcursel.CurrentNetwork.GetTree(nwlcursel.IndexNetworkItem));
					PerformAction((IUndoableAction)(object)new ReplaceNetworkAction(this, nwlcursel.IndexCurrentNetwork, nwlcursel.CurrentNetwork));
					Select(PositionHelper.CombinePosition(NWLElementPosition.Combine(((INWLItem)ibt).Id, 105553116266496L), 0), 0);
					return true;
				}
			}
		}
		return false;
	}

	internal bool LadderPaste(string[] arguments, Pos Position)
	{
		object objectFromClipboard = GetObjectFromClipboard(_adapter.ClipboardTree);
		IBoxTree val = (IBoxTree)((objectFromClipboard is IBoxTree) ? objectFromClipboard : null);
		if (val != null)
		{
			val.ClearID();
			INWLImplementationObject implementationObject = GetImplementationObject(bToModify: false);
			NWLCurrentSelection nwlcursel = new NWLCurrentSelection(arguments, 0, implementationObject, bCloneNetwork: true);
			return PasteIfPossible(nwlcursel, val, Position);
		}
		return false;
	}

	private int[] GetILStatementSelection(INetworkWithIL inwil)
	{
		LList<int> lList = new LList<int>();
		GfxCellCollection cells = _gfxEdControl.Cells;
		GfxCellCollection gfxCellCollection = null;
		long num = NWLElementPosition.Combine(((INWLItem)inwil).Id, 0L);
		for (int i = 0; i < cells.Count; i++)
		{
			if (cells[i] is NWLNetworkCell nWLNetworkCell && nWLNetworkCell.Tag is long && (long)nWLNetworkCell.Tag == num)
			{
				gfxCellCollection = nWLNetworkCell.Cells;
				break;
			}
		}
		for (int j = 0; j < inwil.ILLineCount; j++)
		{
			IILStatement iLLine = inwil.GetILLine(j);
			for (int k = 0; k < gfxCellCollection.Count; k++)
			{
				if (gfxCellCollection[k].Selected)
				{
					long itemId = NWLElementPosition.GetItemId((long)gfxCellCollection[k].Tag);
					if (((INWLItem)iLLine).Id == itemId || (iLLine.Operand != null && ((INWLItem)iLLine.Operand).Id == itemId))
					{
						lList.Add(j);
						break;
					}
				}
			}
		}
		return lList.ToArray();
	}

	private IBoxTree GetTopLevelTreeAfterDelete(INetwork inw, int iStartIndex)
	{
		int i;
		for (i = iStartIndex; i < inw.NetworkItemCount && inw.GetTree(i) == null; i++)
		{
		}
		if (i >= inw.NetworkItemCount)
		{
			i = inw.NetworkItemCount - 1;
			while (i >= 0 && inw.GetTree(i) == null)
			{
				i--;
			}
		}
		if (i >= 0)
		{
			return inw.GetTree(i);
		}
		return null;
	}

	private long RemoveBoxInput(IBoxTreeBox ibtb, int nInputToRemove)
	{
		//IL_0043: Unknown result type (might be due to invalid IL or missing references)
		Debug.Assert(ibtb != null);
		long num = -1L;
		ibtb.RemoveInputItem(nInputToRemove);
		IBoxTree[] inputItemList = ibtb.InputItemList;
		if (nInputToRemove < inputItemList.Length || inputItemList.Length != 0)
		{
			IBoxTree val = ((nInputToRemove >= inputItemList.Length) ? inputItemList[inputItemList.Length - 1] : inputItemList[nInputToRemove]);
			long positionType = 17592186044416L;
			if ((int)_dmView == 0)
			{
				IBoxTreeOperand val2 = (IBoxTreeOperand)(object)((val is IBoxTreeOperand) ? val : null);
				if (val2 != null && (val2.Operand.Type == "BOOL" || val2.Operand.Type == "SAFEBOOL"))
				{
					positionType = 105553116266496L;
				}
			}
			num = NWLElementPosition.Combine(((INWLItem)val).Id, positionType);
		}
		else
		{
			num = NWLElementPosition.Combine(((INWLItem)ibtb).Id, 105553116266496L);
		}
		if (ibtb.InputParams.Names.Length > nInputToRemove)
		{
			ibtb.InputParams.RemoveParam(nInputToRemove);
		}
		return num;
	}

	internal void InsertNetwork(string[] arguments)
	{
		//IL_004f: Unknown result type (might be due to invalid IL or missing references)
		//IL_0055: Invalid comparison between Unknown and I4
		//IL_026b: Unknown result type (might be due to invalid IL or missing references)
		//IL_0271: Invalid comparison between Unknown and I4
		INWLImplementationObject implementationObject = GetImplementationObject(bToModify: false);
		if (implementationObject == null)
		{
			return;
		}
		NWLCurrentSelection nWLCurrentSelection = new NWLCurrentSelection(arguments, 1, implementationObject, bCloneNetwork: false);
		INetwork val = APEnvironment.CreateNetwork();
		INetworkWithIL val2 = (INetworkWithIL)(object)((val is INetworkWithIL) ? val : null);
		Pos pos = Common.ToPosition(arguments[0]);
		INWLItem val3 = null;
		long positionType = 0L;
		if (val2 != null)
		{
			bool iLValid = (val2.FBDValid = true);
			val2.ILValid = iLValid;
			if ((int)_dmView == 2)
			{
				val2.ILActive = true;
				IILStatement val4 = null;
				IILStatement val5 = null;
				switch (Options.Singleton.DefaultILNetworkContent)
				{
				case 1:
					val4 = APEnvironment.CreateILStatement();
					val4.Operator = "LD";
					((INWLItem)val4).Id = -1L;
					val4.Operand = APEnvironment.CreateOperand();
					val4.PostFix = "";
					val4.PreFix = "";
					val5 = APEnvironment.CreateILStatement();
					val5.Operator = "ST";
					((INWLItem)val5).Id = -1L;
					val5.Operand = APEnvironment.CreateOperand();
					val5.PostFix = "";
					val5.PreFix = "";
					val2.ActivateIL(ObjectGuid);
					val2.AppendILLine(val4);
					val2.AppendILLine(val5);
					if (Options.Singleton.AfterInsertionSelectIL == 0)
					{
						val3 = (INWLItem)(object)val;
						positionType = 0L;
					}
					else
					{
						val3 = (INWLItem)(object)val4.Operand;
						positionType = 0L;
					}
					break;
				case 2:
					val4 = APEnvironment.CreateILStatement();
					val4.Operator = "CAL";
					((INWLItem)val4).Id = -1L;
					val4.Operand = APEnvironment.CreateOperand();
					val4.Operand.OperandExpr = "";
					val4.PostFix = "";
					val4.PreFix = "";
					val2.ActivateIL(ObjectGuid);
					val2.AppendILLine(val4);
					if (Options.Singleton.AfterInsertionSelectIL == 0)
					{
						val3 = (INWLItem)(object)val;
						positionType = 0L;
					}
					else
					{
						val3 = (INWLItem)(object)val4.Operand;
						positionType = 0L;
					}
					break;
				default:
					val4 = APEnvironment.CreateILStatement();
					val4.Operator = "";
					((INWLItem)val4).Id = -1L;
					val4.Operand = APEnvironment.CreateOperand();
					val4.Operand.OperandExpr = "";
					val4.PostFix = "";
					val4.PreFix = "";
					val2.ActivateIL(ObjectGuid);
					val2.AppendILLine(val4);
					if (Options.Singleton.AfterInsertionSelectIL == 0)
					{
						val3 = (INWLItem)(object)val;
						positionType = 0L;
					}
					else
					{
						val3 = (INWLItem)(object)val4;
						positionType = 0L;
					}
					break;
				}
			}
			else if ((int)_dmView == 1)
			{
				switch (Options.Singleton.DefaultFBDNetworkContent)
				{
				case 1:
				{
					IBoxTreeOperand val9 = APEnvironment.CreateBoxTreeOperand();
					IBoxTreeAssign val10 = APEnvironment.CreateBoxTreeAssign();
					IOperand val11 = APEnvironment.CreateOperand();
					val10.Outputs.AppendOutputItem(val11);
					((IBoxTree)val10).SetInputTree(0, (IBoxTree)(object)val9);
					val.AppendTree((IBoxTree)(object)val10);
					if (Options.Singleton.AfterInsertionSelectFBD == 0)
					{
						val3 = (INWLItem)(object)val;
						positionType = 0L;
					}
					else
					{
						val3 = (INWLItem)(object)val9.Operand;
						positionType = 0L;
					}
					break;
				}
				case 2:
				{
					IBoxTreeBox val6 = (IBoxTreeBox)(object)APEnvironment.CreateBoxTreeBox();
					val6.BoxType = "???";
					val6.Instance.OperandExpr = "???";
					IBoxTreeOperand val7 = APEnvironment.CreateBoxTreeOperand();
					IBoxTreeOperand val8 = APEnvironment.CreateBoxTreeOperand();
					val6.AppendInputItem((IBoxTree)(object)val7);
					val6.AppendInputItem((IBoxTree)(object)val8);
					val.AppendTree((IBoxTree)(object)val6);
					if (Options.Singleton.AfterInsertionSelectFBD == 0)
					{
						val3 = (INWLItem)(object)val;
						positionType = 0L;
					}
					else
					{
						val3 = (INWLItem)(object)val6;
						positionType = 105553116266496L;
					}
					break;
				}
				default:
					val3 = (INWLItem)(object)val;
					positionType = 0L;
					break;
				}
			}
			else
			{
				switch (Options.Singleton.DefaultLDNetworkContent)
				{
				case 1:
				{
					IBoxTreeOperand val15 = APEnvironment.CreateBoxTreeOperand();
					val15.Operand.Type = "BOOL";
					if (val15.Operand is IOperand2)
					{
						IOperand operand = val15.Operand;
						((IOperand2)((operand is IOperand2) ? operand : null)).Boolean = true;
					}
					IBoxTreeAssign val16 = APEnvironment.CreateBoxTreeAssign();
					IOperand val17 = APEnvironment.CreateOperand();
					val17.Type = "BOOL";
					if (val17 is IOperand2)
					{
						((IOperand2)((val17 is IOperand2) ? val17 : null)).Boolean = true;
					}
					val16.Outputs.AppendOutputItem(val17);
					((IBoxTree)val16).SetInputTree(0, (IBoxTree)(object)val15);
					val.AppendTree((IBoxTree)(object)val16);
					if (Options.Singleton.AfterInsertionSelectLD == 0)
					{
						val3 = (INWLItem)(object)val;
						positionType = 0L;
					}
					else
					{
						val3 = (INWLItem)(object)val15.Operand;
						positionType = 0L;
					}
					break;
				}
				case 2:
				{
					IBoxTreeBox val12 = (IBoxTreeBox)(object)APEnvironment.CreateBoxTreeBox();
					val12.BoxType = "???";
					val12.Instance.OperandExpr = "???";
					IBoxTreeOperand val13 = APEnvironment.CreateBoxTreeOperand();
					IBoxTreeOperand val14 = APEnvironment.CreateBoxTreeOperand();
					val12.AppendInputItem((IBoxTree)(object)val13);
					val12.AppendInputItem((IBoxTree)(object)val14);
					val.AppendTree((IBoxTree)(object)val12);
					if (Options.Singleton.AfterInsertionSelectLD == 0)
					{
						val3 = (INWLItem)(object)val;
						positionType = 0L;
					}
					else
					{
						val3 = (INWLItem)(object)val12;
						positionType = 105553116266496L;
					}
					break;
				}
				default:
					val3 = (INWLItem)(object)val;
					positionType = 0L;
					break;
				}
			}
		}
		if (pos == Pos.Down)
		{
			PerformAction((IUndoableAction)(object)new InsertNetworkAction(this, nWLCurrentSelection.IndexCurrentNetwork + 1, val));
		}
		else
		{
			PerformAction((IUndoableAction)(object)new InsertNetworkAction(this, nWLCurrentSelection.IndexCurrentNetwork, val));
		}
		if (val3 != null)
		{
			Select(PositionHelper.CombinePosition(NWLElementPosition.Combine(val3.Id, positionType), 0), 0);
		}
	}

	internal long InsertBox(NWLCurrentSelection nwlcursel, IBoxTreeBox ibtbToInsert, Pos position, int iDefaultInput, bool bInsertEnEnoCommand, bool bDragDropOperation, bool bUnknownBox, bool bUpdateParamsCommand = false)
	{
		//IL_0001: Unknown result type (might be due to invalid IL or missing references)
		//IL_0007: Invalid comparison between Unknown and I4
		//IL_0065: Unknown result type (might be due to invalid IL or missing references)
		//IL_189b: Unknown result type (might be due to invalid IL or missing references)
		//IL_18a0: Unknown result type (might be due to invalid IL or missing references)
		//IL_18a2: Unknown result type (might be due to invalid IL or missing references)
		//IL_18a6: Invalid comparison between Unknown and I4
		//IL_0077: Unknown result type (might be due to invalid IL or missing references)
		//IL_18a8: Unknown result type (might be due to invalid IL or missing references)
		//IL_18ac: Invalid comparison between Unknown and I4
		//IL_18ae: Unknown result type (might be due to invalid IL or missing references)
		//IL_18b2: Invalid comparison between Unknown and I4
		//IL_030c: Unknown result type (might be due to invalid IL or missing references)
		//IL_04c2: Unknown result type (might be due to invalid IL or missing references)
		//IL_04c9: Invalid comparison between Unknown and I4
		//IL_04cc: Unknown result type (might be due to invalid IL or missing references)
		//IL_04d3: Invalid comparison between Unknown and I4
		//IL_04d6: Unknown result type (might be due to invalid IL or missing references)
		//IL_04dd: Invalid comparison between Unknown and I4
		//IL_04e0: Unknown result type (might be due to invalid IL or missing references)
		//IL_04e7: Invalid comparison between Unknown and I4
		//IL_04ea: Unknown result type (might be due to invalid IL or missing references)
		//IL_04f1: Invalid comparison between Unknown and I4
		//IL_1512: Unknown result type (might be due to invalid IL or missing references)
		//IL_151e: Expected O, but got Unknown
		//IL_133b: Unknown result type (might be due to invalid IL or missing references)
		//IL_1342: Invalid comparison between Unknown and I4
		//IL_0f32: Unknown result type (might be due to invalid IL or missing references)
		//IL_0f39: Invalid comparison between Unknown and I4
		//IL_0e8b: Unknown result type (might be due to invalid IL or missing references)
		//IL_0e92: Invalid comparison between Unknown and I4
		//IL_0f49: Unknown result type (might be due to invalid IL or missing references)
		//IL_139b: Unknown result type (might be due to invalid IL or missing references)
		//IL_13a2: Invalid comparison between Unknown and I4
		if ((int)_dmView != 2)
		{
			bool flag = false;
			bool flag2 = false;
			bool flag3 = false;
			object workObject = nwlcursel.WorkObject;
			IBoxTreeBox val = (IBoxTreeBox)((workObject is IBoxTreeBox) ? workObject : null);
			bool flag4 = false;
			if (ibtbToInsert.InputParams.Names.Length == 0 && ibtbToInsert.InputItemList.Length == 0)
			{
				flag = true;
			}
			if (ibtbToInsert.OutputParams.Names.Length == 0)
			{
				flag2 = true;
			}
			if (ibtbToInsert.Instance != null && ibtbToInsert.Instance is IOperand4 && !((IOperand4)ibtbToInsert.Instance).IsInstance)
			{
				((IOperand4)ibtbToInsert.Instance).IsInstance = true;
			}
			if (iDefaultInput == -1)
			{
				iDefaultInput = 0;
			}
			if (flag && flag2)
			{
				if (ibtbToInsert.Instance != null && ibtbToInsert.Instance.OperandExpr == "???" && val != null && val.Instance != null && val.Instance.OperandExpr != null && val.Instance.OperandExpr.Trim().Length > 0)
				{
					ibtbToInsert.Instance.OperandExpr = val.Instance.OperandExpr;
				}
				while (nwlcursel.CurrentNetwork.NetworkItemCount > 0)
				{
					nwlcursel.CurrentNetwork.RemoveNetworkItem(0);
				}
				AutoPrepareInstance(ibtbToInsert);
				nwlcursel.CurrentNetwork.InsertTree((nwlcursel.IndexNetworkItem >= 0) ? nwlcursel.IndexNetworkItem : 0, (IBoxTree)(object)ibtbToInsert);
				PerformAction((IUndoableAction)(object)new ReplaceNetworkAction(this, nwlcursel.IndexCurrentNetwork, nwlcursel.CurrentNetwork));
				return ((INWLItem)ibtbToInsert).Id;
			}
			if (val != null)
			{
				flag4 = ((nwlcursel.TypeOfFocusedElement != 35184372088832L && nwlcursel.TypeOfFocusedElement != 17592186044416L && nwlcursel.TypeOfFocusedElement != 87960930222080L) ? true : false);
			}
			if (val != null && nwlcursel.TypeOfFocusedElement != 105553116266496L && nwlcursel.TypeOfFocusedElement != 0L)
			{
				val = null;
			}
			IBoxTree val2 = null;
			if (nwlcursel.WorkObject != null || nwlcursel.CurrentNetwork.NetworkItemCount != 0)
			{
				val2 = nwlcursel.CurrentNetwork.GetTree(nwlcursel.IndexNetworkItem);
			}
			if (nwlcursel.WorkObject == null || nwlcursel.TypeOfFocusedElement == 193514046488576L)
			{
				if (nwlcursel.CurrentNetwork.NetworkItemCount == 0)
				{
					nwlcursel.CurrentNetwork.AppendTree((IBoxTree)(object)ibtbToInsert);
				}
				else if (nwlcursel.TypeOfFocusedElement == 193514046488576L)
				{
					if (ibtbToInsert.InputItemList.Length != 0)
					{
						Common.ReplaceBoxInput(ibtbToInsert, 0, val2);
					}
					nwlcursel.CurrentNetwork.SetTree(nwlcursel.IndexNetworkItem, (IBoxTree)(object)ibtbToInsert);
				}
				else
				{
					int num = SmartAppend(ibtbToInsert, (IBoxTreeBox)(object)((val2 is IBoxTreeBox) ? val2 : null));
					INWLImplementationObject implementationObject;
					if (num > 1 && (implementationObject = GetImplementationObject(bToModify: true)) != null)
					{
						IBoxTreeBox val3 = (IBoxTreeBox)(object)((val2 is IBoxTreeBox) ? val2 : null);
						int num2 = 0;
						for (int i = 0; i < num; i++)
						{
							if (i == 0)
							{
								num2 = implementationObject.GetNextBranchCounter();
							}
							else
							{
								num2++;
								implementationObject.GetNextBranchCounter();
							}
							string operandExpr = num2.ToString("_B0000");
							IOperand val4 = APEnvironment.CreateOperand();
							val4.OperandExpr = operandExpr;
							val3.Outputs.RemoveOutputItem(i);
							val3.Outputs.InsertOutputItem(i, val4);
							val4 = APEnvironment.CreateOperand();
							val4.OperandExpr = operandExpr;
							nwlcursel.CurrentNetwork.AppendSplitPoint(val4);
							((IBoxTreeOperand)ibtbToInsert.InputItemList[i]).Operand.OperandExpr = operandExpr;
						}
						nwlcursel.CurrentNetwork.AppendTree((IBoxTree)(object)ibtbToInsert);
					}
					else
					{
						if (ibtbToInsert.InputItemList.Length != 0)
						{
							Common.ReplaceBoxInput(ibtbToInsert, iDefaultInput, val2);
						}
						nwlcursel.CurrentNetwork.SetTree(nwlcursel.IndexNetworkItem, (IBoxTree)(object)ibtbToInsert);
					}
				}
			}
			else
			{
				if (val != null)
				{
					if (ibtbToInsert.Instance != null && ibtbToInsert.Instance.OperandExpr == "???" && val.Instance != null && val.Instance.OperandExpr != null && val.Instance.OperandExpr.Trim().Length > 0)
					{
						ibtbToInsert.Instance.OperandExpr = val.Instance.OperandExpr;
					}
					CopyFlags(((IBoxTree)ibtbToInsert).Flags, ((IBoxTree)val).Flags);
					IBoxTreeBox6 val5 = (IBoxTreeBox6)(object)((val is IBoxTreeBox6) ? val : null);
					IBoxTreeBox6 val6 = (IBoxTreeBox6)(object)((ibtbToInsert is IBoxTreeBox6) ? ibtbToInsert : null);
					int num3 = ibtbToInsert.InputItemList.Length;
					int num4 = val.InputItemList.Length;
					string[] names = ibtbToInsert.InputParams.Names;
					string[] names2 = val.InputParams.Names;
					string[] names3 = ibtbToInsert.OutputParams.Names;
					string[] names4 = val.OutputParams.Names;
					if (names3.Length == 0)
					{
						while (ibtbToInsert.Outputs.List.Length != 0)
						{
							ibtbToInsert.Outputs.RemoveOutputItem(0);
						}
					}
					bool flag5 = (_adapter.ContainsExtensibleInputs(ibtbToInsert) ? true : false);
					bool flag6 = !Common.IsEqualArray(names, names2) || !Common.IsEqualArray(names3, names4);
					if (val.BoxType.ToUpperInvariant().Trim() == ibtbToInsert.BoxType.ToUpperInvariant().Trim() && !bUnknownBox && flag6 && ((int)val.CallType == 87 || (int)val.CallType == 88 || (int)val.CallType == 93 || (int)val.CallType == 118 || (int)val.CallType == 60) && !flag5)
					{
						for (int j = 0; j < Math.Max(names2.Length, names.Length); j++)
						{
							if (j >= names.Length)
							{
								continue;
							}
							string text = names[j];
							for (int k = 0; k < num4; k++)
							{
								if (k < names2.Length && text == names2[k])
								{
									ibtbToInsert.InsertInputItem(j, val.InputItemList[k]);
									if (val6 != null && val5 != null)
									{
										val6.SetInputFlag(j, val5.InputFlags[k]);
									}
									ibtbToInsert.RemoveInputItem(j + 1);
									break;
								}
							}
						}
						for (int l = 0; l < names3.Length; l++)
						{
							string text2 = names3[l];
							for (int m = 0; m < names4.Length; m++)
							{
								if (val.Outputs.List.Length == 0 || !(text2 == names4[m]))
								{
									continue;
								}
								if (val.Outputs.List[m] == null)
								{
									for (int n = 0; n < ibtbToInsert.Outputs.List.Length; n++)
									{
										if (ibtbToInsert.Outputs.List[n] == null && n != l)
										{
											IOperand val7 = APEnvironment.CreateOperand();
											ibtbToInsert.Outputs.InsertOutputItem(n, val7);
											ibtbToInsert.Outputs.RemoveOutputItem(n + 1);
										}
									}
								}
								ibtbToInsert.Outputs.InsertOutputItem(l, val.Outputs.List[m]);
								ibtbToInsert.Outputs.RemoveOutputItem(l + 1);
								break;
							}
						}
						if (Common.GetEnoByPropertyOrParam(ibtbToInsert))
						{
							int? boxMainOutputIndex = Common.GetBoxMainOutputIndex(ibtbToInsert);
							if (boxMainOutputIndex.HasValue && boxMainOutputIndex != 0)
							{
								ibtbToInsert.Outputs.RemoveOutputItem(boxMainOutputIndex.Value);
								ibtbToInsert.Outputs.InsertOutputItem(0, (IOperand)null);
							}
						}
						int? boxMainOutputIndex2 = Common.GetBoxMainOutputIndex(val);
						if (boxMainOutputIndex2.HasValue && boxMainOutputIndex2.Value < names4.Length)
						{
							string text3 = names4[boxMainOutputIndex2.Value];
							bool flag7 = false;
							string[] array = names3;
							for (int num5 = 0; num5 < array.Length; num5++)
							{
								if (array[num5] == text3)
								{
									flag7 = true;
									break;
								}
							}
							flag3 = !flag7;
						}
					}
					else
					{
						for (int num6 = 0; num6 < val.InputItemList.Length; num6++)
						{
							if (num6 < num3)
							{
								Common.ReplaceBoxInput(ibtbToInsert, num6, val.InputItemList[num6]);
								if (val6 != null && val5 != null)
								{
									val6.SetInputFlag(num6, val5.InputFlags[num6]);
								}
							}
							else if (ibtbToInsert is IBoxTreeBox2 && !_bDoNotConsiderAdditionalInputs && num6 < ((IBoxTreeBox2)((ibtbToInsert is IBoxTreeBox2) ? ibtbToInsert : null)).MaxInputPinCount)
							{
								ibtbToInsert.AppendInputItem(val.InputItemList[num6]);
								if (val6 != null && val5 != null)
								{
									val6.SetInputFlag(num6, val5.InputFlags[num6]);
								}
							}
						}
						IOperand[] list = val.Outputs.List;
						int num7 = ibtbToInsert.Outputs.List.Length;
						for (int num8 = 0; num8 < list.Length; num8++)
						{
							if (num8 < num7)
							{
								ibtbToInsert.Outputs.RemoveOutputItem(num8);
							}
							IOperand val8 = list[num8];
							if (val8 == null && ibtbToInsert.Outputs.List.Any((IOperand p) => p == null))
							{
								val8 = APEnvironment.CreateOperand();
							}
							if (num8 < num7)
							{
								ibtbToInsert.Outputs.InsertOutputItem(num8, val8);
							}
							else
							{
								ibtbToInsert.Outputs.AppendOutputItem(val8);
							}
						}
						int num9 = ibtbToInsert.OutputParams.Names.Length;
						for (int num10 = ibtbToInsert.Outputs.List.Length - 1; num10 >= num9; num10--)
						{
							ibtbToInsert.Outputs.RemoveOutputItem(num10);
						}
						int num11 = ibtbToInsert.InputParams.Names.Length;
						for (int num12 = ibtbToInsert.InputItemList.Length; num12 < num11; num12++)
						{
							ibtbToInsert.AppendInputItem((IBoxTree)(object)APEnvironment.CreateBoxTreeOperand());
						}
					}
				}
				if (ibtbToInsert.InputParams.Names.Length == 0 && ibtbToInsert.InputItemList.Length == 0)
				{
					flag = true;
				}
				if (ibtbToInsert.OutputParams.Names.Length == 0)
				{
					flag2 = true;
				}
				LList<int> lList = new LList<int>();
				ProcessNetworkCut(nwlcursel, ibtbToInsert, lList, flag3);
				if (nwlcursel.InParallelBranch && ((nwlcursel.Parent is IBoxTreeBox && nwlcursel.IndexInParent == 0 && nwlcursel.WorkObject is IBoxTreeTerminator) || (nwlcursel.WorkObject is IBoxTreeOperand && position == Pos.Left)))
				{
					((IBoxTree)ibtbToInsert).SetInputTree(0, (IBoxTree)(object)APEnvironment.CreateBoxTreeTerminator());
				}
				if (nwlcursel.WorkObject is IBoxTreeAssign)
				{
					object workObject2 = nwlcursel.WorkObject;
					IBoxTreeAssign val9 = (IBoxTreeAssign)((workObject2 is IBoxTreeAssign) ? workObject2 : null);
					if (nwlcursel.Parent is IBoxTreeBox)
					{
						IBoxTree obj = nwlcursel.Parent;
						IBoxTree obj2 = ((obj is IBoxTreeBox) ? obj : null);
						IBoxTree val10 = ((IBoxTreeBox)obj2).InputItemList[nwlcursel.IndexInParent];
						obj2.SetInputTree(nwlcursel.IndexInParent, (IBoxTree)(object)ibtbToInsert);
						if (ibtbToInsert.InputItemList.Length != 0)
						{
							((IBoxTree)ibtbToInsert).SetInputTree(0, val10);
						}
					}
					else if (nwlcursel.Parent is IBoxTreeAssign)
					{
						IBoxTree obj3 = nwlcursel.Parent;
						IBoxTreeAssign val11 = (IBoxTreeAssign)(object)((obj3 is IBoxTreeAssign) ? obj3 : null);
						if (ibtbToInsert.InputItemList.Length != 0)
						{
							((IBoxTree)ibtbToInsert).SetInputTree(0, (IBoxTree)(object)val9);
							((IBoxTree)val11).SetInputTree(0, (IBoxTree)(object)ibtbToInsert);
						}
					}
					else
					{
						ibtbToInsert.InsertInputItem(iDefaultInput, val9.RValue);
						if (ibtbToInsert.InputItemList.Length > 1 + iDefaultInput)
						{
							ibtbToInsert.RemoveInputItem(iDefaultInput + 1);
						}
						val9.RValue = (IBoxTree)(object)ibtbToInsert;
					}
				}
				else if (nwlcursel.WorkObject is IBoxTreeBox && nwlcursel.Parent is IBoxTreeDemux && !flag4)
				{
					object workObject3 = nwlcursel.WorkObject;
					IBoxTreeBox ibt = (IBoxTreeBox)((workObject3 is IBoxTreeBox) ? workObject3 : null);
					IBoxTree obj4 = nwlcursel.Parent;
					IBoxTree obj5 = ((obj4 is IBoxTreeDemux) ? obj4 : null);
					if (ibtbToInsert.InputItemList.Length > 1)
					{
						if (ibtbToInsert is IBoxTreeBox7)
						{
							Common.GetIndicesToConnect(ibtbToInsert, null, ProjectHandle, ObjectGuid, GetImplementationObject(bToModify: false), out var nIndexToInsert, out var _);
							Common.ReplaceBoxInput(ibtbToInsert, nIndexToInsert, (IBoxTree)(object)ibt);
						}
						else
						{
							Common.ReplaceBoxInput(ibtbToInsert, 0, (IBoxTree)(object)ibt);
						}
					}
					obj5.SetInputTree(nwlcursel.IndexInParent, (IBoxTree)(object)ibtbToInsert);
				}
				else if (nwlcursel.WorkObject is IBoxTreeDemux && nwlcursel.Parent is IBoxTreeAssign)
				{
					object workObject4 = nwlcursel.WorkObject;
					IBoxTreeDemux val12 = (IBoxTreeDemux)((workObject4 is IBoxTreeDemux) ? workObject4 : null);
					IBoxTree obj6 = nwlcursel.Parent;
					IBoxTree obj7 = ((obj6 is IBoxTreeAssign) ? obj6 : null);
					int num13 = -1;
					if (!flag)
					{
						if (ibtbToInsert is IBoxTreeBox7)
						{
							Common.GetIndicesToConnect(ibtbToInsert, null, ProjectHandle, ObjectGuid, GetImplementationObject(bToModify: false), out var nIndexToInsert2, out var _);
							Common.ReplaceBoxInput(ibtbToInsert, nIndexToInsert2, (IBoxTree)(object)val12);
						}
						else
						{
							ibtbToInsert.InsertInputItem(0, (IBoxTree)(object)val12);
							num13 = 1;
						}
					}
					if (ibtbToInsert.InputItemList.Length > 1 && num13 >= 0)
					{
						ibtbToInsert.RemoveInputItem(num13);
					}
					((IBoxTreeAssign)obj7).RValue = (IBoxTree)(object)ibtbToInsert;
				}
				else if (nwlcursel.WorkObject is IBoxTreeDemux && nwlcursel.Parent is IBoxTreeBox && !flag4)
				{
					object workObject5 = nwlcursel.WorkObject;
					IBoxTreeDemux ibt2 = (IBoxTreeDemux)((workObject5 is IBoxTreeDemux) ? workObject5 : null);
					if (ibtbToInsert.InputItemList.Length != 0)
					{
						IBoxTree obj8 = nwlcursel.Parent;
						IBoxTree obj9 = ((obj8 is IBoxTreeBox) ? obj8 : null);
						if (ibtbToInsert is IBoxTreeBox7)
						{
							Common.GetIndicesToConnect(ibtbToInsert, null, ProjectHandle, ObjectGuid, GetImplementationObject(bToModify: false), out var nIndexToInsert3, out var _);
							Common.ReplaceBoxInput(ibtbToInsert, nIndexToInsert3, (IBoxTree)(object)ibt2);
						}
						else
						{
							Common.ReplaceBoxInput(ibtbToInsert, 0, (IBoxTree)(object)ibt2);
						}
						obj9.SetInputTree(nwlcursel.IndexInParent, (IBoxTree)(object)ibtbToInsert);
					}
					else
					{
						BranchParentFinder branchParentFinder = new BranchParentFinder();
						val2.Visit((IBoxTreeVisitor)(object)branchParentFinder);
						IBoxTree val13 = branchParentFinder.Parent;
						if (val13 != null)
						{
							val13.SetInputTree(branchParentFinder.IndexInParent, (IBoxTree)(object)ibtbToInsert);
						}
					}
				}
				else if (flag3)
				{
					nwlcursel.CurrentNetwork.RemoveNetworkItem(nwlcursel.IndexNetworkItem);
					nwlcursel.CurrentNetwork.InsertTree(nwlcursel.IndexNetworkItem, (IBoxTree)(object)ibtbToInsert);
				}
				else if (nwlcursel.WorkObject is IBoxTreeDemux)
				{
					object workObject6 = nwlcursel.WorkObject;
					IBoxTreeDemux ibt3 = (IBoxTreeDemux)((workObject6 is IBoxTreeDemux) ? workObject6 : null);
					if (ibtbToInsert.InputItemList.Length != 0)
					{
						if (ibtbToInsert is IBoxTreeBox7)
						{
							Common.GetIndicesToConnect(ibtbToInsert, null, ProjectHandle, ObjectGuid, GetImplementationObject(bToModify: false), out var nIndexToInsert4, out var _);
							Common.ReplaceBoxInput(ibtbToInsert, nIndexToInsert4, (IBoxTree)(object)ibt3);
						}
						else
						{
							Common.ReplaceBoxInput(ibtbToInsert, 0, (IBoxTree)(object)ibt3);
						}
						if (nwlcursel.Parent == null)
						{
							nwlcursel.CurrentNetwork.SetTree(nwlcursel.IndexNetworkItem, (IBoxTree)(object)ibtbToInsert);
						}
						else if (nwlcursel.Parent is IBoxTreeDemux)
						{
							IBoxTree obj10 = nwlcursel.Parent;
							((obj10 is IBoxTreeDemux) ? obj10 : null).SetInputTree(0, (IBoxTree)(object)ibtbToInsert);
						}
					}
					else if (nwlcursel.Parent == null)
					{
						nwlcursel.CurrentNetwork.SetTree(nwlcursel.IndexNetworkItem, (IBoxTree)(object)ibtbToInsert);
					}
					else
					{
						nwlcursel.Parent.SetInputTree(nwlcursel.IndexInParent, (IBoxTree)(object)ibtbToInsert);
					}
				}
				else if (nwlcursel.WorkObject is IBoxTreeTerminator)
				{
					if (nwlcursel.Parent != null)
					{
						nwlcursel.Parent.SetInputTree(nwlcursel.IndexInParent, (IBoxTree)(object)ibtbToInsert);
					}
				}
				else if (nwlcursel.Parent is IBoxTreeDemux)
				{
					IBoxTree obj11 = nwlcursel.Parent;
					IBoxTreeDemux val14 = (IBoxTreeDemux)(object)((obj11 is IBoxTreeDemux) ? obj11 : null);
					_ = nwlcursel.IndexInParent;
					if (nwlcursel.WorkObject is IBoxTreeBox)
					{
						_ = nwlcursel.WorkObject;
						((IBoxTree)val14).SetInputTree(0, (IBoxTree)(object)ibtbToInsert);
					}
					else if (nwlcursel.WorkObject is IBoxTreeOperand)
					{
						object workObject7 = nwlcursel.WorkObject;
						IBoxTreeOperand val15 = (IBoxTreeOperand)((workObject7 is IBoxTreeOperand) ? workObject7 : null);
						((IBoxTree)ibtbToInsert).SetInputTree(0, (IBoxTree)(object)val15);
						((IBoxTree)val14).SetInputTree(0, (IBoxTree)(object)ibtbToInsert);
					}
					nwlcursel.CurrentNetwork.SetTree(nwlcursel.IndexNetworkItem, (IBoxTree)(object)val14);
				}
				else if (nwlcursel.Parent == null)
				{
					if (nwlcursel.WorkObject != null)
					{
						if (nwlcursel.WorkObject is IBoxTreeOperand && position == Pos.Left)
						{
							IBoxTreeBox val16 = (IBoxTreeBox)(object)APEnvironment.CreateBoxTreeBox();
							val16.BoxType = "AND";
							val16.CallType = (Operator)127;
							val16.Instance.OperandExpr = null;
							val16.AppendInputItem((IBoxTree)(object)ibtbToInsert);
							val16.AppendInputItem(val2);
							nwlcursel.CurrentNetwork.SetTree(nwlcursel.IndexNetworkItem, (IBoxTree)(object)val16);
						}
						else if (val == null)
						{
							if (ibtbToInsert.InputItemList.Length != 0)
							{
								if (!bUpdateParamsCommand && (int)ibtbToInsert.CallType == 88 && val2 is IBoxTreeBox)
								{
									IBoxTreeBox inputBox = (IBoxTreeBox)(object)((val2 is IBoxTreeBox) ? val2 : null);
									AdaptBoxConnectionsByAttributeAndType(inputBox, ibtbToInsert, bAdaptMainOutput: true);
									nwlcursel.CurrentNetwork.SetTree(nwlcursel.IndexNetworkItem, (IBoxTree)(object)ibtbToInsert);
								}
								else
								{
									Common.ReplaceBoxInput(ibtbToInsert, iDefaultInput, val2);
									nwlcursel.CurrentNetwork.SetTree(nwlcursel.IndexNetworkItem, (IBoxTree)(object)ibtbToInsert);
								}
							}
							else if (nwlcursel.Parent == null)
							{
								nwlcursel.CurrentNetwork.SetTree(nwlcursel.IndexNetworkItem, (IBoxTree)(object)ibtbToInsert);
							}
							else
							{
								nwlcursel.Parent.SetInputTree(nwlcursel.IndexInParent, (IBoxTree)(object)ibtbToInsert);
							}
						}
						else if (ibtbToInsert.InputItemList.Length != 0)
						{
							if (!bUpdateParamsCommand && (int)ibtbToInsert.CallType == 88 && val2 is IBoxTreeBox7 && ((IBoxTreeBox7)val2).MainInputIndex.HasValue)
							{
								IBoxTreeBox7 val17 = (IBoxTreeBox7)(object)((val2 is IBoxTreeBox7) ? val2 : null);
								IBoxTree obj12 = ((IBoxTreeBox)val17).InputItemList[val17.MainInputIndex.Value];
								IBoxTreeBox val18 = (IBoxTreeBox)(object)((obj12 is IBoxTreeBox) ? obj12 : null);
								if (val18 != null)
								{
									AdaptBoxConnectionsByAttributeAndType(val18, ibtbToInsert, bAdaptMainOutput: true);
									nwlcursel.CurrentNetwork.SetTree(nwlcursel.IndexNetworkItem, (IBoxTree)(object)ibtbToInsert);
								}
								else
								{
									nwlcursel.CurrentNetwork.SetTree(nwlcursel.IndexNetworkItem, (IBoxTree)(object)ibtbToInsert);
								}
							}
							else
							{
								nwlcursel.CurrentNetwork.SetTree(nwlcursel.IndexNetworkItem, (IBoxTree)(object)ibtbToInsert);
							}
						}
						else if (nwlcursel.Parent == null)
						{
							nwlcursel.CurrentNetwork.SetTree(nwlcursel.IndexNetworkItem, (IBoxTree)(object)ibtbToInsert);
						}
						else
						{
							nwlcursel.Parent.SetInputTree(nwlcursel.IndexInParent, (IBoxTree)(object)ibtbToInsert);
						}
					}
					else
					{
						nwlcursel.CurrentNetwork.RemoveNetworkItem(nwlcursel.IndexNetworkItem);
						if (nwlcursel.IndexNetworkItem > nwlcursel.CurrentNetwork.NetworkItemCount)
						{
							nwlcursel.CurrentNetwork.AppendTree((IBoxTree)(object)ibtbToInsert);
						}
						else
						{
							nwlcursel.CurrentNetwork.InsertTree(nwlcursel.IndexNetworkItem, (IBoxTree)(object)ibtbToInsert);
						}
					}
				}
				else if (nwlcursel.Parent is IBoxTreeBox)
				{
					IBoxTree obj13 = nwlcursel.Parent;
					IBoxTreeBox val19 = (IBoxTreeBox)(object)((obj13 is IBoxTreeBox) ? obj13 : null);
					int num14 = SmartAppend(val19, ibtbToInsert);
					INWLImplementationObject implementationObject2;
					if (num14 > 1 && nwlcursel.IndexInParent == 0 && (implementationObject2 = GetImplementationObject(bToModify: true)) != null)
					{
						IBoxTree[] inputItemList = val19.InputItemList;
						int num15 = 0;
						for (int num16 = 0; num16 < num14 && num16 < inputItemList.Length && num16 < ibtbToInsert.InputItemList.Length; num16++)
						{
							((IBoxTree)ibtbToInsert).SetInputTree(num16, inputItemList[num16]);
							if (num16 == 0)
							{
								num15 = implementationObject2.GetNextBranchCounter();
							}
							else
							{
								num15++;
								implementationObject2.GetNextBranchCounter();
							}
							string operandExpr2 = num15.ToString("_B0000");
							IOperand val20 = APEnvironment.CreateOperand();
							val20.OperandExpr = operandExpr2;
							ibtbToInsert.Outputs.RemoveOutputItem(num16);
							ibtbToInsert.Outputs.InsertOutputItem(num16, val20);
							val20 = APEnvironment.CreateOperand();
							val20.OperandExpr = operandExpr2;
							nwlcursel.CurrentNetwork.InsertSplitPoint(nwlcursel.IndexNetworkItem + num16, val20);
							IBoxTreeOperand val21 = APEnvironment.CreateBoxTreeOperand();
							val21.Operand.OperandExpr = operandExpr2;
							((IBoxTree)val19).SetInputTree(num16, (IBoxTree)(object)val21);
						}
						nwlcursel.CurrentNetwork.InsertTree(nwlcursel.IndexNetworkItem, (IBoxTree)(object)ibtbToInsert);
					}
					else if (nwlcursel.WorkObject is IBoxTreeOperand && nwlcursel.TypeOfFocusedElement == 105553116266496L && val == null && val19.BoxType.ToUpperInvariant().Trim() == "AND")
					{
						IBoxTreeBox val22 = (IBoxTreeBox)(object)APEnvironment.CreateBoxTreeBox();
						int num17 = 0;
						if (position == Pos.Right)
						{
							num17 = 1;
						}
						val22.BoxType = "AND";
						val22.CallType = (Operator)127;
						val22.Instance.OperandExpr = null;
						IBoxTree[] inputItemList2 = val19.InputItemList;
						for (int num18 = 0; num18 < nwlcursel.IndexInParent + num17; num18++)
						{
							val22.AppendInputItem(inputItemList2[num18]);
							val19.RemoveInputItem(0);
						}
						if (val22.InputItemList.Length != 0)
						{
							ibtbToInsert.InsertInputItem(0, (IBoxTree)(object)val22);
							if (ibtbToInsert.InputItemList.Length > 1)
							{
								ibtbToInsert.RemoveInputItem(1);
							}
						}
						if (nwlcursel.IndexInParent + num17 >= inputItemList2.Length)
						{
							val19.AppendInputItem((IBoxTree)(object)ibtbToInsert);
						}
						else
						{
							val19.InsertInputItem(0, (IBoxTree)(object)ibtbToInsert);
						}
						IBoxTree val23 = NormalizeBoxTree(val2);
						if (val23 != val2)
						{
							nwlcursel.CurrentNetwork.SetTree(nwlcursel.IndexNetworkItem, val23);
						}
					}
					else if (position == Pos.Left && !(FocusedCell is NWLBoxConnectorCell))
					{
						if (val == null)
						{
							IBoxTreeBox val24 = (IBoxTreeBox)(object)APEnvironment.CreateBoxTreeBox();
							val24.BoxType = "AND";
							val24.CallType = (Operator)127;
							val24.Instance.OperandExpr = null;
							val24.AppendInputItem((IBoxTree)(object)ibtbToInsert);
							val24.AppendInputItem(val19.InputItemList[nwlcursel.IndexInParent]);
							Common.ReplaceBoxInput(val19, nwlcursel.IndexInParent, (IBoxTree)(object)val24);
						}
					}
					else if (!bUpdateParamsCommand && (int)ibtbToInsert.CallType == 88 && val19.InputItemList[nwlcursel.IndexInParent] is IBoxTreeBox && val == null)
					{
						IBoxTree obj14 = val19.InputItemList[nwlcursel.IndexInParent];
						AdaptBoxConnectionsByAttributeAndType((IBoxTreeBox)(object)((obj14 is IBoxTreeBox) ? obj14 : null), ibtbToInsert, bAdaptMainOutput: true);
						IBoxTreeBox val25 = val19;
						IBoxTree obj15 = val19.InputItemList[nwlcursel.IndexInParent];
						IBoxTreeBox val26 = (IBoxTreeBox)(object)((obj15 is IBoxTreeBox) ? obj15 : null);
						if ((int)val25.CallType == 88 && Common.SignatureContainsDataFlowAttribute(val25, ProjectHandle, ObjectGuid, (VarFlag)10))
						{
							AdaptBoxConnectionsByAttributeAndType(ibtbToInsert, val25, bAdaptMainOutput: false);
							int num19 = val25.InputItemList.Length;
							while (num19-- > 0)
							{
								if (val25.InputItemList[num19] == val26)
								{
									Common.ReplaceBoxInput(val25, num19, (IBoxTree)(object)APEnvironment.CreateBoxTreeOperand());
									break;
								}
							}
						}
						else
						{
							Common.ReplaceBoxInput(val19, nwlcursel.IndexInParent, (IBoxTree)(object)ibtbToInsert);
						}
						nwlcursel.CurrentNetwork.SetTree(nwlcursel.IndexNetworkItem, val2);
					}
					else
					{
						if (val == null && !_bKeepInputOperand && ibtbToInsert.InputItemList.Length > iDefaultInput)
						{
							Common.ReplaceBoxInput(ibtbToInsert, iDefaultInput, val19.InputItemList[nwlcursel.IndexInParent]);
						}
						Common.ReplaceBoxInput(val19, nwlcursel.IndexInParent, (IBoxTree)(object)ibtbToInsert);
						CheckInputsForEmptyPin(ibtbToInsert);
					}
				}
				else if (nwlcursel.Parent is IBoxTreeAssign)
				{
					IBoxTree obj16 = nwlcursel.Parent;
					IBoxTreeAssign val27 = (IBoxTreeAssign)(object)((obj16 is IBoxTreeAssign) ? obj16 : null);
					if (nwlcursel.WorkObject is IBoxTreeOperand && nwlcursel.TypeOfFocusedElement == 105553116266496L && position != Pos.Right && val == null)
					{
						IBoxTreeBox val28 = (IBoxTreeBox)(object)APEnvironment.CreateBoxTreeBox();
						val28.BoxType = "AND";
						val28.CallType = (Operator)127;
						val28.Instance.OperandExpr = null;
						val28.AppendInputItem((IBoxTree)(object)ibtbToInsert);
						val28.AppendInputItem(val27.RValue);
						val27.RValue = (IBoxTree)(object)val28;
					}
					else
					{
						if (val == null)
						{
							if (val27.RValue is IBoxTreeBox)
							{
								AdaptBoxConnectionsByAttributeAndType((IBoxTreeBox)val27.RValue, ibtbToInsert, bAdaptMainOutput: false);
							}
							else
							{
								if (!flag)
								{
									ibtbToInsert.InsertInputItem(0, val27.RValue);
								}
								if (ibtbToInsert.InputItemList.Length > 1 + iDefaultInput)
								{
									ibtbToInsert.RemoveInputItem(1 + iDefaultInput);
								}
							}
						}
						val27.RValue = (IBoxTree)(object)ibtbToInsert;
					}
				}
				else if (nwlcursel.Parent is IBoxTreeParallel)
				{
					IBoxTree obj17 = nwlcursel.Parent;
					IBoxTreeParallel val29 = (IBoxTreeParallel)(object)((obj17 is IBoxTreeParallel) ? obj17 : null);
					bool flag8 = false;
					if (val == null && nwlcursel.WorkObject != null && nwlcursel.IndexInParent != -1)
					{
						if (!flag && !flag2)
						{
							if (nwlcursel.WorkObject is IBoxTreeOperand && position == Pos.Left)
							{
								IBoxTreeBox val30 = (IBoxTreeBox)(object)APEnvironment.CreateBoxTreeBox();
								val30.BoxType = "AND";
								val30.CallType = (Operator)127;
								val30.Instance.OperandExpr = null;
								val30.AppendInputItem((IBoxTree)(object)ibtbToInsert);
								_003F val31 = val30;
								object workObject8 = nwlcursel.WorkObject;
								((IBoxTreeBox)val31).AppendInputItem((IBoxTree)((workObject8 is IBoxTreeOperand) ? workObject8 : null));
								val29.Set(nwlcursel.IndexInParent, (IBoxTree)(object)val30);
								flag8 = true;
							}
							else
							{
								_003F val32 = ibtbToInsert;
								object workObject9 = nwlcursel.WorkObject;
								((IBoxTree)val32).SetInputTree(0, (IBoxTree)((workObject9 is IBoxTree) ? workObject9 : null));
								val29.Set(nwlcursel.IndexInParent, (IBoxTree)(object)ibtbToInsert);
							}
						}
						else if (nwlcursel.WorkObject is IBoxTreeOperand)
						{
							IBoxTreeBox val33 = (IBoxTreeBox)(object)APEnvironment.CreateBoxTreeBox();
							val33.BoxType = "AND";
							val33.CallType = (Operator)127;
							val33.Instance.OperandExpr = null;
							if (position == Pos.Left)
							{
								val33.AppendInputItem((IBoxTree)(object)ibtbToInsert);
								_003F val34 = val33;
								object workObject10 = nwlcursel.WorkObject;
								((IBoxTreeBox)val34).AppendInputItem((IBoxTree)((workObject10 is IBoxTreeOperand) ? workObject10 : null));
							}
							else
							{
								if (!flag)
								{
									_003F val35 = val33;
									object workObject11 = nwlcursel.WorkObject;
									((IBoxTreeBox)val35).AppendInputItem((IBoxTree)((workObject11 is IBoxTreeOperand) ? workObject11 : null));
								}
								val33.AppendInputItem((IBoxTree)(object)ibtbToInsert);
							}
							val29.Set(nwlcursel.IndexInParent, (IBoxTree)(object)val33);
						}
						else
						{
							val29.Set(nwlcursel.IndexInParent, (IBoxTree)(object)ibtbToInsert);
						}
					}
					if (nwlcursel.IndexInParent == -1)
					{
						if (nwlcursel.WorkObject is IBoxTreeOperand)
						{
							if (position == Pos.Left)
							{
								IBoxTreeBox val36 = (IBoxTreeBox)(object)APEnvironment.CreateBoxTreeBox();
								val36.BoxType = "AND";
								val36.CallType = (Operator)127;
								val36.Instance.OperandExpr = null;
								val36.AppendInputItem((IBoxTree)(object)ibtbToInsert);
								if (!flag2)
								{
									_003F val37 = val36;
									object workObject12 = nwlcursel.WorkObject;
									((IBoxTreeBox)val37).AppendInputItem((IBoxTree)((workObject12 is IBoxTreeOperand) ? workObject12 : null));
								}
								((IBoxTree)val29).SetInputTree(0, (IBoxTree)(object)val36);
							}
							else
							{
								if (!flag)
								{
									_003F val38 = ibtbToInsert;
									object workObject13 = nwlcursel.WorkObject;
									((IBoxTree)val38).SetInputTree(0, (IBoxTree)((workObject13 is IBoxTreeOperand) ? workObject13 : null));
								}
								((IBoxTree)val29).SetInputTree(0, (IBoxTree)(object)ibtbToInsert);
							}
						}
						else
						{
							((IBoxTree)val29).SetInputTree(0, (IBoxTree)(object)ibtbToInsert);
						}
					}
					else if (!flag8)
					{
						val29.Set(nwlcursel.IndexInParent, (IBoxTree)(object)ibtbToInsert);
					}
				}
				lList.Sort();
				lList.Reverse();
				if (flag2)
				{
					nwlcursel.CurrentNetwork.SetTree(nwlcursel.IndexNetworkItem, (IBoxTree)(object)ibtbToInsert);
				}
				if (val != null && Common.BranchHelper.Value.ConnectedToSourceDemuxMayBeIndirect(((INWLItem)val).Id))
				{
					if (flag)
					{
						BranchParentFinder branchParentFinder2 = new BranchParentFinder();
						val2.Visit((IBoxTreeVisitor)(object)branchParentFinder2);
						IBoxTree val39 = branchParentFinder2.Parent;
						if (val39 != null)
						{
							IBoxTreeOperand val40 = APEnvironment.CreateBoxTreeOperand();
							val39.SetInputTree(branchParentFinder2.IndexInParent, (IBoxTree)(object)val40);
						}
					}
					foreach (int item in lList)
					{
						nwlcursel.CurrentNetwork.RemoveNetworkItem(item);
					}
				}
			}
			CheckInputsForEmptyPin(ibtbToInsert);
			AutoPrepareInstance(ibtbToInsert);
			PerformAction((IUndoableAction)(object)new ReplaceNetworkAction(this, nwlcursel.IndexCurrentNetwork, nwlcursel.CurrentNetwork));
		}
		else if (nwlcursel.CurrentNetwork != null)
		{
			INetwork currentNetwork = nwlcursel.CurrentNetwork;
			INetworkWithIL val41 = (INetworkWithIL)(object)((currentNetwork is INetworkWithIL) ? currentNetwork : null);
			if (val41 != null && val41.ILActive)
			{
				int num20 = nwlcursel.IndexInParent;
				if (num20 == -1 || num20 >= val41.ILLineCount)
				{
					num20 = val41.ILLineCount;
				}
				LList<IILStatement> lList2 = new LList<IILStatement>();
				Operator callType = ibtbToInsert.CallType;
				if ((int)callType == 60 || (int)callType == 88 || (int)callType == 93)
				{
					IILStatement val42 = APEnvironment.CreateILStatement();
					((INWLItem)val42).Id = -1L;
					val42.Operand = APEnvironment.CreateOperand();
					if (ibtbToInsert.Instance.OperandExpr != null)
					{
						val42.Operand.OperandExpr = ibtbToInsert.Instance.OperandExpr;
					}
					else
					{
						val42.Operand.OperandExpr = ibtbToInsert.BoxType;
					}
					val42.PostFix = "(";
					val42.PreFix = "";
					val42.Operator = "CAL";
					string[] names5 = ibtbToInsert.InputParams.Names;
					for (int num21 = 0; num21 < names5.Length; num21++)
					{
						lList2.Add(val42);
						val42 = APEnvironment.CreateILStatement();
						((INWLItem)val42).Id = -1L;
						val42.Operand = APEnvironment.CreateOperand();
						val42.Operator = names5[num21];
						val42.PostFix = ",";
						val42.PreFix = ":=";
					}
					string[] names6 = ibtbToInsert.OutputParams.Names;
					for (int num22 = 0; num22 < names6.Length; num22++)
					{
						lList2.Add(val42);
						val42 = APEnvironment.CreateILStatement();
						((INWLItem)val42).Id = -1L;
						val42.Operand = APEnvironment.CreateOperand();
						val42.Operator = names6[num22];
						val42.PostFix = ",";
						val42.PreFix = "=>";
					}
					if (val42.PostFix == "(")
					{
						val42.PostFix = "()";
					}
					else
					{
						val42.PostFix = ")";
					}
					lList2.Add(val42);
				}
				else
				{
					IILStatement val43 = APEnvironment.CreateILStatement();
					((INWLItem)val43).Id = -1L;
					val43.Operand = APEnvironment.CreateOperand();
					val43.Operand.OperandExpr = "";
					val43.PostFix = "";
					val43.PreFix = "";
					val43.Operator = ibtbToInsert.BoxType;
					lList2.Add(val43);
					IBoxTree[] inputItemList3 = ibtbToInsert.InputItemList;
					for (int num23 = 1; num23 < inputItemList3.Length; num23++)
					{
						if (num23 == 1)
						{
							val43.Operand.OperandExpr = "???";
							continue;
						}
						val43 = APEnvironment.CreateILStatement();
						((INWLItem)val43).Id = -1L;
						val43.Operator = "";
						val43.Operand = APEnvironment.CreateOperand();
						val43.Operand.OperandExpr = "???";
						val43.PostFix = "";
						val43.PreFix = "";
						lList2.Add(val43);
					}
				}
				PerformAction((IUndoableAction)(object)new InsertILLinesAction(this, nwlcursel.IndexCurrentNetwork, num20, lList2));
				SelectILLine(nwlcursel.IndexCurrentNetwork, ((INWLItem)lList2[0]).Id, bOpenForEdit: true);
			}
		}
		return ((INWLItem)ibtbToInsert).Id;
	}

	internal long InsertSTBox(string[] arguments)
	{
		//IL_0014: Unknown result type (might be due to invalid IL or missing references)
		//IL_0141: Unknown result type (might be due to invalid IL or missing references)
		//IL_0146: Unknown result type (might be due to invalid IL or missing references)
		//IL_0147: Unknown result type (might be due to invalid IL or missing references)
		//IL_014e: Unknown result type (might be due to invalid IL or missing references)
		//IL_02fe: Unknown result type (might be due to invalid IL or missing references)
		//IL_0304: Invalid comparison between Unknown and I4
		//IL_0378: Unknown result type (might be due to invalid IL or missing references)
		//IL_037f: Invalid comparison between Unknown and I4
		//IL_05e4: Unknown result type (might be due to invalid IL or missing references)
		//IL_05ea: Invalid comparison between Unknown and I4
		//IL_0535: Unknown result type (might be due to invalid IL or missing references)
		//IL_0543: Unknown result type (might be due to invalid IL or missing references)
		//IL_0554: Unknown result type (might be due to invalid IL or missing references)
		//IL_0565: Unknown result type (might be due to invalid IL or missing references)
		//IL_05ac: Unknown result type (might be due to invalid IL or missing references)
		INWLImplementationObject implementationObject = GetImplementationObject(bToModify: false);
		string text = arguments[0].Trim();
		bool bValue = true;
		if ((int)Common.GetOperator(text) != 0)
		{
			text = text.ToUpperInvariant();
		}
		string text2 = arguments[1];
		int num = Convert.ToInt32(arguments[2]);
		Pos position = Pos.None;
		bool flag = arguments[3] == "eneno";
		if (!flag)
		{
			position = Common.ToPosition(arguments[3]);
		}
		else
		{
			try
			{
				int num2 = 4;
				position = Common.ToPosition(arguments[num2].Substring(arguments[num2].LastIndexOf(",") + 1));
			}
			catch
			{
			}
		}
		bool flag2 = text == "???" && text2 == "???";
		bool bUpdateParamsCommand = num == -2;
		bool flag3 = false;
		bool flag4 = false;
		bool flag5 = false;
		bool flag6 = false;
		bool flag7 = false;
		bool flag8 = false;
		bool flag9 = false;
		if (implementationObject == null)
		{
			return -1L;
		}
		NWLCurrentSelection nWLCurrentSelection = new NWLCurrentSelection(arguments, flag ? 6 : 5, implementationObject, bCloneNetwork: true);
		if (nWLCurrentSelection.IndexCurrentNetwork == -1)
		{
			return -1L;
		}
		object workObject = nWLCurrentSelection.WorkObject;
		IBoxTreeBox val = (IBoxTreeBox)((workObject is IBoxTreeBox) ? workObject : null);
		IBoxTreeBox2 val2 = APEnvironment.CreateBoxTreeBox();
		if (_adapter.IsIBoxTreeBox8((IBoxTreeBox)(object)val2))
		{
			_adapter.SetProvidesSTSnippet((IBoxTreeBox)(object)val2, bValue);
		}
		((IBoxTreeBox)val2).BoxType = text;
		if (!string.IsNullOrEmpty(text2))
		{
			((IBoxTreeBox)val2).Instance.OperandExpr = text2;
		}
		if (nWLCurrentSelection.TypeOfFocusedElement == 193514046488576L)
		{
			position = Pos.Right;
		}
		Operator val3 = (((IBoxTreeBox)val2).CallType = Common.GetOperator(text));
		if ((int)val3 == 0)
		{
			flag9 = ((!_adapter.IsIBoxTreeBox8((IBoxTreeBox)(object)val2) || !_adapter.ProvidesSTSnippet((IBoxTreeBox)(object)val2)) ? true : false);
		}
		else
		{
			flag8 = true;
		}
		((IBoxTreeBox)val2).Instance.OperandExpr = null;
		int num3 = num;
		if (flag9)
		{
			if (val != null)
			{
				bool enoByPropertyOrParam = Common.GetEnoByPropertyOrParam(val);
				num3 = val.InputItemList.Length;
				for (int i = (enoByPropertyOrParam ? 1 : 0); i < val.Outputs.List.Length; i++)
				{
					IOperand val4 = val.Outputs.List[i];
					((IBoxTreeBox)val2).Outputs.AppendOutputItem(val4);
					((IBoxTreeBox)val2).OutputParams.AppendParam("", Ad.IsSafetyEditor ? SafetyTypes.stBOOL : "");
				}
			}
		}
		else if (num3 < 0)
		{
			num3 = val2.MinInputPinCount;
		}
		for (int j = (Common.GetEnByPropertyOrParam((IBoxTreeBox)(((object)val) ?? ((object)val2))) ? 1 : 0); j < num3; j++)
		{
			IBoxTreeOperand val5 = APEnvironment.CreateBoxTreeOperand();
			((IBoxTreeBox)val2).AppendInputItem((IBoxTree)(object)val5);
		}
		if (val != null)
		{
			if (nWLCurrentSelection.TypeOfFocusedElement == 35184372088832L || nWLCurrentSelection.TypeOfFocusedElement == 17592186044416L || nWLCurrentSelection.TypeOfFocusedElement == 87960930222080L)
			{
				flag3 = false;
			}
			else
			{
				flag3 = true;
				flag4 = Common.GetEnByPropertyOrParam(val) && !flag6;
				flag5 = flag4 && Common.GetEnoByPropertyOrParam(val) && !flag7;
			}
		}
		bool flag10 = false;
		bool flag11 = false;
		if (flag)
		{
			flag10 = (flag11 = true);
		}
		else if (flag3)
		{
			flag10 = flag4;
			flag11 = flag5;
		}
		else if (text == "MOVE")
		{
			flag10 = (flag11 = true);
		}
		else if ((int)_dmView == 0 && flag8)
		{
			switch (text)
			{
			case "NE":
			case "EQ":
			case "GE":
			case "GT":
			case "LE":
			case "LT":
				flag10 = true;
				flag11 = false;
				break;
			default:
				flag10 = (flag11 = true);
				break;
			}
		}
		else
		{
			flag10 = (flag11 = false);
		}
		if (flag8)
		{
			if ((int)((IBoxTreeBox)val2).CallType == 121)
			{
				if (flag11)
				{
					((IBoxTreeBox)val2).Outputs.AppendOutputItem(APEnvironment.CreateOperand());
				}
			}
			else
			{
				Common.GetBoxTypes((IBoxTreeBox)(object)val2, Guid.Empty, out var _, out var stOutputTypes);
				if (flag11)
				{
					((IBoxTreeBox)val2).Outputs.AppendOutputItem(APEnvironment.CreateOperand());
				}
				else
				{
					((IBoxTreeBox)val2).Outputs.InsertOutputItem(0, (IOperand)null);
				}
				for (int k = (Common.GetEnoByPropertyOrParam((IBoxTreeBox)(object)val2) ? 1 : 0); k < stOutputTypes.Length; k++)
				{
					((IBoxTreeBox)val2).OutputParams.AppendParam("", stOutputTypes[k]);
				}
			}
			if (flag10)
			{
				IBoxTreeOperand val6 = APEnvironment.CreateBoxTreeOperand();
				if (val6.Operand is IOperand2)
				{
					IOperand operand = val6.Operand;
					((IOperand2)((operand is IOperand2) ? operand : null)).Boolean = true;
				}
				((IBoxTreeBox)val2).InsertInputItem(0, (IBoxTree)(object)val6);
				((IBoxTreeBox)val2).InputParams.InsertParam(0, "EN", "BOOL");
			}
			if (flag11)
			{
				((IBoxTreeBox)val2).Outputs.InsertOutputItem(0, (IOperand)null);
				((IBoxTreeBox)val2).OutputParams.InsertParam(0, "ENO", "BOOL");
			}
		}
		else
		{
			if (flag10)
			{
				((IBoxTreeBox)val2).InsertInputItem(0, (IBoxTree)(object)APEnvironment.CreateBoxTreeOperand());
				((IBoxTreeBox)val2).InputParams.InsertParam(0, "EN", "BOOL");
			}
			if (flag11)
			{
				if (((IBoxTreeBox)val2).OutputParams.Names.Length != 0)
				{
					((IBoxTreeBox)val2).Outputs.InsertOutputItem(1, APEnvironment.CreateOperand());
				}
				((IBoxTreeBox)val2).OutputParams.InsertParam(0, "ENO", "BOOL");
			}
		}
		if (val2 is IBoxTreeBox5)
		{
			((IBoxTreeBox5)((val2 is IBoxTreeBox5) ? val2 : null)).En = flag10;
			((IBoxTreeBox5)((val2 is IBoxTreeBox5) ? val2 : null)).Eno = flag11;
		}
		if (_adapter.IsIBoxTreeBox8((IBoxTreeBox)(object)val2) && _adapter.ProvidesSTSnippet((IBoxTreeBox)(object)val2))
		{
			if (((IBoxTreeBox7)val2).STSnippet == null)
			{
				((IBoxTreeBox7)val2).STSnippet = APEnvironment.CreateSTSnippet();
				((IBoxTreeBox7)val2).STSnippet.Initialize();
				((IBoxTreeBox7)val2).STSnippet.Snippet.TextDocument.SetUniqueIdGenerator(((IEmbeddedObject)implementationObject).OwnerObject.UniqueIdGenerator);
			}
			if (((IBoxTreeBox)val2).Outputs.List.Count() == 0)
			{
				((IBoxTreeBox)val2).Outputs.InsertOutputItem(0, (IOperand)null);
			}
			((IBoxTreeBox7)val2).STSnippet.Snippet.TextDocument.Text = arguments[flag ? 5 : 4];
		}
		long result = InsertBox(nWLCurrentSelection, (IBoxTreeBox)(object)val2, position, -1, flag, bDragDropOperation: false, flag9, bUpdateParamsCommand);
		if ((int)_dmView != 2)
		{
			if (string.IsNullOrEmpty(LastAutoName))
			{
				if (flag2)
				{
					Select(PositionHelper.CombinePosition(NWLElementPosition.Combine(((INWLItem)((IBoxTreeBox)val2).Instance).Id, 0L), 0), 3);
					return result;
				}
				Select(PositionHelper.CombinePosition(NWLElementPosition.Combine(((INWLItem)val2).Id, 105553116266496L), 0), 0);
				return result;
			}
			if (((IBoxTreeBox)val2).Instance != null)
			{
				Select(PositionHelper.CombinePosition(NWLElementPosition.Combine(((INWLItem)((IBoxTreeBox)val2).Instance).Id, 0L), 0), 3);
				if (_gfxEdControl.FocusedCell is NWLTextCell nWLTextCell && nWLTextCell.Text == LastAutoName)
				{
					nWLTextCell.AutoTextPrepared = true;
					nWLTextCell.BeginEdit();
					_autoNameTextCell = nWLTextCell;
					if (_gfxEdControl.FocusedCell != null && _gfxEdControl.FocusedCell == nWLTextCell)
					{
						_gfxEdControl.Click += OnControlClick;
					}
				}
			}
		}
		return result;
	}

	internal long InsertBox(string[] arguments)
	{
		//IL_0012: Unknown result type (might be due to invalid IL or missing references)
		//IL_029a: Unknown result type (might be due to invalid IL or missing references)
		//IL_02b4: Unknown result type (might be due to invalid IL or missing references)
		//IL_02b9: Unknown result type (might be due to invalid IL or missing references)
		//IL_02ba: Unknown result type (might be due to invalid IL or missing references)
		//IL_02c1: Unknown result type (might be due to invalid IL or missing references)
		//IL_09c8: Unknown result type (might be due to invalid IL or missing references)
		//IL_09cd: Unknown result type (might be due to invalid IL or missing references)
		//IL_09ce: Unknown result type (might be due to invalid IL or missing references)
		//IL_09d5: Unknown result type (might be due to invalid IL or missing references)
		//IL_02fa: Unknown result type (might be due to invalid IL or missing references)
		//IL_02fe: Invalid comparison between Unknown and I4
		//IL_05df: Unknown result type (might be due to invalid IL or missing references)
		//IL_05e6: Unknown result type (might be due to invalid IL or missing references)
		//IL_05ea: Invalid comparison between Unknown and I4
		//IL_05fd: Unknown result type (might be due to invalid IL or missing references)
		//IL_0601: Invalid comparison between Unknown and I4
		//IL_05ec: Unknown result type (might be due to invalid IL or missing references)
		//IL_05f0: Invalid comparison between Unknown and I4
		//IL_0b93: Unknown result type (might be due to invalid IL or missing references)
		//IL_0b9a: Invalid comparison between Unknown and I4
		//IL_069f: Unknown result type (might be due to invalid IL or missing references)
		//IL_06a3: Invalid comparison between Unknown and I4
		//IL_0606: Unknown result type (might be due to invalid IL or missing references)
		//IL_060a: Invalid comparison between Unknown and I4
		//IL_05f2: Unknown result type (might be due to invalid IL or missing references)
		//IL_05f6: Invalid comparison between Unknown and I4
		//IL_060c: Unknown result type (might be due to invalid IL or missing references)
		//IL_0610: Invalid comparison between Unknown and I4
		//IL_03cc: Unknown result type (might be due to invalid IL or missing references)
		//IL_03d3: Invalid comparison between Unknown and I4
		//IL_0d53: Unknown result type (might be due to invalid IL or missing references)
		//IL_0d59: Invalid comparison between Unknown and I4
		//IL_03d7: Unknown result type (might be due to invalid IL or missing references)
		//IL_03de: Invalid comparison between Unknown and I4
		//IL_08f4: Unknown result type (might be due to invalid IL or missing references)
		//IL_08f8: Invalid comparison between Unknown and I4
		//IL_04ee: Unknown result type (might be due to invalid IL or missing references)
		//IL_0502: Unknown result type (might be due to invalid IL or missing references)
		//IL_0508: Invalid comparison between Unknown and I4
		//IL_078d: Unknown result type (might be due to invalid IL or missing references)
		//IL_0791: Invalid comparison between Unknown and I4
		//IL_0548: Unknown result type (might be due to invalid IL or missing references)
		//IL_0556: Unknown result type (might be due to invalid IL or missing references)
		//IL_0575: Unknown result type (might be due to invalid IL or missing references)
		//IL_0814: Unknown result type (might be due to invalid IL or missing references)
		//IL_0818: Invalid comparison between Unknown and I4
		INWLImplementationObject implementationObject = GetImplementationObject(bToModify: false);
		string text = arguments[0].Trim();
		if ((int)Common.GetOperator(text) != 0)
		{
			text = text.ToUpperInvariant();
		}
		string text2 = arguments[1];
		int num = Convert.ToInt32(arguments[2]);
		Pos position = Pos.None;
		bool flag = arguments[3] == "eneno";
		if (!flag)
		{
			position = Common.ToPosition(arguments[3]);
		}
		else
		{
			try
			{
				int num2 = 4;
				position = Common.ToPosition(arguments[num2].Substring(arguments[num2].LastIndexOf(",") + 1));
			}
			catch
			{
			}
		}
		bool flag2 = text == "???" && text2 == "???";
		bool flag3 = num == -2;
		bool flag4 = false;
		bool flag5 = false;
		bool flag6 = false;
		bool flag7 = false;
		bool flag8 = false;
		bool flag9 = false;
		bool flag10 = false;
		if (implementationObject == null)
		{
			return -1L;
		}
		bool flag11 = text.Equals(Common.EXECUTEBOX_TYPE, StringComparison.InvariantCultureIgnoreCase) && _gfxEdControl.FocusedCell is NWLSTSnippetCell;
		NWLCurrentSelection nWLCurrentSelection = new NWLCurrentSelection(arguments, (flag11 || flag) ? 5 : 4, implementationObject, bCloneNetwork: true);
		if (nWLCurrentSelection.IndexCurrentNetwork == -1)
		{
			return -1L;
		}
		if (FocusedCell is NWLContactCell && ((NWLContactCell)FocusedCell).NoDropBoxes)
		{
			_undoMgr.BeginCompoundAction(string.Empty);
			NormalizeBoxTree(nWLCurrentSelection.CurrentNetwork.GetTree(nWLCurrentSelection.IndexNetworkItem), bWiredOrToParallel: true);
			NormalizeBoxTree(nWLCurrentSelection.CurrentNetwork.GetTree(nWLCurrentSelection.IndexNetworkItem), bWiredOrToParallel: true);
			PerformAction((IUndoableAction)(object)new ReplaceNetworkAction(this, nWLCurrentSelection.IndexCurrentNetwork, nWLCurrentSelection.CurrentNetwork));
			long result = InsertBox(arguments);
			_undoMgr.EndCompoundAction();
			return result;
		}
		object workObject = nWLCurrentSelection.WorkObject;
		IBoxTreeBox val = (IBoxTreeBox)((workObject is IBoxTreeBox) ? workObject : null);
		if (flag11 && val != null && val.BoxType.Equals(Common.EXECUTEBOX_TYPE, StringComparison.InvariantCultureIgnoreCase))
		{
			return InsertSTBox(arguments);
		}
		IBoxTreeBox2 val2 = APEnvironment.CreateBoxTreeBox();
		((IBoxTreeBox)val2).BoxType = text;
		if (!string.IsNullOrEmpty(text2))
		{
			((IBoxTreeBox)val2).Instance.OperandExpr = text2;
		}
		if (nWLCurrentSelection.TypeOfFocusedElement == 193514046488576L)
		{
			position = Pos.Right;
		}
		ISignature2 val3 = null;
		int num3 = -1;
		int num4 = -1;
		Operator opCallType;
		Instance instance;
		IVariable2[] array;
		if (flag2)
		{
			((IBoxTreeBox)val2).CallType = (Operator)88;
			int num5 = num;
			if (num5 < 0)
			{
				num5 = 2;
			}
			for (int i = 0; i < num5; i++)
			{
				IBoxTreeOperand val4 = APEnvironment.CreateBoxTreeOperand();
				if (Options.Singleton.EmptyFBPins)
				{
					val4.Operand.OperandExpr = string.Empty;
				}
				((IBoxTreeBox)val2).AppendInputItem((IBoxTree)(object)val4);
			}
			((IBoxTreeBox)val2).Outputs.AppendOutputItem((IOperand)null);
			((IBoxTreeBox)val2).OutputParams.AppendParam("", "BOOL");
		}
		else
		{
			val3 = Common.FindSignatureByBoxName(ProjectHandle, ObjectGuid, text, out opCallType, out var opCallTypePOU, out instance, (int)Common.GetOperator(text) == 0, bUseAppGuid: true);
			Operator val5;
			if (val3 == null)
			{
				val5 = (((IBoxTreeBox)val2).CallType = Common.GetOperator(text));
				if ((int)val5 == 0 && IsExcludedFromBuild)
				{
					val3 = Common.FindSignatureByBoxName(ProjectHandle, ObjectGuid, text, out opCallType, out opCallTypePOU, out instance, bForceLoadLibraries: true, bUseAppGuid: true);
				}
			}
			if (val3 != null)
			{
				array = Common.LMM4_GetAllVariables(val3, bForceLoadLibraries: true);
				if ((int)opCallType != 60 || instance != 0 || flag3)
				{
					int num6 = 0;
					IVariable2[] array2 = array;
					foreach (IVariable2 ivar2 in array2)
					{
						if (Common.IsHidden((IVariable)(object)ivar2) || !((IVariable)ivar2).HasFlag((VarFlag)10) || (flag3 && _refactoringContext != null && _refactoringContext.OldSignature != null && !val.InputParams.Names.Any((string p) => p.Equals(((IVariable)ivar2).OrgName, StringComparison.InvariantCultureIgnoreCase)) && _refactoringContext.OldSignature.AllInputs.Any((IVariable p) => p.OrgName.Equals(((IVariable)ivar2).OrgName, StringComparison.InvariantCultureIgnoreCase))))
						{
							continue;
						}
						int result2 = 1;
						bool flag12 = false;
						if (_adapter.IsIBoxTreeBox8((IBoxTreeBox)(object)val2) && ((int)((ISignature)val3).POUType == 87 || (int)((ISignature)val3).POUType == 118) && ((IVariable)ivar2).HasFlag((VarFlag)1073741824))
						{
							_adapter.SetContainsExtensibleInputs((IBoxTreeBox)(object)val2, bValue: true);
							flag12 = true;
							if ((!((IVariable)ivar2).HasAttribute(Common.ST_MINIMAL_NUMBER) || !int.TryParse(((IVariable)ivar2).GetAttributeValue(Common.ST_MINIMAL_NUMBER), out result2)) && ((IVariable)ivar2).HasAttribute(Common.ST_DEFAULT_NUMBER))
							{
								int.TryParse(((IVariable)ivar2).GetAttributeValue(Common.ST_DEFAULT_NUMBER), out result2);
							}
						}
						string variableType = Common.GetVariableType((IVariable)(object)ivar2);
						for (int k = 0; k < result2; k++)
						{
							string text3 = variableType;
							if (((IVariable)ivar2).GetFlag((VarFlag)8))
							{
								text3 += "[REF]";
							}
							((IBoxTreeBox)val2).InputParams.AppendParam(((IVariable)ivar2).OrgName, text3);
							IBoxTreeOperand val4 = APEnvironment.CreateBoxTreeOperand();
							if (Options.Singleton.EmptyFBPins)
							{
								val4.Operand.OperandExpr = string.Empty;
							}
							if (val4.Operand is IOperand2 && (int)((IVariable)ivar2).Type.Class == 0)
							{
								IOperand operand = val4.Operand;
								((IOperand2)((operand is IOperand2) ? operand : null)).Boolean = (int)View == 0;
							}
							Adapter.SetOperandEmptyPin(val4.Operand, string.Empty == NWLOptions.EmptyOperand);
							((IBoxTreeBox)val2).AppendInputItem((IBoxTree)(object)val4);
							if (flag12 && val2 is IBoxTreeBox6 && ((IBoxTreeBox6)val2).InputFlags != null)
							{
								IFlags2 val6 = ((IBoxTreeBox6)val2).InputFlags[num6];
								_adapter.SetFlagExtensible((IFlags)(object)val6, bValue: true);
								((IBoxTreeBox6)val2).SetInputFlag(num6, val6);
							}
							num6++;
						}
						if (num3 == -1 && ((object)((IVariable)ivar2).Type).ToString() == SafetyTypes.stSAFEBOOL)
						{
							num3 = ((IBoxTreeBox)val2).InputParams.Names.Length - 1;
						}
					}
				}
				((IBoxTreeBox)val2).CallType = opCallType;
				if ((int)opCallType <= 87)
				{
					if ((int)opCallType != 60)
					{
						if ((int)opCallType != 87)
						{
							goto IL_068f;
						}
						((IBoxTreeBox)val2).Outputs.AppendOutputItem((IOperand)null);
						((IBoxTreeBox)val2).Instance.OperandExpr = null;
					}
					else
					{
						if (instance == Instance.NotRequired)
						{
							((IBoxTreeBox)val2).Instance.OperandExpr = null;
						}
						((IBoxTreeBox)val2).Outputs.AppendOutputItem((IOperand)null);
					}
				}
				else if ((int)opCallType != 88)
				{
					if ((int)opCallType != 93)
					{
						if ((int)opCallType != 118)
						{
							goto IL_068f;
						}
						if (instance == Instance.CanBeEmpty)
						{
							((IBoxTreeBox)val2).Instance.OperandExpr = " ";
						}
						((IBoxTreeBox)val2).Outputs.AppendOutputItem((IOperand)null);
					}
					else
					{
						((IBoxTreeBox)val2).Outputs.AppendOutputItem((IOperand)null);
						((IBoxTreeBox)val2).Instance.OperandExpr = null;
					}
				}
				goto IL_069c;
			}
			val5 = (((IBoxTreeBox)val2).CallType = Common.GetOperator(text));
			if ((int)val5 != 0)
			{
				flag9 = true;
			}
			else
			{
				flag10 = true;
			}
			((IBoxTreeBox)val2).Instance.OperandExpr = null;
			int num7 = num;
			if (flag10)
			{
				if (val != null)
				{
					bool enoByPropertyOrParam = Common.GetEnoByPropertyOrParam(val);
					num7 = val.InputItemList.Length;
					for (int l = (enoByPropertyOrParam ? 1 : 0); l < val.Outputs.List.Length; l++)
					{
						IOperand val7 = val.Outputs.List[l];
						((IBoxTreeBox)val2).Outputs.AppendOutputItem(val7);
						((IBoxTreeBox)val2).OutputParams.AppendParam("", Ad.IsSafetyEditor ? SafetyTypes.stBOOL : "");
					}
				}
			}
			else if (num7 < 0)
			{
				num7 = val2.MinInputPinCount;
			}
			for (int m = ((Common.GetEnByPropertyOrParam((IBoxTreeBox)(((object)val) ?? ((object)val2))) && flag10) ? 1 : 0); m < num7; m++)
			{
				IBoxTreeOperand val4 = APEnvironment.CreateBoxTreeOperand();
				((IBoxTreeBox)val2).AppendInputItem((IBoxTree)(object)val4);
			}
		}
		goto IL_0abc;
		IL_069c:
		bool flag13 = false;
		if ((int)opCallType != 60 || instance != 0 || flag3)
		{
			bool flag14 = true;
			IVariable2[] array2 = array;
			foreach (IVariable2 ivar in array2)
			{
				if (Common.IsHidden((IVariable)(object)ivar) || !((IVariable)ivar).HasFlag((VarFlag)4) || ((IVariable)ivar).HasFlag((VarFlag)8) || (flag3 && _refactoringContext != null && _refactoringContext.OldSignature != null && !val.OutputParams.Names.Any((string p) => p.Equals(((IVariable)ivar).OrgName, StringComparison.InvariantCultureIgnoreCase)) && _refactoringContext.OldSignature.Outputs.Any((IVariable p) => p.OrgName.Equals(((IVariable)ivar).OrgName, StringComparison.InvariantCultureIgnoreCase))))
				{
					continue;
				}
				if (((IVariable)ivar).OrgName.ToUpperInvariant() == ((IBoxTreeBox)val2).BoxType.ToUpperInvariant() && (int)opCallType == 87)
				{
					((IBoxTreeBox)val2).OutputParams.AppendParam("   ", ((object)((IVariable)ivar).Type).ToString());
				}
				else
				{
					((IBoxTreeBox)val2).OutputParams.AppendParam(((IVariable)ivar).OrgName, ((object)((IVariable)ivar).Type).ToString());
				}
				if (num4 == -1 && ((object)((IVariable)ivar).Type).ToString() == SafetyTypes.stSAFEBOOL)
				{
					num4 = ((IBoxTreeBox)val2).OutputParams.Names.Length - 1;
				}
				if ((int)opCallType == 88)
				{
					if (((IVariable)ivar).HasAttribute("dataflow") && !flag13)
					{
						flag13 = true;
						((IBoxTreeBox)val2).Outputs.AppendOutputItem((IOperand)null);
						continue;
					}
					IOperand val8 = APEnvironment.CreateOperand();
					if (Options.Singleton.EmptyFBPins)
					{
						val8.OperandExpr = string.Empty;
					}
					Adapter.SetOperandEmptyPin(val8, string.Empty == NWLOptions.EmptyOperand);
					((IBoxTreeBox)val2).Outputs.AppendOutputItem(val8);
				}
				else if (!flag14)
				{
					IOperand val9 = APEnvironment.CreateOperand();
					if (Options.Singleton.EmptyFBPins)
					{
						val9.OperandExpr = string.Empty;
					}
					Adapter.SetOperandEmptyPin(val9, string.Empty == NWLOptions.EmptyOperand);
					((IBoxTreeBox)val2).Outputs.AppendOutputItem(val9);
				}
				else
				{
					flag14 = false;
				}
			}
		}
		if ((int)opCallType == 88 && ((IBoxTreeBox)val2).Outputs.List.Count() > 0 && !flag13)
		{
			((IBoxTreeBox)val2).Outputs.RemoveOutputItem(0);
			((IBoxTreeBox)val2).Outputs.InsertOutputItem(0, (IOperand)null);
		}
		IVariable[] allInputs = ((ISignature)val3).AllInputs;
		IVariable[] outputs = ((ISignature)val3).Outputs;
		if (allInputs.Length != 0 && allInputs[0].OrgName.ToUpperInvariant().Trim() == "EN")
		{
			flag7 = true;
		}
		if (outputs.Length != 0 && outputs[0].OrgName.ToUpperInvariant().Trim() == "ENO")
		{
			flag8 = true;
		}
		if (Ad.IsSafetyEditor)
		{
			if (num4 == -1)
			{
				num4 = 0;
			}
			else
			{
				((IBoxTreeBox)val2).Outputs.RemoveOutputItem(0);
				((IBoxTreeBox)val2).Outputs.InsertOutputItem(num4, (IOperand)null);
			}
		}
		goto IL_0abc;
		IL_0abc:
		if (val != null)
		{
			if (nWLCurrentSelection.TypeOfFocusedElement == 35184372088832L || nWLCurrentSelection.TypeOfFocusedElement == 17592186044416L || nWLCurrentSelection.TypeOfFocusedElement == 87960930222080L)
			{
				flag4 = false;
			}
			else
			{
				flag4 = true;
				flag5 = Common.GetEnByPropertyOrParam(val) && !flag7;
				flag6 = flag5 && Common.GetEnoByPropertyOrParam(val) && !flag8;
			}
		}
		bool bDoAddEn = false;
		bool bDoAddEno = false;
		if (flag)
		{
			bDoAddEn = (bDoAddEno = true);
		}
		else if (flag4 && nWLCurrentSelection.Parent is IBoxTreeParallel && val.BoxType.Equals("???", StringComparison.InvariantCultureIgnoreCase))
		{
			CheckEnEno(text, flag9, ref bDoAddEn, ref bDoAddEno);
		}
		else if (flag4)
		{
			bDoAddEn = flag5;
			bDoAddEno = flag6;
		}
		else
		{
			CheckEnEno(text, flag9, ref bDoAddEn, ref bDoAddEno);
		}
		if (flag9)
		{
			if ((int)((IBoxTreeBox)val2).CallType == 121)
			{
				if (bDoAddEno)
				{
					((IBoxTreeBox)val2).Outputs.AppendOutputItem(APEnvironment.CreateOperand());
				}
			}
			else
			{
				Common.GetBoxTypes((IBoxTreeBox)(object)val2, Guid.Empty, out var _, out var stOutputTypes);
				if (bDoAddEno)
				{
					((IBoxTreeBox)val2).Outputs.AppendOutputItem(APEnvironment.CreateOperand());
				}
				else
				{
					((IBoxTreeBox)val2).Outputs.InsertOutputItem(0, (IOperand)null);
				}
				for (int n = (Common.GetEnoByPropertyOrParam((IBoxTreeBox)(object)val2) ? 1 : 0); n < stOutputTypes.Length; n++)
				{
					((IBoxTreeBox)val2).OutputParams.AppendParam("", stOutputTypes[n]);
				}
			}
			if (bDoAddEn)
			{
				IBoxTreeOperand val10 = APEnvironment.CreateBoxTreeOperand();
				if (val10.Operand is IOperand2)
				{
					IOperand operand2 = val10.Operand;
					((IOperand2)((operand2 is IOperand2) ? operand2 : null)).Boolean = true;
				}
				((IBoxTreeBox)val2).InsertInputItem(0, (IBoxTree)(object)val10);
				((IBoxTreeBox)val2).InputParams.InsertParam(0, "EN", "BOOL");
			}
			if (bDoAddEno)
			{
				((IBoxTreeBox)val2).Outputs.InsertOutputItem(0, (IOperand)null);
				((IBoxTreeBox)val2).OutputParams.InsertParam(0, "ENO", "BOOL");
			}
		}
		else
		{
			if (bDoAddEn)
			{
				((IBoxTreeBox)val2).InsertInputItem(0, (IBoxTree)(object)APEnvironment.CreateBoxTreeOperand());
				((IBoxTreeBox)val2).InputParams.InsertParam(0, "EN", "BOOL");
			}
			if (bDoAddEno)
			{
				if (((IBoxTreeBox)val2).OutputParams.Names.Length != 0)
				{
					((IBoxTreeBox)val2).Outputs.InsertOutputItem(1, APEnvironment.CreateOperand());
				}
				else
				{
					((IBoxTreeBox)val2).Outputs.AppendOutputItem(APEnvironment.CreateOperand());
				}
				((IBoxTreeBox)val2).OutputParams.InsertParam(0, "ENO", "BOOL");
			}
		}
		if (val2 is IBoxTreeBox5)
		{
			((IBoxTreeBox5)((val2 is IBoxTreeBox5) ? val2 : null)).En = bDoAddEn;
			((IBoxTreeBox5)((val2 is IBoxTreeBox5) ? val2 : null)).Eno = bDoAddEno;
		}
		long result3 = InsertBox(nWLCurrentSelection, (IBoxTreeBox)(object)val2, position, num3, flag, bDragDropOperation: false, flag10, flag3);
		if ((int)_dmView != 2)
		{
			if (string.IsNullOrEmpty(LastAutoName))
			{
				if (flag2)
				{
					Select(PositionHelper.CombinePosition(NWLElementPosition.Combine(((INWLItem)((IBoxTreeBox)val2).Instance).Id, 0L), 0), 3);
					return result3;
				}
				Select(PositionHelper.CombinePosition(NWLElementPosition.Combine(((INWLItem)val2).Id, 105553116266496L), 0), 0);
				return result3;
			}
			if (((IBoxTreeBox)val2).Instance != null)
			{
				Select(PositionHelper.CombinePosition(NWLElementPosition.Combine(((INWLItem)((IBoxTreeBox)val2).Instance).Id, 0L), 0), 3);
				if (_gfxEdControl.FocusedCell is NWLTextCell nWLTextCell && nWLTextCell.Text == LastAutoName)
				{
					nWLTextCell.AutoTextPrepared = true;
					nWLTextCell.BeginEdit();
					_autoNameTextCell = nWLTextCell;
					if (_gfxEdControl.FocusedCell != null && _gfxEdControl.FocusedCell == nWLTextCell)
					{
						_gfxEdControl.Click += OnControlClick;
					}
				}
			}
		}
		return result3;
		IL_068f:
		((IBoxTreeBox)val2).Instance.OperandExpr = null;
		goto IL_069c;
	}

	internal void ToggleParallelMode(string[] arguments)
	{
		//IL_0035: Unknown result type (might be due to invalid IL or missing references)
		if (arguments == null)
		{
			return;
		}
		INWLImplementationObject implementationObject = GetImplementationObject(bToModify: false);
		if (implementationObject == null)
		{
			return;
		}
		NWLCurrentSelection nWLCurrentSelection = new NWLCurrentSelection(arguments, 0, implementationObject, bCloneNetwork: false);
		if (nWLCurrentSelection.IndexCurrentNetwork == -1)
		{
			return;
		}
		INWLItem obj = nWLCurrentSelection.SelectedItems[0];
		IBoxTreeParallel val = (IBoxTreeParallel)(object)((obj is IBoxTreeParallel) ? obj : null);
		if (val != null)
		{
			if ((int)val.Mode == 0)
			{
				val.Mode = (OperationMode)1;
			}
			else
			{
				val.Mode = (OperationMode)0;
			}
			PerformAction((IUndoableAction)(object)new ReplaceNetworkAction(this, nWLCurrentSelection.IndexCurrentNetwork, nWLCurrentSelection.CurrentNetwork));
		}
	}

	private void CheckEnEno(string stBoxType, bool bOperatorBox, ref bool bDoAddEn, ref bool bDoAddEno)
	{
		//IL_0018: Unknown result type (might be due to invalid IL or missing references)
		//IL_001e: Invalid comparison between Unknown and I4
		if (stBoxType == "MOVE")
		{
			bDoAddEn = (bDoAddEno = true);
		}
		else if ((int)_dmView == 0 && bOperatorBox)
		{
			switch (stBoxType)
			{
			case "NE":
			case "EQ":
			case "GE":
			case "GT":
			case "LE":
			case "LT":
				bDoAddEn = true;
				bDoAddEno = false;
				break;
			default:
				bDoAddEn = (bDoAddEno = true);
				break;
			}
		}
		else
		{
			bDoAddEn = (bDoAddEno = false);
		}
	}

	public void SetZoomFactor(float fZoomFactor)
	{
		_gfxEdControl.ZoomFactor = fZoomFactor;
	}

	public void SetZoomButtonVisible(bool bEnabled)
	{
		_gfxEdControl.ZoomButtonVisible = bEnabled;
	}

	internal void InsertInput(string[] arguments)
	{
		//IL_0101: Unknown result type (might be due to invalid IL or missing references)
		//IL_0120: Unknown result type (might be due to invalid IL or missing references)
		INWLImplementationObject implementationObject = GetImplementationObject(bToModify: false);
		if (implementationObject == null)
		{
			return;
		}
		NWLCurrentSelection nWLCurrentSelection = new NWLCurrentSelection(arguments, 0, implementationObject, bCloneNetwork: true);
		bool flag = nWLCurrentSelection.TypeOfFocusedElement == 105553116266496L;
		bool flag2 = false;
		if (nWLCurrentSelection.IndexCurrentNetwork == -1 || nWLCurrentSelection.WorkObject == null)
		{
			return;
		}
		IBoxTreeOperand val = APEnvironment.CreateBoxTreeOperand();
		object workObject = nWLCurrentSelection.WorkObject;
		IBoxTreeBox2 val2 = (IBoxTreeBox2)((workObject is IBoxTreeBox2) ? workObject : null);
		Tuple<string, string> tuple = null;
		if (_adapter.ContainsExtensibleInputs((IBoxTreeBox)(object)val2))
		{
			tuple = new Tuple<string, string>(((IBoxTreeBox)val2).InputParams.Names[((IBoxTreeBox)val2).InputItemList.Count() - 1], ((IBoxTreeBox)val2).InputParams.Types[((IBoxTreeBox)val2).InputItemList.Count() - 1]);
		}
		if (val2 != null && flag && val2.MaxInputPinCount > ((IBoxTreeBox)val2).InputItemList.Length)
		{
			((IBoxTreeBox)val2).AppendInputItem((IBoxTree)(object)val);
			if (tuple != null && val2 is IBoxTreeBox6)
			{
				((IBoxTreeBox)val2).InputParams.AppendParam(tuple.Item1, tuple.Item2);
				int num = ((IBoxTreeBox)val2).InputItemList.Count() - 1;
				IFlags2 val3 = ((IBoxTreeBox6)val2).InputFlags[num];
				_adapter.SetFlagExtensible((IFlags)(object)val3, bValue: true);
				((IBoxTreeBox6)val2).SetInputFlag(num, val3);
			}
			flag2 = true;
		}
		else
		{
			IBoxTree obj = nWLCurrentSelection.Parent;
			val2 = (IBoxTreeBox2)(object)((obj is IBoxTreeBox2) ? obj : null);
			if (val2 != null && val2.MaxInputPinCount > ((IBoxTreeBox)val2).InputItemList.Length)
			{
				((IBoxTreeBox)val2).InsertInputItem(nWLCurrentSelection.IndexInParent, (IBoxTree)(object)val);
				if (tuple != null)
				{
					((IBoxTreeBox)val2).InputParams.InsertParam(nWLCurrentSelection.IndexInParent, tuple.Item1, tuple.Item2);
				}
				flag2 = true;
			}
		}
		if (flag2)
		{
			PerformAction((IUndoableAction)(object)new ReplaceNetworkAction(this, nWLCurrentSelection.IndexCurrentNetwork, nWLCurrentSelection.CurrentNetwork));
			Select(PositionHelper.CombinePosition(NWLElementPosition.Combine(((INWLItem)val.Operand).Id, 0L), 0), val.Operand.OperandExpr.Length);
		}
	}

	internal void Negate(string[] arguments)
	{
		INWLImplementationObject implementationObject = GetImplementationObject(bToModify: false);
		if (implementationObject == null)
		{
			return;
		}
		NWLCurrentSelection nWLCurrentSelection = new NWLCurrentSelection(arguments, 0, implementationObject, bCloneNetwork: true);
		if (nWLCurrentSelection.IndexCurrentNetwork == -1 || nWLCurrentSelection.WorkObject == null)
		{
			return;
		}
		if (nWLCurrentSelection.WorkObject is IOperand)
		{
			object workObject = nWLCurrentSelection.WorkObject;
			IOperand val = (IOperand)((workObject is IOperand) ? workObject : null);
			val.Flags.Rtrig = false;
			val.Flags.Ftrig = false;
			IFlags flags = val.Flags;
			((IFlags2)((flags is IFlags2) ? flags : null)).Negation2 = !Common.IsNegated(val.Flags);
		}
		else if (Common.NewSemantics)
		{
			if (nWLCurrentSelection.WorkObject is IBoxTreeBox && nWLCurrentSelection.TypeOfFocusedElement == 35184372088832L)
			{
				object workObject2 = nWLCurrentSelection.WorkObject;
				IBoxTreeBox val2 = (IBoxTreeBox)((workObject2 is IBoxTreeBox) ? workObject2 : null);
				((IBoxTree)val2).Flags.Rtrig = false;
				((IBoxTree)val2).Flags.Ftrig = false;
				IFlags flags2 = ((IBoxTree)val2).Flags;
				((IFlags2)((flags2 is IFlags2) ? flags2 : null)).Negation2 = !Common.IsNegated(((IBoxTree)val2).Flags);
			}
			else if (nWLCurrentSelection.WorkObject is IBoxTreeOperand && (nWLCurrentSelection.TypeOfFocusedElement == 70368744177664L || nWLCurrentSelection.TypeOfFocusedElement == 105553116266496L))
			{
				object workObject3 = nWLCurrentSelection.WorkObject;
				IBoxTreeOperand val3 = (IBoxTreeOperand)((workObject3 is IBoxTreeOperand) ? workObject3 : null);
				((IBoxTree)val3).Flags.Rtrig = false;
				((IBoxTree)val3).Flags.Ftrig = false;
				IFlags flags3 = ((IBoxTree)val3).Flags;
				((IFlags2)((flags3 is IFlags2) ? flags3 : null)).Negation2 = !Common.IsNegated(((IBoxTree)val3).Flags);
			}
			else if (nWLCurrentSelection.Parent is IBoxTreeBox6)
			{
				IBoxTree obj = nWLCurrentSelection.Parent;
				IBoxTreeBox6 val4 = (IBoxTreeBox6)(object)((obj is IBoxTreeBox6) ? obj : null);
				int indexInParent = nWLCurrentSelection.IndexInParent;
				if (indexInParent < val4.InputFlags.Length)
				{
					IFlags2 val5 = val4.InputFlags[indexInParent];
					((IFlags)val5).Rtrig = false;
					((IFlags)val5).Ftrig = false;
					val5.Negation2 = !Common.IsNegated((IFlags)(object)val5);
					val4.SetInputFlag(indexInParent, val5);
				}
			}
			else if (nWLCurrentSelection.Parent is IBoxTreeAssign)
			{
				IBoxTree obj2 = nWLCurrentSelection.Parent;
				IBoxTreeAssign val6 = (IBoxTreeAssign)(object)((obj2 is IBoxTreeAssign) ? obj2 : null);
				IFlags flags4 = ((IBoxTree)val6).Flags;
				((IFlags2)((flags4 is IFlags2) ? flags4 : null)).Negation2 = !Common.IsNegated(((IBoxTree)val6).Flags);
			}
		}
		else
		{
			object workObject4 = nWLCurrentSelection.WorkObject;
			IBoxTree val7 = (IBoxTree)((workObject4 is IBoxTree) ? workObject4 : null);
			if (val7 != null)
			{
				val7.Flags.Rtrig = false;
				val7.Flags.Ftrig = false;
				IFlags flags5 = val7.Flags;
				_003F val8 = ((flags5 is IFlags2) ? flags5 : null);
				IFlags flags6 = val7.Flags;
				((IFlags2)val8).Negation2 = !((IFlags2)((flags6 is IFlags2) ? flags6 : null)).Negation2;
			}
		}
		PerformAction((IUndoableAction)(object)new ReplaceNetworkAction(this, nWLCurrentSelection.IndexCurrentNetwork, nWLCurrentSelection.CurrentNetwork));
		RestoreSelection(arguments);
	}

	internal void Trigger(string[] arguments)
	{
		//IL_00e9: Unknown result type (might be due to invalid IL or missing references)
		//IL_00ef: Expected O, but got Unknown
		INWLImplementationObject implementationObject = GetImplementationObject(bToModify: false);
		int num = Convert.ToInt32(arguments[0]);
		if (implementationObject == null)
		{
			return;
		}
		NWLCurrentSelection nWLCurrentSelection = new NWLCurrentSelection(arguments, 1, implementationObject, bCloneNetwork: true);
		if (nWLCurrentSelection.IndexCurrentNetwork == -1 || nWLCurrentSelection.WorkObject == null)
		{
			return;
		}
		IFlags2 val = null;
		IBoxTreeBox6 val2 = null;
		if (Common.NewSemantics && (nWLCurrentSelection.TypeOfFocusedElement == 17592186044416L || nWLCurrentSelection.TypeOfFocusedElement == 87960930222080L))
		{
			if (nWLCurrentSelection.TypeOfFocusedElement == 17592186044416L)
			{
				IBoxTree obj = nWLCurrentSelection.Parent;
				val2 = (IBoxTreeBox6)(object)((obj is IBoxTreeBox6) ? obj : null);
				if (val2 != null)
				{
					int indexInParent = nWLCurrentSelection.IndexInParent;
					if (indexInParent < ((IBoxTreeBox)val2).InputItemList.Length)
					{
						val = val2.InputFlags[indexInParent];
					}
				}
			}
			else if (nWLCurrentSelection.TypeOfFocusedElement == 87960930222080L && nWLCurrentSelection.Parent is IBoxTreeAssign && nWLCurrentSelection.Parent.Flags is IFlags2)
			{
				val = (IFlags2)nWLCurrentSelection.Parent.Flags;
			}
		}
		else
		{
			object workObject = nWLCurrentSelection.WorkObject;
			IBoxTree val3 = (IBoxTree)((workObject is IBoxTree) ? workObject : null);
			if (val3 != null)
			{
				IFlags flags = val3.Flags;
				val = (IFlags2)(object)((flags is IFlags2) ? flags : null);
			}
		}
		Debug.Assert(val != null);
		switch (num)
		{
		default:
			return;
		case 0:
			if (!((IFlags)val).Rtrig && !((IFlags)val).Ftrig)
			{
				return;
			}
			val.Reset = false;
			((IFlags)val).Rtrig = false;
			((IFlags)val).Ftrig = false;
			break;
		case 1:
			val.Reset = false;
			if (((IFlags)val).Rtrig)
			{
				((IFlags)val).Rtrig = false;
				((IFlags)val).Ftrig = true;
			}
			else if (((IFlags)val).Ftrig)
			{
				((IFlags)val).Rtrig = false;
				((IFlags)val).Ftrig = false;
			}
			else
			{
				((IFlags)val).Rtrig = true;
				((IFlags)val).Ftrig = false;
			}
			break;
		case 2:
			if (((IFlags)val).Rtrig && !((IFlags)val).Ftrig)
			{
				return;
			}
			val.Reset = false;
			((IFlags)val).Rtrig = true;
			((IFlags)val).Ftrig = false;
			break;
		case 3:
			if (!((IFlags)val).Rtrig && ((IFlags)val).Ftrig)
			{
				return;
			}
			val.Reset = false;
			((IFlags)val).Rtrig = false;
			((IFlags)val).Ftrig = true;
			break;
		}
		if (val2 != null)
		{
			val2.SetInputFlag(nWLCurrentSelection.IndexInParent, val);
		}
		PerformAction((IUndoableAction)(object)new ReplaceNetworkAction(this, nWLCurrentSelection.IndexCurrentNetwork, nWLCurrentSelection.CurrentNetwork));
		RestoreSelection(1, arguments);
	}

	internal void SetReset(string[] arguments)
	{
		INWLImplementationObject implementationObject = GetImplementationObject(bToModify: false);
		int num = Convert.ToInt32(arguments[0]);
		if (implementationObject == null)
		{
			return;
		}
		NWLCurrentSelection nWLCurrentSelection = new NWLCurrentSelection(arguments, 1, implementationObject, bCloneNetwork: true);
		if (nWLCurrentSelection.IndexCurrentNetwork == -1 || nWLCurrentSelection.WorkObject == null)
		{
			return;
		}
		object workObject = nWLCurrentSelection.WorkObject;
		IOperand val = (IOperand)((workObject is IOperand) ? workObject : null);
		if (val == null)
		{
			return;
		}
		IFlags flags = val.Flags;
		IFlags2 val2 = (IFlags2)(object)((flags is IFlags2) ? flags : null);
		Debug.Assert(val2 != null);
		switch (num)
		{
		default:
			return;
		case 0:
			if (!val2.Reset && !((IFlags)val2).Rtrig && !((IFlags)val2).Ftrig)
			{
				return;
			}
			val2.Reset = false;
			((IFlags)val2).Rtrig = false;
			((IFlags)val2).Ftrig = false;
			break;
		case 1:
			((IFlags)val2).Rtrig = false;
			((IFlags)val2).Ftrig = false;
			if (val2.Set2)
			{
				val2.Reset = true;
			}
			else if (val2.Reset)
			{
				val2.Reset = false;
			}
			else
			{
				val2.Set2 = true;
			}
			break;
		case 2:
			if (val2.Set2 && !((IFlags)val2).Rtrig && !((IFlags)val2).Ftrig)
			{
				return;
			}
			val2.Set2 = true;
			((IFlags)val2).Rtrig = false;
			((IFlags)val2).Ftrig = false;
			break;
		case 3:
			if (val2.Reset && !((IFlags)val2).Rtrig && !((IFlags)val2).Ftrig)
			{
				return;
			}
			val2.Reset = true;
			((IFlags)val2).Rtrig = false;
			((IFlags)val2).Ftrig = false;
			break;
		}
		PerformAction((IUndoableAction)(object)new ReplaceNetworkAction(this, nWLCurrentSelection.IndexCurrentNetwork, nWLCurrentSelection.CurrentNetwork));
		RestoreSelection(1, arguments);
	}

	internal void InsertAssign(string[] arguments)
	{
		//IL_00a8: Unknown result type (might be due to invalid IL or missing references)
		//IL_00ae: Invalid comparison between Unknown and I4
		//IL_0204: Unknown result type (might be due to invalid IL or missing references)
		//IL_0256: Unknown result type (might be due to invalid IL or missing references)
		//IL_025c: Invalid comparison between Unknown and I4
		bool flag = arguments[0] == "jump";
		bool flag2 = arguments[0] == "return";
		bool flag3 = arguments[0] == "set" || arguments[0] == "setLD";
		bool flag4 = arguments[0] == "reset" || arguments[0] == "resetLD";
		string text = (string.IsNullOrEmpty(arguments[1]) ? string.Empty : arguments[1]);
		bool flag5 = Common.ToPosition(arguments[2]) == Pos.Inside;
		INWLImplementationObject implementationObject = GetImplementationObject(bToModify: false);
		if (implementationObject == null)
		{
			return;
		}
		NWLCurrentSelection nWLCurrentSelection = new NWLCurrentSelection(arguments, 3, implementationObject, bCloneNetwork: true);
		if (nWLCurrentSelection.IndexCurrentNetwork == -1)
		{
			return;
		}
		if ((int)View != 2)
		{
			if (nWLCurrentSelection.TypeOfFocusedElement != 193514046488576L)
			{
				_ = nWLCurrentSelection.TypeOfFocusedElement;
				_ = 158329674399744L;
			}
			IBoxTreeAssign val = APEnvironment.CreateBoxTreeAssign();
			IOperand val2 = APEnvironment.CreateOperand();
			string type;
			if (arguments[0] == "assignLD" || arguments[0] == "setLD" || arguments[0] == "resetLD")
			{
				type = "BOOL";
				((IOperand2)((val2 is IOperand2) ? val2 : null)).Boolean = true;
			}
			else
			{
				type = "";
				((IOperand2)((val2 is IOperand2) ? val2 : null)).Boolean = false;
			}
			long positionType = 0L;
			if (flag2)
			{
				positionType = 52776558133248L;
			}
			IFlags flags = val2.Flags;
			IFlags2 val3 = (IFlags2)(object)((flags is IFlags2) ? flags : null);
			Debug.Assert(val3 != null);
			((IFlags)val3).Jump = flag;
			((IFlags)val3).Return = flag2;
			if (flag4)
			{
				val3.Reset = true;
			}
			else if (flag3)
			{
				val3.Set2 = true;
			}
			val2.Type = type;
			if (!string.IsNullOrEmpty(text))
			{
				val2.OperandExpr = text;
			}
			val.Outputs.AppendOutputItem(val2);
			if (nWLCurrentSelection.CurrentNetwork.NetworkItemCount == 0 || nWLCurrentSelection.TypeOfFocusedElement == 193514046488576L || nWLCurrentSelection.TypeOfFocusedElement == 158329674399744L || nWLCurrentSelection.Parent == null)
			{
				if (nWLCurrentSelection.CurrentNetwork.NetworkItemCount == 0)
				{
					if ((int)_dmView == 0)
					{
						IBoxTreeTerminator val4 = APEnvironment.CreateBoxTreeTerminator();
						((IBoxTree)val4).SetInputTree(0, (IBoxTree)null);
						val.RValue = (IBoxTree)(object)val4;
					}
					else
					{
						IBoxTreeOperand val5 = APEnvironment.CreateBoxTreeOperand();
						val5.Operand.Type = type;
						if (val5.Operand is IOperand2)
						{
							IOperand operand = val5.Operand;
							((IOperand2)((operand is IOperand2) ? operand : null)).Boolean = (int)View == 0;
						}
						val.RValue = (IBoxTree)(object)val5;
					}
					nWLCurrentSelection.CurrentNetwork.AppendTree((IBoxTree)(object)val);
				}
				else if (nWLCurrentSelection.TypeOfFocusedElement == 193514046488576L)
				{
					IBoxTree tree = nWLCurrentSelection.CurrentNetwork.GetTree(nWLCurrentSelection.IndexNetworkItem);
					val.RValue = tree;
					nWLCurrentSelection.CurrentNetwork.SetTree(nWLCurrentSelection.IndexNetworkItem, (IBoxTree)(object)val);
				}
				else if (nWLCurrentSelection.CurrentNetwork.GetTree(nWLCurrentSelection.IndexNetworkItem) is IBoxTreeAssign)
				{
					IBoxTree tree2 = nWLCurrentSelection.CurrentNetwork.GetTree(nWLCurrentSelection.IndexNetworkItem);
					((IBoxTreeAssign)((tree2 is IBoxTreeAssign) ? tree2 : null)).Outputs.AppendOutputItem(val2);
				}
				else
				{
					val.RValue = nWLCurrentSelection.CurrentNetwork.GetTree(nWLCurrentSelection.IndexNetworkItem);
					nWLCurrentSelection.CurrentNetwork.SetTree(nWLCurrentSelection.IndexNetworkItem, (IBoxTree)(object)val);
				}
			}
			else if (nWLCurrentSelection.WorkObject is IBoxTreeAssign)
			{
				object workObject = nWLCurrentSelection.WorkObject;
				((IBoxTreeAssign)((workObject is IBoxTreeAssign) ? workObject : null)).Outputs.AppendOutputItem(val2);
			}
			else if (nWLCurrentSelection.Parent is IBoxTreeAssign && nWLCurrentSelection.TypeOfFocusedElement == 87960930222080L)
			{
				IBoxTree obj = nWLCurrentSelection.Parent;
				((IBoxTreeAssign)((obj is IBoxTreeAssign) ? obj : null)).Outputs.AppendOutputItem(val2);
			}
			else if (nWLCurrentSelection.Parent is IBoxTreeParallel)
			{
				val.RValue = nWLCurrentSelection.CurrentNetwork.GetTree(nWLCurrentSelection.IndexNetworkItem);
				nWLCurrentSelection.CurrentNetwork.SetTree(nWLCurrentSelection.IndexNetworkItem, (IBoxTree)(object)val);
			}
			else
			{
				IBoxTree obj2 = nWLCurrentSelection.Parent;
				IBoxTreeBox val6 = (IBoxTreeBox)(object)((obj2 is IBoxTreeBox) ? obj2 : null);
				if (val6 != null && nWLCurrentSelection.WorkObject is IBoxTree)
				{
					_003F val7 = val;
					object workObject2 = nWLCurrentSelection.WorkObject;
					((IBoxTreeAssign)val7).RValue = (IBoxTree)((workObject2 is IBoxTree) ? workObject2 : null);
					Common.ReplaceBoxInput(val6, nWLCurrentSelection.IndexInParent, (IBoxTree)(object)val);
				}
				IBoxTree obj3 = nWLCurrentSelection.Parent;
				IBoxTreeAssign val8 = (IBoxTreeAssign)(object)((obj3 is IBoxTreeAssign) ? obj3 : null);
				if (val8 != null)
				{
					if (nWLCurrentSelection.WorkObject is IOperand)
					{
						val2 = APEnvironment.CreateOperand();
						IFlags flags2 = val2.Flags;
						val3 = (IFlags2)(object)((flags2 is IFlags2) ? flags2 : null);
						((IFlags)val3).Jump = flag;
						((IFlags)val3).Return = flag2;
						if (flag3)
						{
							val3.Set2 = true;
						}
						else if (flag4)
						{
							val3.Reset = true;
						}
						if (val8.Outputs != null && val8.Outputs.List != null && val8.Outputs.List.Length != 0)
						{
							val2.Type = val8.Outputs.List[0].Type;
						}
						if (!string.IsNullOrEmpty(text))
						{
							val2.OperandExpr = text;
						}
						if (flag5 && nWLCurrentSelection.IndexInParent <= val8.Outputs.List.Count())
						{
							val8.Outputs.RemoveOutputItem(nWLCurrentSelection.IndexInParent);
						}
						val8.Outputs.InsertOutputItem(nWLCurrentSelection.IndexInParent, val2);
					}
					else
					{
						_003F val9 = val;
						object workObject3 = nWLCurrentSelection.WorkObject;
						((IBoxTreeAssign)val9).RValue = (IBoxTree)((workObject3 is IBoxTree) ? workObject3 : null);
						val8.RValue = (IBoxTree)(object)val;
					}
				}
			}
			PerformAction((IUndoableAction)(object)new ReplaceNetworkAction(this, nWLCurrentSelection.IndexCurrentNetwork, nWLCurrentSelection.CurrentNetwork));
			if (!string.IsNullOrEmpty(text))
			{
				Select(PositionHelper.CombinePosition(NWLElementPosition.Combine(((INWLItem)val2).Id, 105553116266496L), 0), -1);
			}
			else
			{
				Select(PositionHelper.CombinePosition(NWLElementPosition.Combine(((INWLItem)val2).Id, positionType), 0), val2.OperandExpr.Length);
			}
			return;
		}
		INetwork currentNetwork = nWLCurrentSelection.CurrentNetwork;
		INetworkWithIL val10 = (INetworkWithIL)(object)((currentNetwork is INetworkWithIL) ? currentNetwork : null);
		if (val10 != null && val10.ILActive)
		{
			int num = nWLCurrentSelection.IndexInParent;
			if (num == -1 || num >= val10.ILLineCount)
			{
				num = val10.ILLineCount;
			}
			LList<IILStatement> lList = new LList<IILStatement>();
			IILStatement val11 = APEnvironment.CreateILStatement();
			((INWLItem)val11).Id = -1L;
			val11.Operand = APEnvironment.CreateOperand();
			val11.PostFix = "";
			val11.PreFix = "";
			if (flag)
			{
				val11.Operator = "JMP";
			}
			else if (flag2)
			{
				val11.Operator = "RET";
			}
			else
			{
				val11.Operator = "ST";
			}
			lList.Add(val11);
			PerformAction((IUndoableAction)(object)new InsertILLinesAction(this, nWLCurrentSelection.IndexCurrentNetwork, num, lList));
			SelectILLine(nWLCurrentSelection.IndexCurrentNetwork, ((INWLItem)val11).Id, bOpenForEdit: true);
		}
	}

	internal long InsertContact(string[] arguments, bool bParallel)
	{
		//IL_0047: Unknown result type (might be due to invalid IL or missing references)
		//IL_003c: Unknown result type (might be due to invalid IL or missing references)
		//IL_00cf: Unknown result type (might be due to invalid IL or missing references)
		//IL_00d5: Invalid comparison between Unknown and I4
		//IL_0665: Unknown result type (might be due to invalid IL or missing references)
		//IL_0761: Unknown result type (might be due to invalid IL or missing references)
		//IL_06b9: Unknown result type (might be due to invalid IL or missing references)
		//IL_0a5b: Unknown result type (might be due to invalid IL or missing references)
		//IL_09e1: Unknown result type (might be due to invalid IL or missing references)
		//IL_0355: Unknown result type (might be due to invalid IL or missing references)
		//IL_0546: Unknown result type (might be due to invalid IL or missing references)
		//IL_03fe: Unknown result type (might be due to invalid IL or missing references)
		//IL_0b30: Unknown result type (might be due to invalid IL or missing references)
		bool negation = Convert.ToInt32(arguments[0]) == 1;
		string text = (string.IsNullOrEmpty(arguments[1]) ? string.Empty : arguments[1]);
		Pos pos = Common.ToPosition(arguments[2]);
		bool flag = false;
		string text2;
		Operator callType;
		if (bParallel)
		{
			text2 = "OR";
			callType = (Operator)129;
		}
		else
		{
			text2 = "AND";
			callType = (Operator)127;
		}
		INWLImplementationObject implementationObject = GetImplementationObject(bToModify: false);
		if (implementationObject != null)
		{
			NWLCurrentSelection nWLCurrentSelection = new NWLCurrentSelection(arguments, 3, implementationObject, bCloneNetwork: true);
			if (nWLCurrentSelection.IndexCurrentNetwork == -1)
			{
				return -1L;
			}
			IBoxTreeOperand val = APEnvironment.CreateBoxTreeOperand();
			val.Operand.Type = "BOOL";
			flag = pos == Pos.Inside && _gfxEdControl.FocusedCell != null && _gfxEdControl.FocusedCell is NWLContactCell;
			if (val.Operand is IOperand2)
			{
				IOperand operand = val.Operand;
				((IOperand2)((operand is IOperand2) ? operand : null)).Boolean = (int)View == 0;
			}
			IFlags flags = ((IBoxTree)val).Flags;
			((IFlags2)((flags is IFlags2) ? flags : null)).Negation2 = negation;
			if (!string.IsNullOrEmpty(text))
			{
				val.Operand.OperandExpr = text;
			}
			if (nWLCurrentSelection.WorkObject is IBoxTreeDemux && pos == Pos.Left)
			{
				pos = Pos.Right;
			}
			else if (nWLCurrentSelection.TypeOfFocusedElement == 193514046488576L)
			{
				pos = Pos.Right;
			}
			else if (nWLCurrentSelection.WorkObject is IBoxTreeBox && nWLCurrentSelection.TypeOfFocusedElement == 35184372088832L && (pos == Pos.Left || pos == Pos.Inside))
			{
				pos = Pos.Right;
			}
			else if ((nWLCurrentSelection.WorkObject is IBoxTreeOperand || nWLCurrentSelection.WorkObject is IBoxTreeBox) && nWLCurrentSelection.TypeOfFocusedElement == 17592186044416L)
			{
				pos = Pos.Right;
			}
			else if (nWLCurrentSelection.WorkObject is IBoxTreeBox && nWLCurrentSelection.Parent is IBoxTreeAssign && pos == Pos.Left)
			{
				pos = Pos.Right;
			}
			else if (nWLCurrentSelection.WorkObject is IBoxTreeDemux && nWLCurrentSelection.TypeOfFocusedElement == 123145302310912L && pos == Pos.Inside)
			{
				pos = Pos.Right;
			}
			else if (nWLCurrentSelection.TypeOfFocusedElement == 158329674399744L)
			{
				pos = Pos.Right;
			}
			else if (nWLCurrentSelection.WorkObject is IBoxTreeTerminator && ((IBoxTreeTerminator)/*isinst with value type is only supported in some contexts*/).Input == null)
			{
				pos = Pos.Right;
			}
			else if (nWLCurrentSelection.WorkObject is IBoxTreeParallel && nWLCurrentSelection.TypeOfFocusedElement == 87960930222080L)
			{
				pos = Pos.Right;
			}
			else if (nWLCurrentSelection.WorkObject is IBoxTreeOperand && nWLCurrentSelection.TypeOfFocusedElement == 87960930222080L)
			{
				pos = Pos.Right;
			}
			BoxTreeRangeSelection boxTreeRangeSelection = new BoxTreeRangeSelection(nWLCurrentSelection);
			object workObject = nWLCurrentSelection.WorkObject;
			IBoxTreeParallel val2 = (IBoxTreeParallel)((workObject is IBoxTreeParallel) ? workObject : null);
			if (boxTreeRangeSelection.RangeParent != null && val2 == null && !flag)
			{
				IBoxTreeBox val3 = null;
				val3 = (IBoxTreeBox)((!(boxTreeRangeSelection.RangeParent is IBoxTreeAssign)) ? /*isinst with value type is only supported in some contexts*/: /*isinst with value type is only supported in some contexts*/);
				if (val3 != null)
				{
					string text3 = val3.BoxType.ToUpperInvariant().Trim();
					bool flag2 = false;
					if (val3 is IBoxTreeBox4)
					{
						flag2 = ((IBoxTreeBox4)((val3 is IBoxTreeBox4) ? val3 : null)).Ordinary;
					}
					if (!flag2 && (text3 == "AND" || text3 == "OR"))
					{
						IBoxTreeBox val4 = (IBoxTreeBox)(object)APEnvironment.CreateBoxTreeBox();
						val4.BoxType = text3;
						val4.CallType = val3.CallType;
						val4.Instance.OperandExpr = null;
						IBoxTree[] inputItemList = val3.InputItemList;
						IBoxTreeBox6 val5 = (IBoxTreeBox6)(object)((val3 is IBoxTreeBox6) ? val3 : null);
						IBoxTreeBox6 val6 = (IBoxTreeBox6)(object)((val4 is IBoxTreeBox6) ? val4 : null);
						for (int i = boxTreeRangeSelection.StartIndex; i <= boxTreeRangeSelection.EndIndex; i++)
						{
							val4.AppendInputItem(inputItemList[i]);
							if (val5 != null && val6 != null)
							{
								CopyFlags((IFlags)(object)val6.InputFlags[val6.InputFlags.Length - 1], (IFlags)(object)val5.InputFlags[boxTreeRangeSelection.StartIndex]);
							}
							val3.RemoveInputItem(boxTreeRangeSelection.StartIndex);
						}
						IBoxTreeBox val7 = (IBoxTreeBox)(object)APEnvironment.CreateBoxTreeBox();
						val7.BoxType = text2;
						val7.CallType = callType;
						val7.Instance.OperandExpr = null;
						if (pos == Pos.Right || pos == Pos.Down)
						{
							val7.AppendInputItem((IBoxTree)(object)val4);
							val7.AppendInputItem((IBoxTree)(object)val);
						}
						else
						{
							val7.AppendInputItem((IBoxTree)(object)val);
							val7.AppendInputItem((IBoxTree)(object)val4);
						}
						val3.InsertInputItem(boxTreeRangeSelection.StartIndex, (IBoxTree)(object)val7);
						NormalizeBoxTree(nWLCurrentSelection.CurrentNetwork.GetTree(nWLCurrentSelection.IndexNetworkItem));
						PerformAction((IUndoableAction)(object)new ReplaceNetworkAction(this, nWLCurrentSelection.IndexCurrentNetwork, nWLCurrentSelection.CurrentNetwork));
						if (!string.IsNullOrEmpty(text))
						{
							Select(PositionHelper.CombinePosition(NWLElementPosition.Combine(((INWLItem)val).Id, 105553116266496L), 0), -1);
						}
						else
						{
							Select(PositionHelper.CombinePosition(NWLElementPosition.Combine(((INWLItem)val.Operand).Id, 0L), 0), val.Operand.OperandExpr.Length);
						}
						return ((INWLItem)val).Id;
					}
					if (bParallel && nWLCurrentSelection.TypeOfFocusedElement == 87960930222080L)
					{
						IBoxTree val8 = null;
						INWLElementExplorer obj = APEnvironment.CreateElementExplorer();
						obj.Find(((INWLItem)val3).Id, nWLCurrentSelection.CurrentNetwork);
						INWLItem obj2 = obj.Parent;
						val8 = (IBoxTree)(object)((obj2 is IBoxTree) ? obj2 : null);
						if (val8 != null)
						{
							IBoxTreeBox val7 = (IBoxTreeBox)(object)APEnvironment.CreateBoxTreeBox();
							val7.BoxType = text2;
							val7.CallType = callType;
							val7.Instance.OperandExpr = null;
							if (pos == Pos.Down)
							{
								val7.AppendInputItem((IBoxTree)(object)val3);
								val7.AppendInputItem((IBoxTree)(object)val);
							}
							else
							{
								val7.AppendInputItem((IBoxTree)(object)val);
								val7.AppendInputItem((IBoxTree)(object)val3);
							}
							val8.SetInputTree(0, (IBoxTree)(object)val7);
							NormalizeBoxTree(nWLCurrentSelection.CurrentNetwork.GetTree(nWLCurrentSelection.IndexNetworkItem));
							PerformAction((IUndoableAction)(object)new ReplaceNetworkAction(this, nWLCurrentSelection.IndexCurrentNetwork, nWLCurrentSelection.CurrentNetwork));
							if (!string.IsNullOrEmpty(text))
							{
								Select(PositionHelper.CombinePosition(NWLElementPosition.Combine(((INWLItem)val).Id, 105553116266496L), 0), -1);
							}
							else
							{
								Select(PositionHelper.CombinePosition(NWLElementPosition.Combine(((INWLItem)val.Operand).Id, 0L), 0), val.Operand.OperandExpr.Length);
							}
							return ((INWLItem)val).Id;
						}
					}
				}
			}
			object workObject2 = nWLCurrentSelection.WorkObject;
			IBoxTree val9 = (IBoxTree)((workObject2 is IBoxTree) ? workObject2 : null);
			if (val9 == null && nWLCurrentSelection.WorkObject is IOperand)
			{
				IBoxTreeOperand val10 = null;
				if (nWLCurrentSelection.Parent is IBoxTreeBox)
				{
					IBoxTree[] inputItemList2 = ((IBoxTreeBox)nWLCurrentSelection.Parent).InputItemList;
					if (nWLCurrentSelection.IndexInParent >= 0 && nWLCurrentSelection.IndexInParent < inputItemList2.Length)
					{
						IBoxTree obj3 = inputItemList2[nWLCurrentSelection.IndexInParent];
						val10 = (IBoxTreeOperand)(object)((obj3 is IBoxTreeOperand) ? obj3 : null);
					}
				}
				else if (nWLCurrentSelection.Parent is IBoxTreeAssign && nWLCurrentSelection.IndexInParent == 0)
				{
					IBoxTree rValue = ((IBoxTreeAssign)nWLCurrentSelection.Parent).RValue;
					val10 = (IBoxTreeOperand)(object)((rValue is IBoxTreeOperand) ? rValue : null);
				}
				else if (nWLCurrentSelection.Parent == null)
				{
					IBoxTree tree = nWLCurrentSelection.CurrentNetwork.GetTree(nWLCurrentSelection.IndexNetworkItem);
					val10 = (IBoxTreeOperand)(object)((tree is IBoxTreeOperand) ? tree : null);
				}
				if (val10 != null && val10.Operand == nWLCurrentSelection.WorkObject)
				{
					val9 = (IBoxTree)(object)val10;
				}
			}
			if (nWLCurrentSelection.WorkObject == null)
			{
				if (nWLCurrentSelection.CurrentNetwork.NetworkItemCount == 0 || nWLCurrentSelection.CurrentNetwork.GetTree(nWLCurrentSelection.CurrentNetwork.NetworkItemCount - 1) == null)
				{
					nWLCurrentSelection.CurrentNetwork.AppendTree((IBoxTree)(object)val);
				}
				else
				{
					IBoxTreeBox val7 = (IBoxTreeBox)(object)APEnvironment.CreateBoxTreeBox();
					val7.BoxType = text2;
					val7.CallType = callType;
					val7.Instance.OperandExpr = null;
					int num = nWLCurrentSelection.CurrentNetwork.NetworkItemCount - 1;
					IBoxTree tree2 = nWLCurrentSelection.CurrentNetwork.GetTree(num);
					IBoxTreeAssign val11 = (IBoxTreeAssign)(object)((tree2 is IBoxTreeAssign) ? tree2 : null);
					if (val11 != null)
					{
						val7.AppendInputItem(val11.RValue);
						val7.AppendInputItem((IBoxTree)(object)val);
						val11.RValue = (IBoxTree)(object)val7;
					}
					else
					{
						val7.AppendInputItem(nWLCurrentSelection.CurrentNetwork.GetTree(num));
						val7.AppendInputItem((IBoxTree)(object)val);
						nWLCurrentSelection.CurrentNetwork.SetTree(num, (IBoxTree)(object)val7);
					}
				}
			}
			else if (val9 != null)
			{
				IBoxTree obj4 = nWLCurrentSelection.Parent;
				IBoxTreeBox val12 = (IBoxTreeBox)(object)((obj4 is IBoxTreeBox) ? obj4 : null);
				IBoxTree obj5 = nWLCurrentSelection.Parent;
				IBoxTreeDemux val13 = (IBoxTreeDemux)(object)((obj5 is IBoxTreeDemux) ? obj5 : null);
				if (val2 != null)
				{
					if (nWLCurrentSelection.TypeOfFocusedElement == 140737488355328L)
					{
						if (val2.Input == null)
						{
							((IBoxTree)val2).SetInputTree(0, (IBoxTree)(object)val);
						}
						else if (!(val2.Input is IBoxTreeOperand))
						{
						}
					}
					else if (nWLCurrentSelection.TypeOfFocusedElement == 87960930222080L)
					{
						IBoxTreeBox val14 = (IBoxTreeBox)(object)APEnvironment.CreateBoxTreeBox();
						val14.BoxType = "AND";
						val14.CallType = (Operator)127;
						val14.Instance.OperandExpr = null;
						val14.AppendInputItem((IBoxTree)(object)val2);
						val14.AppendInputItem((IBoxTree)(object)val);
						if (nWLCurrentSelection.Parent != null)
						{
							nWLCurrentSelection.Parent.SetInputTree(0, (IBoxTree)(object)val14);
						}
						else
						{
							nWLCurrentSelection.CurrentNetwork.SetTree(nWLCurrentSelection.IndexNetworkItem, (IBoxTree)(object)val14);
						}
					}
				}
				else if (flag)
				{
					if (val12 == null && nWLCurrentSelection.Parent is IBoxTreeAssign)
					{
						IBoxTree obj6 = nWLCurrentSelection.Parent;
						((IBoxTreeAssign)((obj6 is IBoxTreeAssign) ? obj6 : null)).RValue = (IBoxTree)(object)val;
					}
					else if (val12 == null && val13 != null)
					{
						((IBoxTree)val13).SetInputTree(0, (IBoxTree)(object)val);
					}
					else if (val12 != null)
					{
						Common.ReplaceBoxInput(val12, nWLCurrentSelection.IndexInParent, (IBoxTree)(object)val);
					}
					else
					{
						nWLCurrentSelection.CurrentNetwork.SetTree(nWLCurrentSelection.IndexInParent, (IBoxTree)(object)val);
					}
				}
				else if (val12 != null && val12.BoxType.ToUpperInvariant().Trim() == text2)
				{
					if (pos == Pos.Right)
					{
						val12.InsertInputItem(nWLCurrentSelection.IndexInParent + 1, (IBoxTree)(object)val);
					}
					else
					{
						val12.InsertInputItem(nWLCurrentSelection.IndexInParent, (IBoxTree)(object)val);
					}
				}
				else if (val13 != null)
				{
					if (nWLCurrentSelection.WorkObject is IBoxTreeTerminator)
					{
						((IBoxTree)val13).SetInputTree(0, (IBoxTree)(object)val);
					}
					else
					{
						IBoxTreeBox val7 = (IBoxTreeBox)(object)APEnvironment.CreateBoxTreeBox();
						val7.BoxType = text2;
						val7.CallType = callType;
						val7.Instance.OperandExpr = null;
						if (pos == Pos.Right || pos == Pos.Down)
						{
							val7.AppendInputItem(val9);
							val7.AppendInputItem((IBoxTree)(object)val);
						}
						else
						{
							val7.AppendInputItem((IBoxTree)(object)val);
							val7.AppendInputItem(val9);
						}
						((IBoxTree)val13).SetInputTree(0, (IBoxTree)(object)val7);
					}
				}
				else if (val9 is IBoxTreeAssign)
				{
					object workObject3 = nWLCurrentSelection.WorkObject;
					IBoxTreeAssign val15 = (IBoxTreeAssign)((workObject3 is IBoxTreeAssign) ? workObject3 : null);
					IBoxTreeBox val7 = (IBoxTreeBox)(object)APEnvironment.CreateBoxTreeBox();
					val7.BoxType = text2;
					val7.CallType = callType;
					val7.Instance.OperandExpr = null;
					val7.AppendInputItem(val15.RValue);
					val7.AppendInputItem((IBoxTree)(object)val);
					val15.RValue = (IBoxTree)(object)val7;
				}
				else if (val12 != null && val9 is IBoxTreeOperand && string.IsNullOrEmpty(((IBoxTreeOperand)((val9 is IBoxTreeOperand) ? val9 : null)).Operand.OperandExpr))
				{
					Common.ReplaceBoxInput(val12, nWLCurrentSelection.IndexInParent, (IBoxTree)(object)val);
				}
				else if (val9 is IBoxTreeTerminator)
				{
					nWLCurrentSelection.Parent.SetInputTree(nWLCurrentSelection.IndexInParent, (IBoxTree)(object)val);
				}
				else if (val9 is IBoxTreeParallel && nWLCurrentSelection.TypeOfFocusedElement == 140737488355328L)
				{
					((val9 is IBoxTreeParallel) ? val9 : null).SetInputTree(0, (IBoxTree)(object)val);
				}
				else
				{
					IBoxTreeBox val7 = (IBoxTreeBox)(object)APEnvironment.CreateBoxTreeBox();
					val7.BoxType = text2;
					val7.CallType = callType;
					val7.Instance.OperandExpr = null;
					if (pos == Pos.Right || pos == Pos.Down)
					{
						val7.AppendInputItem(val9);
						val7.AppendInputItem((IBoxTree)(object)val);
					}
					else
					{
						val7.AppendInputItem((IBoxTree)(object)val);
						val7.AppendInputItem(val9);
					}
					if (nWLCurrentSelection.Parent == null)
					{
						nWLCurrentSelection.CurrentNetwork.InsertTree(nWLCurrentSelection.IndexNetworkItem, (IBoxTree)(object)val7);
						nWLCurrentSelection.CurrentNetwork.RemoveNetworkItem(nWLCurrentSelection.IndexNetworkItem + 1);
					}
					else if (val12 != null)
					{
						Common.ReplaceBoxInput(val12, nWLCurrentSelection.IndexInParent, (IBoxTree)(object)val7);
					}
					else if (nWLCurrentSelection.Parent is IBoxTreeParallel)
					{
						IBoxTree obj7 = nWLCurrentSelection.Parent;
						IBoxTreeParallel val16 = (IBoxTreeParallel)(object)((obj7 is IBoxTreeParallel) ? obj7 : null);
						int indexInParent = nWLCurrentSelection.IndexInParent;
						if (indexInParent == -1)
						{
							((IBoxTree)val16).SetInputTree(0, (IBoxTree)(object)val7);
						}
						else
						{
							val16.Set(indexInParent, (IBoxTree)(object)val7);
						}
					}
					else
					{
						IBoxTree obj8 = nWLCurrentSelection.Parent;
						IBoxTreeAssign val17 = (IBoxTreeAssign)(object)((obj8 is IBoxTreeAssign) ? obj8 : null);
						if (val17 != null)
						{
							val17.RValue = (IBoxTree)(object)val7;
						}
					}
				}
			}
			if (nWLCurrentSelection.IndexNetworkItem != -1)
			{
				NormalizeBoxTree(nWLCurrentSelection.CurrentNetwork.GetTree(nWLCurrentSelection.IndexNetworkItem));
			}
			PerformAction((IUndoableAction)(object)new ReplaceNetworkAction(this, nWLCurrentSelection.IndexCurrentNetwork, nWLCurrentSelection.CurrentNetwork));
			if (!string.IsNullOrEmpty(text))
			{
				Select(PositionHelper.CombinePosition(NWLElementPosition.Combine(((INWLItem)val).Id, 105553116266496L), 0), -1);
			}
			else
			{
				Select(PositionHelper.CombinePosition(NWLElementPosition.Combine(((INWLItem)val.Operand).Id, 0L), 0), val.Operand.OperandExpr.Length);
			}
			return ((INWLItem)val).Id;
		}
		return -1L;
	}

	internal void InsertLabel(string[] arguments)
	{
		INWLImplementationObject implementationObject = GetImplementationObject(bToModify: false);
		if (implementationObject != null)
		{
			NWLCurrentSelection nWLCurrentSelection = new NWLCurrentSelection(arguments, 0, implementationObject, bCloneNetwork: true);
			if (nWLCurrentSelection.CurrentNetwork != null && nWLCurrentSelection.CurrentNetwork.Label.Length == 0)
			{
				PerformAction((IUndoableAction)(object)new ChangeTextAction(this, nWLCurrentSelection.IndexCurrentNetwork, ((INWLItem)nWLCurrentSelection.CurrentNetwork).Id, NWLTextType.Label, "Label"));
				Select(PositionHelper.CombinePosition(NWLElementPosition.Combine(((INWLItem)nWLCurrentSelection.CurrentNetwork).Id, 35184372088832L), 0), 5);
			}
		}
	}

	internal void InsertBranch(string[] arguments)
	{
		//IL_01c4: Unknown result type (might be due to invalid IL or missing references)
		//IL_01ca: Invalid comparison between Unknown and I4
		//IL_026b: Unknown result type (might be due to invalid IL or missing references)
		//IL_0271: Invalid comparison between Unknown and I4
		INWLImplementationObject implementationObject = GetImplementationObject(bToModify: false);
		if (implementationObject == null)
		{
			return;
		}
		NWLCurrentSelection nWLCurrentSelection = new NWLCurrentSelection(arguments, 1, implementationObject, bCloneNetwork: true);
		if (nWLCurrentSelection.IndexCurrentNetwork == -1 || nWLCurrentSelection.WorkObject == null)
		{
			return;
		}
		object workObject = nWLCurrentSelection.WorkObject;
		IBoxTree val = (IBoxTree)((workObject is IBoxTree) ? workObject : null);
		object workObject2 = nWLCurrentSelection.WorkObject;
		IOperand val2 = (IOperand)((workObject2 is IOperand) ? workObject2 : null);
		IBoxTree val3 = nWLCurrentSelection.Parent;
		int num = nWLCurrentSelection.IndexInParent;
		if (nWLCurrentSelection.WorkObject is IBoxTreeOperand && nWLCurrentSelection.TypeOfFocusedElement == 105553116266496L)
		{
			IBoxTreeBox val4 = (IBoxTreeBox)(object)((val3 is IBoxTreeBox) ? val3 : null);
			if (val4 == null || !(val4.BoxType.ToUpperInvariant().Trim() == "AND") || num <= 0)
			{
				return;
			}
			IBoxTree[] inputItemList = val4.InputItemList;
			IBoxTreeBox val5 = (IBoxTreeBox)(object)APEnvironment.CreateBoxTreeBox();
			val5.BoxType = "AND";
			for (int i = 0; i < num; i++)
			{
				val5.AppendInputItem(inputItemList[i]);
				val4.RemoveInputItem(0);
			}
			val = (IBoxTree)(object)val5;
			val4.InsertInputItem(0, (IBoxTree)(object)val5);
			num = 0;
		}
		if (val == null && (val2 == null || !(val3 is IBoxTreeBox)))
		{
			return;
		}
		INWLImplementationObject implementationObject2 = GetImplementationObject(bToModify: true);
		if (implementationObject2 == null)
		{
			return;
		}
		string operandExpr = "???";
		string operandExpr2 = implementationObject2.GetNextBranchCounter().ToString("_B0000");
		IBoxTree val6 = null;
		IBoxTreeAssign val8;
		IOperand val7;
		if (val != null)
		{
			val7 = APEnvironment.CreateOperand();
			val7.OperandExpr = operandExpr2;
			val8 = APEnvironment.CreateBoxTreeAssign();
			val8.Outputs.AppendOutputItem(val7);
			val8.RValue = val;
			val6 = nWLCurrentSelection.CurrentNetwork.GetTree(nWLCurrentSelection.IndexNetworkItem);
			nWLCurrentSelection.CurrentNetwork.InsertTree(nWLCurrentSelection.IndexNetworkItem, (IBoxTree)(object)val8);
			nWLCurrentSelection.CurrentNetwork.RemoveNetworkItem(nWLCurrentSelection.IndexNetworkItem + 1);
		}
		else
		{
			operandExpr = val2.OperandExpr;
			val2.OperandExpr = operandExpr2;
		}
		int j = nWLCurrentSelection.IndexNetworkItem + 1;
		if ((int)_dmView == 1)
		{
			for (; j < nWLCurrentSelection.CurrentNetwork.NetworkItemCount && nWLCurrentSelection.CurrentNetwork.GetSplitPoint(j) == null; j++)
			{
			}
		}
		val7 = APEnvironment.CreateOperand();
		val7.OperandExpr = operandExpr2;
		nWLCurrentSelection.CurrentNetwork.InsertSplitPoint(j, val7);
		IBoxTreeOperand val9 = APEnvironment.CreateBoxTreeOperand();
		val9.Operand.OperandExpr = operandExpr2;
		if (val != null && val3 != null)
		{
			IBoxTreeBox val10 = (IBoxTreeBox)(object)((val3 is IBoxTreeBox) ? val3 : null);
			if (val10 != null)
			{
				Common.ReplaceBoxInput(val10, num, (IBoxTree)(object)val9);
			}
			else
			{
				IBoxTreeAssign val11 = (IBoxTreeAssign)(object)((val3 is IBoxTreeAssign) ? val3 : null);
				if (val11 != null)
				{
					val11.RValue = (IBoxTree)(object)val9;
				}
				else
				{
					Debug.Assert(condition: false, "No parent found");
				}
			}
		}
		if ((int)_dmView == 1)
		{
			for (; j < nWLCurrentSelection.CurrentNetwork.NetworkItemCount && nWLCurrentSelection.CurrentNetwork.GetTree(j) == null; j++)
			{
			}
			for (; j < nWLCurrentSelection.CurrentNetwork.NetworkItemCount && nWLCurrentSelection.CurrentNetwork.GetTree(j) != null; j++)
			{
			}
		}
		else
		{
			j++;
		}
		if (val6 != null && val3 != null)
		{
			nWLCurrentSelection.CurrentNetwork.InsertTree(j, val6);
			j++;
		}
		val8 = APEnvironment.CreateBoxTreeAssign();
		val9 = APEnvironment.CreateBoxTreeOperand();
		val9.Operand.OperandExpr = operandExpr2;
		val7 = APEnvironment.CreateOperand();
		if (val2 != null)
		{
			val7.OperandExpr = operandExpr;
		}
		val8.Outputs.AppendOutputItem(val7);
		val8.RValue = (IBoxTree)(object)val9;
		nWLCurrentSelection.CurrentNetwork.InsertTree(j, (IBoxTree)(object)val8);
		SortBranches(nWLCurrentSelection.CurrentNetwork);
		PerformAction((IUndoableAction)(object)new ReplaceNetworkAction(this, nWLCurrentSelection.IndexCurrentNetwork, nWLCurrentSelection.CurrentNetwork));
	}

	internal long InsertParallel(string[] arguments)
	{
		//IL_03e6: Unknown result type (might be due to invalid IL or missing references)
		//IL_0672: Unknown result type (might be due to invalid IL or missing references)
		INWLImplementationObject implementationObject = GetImplementationObject(bToModify: false);
		if (implementationObject != null)
		{
			NWLCurrentSelection nWLCurrentSelection = new NWLCurrentSelection(arguments, 3, implementationObject, bCloneNetwork: true);
			if (nWLCurrentSelection.IndexCurrentNetwork == -1)
			{
				return -1L;
			}
			bool negation = Convert.ToInt32(arguments[0]) == 1;
			IBoxTree val = null;
			if (arguments.Length == 8 && arguments[7] == "EmptyBox")
			{
				IBoxTreeBox val2 = (IBoxTreeBox)(object)APEnvironment.CreateBoxTreeBox();
				val2.BoxType = "???";
				val2.Instance.OperandExpr = "???";
				val = (IBoxTree)(object)val2;
				val2.CallType = (Operator)88;
				int num = 2;
				for (int i = 0; i < num; i++)
				{
					IBoxTreeOperand val3 = APEnvironment.CreateBoxTreeOperand();
					if (Options.Singleton.EmptyFBPins)
					{
						val3.Operand.OperandExpr = string.Empty;
					}
					val2.AppendInputItem((IBoxTree)(object)val3);
				}
				val2.Outputs.AppendOutputItem((IOperand)null);
				val2.OutputParams.AppendParam("", "BOOL");
				((IBoxTree)val2).SetInputTree(0, (IBoxTree)(object)APEnvironment.CreateBoxTreeTerminator());
			}
			else
			{
				IBoxTreeOperand val4 = APEnvironment.CreateBoxTreeOperand();
				val4.Operand.OperandExpr = "???";
				val4.Operand.Type = "BOOL";
				if (((IBoxTree)val4).Flags is IFlags2)
				{
					IFlags flags = ((IBoxTree)val4).Flags;
					((IFlags2)((flags is IFlags2) ? flags : null)).Negation2 = negation;
				}
				val = (IBoxTree)(object)val4;
			}
			Pos pos = Common.ToPosition(arguments[2]);
			if (nWLCurrentSelection.WorkObject is IBoxTreeBox)
			{
				object workObject = nWLCurrentSelection.WorkObject;
				IBoxTreeBox val5 = (IBoxTreeBox)((workObject is IBoxTreeBox) ? workObject : null);
				if (val5.InputItemList.Length != 0)
				{
					IBoxTree val6 = val5.InputItemList[0];
					IBoxTree val7 = nWLCurrentSelection.Parent;
					if (val6 != null)
					{
						IBoxTreeParallel val8 = APEnvironment.CreateBoxTreeParallel();
						val8.Mode = (OperationMode)1;
						IBoxTreeTerminator val9 = APEnvironment.CreateBoxTreeTerminator();
						((IBoxTree)val9).SetInputTree(0, (IBoxTree)null);
						((IBoxTree)val5).SetInputTree(0, (IBoxTree)(object)val9);
						if (pos == Pos.Up)
						{
							val8.Append(val);
							val8.Append((IBoxTree)(object)val5);
						}
						else
						{
							val8.Append((IBoxTree)(object)val5);
							val8.Append(val);
						}
						((IBoxTree)val8).SetInputTree(0, val6);
						if (val7 is IBoxTreeAssign)
						{
							((val7 is IBoxTreeAssign) ? val7 : null).SetInputTree(0, (IBoxTree)(object)val8);
						}
						else if (val7 is IBoxTreeBox)
						{
							BoxTreeRangeSelection boxTreeRangeSelection = new BoxTreeRangeSelection(nWLCurrentSelection);
							if (boxTreeRangeSelection.RangeParent != null && boxTreeRangeSelection.RangeParent is IBoxTreeBox)
							{
								IBoxTree rangeParent = boxTreeRangeSelection.RangeParent;
								IBoxTreeBox val10 = (IBoxTreeBox)(object)((rangeParent is IBoxTreeBox) ? rangeParent : null);
								if (val10.BoxType.ToUpperInvariant().Trim() == "AND")
								{
									((IBoxTree)val10).SetInputTree(boxTreeRangeSelection.StartIndex, (IBoxTree)(object)val8);
								}
								else
								{
									((IBoxTree)val10).SetInputTree(boxTreeRangeSelection.StartIndex, (IBoxTree)(object)val8);
								}
							}
						}
						else if (val7 is IBoxTreeDemux)
						{
							((val7 is IBoxTreeDemux) ? val7 : null).SetInputTree(0, (IBoxTree)(object)val8);
						}
						else if (val7 is IBoxTreeParallel)
						{
							IBoxTreeParallel val11 = (IBoxTreeParallel)(object)((val7 is IBoxTreeParallel) ? val7 : null);
							if (nWLCurrentSelection.IndexInParent == -1)
							{
								((IBoxTree)val11).SetInputTree(-1, (IBoxTree)(object)val8);
							}
							else
							{
								val11.Set(nWLCurrentSelection.IndexInParent, (IBoxTree)(object)val8);
							}
						}
						else if (val7 == null)
						{
							nWLCurrentSelection.CurrentNetwork.SetTree(nWLCurrentSelection.IndexNetworkItem, (IBoxTree)(object)val8);
						}
						PerformAction((IUndoableAction)(object)new ReplaceNetworkAction(this, nWLCurrentSelection.IndexCurrentNetwork, nWLCurrentSelection.CurrentNetwork));
						Select(PositionHelper.CombinePosition(NWLElementPosition.Combine(((INWLItem)val).Id, 105553116266496L), 0), -1);
					}
				}
			}
			else if (nWLCurrentSelection.WorkObject is IBoxTreeOperand)
			{
				IBoxTree obj = nWLCurrentSelection.Parent;
				IBoxTreeBox val12 = (IBoxTreeBox)(object)((obj is IBoxTreeBox) ? obj : null);
				int indexInParent = nWLCurrentSelection.IndexInParent;
				object workObject2 = nWLCurrentSelection.WorkObject;
				IBoxTreeParallel val13 = (IBoxTreeParallel)((workObject2 is IBoxTreeParallel) ? workObject2 : null);
				BoxTreeRangeSelection boxTreeRangeSelection2 = new BoxTreeRangeSelection(nWLCurrentSelection);
				if (boxTreeRangeSelection2.RangeParent != null && val13 == null && boxTreeRangeSelection2.StartIndex != boxTreeRangeSelection2.EndIndex)
				{
					val12 = (IBoxTreeBox)((!(boxTreeRangeSelection2.RangeParent is IBoxTreeAssign)) ? /*isinst with value type is only supported in some contexts*/: /*isinst with value type is only supported in some contexts*/);
					if (val12 != null)
					{
						indexInParent = boxTreeRangeSelection2.StartIndex;
						IBoxTreeBox val14 = (IBoxTreeBox)(object)APEnvironment.CreateBoxTreeBox();
						val14.BoxType = val12.BoxType;
						val14.CallType = val12.CallType;
						val14.Instance.OperandExpr = null;
						IBoxTree[] inputItemList = val12.InputItemList;
						IBoxTreeBox6 val15 = (IBoxTreeBox6)(object)((val12 is IBoxTreeBox6) ? val12 : null);
						IBoxTreeBox6 val16 = (IBoxTreeBox6)(object)((val14 is IBoxTreeBox6) ? val14 : null);
						for (int j = boxTreeRangeSelection2.StartIndex; j <= boxTreeRangeSelection2.EndIndex; j++)
						{
							val14.AppendInputItem(inputItemList[j]);
							if (val15 != null && val16 != null)
							{
								CopyFlags((IFlags)(object)val16.InputFlags[val16.InputFlags.Length - 1], (IFlags)(object)val15.InputFlags[boxTreeRangeSelection2.StartIndex]);
							}
							val12.RemoveInputItem(boxTreeRangeSelection2.StartIndex);
						}
						IBoxTreeBox val17 = (IBoxTreeBox)(object)APEnvironment.CreateBoxTreeBox();
						val17.BoxType = "AND";
						val17.CallType = (Operator)127;
						val17.Instance.OperandExpr = null;
						for (int k = 0; k < indexInParent; k++)
						{
							val17.AppendInputItem(val12.InputItemList[k]);
						}
						IBoxTreeParallel val18 = APEnvironment.CreateBoxTreeParallel();
						val18.Mode = (OperationMode)0;
						((IBoxTree)APEnvironment.CreateBoxTreeTerminator()).SetInputTree(0, (IBoxTree)null);
						if (pos == Pos.Up)
						{
							val18.Append(val);
							val18.Append((IBoxTree)(object)val14);
						}
						else
						{
							val18.Append((IBoxTree)(object)val14);
							val18.Append(val);
						}
						((IBoxTree)val18).SetInputTree(0, (IBoxTree)(object)val17);
						Common.ReplaceBoxInput(val12, 0, (IBoxTree)(object)val18);
						PerformAction((IUndoableAction)(object)new ReplaceNetworkAction(this, nWLCurrentSelection.IndexCurrentNetwork, nWLCurrentSelection.CurrentNetwork));
					}
				}
				else if (val12 != null)
				{
					IBoxTreeBox val19 = (IBoxTreeBox)(object)APEnvironment.CreateBoxTreeBox();
					val19.BoxType = "AND";
					val19.CallType = (Operator)127;
					val19.Instance.OperandExpr = null;
					if (indexInParent == 1 && val12.InputItemList[0] is IBoxTreeBox)
					{
						IBoxTree obj2 = val12.InputItemList[0];
						val19 = (IBoxTreeBox)(object)((obj2 is IBoxTreeBox) ? obj2 : null);
					}
					else if (indexInParent == 0)
					{
						val19 = null;
					}
					else
					{
						for (int l = 0; l < indexInParent; l++)
						{
							val19.AppendInputItem(val12.InputItemList[l]);
						}
					}
					IBoxTreeParallel val20 = APEnvironment.CreateBoxTreeParallel();
					val20.Mode = (OperationMode)0;
					IBoxTreeTerminator val21 = APEnvironment.CreateBoxTreeTerminator();
					((IBoxTree)val21).SetInputTree(0, (IBoxTree)null);
					((IBoxTree)val12).SetInputTree(indexInParent, (IBoxTree)(object)val21);
					if (pos == Pos.Up)
					{
						val20.Append(val);
						_003F val22 = val20;
						object workObject3 = nWLCurrentSelection.WorkObject;
						((IBoxTreeParallel)val22).Append((IBoxTree)((workObject3 is IBoxTree) ? workObject3 : null));
					}
					else
					{
						_003F val23 = val20;
						object workObject4 = nWLCurrentSelection.WorkObject;
						((IBoxTreeParallel)val23).Append((IBoxTree)((workObject4 is IBoxTree) ? workObject4 : null));
						val20.Append(val);
					}
					((IBoxTree)val20).SetInputTree(0, (IBoxTree)(object)val19);
					Common.ReplaceBoxInput(val12, indexInParent, (IBoxTree)(object)val20);
					int num2 = indexInParent;
					while (num2-- > 0)
					{
						val12.RemoveInputItem(num2);
					}
					if (nWLCurrentSelection.ParentParent is IBoxTreeParallel && val12.InputItemList.Length == 1)
					{
						((IBoxTreeParallel)nWLCurrentSelection.ParentParent).Set(nWLCurrentSelection.IndexInParentParent, (IBoxTree)(object)val20);
					}
					NormalizeBoxTree(nWLCurrentSelection.CurrentNetwork.GetTree(nWLCurrentSelection.IndexNetworkItem));
					PerformAction((IUndoableAction)(object)new ReplaceNetworkAction(this, nWLCurrentSelection.IndexCurrentNetwork, nWLCurrentSelection.CurrentNetwork));
				}
				else if (val12 == null && nWLCurrentSelection.Parent is IBoxTreeParallel)
				{
					IBoxTree obj3 = nWLCurrentSelection.Parent;
					IBoxTreeParallel val24 = (IBoxTreeParallel)(object)((obj3 is IBoxTreeParallel) ? obj3 : null);
					IBoxTreeParallel val25 = APEnvironment.CreateBoxTreeParallel();
					val25.Mode = (OperationMode)0;
					IBoxTreeTerminator val26 = APEnvironment.CreateBoxTreeTerminator();
					((IBoxTree)val26).SetInputTree(0, (IBoxTree)null);
					if (indexInParent < 0)
					{
						((IBoxTree)val24).SetInputTree(0, (IBoxTree)(object)val26);
					}
					else
					{
						val24.Set(indexInParent, (IBoxTree)(object)val26);
					}
					if (pos == Pos.Up)
					{
						val25.Append(val);
						_003F val27 = val25;
						object workObject5 = nWLCurrentSelection.WorkObject;
						((IBoxTreeParallel)val27).Append((IBoxTree)((workObject5 is IBoxTree) ? workObject5 : null));
					}
					else
					{
						_003F val28 = val25;
						object workObject6 = nWLCurrentSelection.WorkObject;
						((IBoxTreeParallel)val28).Append((IBoxTree)((workObject6 is IBoxTree) ? workObject6 : null));
						val25.Append(val);
					}
					if (indexInParent < 0)
					{
						((IBoxTree)val24).SetInputTree(0, (IBoxTree)(object)val25);
					}
					else
					{
						val24.Set(nWLCurrentSelection.IndexInParent, (IBoxTree)(object)val25);
					}
					NormalizeBoxTree(nWLCurrentSelection.CurrentNetwork.GetTree(nWLCurrentSelection.IndexNetworkItem));
					PerformAction((IUndoableAction)(object)new ReplaceNetworkAction(this, nWLCurrentSelection.IndexCurrentNetwork, nWLCurrentSelection.CurrentNetwork));
				}
			}
			return ((INWLItem)val).Id;
		}
		return -1L;
	}

	internal void InsertDemux(string[] arguments)
	{
		INWLImplementationObject implementationObject = GetImplementationObject(bToModify: false);
		Pos pos = Common.ToPosition(arguments[0]);
		if (implementationObject == null)
		{
			return;
		}
		IBoxTreeDemux val = null;
		NWLCurrentSelection nWLCurrentSelection = new NWLCurrentSelection(arguments, 1, implementationObject, bCloneNetwork: true);
		if (nWLCurrentSelection.IndexCurrentNetwork == -1 || nWLCurrentSelection.WorkObject == null)
		{
			return;
		}
		object workObject = nWLCurrentSelection.WorkObject;
		IBoxTree val2 = (IBoxTree)((workObject is IBoxTree) ? workObject : null);
		_ = nWLCurrentSelection.WorkObject;
		IBoxTree val3 = nWLCurrentSelection.Parent;
		IBoxTree parentParent = nWLCurrentSelection.ParentParent;
		INWLImplementationObject implementationObject2 = GetImplementationObject(bToModify: true);
		if (implementationObject2 == null || val2 == null)
		{
			return;
		}
		if (val2 is IBoxTreeDemux)
		{
			int varId = ((IBoxTreeDemux)((val2 is IBoxTreeDemux) ? val2 : null)).VarId;
			IBoxTreeDemux val4 = APEnvironment.CreateBoxTreeDemux();
			val4.VarId = varId;
			((IBoxTree)val4).SetInputTree(0, (IBoxTree)null);
			val = val4;
			switch (pos)
			{
			case Pos.Up:
				nWLCurrentSelection.CurrentNetwork.InsertTree(nWLCurrentSelection.IndexNetworkItem, (IBoxTree)(object)val4);
				break;
			case Pos.Down:
				if (nWLCurrentSelection.IndexNetworkItem + 1 < nWLCurrentSelection.CurrentNetwork.NetworkItemCount)
				{
					nWLCurrentSelection.CurrentNetwork.InsertTree(nWLCurrentSelection.IndexNetworkItem + 1, (IBoxTree)(object)val4);
				}
				else
				{
					nWLCurrentSelection.CurrentNetwork.AppendTree((IBoxTree)(object)val4);
				}
				break;
			}
		}
		else
		{
			IBoxTreeDemux val5 = APEnvironment.CreateBoxTreeDemux();
			IBoxTreeDemux val6 = APEnvironment.CreateBoxTreeDemux();
			IBoxTreeDemux val7 = APEnvironment.CreateBoxTreeDemux();
			int nextBranchCounter = implementationObject2.GetNextBranchCounter();
			IBoxTree tree = nWLCurrentSelection.CurrentNetwork.GetTree(nWLCurrentSelection.IndexNetworkItem);
			BoxTreeRangeSelection boxTreeRangeSelection = new BoxTreeRangeSelection(nWLCurrentSelection);
			if (boxTreeRangeSelection.RangeParent != null && nWLCurrentSelection.TypeOfFocusedElement != 70368744177664L && nWLCurrentSelection.TypeOfFocusedElement != 35184372088832L && nWLCurrentSelection.TypeOfFocusedElement != 158329674399744L)
			{
				IBoxTree rangeParent = boxTreeRangeSelection.RangeParent;
				IBoxTreeBox val8 = (IBoxTreeBox)(object)((rangeParent is IBoxTreeBox) ? rangeParent : null);
				if (val8 != null && _gfxEdControl.FocusedCell is NWLNavigationConnectorCell && (_gfxEdControl.FocusedCell as NWLNavigationConnectorCell).Position == Pos.Left && boxTreeRangeSelection.EndIndex == 0 && val8.BoxType.ToUpperInvariant().Trim() == "AND" && !((IBoxTreeBox4)((val8 is IBoxTreeBox4) ? val8 : null)).Ordinary)
				{
					val5.VarId = nextBranchCounter;
					IBoxTreeTerminator val9 = APEnvironment.CreateBoxTreeTerminator();
					((IBoxTree)val9).SetInputTree(0, (IBoxTree)null);
					((IBoxTree)val5).SetInputTree(0, (IBoxTree)(object)val9);
					val6.VarId = nextBranchCounter;
					val8.InsertInputItem(0, (IBoxTree)(object)val6);
					val7.VarId = nextBranchCounter;
					((IBoxTree)val7).SetInputTree(0, (IBoxTree)null);
					nWLCurrentSelection.CurrentNetwork.AppendTree((IBoxTree)(object)val7);
					nWLCurrentSelection.CurrentNetwork.InsertTree(0, (IBoxTree)(object)val5);
					val = ((val3 != null) ? val7 : val6);
					PerformAction((IUndoableAction)(object)new ReplaceNetworkAction(this, nWLCurrentSelection.IndexCurrentNetwork, SortSubnetworks(nWLCurrentSelection.CurrentNetwork)));
					if (val != null)
					{
						Select(PositionHelper.CombinePosition(NWLElementPosition.Combine(((INWLItem)val).Id, 123145302310912L), 0), 0);
					}
					return;
				}
				if (val8 != null && val8.BoxType.ToUpperInvariant().Trim() == "AND" && !((IBoxTreeBox4)((val8 is IBoxTreeBox4) ? val8 : null)).Ordinary)
				{
					IBoxTreeBox val10 = (IBoxTreeBox)(object)APEnvironment.CreateBoxTreeBox();
					val10.BoxType = "AND";
					val10.CallType = (Operator)127;
					val10.Instance.OperandExpr = null;
					IBoxTree[] inputItemList = val8.InputItemList;
					int num = boxTreeRangeSelection.EndIndex;
					if (_gfxEdControl.FocusedCell is NWLContactCell)
					{
						num++;
					}
					else if (_gfxEdControl.FocusedCell is NWLNavigationConnectorCell && (_gfxEdControl.FocusedCell as NWLNavigationConnectorCell).Position == Pos.Right)
					{
						num++;
					}
					for (int i = 0; i < num; i++)
					{
						val10.AppendInputItem(inputItemList[i]);
						val8.RemoveInputItem(0);
					}
					val5.VarId = nextBranchCounter;
					((IBoxTree)val5).SetInputTree(0, (IBoxTree)(object)val10);
					nWLCurrentSelection.CurrentNetwork.SetTree(nWLCurrentSelection.IndexNetworkItem, (IBoxTree)(object)val5);
					val6.VarId = nextBranchCounter;
					((IBoxTree)val6).SetInputTree(0, (IBoxTree)null);
					val8.InsertInputItem(0, (IBoxTree)(object)val6);
					if (parentParent != null)
					{
						parentParent.SetInputTree(nWLCurrentSelection.IndexInParentParent, (IBoxTree)(object)val8);
						if (nWLCurrentSelection.IndexNetworkItem + 1 < nWLCurrentSelection.CurrentNetwork.NetworkItemCount)
						{
							nWLCurrentSelection.CurrentNetwork.InsertTree(nWLCurrentSelection.IndexNetworkItem + 1, tree);
						}
						else
						{
							nWLCurrentSelection.CurrentNetwork.AppendTree(tree);
						}
					}
					else
					{
						nWLCurrentSelection.CurrentNetwork.AppendTree((IBoxTree)(object)val8);
					}
					val7.VarId = nextBranchCounter;
					((IBoxTree)val7).SetInputTree(0, (IBoxTree)null);
					nWLCurrentSelection.CurrentNetwork.AppendTree((IBoxTree)(object)val7);
					val = ((parentParent != null) ? val7 : val6);
					NormalizeBoxTree(nWLCurrentSelection.CurrentNetwork.GetTree(nWLCurrentSelection.IndexNetworkItem));
					NormalizeBoxTree(tree);
					PerformAction((IUndoableAction)(object)new ReplaceNetworkAction(this, nWLCurrentSelection.IndexCurrentNetwork, SortSubnetworks(nWLCurrentSelection.CurrentNetwork)));
					if (val != null)
					{
						Select(PositionHelper.CombinePosition(NWLElementPosition.Combine(((INWLItem)val).Id, 123145302310912L), 0), 0);
					}
					return;
				}
			}
			if (_gfxEdControl.FocusedCell is NWLNavigationConnectorCell)
			{
				val5.VarId = nextBranchCounter;
				IBoxTreeTerminator val11 = APEnvironment.CreateBoxTreeTerminator();
				((IBoxTree)val11).SetInputTree(0, (IBoxTree)null);
				((IBoxTree)val5).SetInputTree(0, (IBoxTree)(object)val11);
				val6.VarId = nextBranchCounter;
				if (val2 is IBoxTreeOperand)
				{
					IBoxTreeBox val12 = (IBoxTreeBox)(object)APEnvironment.CreateBoxTreeBox();
					val12.BoxType = "AND";
					val12.CallType = (Operator)127;
					val12.Instance.OperandExpr = null;
					val12.AppendInputItem((IBoxTree)(object)val6);
					val12.AppendInputItem(val2);
					if (val3 != null)
					{
						val3.SetInputTree(nWLCurrentSelection.IndexInParent, (IBoxTree)(object)val12);
					}
					else
					{
						nWLCurrentSelection.CurrentNetwork.InsertTree(nWLCurrentSelection.IndexNetworkItem, (IBoxTree)(object)val12);
						nWLCurrentSelection.CurrentNetwork.RemoveNetworkItem(nWLCurrentSelection.IndexNetworkItem + 1);
					}
				}
				else
				{
					val2.SetInputTree(0, (IBoxTree)(object)val6);
				}
				val7.VarId = nextBranchCounter;
				((IBoxTree)val7).SetInputTree(0, (IBoxTree)null);
				nWLCurrentSelection.CurrentNetwork.AppendTree((IBoxTree)(object)val7);
				nWLCurrentSelection.CurrentNetwork.InsertTree(0, (IBoxTree)(object)val5);
				val = ((val3 != null) ? val7 : val6);
			}
			else if (val2 is IBoxTreeBox || val2.IsOperand() || val2 is IBoxTreeParallel)
			{
				val5.VarId = nextBranchCounter;
				nWLCurrentSelection.CurrentNetwork.SetTree(nWLCurrentSelection.IndexNetworkItem, (IBoxTree)(object)val5);
				val6.VarId = nextBranchCounter;
				((IBoxTree)val6).SetInputTree(0, (IBoxTree)null);
				if (val3 != null && !(_gfxEdControl.FocusedCell is NWLBraceConnectorCell))
				{
					val3.SetInputTree(nWLCurrentSelection.IndexInParent, (IBoxTree)(object)val6);
					((IBoxTree)val5).SetInputTree(0, val2);
					if (nWLCurrentSelection.IndexNetworkItem + 1 < nWLCurrentSelection.CurrentNetwork.NetworkItemCount)
					{
						nWLCurrentSelection.CurrentNetwork.InsertTree(nWLCurrentSelection.IndexNetworkItem + 1, tree);
					}
					else
					{
						nWLCurrentSelection.CurrentNetwork.AppendTree(tree);
					}
				}
				else if (parentParent != null && nWLCurrentSelection.IndexInParent > 0 && _gfxEdControl.FocusedCell is NWLBraceConnectorCell)
				{
					parentParent.SetInputTree(nWLCurrentSelection.IndexInParentParent, (IBoxTree)(object)val6);
					((IBoxTree)val5).SetInputTree(0, val3);
					if (nWLCurrentSelection.IndexNetworkItem + 1 < nWLCurrentSelection.CurrentNetwork.NetworkItemCount)
					{
						nWLCurrentSelection.CurrentNetwork.InsertTree(nWLCurrentSelection.IndexNetworkItem + 1, tree);
					}
					else
					{
						nWLCurrentSelection.CurrentNetwork.AppendTree(tree);
					}
				}
				else
				{
					((IBoxTree)val5).SetInputTree(0, val2);
					nWLCurrentSelection.CurrentNetwork.AppendTree((IBoxTree)(object)val6);
				}
				val7.VarId = nextBranchCounter;
				((IBoxTree)val7).SetInputTree(0, (IBoxTree)null);
				nWLCurrentSelection.CurrentNetwork.AppendTree((IBoxTree)(object)val7);
				NormalizeBoxTree(nWLCurrentSelection.CurrentNetwork.GetTree(nWLCurrentSelection.IndexNetworkItem));
				val = ((val3 != null) ? val7 : val6);
			}
			else if (val2 is IBoxTreeAssign)
			{
				val5.VarId = nextBranchCounter;
				((IBoxTree)val5).SetInputTree(0, ((IBoxTreeAssign)((val2 is IBoxTreeAssign) ? val2 : null)).RValue);
				nWLCurrentSelection.CurrentNetwork.SetTree(nWLCurrentSelection.IndexNetworkItem, (IBoxTree)(object)val5);
				val6.VarId = nextBranchCounter;
				((IBoxTree)val6).SetInputTree(0, (IBoxTree)null);
				Debug.Assert(tree is IBoxTreeAssign);
				((IBoxTreeAssign)((tree is IBoxTreeAssign) ? tree : null)).RValue = (IBoxTree)(object)val6;
				if (nWLCurrentSelection.IndexNetworkItem + 1 < nWLCurrentSelection.CurrentNetwork.NetworkItemCount)
				{
					nWLCurrentSelection.CurrentNetwork.InsertTree(nWLCurrentSelection.IndexNetworkItem + 1, tree);
				}
				else
				{
					nWLCurrentSelection.CurrentNetwork.AppendTree(tree);
				}
				val7.VarId = nextBranchCounter;
				((IBoxTree)val7).SetInputTree(0, (IBoxTree)null);
				nWLCurrentSelection.CurrentNetwork.AppendTree((IBoxTree)(object)val7);
				val = val7;
			}
			else if (val2 is IBoxTreeTerminator)
			{
				val5.VarId = nextBranchCounter;
				((IBoxTree)val5).SetInputTree(0, val2);
				nWLCurrentSelection.CurrentNetwork.SetTree(nWLCurrentSelection.IndexNetworkItem, (IBoxTree)(object)val5);
				val6.VarId = nextBranchCounter;
				((IBoxTree)val6).SetInputTree(0, (IBoxTree)null);
				if (val3 != null)
				{
					val3.SetInputTree(nWLCurrentSelection.IndexInParent, (IBoxTree)(object)val6);
					if (nWLCurrentSelection.IndexNetworkItem + 1 < nWLCurrentSelection.CurrentNetwork.NetworkItemCount)
					{
						nWLCurrentSelection.CurrentNetwork.InsertTree(nWLCurrentSelection.IndexNetworkItem + 1, tree);
					}
					else
					{
						nWLCurrentSelection.CurrentNetwork.AppendTree(tree);
					}
				}
				else
				{
					nWLCurrentSelection.CurrentNetwork.AppendTree((IBoxTree)(object)val6);
				}
				val7.VarId = nextBranchCounter;
				((IBoxTree)val7).SetInputTree(0, (IBoxTree)null);
				nWLCurrentSelection.CurrentNetwork.AppendTree((IBoxTree)(object)val7);
				val = ((val3 != null) ? val7 : val6);
			}
		}
		PerformAction((IUndoableAction)(object)new ReplaceNetworkAction(this, nWLCurrentSelection.IndexCurrentNetwork, SortSubnetworks(nWLCurrentSelection.CurrentNetwork)));
		if (val != null)
		{
			Select(PositionHelper.CombinePosition(NWLElementPosition.Combine(((INWLItem)val).Id, 123145302310912L), 0), 0);
		}
	}

	internal long InsertParallelBranch(NWLCurrentSelection selStart, NWLCurrentSelection selEnd, Pos position)
	{
		//IL_02b1: Unknown result type (might be due to invalid IL or missing references)
		//IL_0086: Unknown result type (might be due to invalid IL or missing references)
		//IL_030e: Unknown result type (might be due to invalid IL or missing references)
		//IL_03b4: Unknown result type (might be due to invalid IL or missing references)
		//IL_03ba: Invalid comparison between Unknown and I4
		Debug.Assert(selStart != null);
		Debug.Assert(selEnd != null);
		IBoxTree val = null;
		IBoxTree val2 = null;
		IBoxTree val3 = null;
		IBoxTree val4 = null;
		INWLTypeProvider val5 = APEnvironment.CreateTypeProvider();
		val5.Initialize(ProjectHandle, ObjectGuid);
		if (selStart.Parent is IBoxTreeBox && selEnd.Parent is IBoxTreeBox)
		{
			IBoxTree obj = selStart.Parent;
			IBoxTreeBox val6 = (IBoxTreeBox)(object)((obj is IBoxTreeBox) ? obj : null);
			IBoxTree obj2 = selEnd.Parent;
			IBoxTreeBox val7 = (IBoxTreeBox)(object)((obj2 is IBoxTreeBox) ? obj2 : null);
			if (((INWLItem)val6).Id == ((INWLItem)val7).Id && val5.Wired(val7, _dmView, (TypeHandlingMode)2, true, (string[])null))
			{
				int num = Math.Min(selStart.IndexInParent, selEnd.IndexInParent);
				int num2 = Math.Max(selStart.IndexInParent, selEnd.IndexInParent);
				_startPointSel = null;
				LList<string> arguments = new LList<string>
				{
					"0",
					"",
					Pos.Down.ToString()
				};
				GfxCell cellParent = FocusedCell.Parent;
				_gfxEdControl.DeselectAll();
				IBoxTree[] inputItemList = val6.InputItemList;
				for (int i = num; i < num2; i++)
				{
					SelectContactsOfBoxTree(inputItemList[i], cellParent);
				}
				string[] selectionAsArgument = GetSelectionAsArgument(arguments);
				long num3 = PositionHelper.CombinePosition(NWLElementPosition.Combine(InsertParallel(selectionAsArgument), 105553116266496L), 0);
				Select(num3, -1);
				return num3;
			}
		}
		else if (selStart.WorkObject is IBoxTreeOperand && selEnd.WorkObject is IBoxTreeOperand && ((INWLItem)/*isinst with value type is only supported in some contexts*/).Id == ((INWLItem)/*isinst with value type is only supported in some contexts*/).Id && selStart.Parent is IBoxTreeAssign)
		{
			_startPointSel = null;
			LList<string> lList = new LList<string>();
			lList.Add("0");
			lList.Add("");
			lList.Add(Pos.Down.ToString());
			object workObject = selStart.WorkObject;
			Select(PositionHelper.CombinePosition(NWLElementPosition.Combine(((INWLItem)((workObject is IBoxTreeOperand) ? workObject : null)).Id, 105553116266496L), 0), -1);
			string[] selectionAsArgument2 = GetSelectionAsArgument(lList);
			long num4 = PositionHelper.CombinePosition(NWLElementPosition.Combine(InsertContact(selectionAsArgument2, bParallel: true), 105553116266496L), 0);
			Select(num4, -1);
			return num4;
		}
		if (selStart.WorkObject is IBoxTree && selEnd.WorkObject is IBoxTree && ((INWLItem)/*isinst with value type is only supported in some contexts*/).Id == ((INWLItem)/*isinst with value type is only supported in some contexts*/).Id && selStart.PositionOfFocusedElement == selEnd.PositionOfFocusedElement)
		{
			return -1L;
		}
		RangeCutter rangeCutter = new RangeCutter(selStart, selEnd, val5, _dmView);
		selEnd.CurrentNetwork.GetTree(selEnd.IndexNetworkItem).Visit((IBoxTreeVisitor)(object)rangeCutter);
		val = rangeCutter.LeftTree;
		_ = rangeCutter.MiddleTreeHead;
		val2 = rangeCutter.MiddleTreeTail;
		val4 = rangeCutter.RightTreeHead;
		val3 = rangeCutter.RightTreeTail;
		if (val4 is IBoxTreeBox && val5.Wired((IBoxTreeBox)(object)((val4 is IBoxTreeBox) ? val4 : null), _dmView, (TypeHandlingMode)2, true, (string[])null))
		{
			((IBoxTreeBox)((val4 is IBoxTreeBox) ? val4 : null)).InsertInputItem(0, (IBoxTree)null);
		}
		if (selStart.IndexCurrentNetwork == selEnd.IndexCurrentNetwork && selStart.IndexNetworkItem == selEnd.IndexNetworkItem && !rangeCutter.InvalidOperation)
		{
			IBoxTreeParallel val8 = APEnvironment.CreateBoxTreeParallel();
			val8.Mode = (OperationMode)1;
			((IBoxTree)val8).SetInputTree(0, val);
			IBoxTreeOperand val9 = APEnvironment.CreateBoxTreeOperand();
			val9.Operand.OperandExpr = "???";
			val9.Operand.Type = "BOOL";
			if (val9.Operand is IOperand2)
			{
				IOperand operand = val9.Operand;
				((IOperand2)((operand is IOperand2) ? operand : null)).Boolean = (int)View == 0;
			}
			if (position == Pos.Up)
			{
				val8.Append((IBoxTree)(object)val9);
				val8.Append(val2);
			}
			else
			{
				val8.Append(val2);
				val8.Append((IBoxTree)(object)val9);
			}
			if (rangeCutter.CurrentParallelBranch != null)
			{
				if (val3 != null)
				{
					val4.SetInputTree(0, (IBoxTree)(object)val8);
					rangeCutter.CurrentParallelBranch.Set(rangeCutter.TreeIndexOfCurrentParallelBranch, val3);
				}
				else
				{
					rangeCutter.CurrentParallelBranch.Set(rangeCutter.TreeIndexOfCurrentParallelBranch, (IBoxTree)(object)val8);
				}
			}
			else if (val4 != null)
			{
				val4.SetInputTree(0, (IBoxTree)(object)val8);
				selEnd.CurrentNetwork.SetTree(selEnd.IndexNetworkItem, val3);
			}
			else
			{
				selEnd.CurrentNetwork.SetTree(selEnd.IndexNetworkItem, (IBoxTree)(object)val8);
			}
			INWLChecker obj3 = APEnvironment.CreateGeneralNWLChecker();
			obj3.Initialize((CheckingOptions)1);
			if (!obj3.Check(selEnd.CurrentNetwork))
			{
				((IEngine)APEnvironment.Engine).MessageService.Information(Strings.NWLErrOperationFailed);
				_startPointSel = null;
				return -1L;
			}
			NormalizeBoxTree(selEnd.CurrentNetwork.GetTree(selEnd.IndexNetworkItem));
			_startPointSel = null;
			PerformAction((IUndoableAction)(object)new ReplaceNetworkAction(this, selEnd.IndexCurrentNetwork, selEnd.CurrentNetwork));
			long num5 = PositionHelper.CombinePosition(NWLElementPosition.Combine(((INWLItem)val9).Id, 105553116266496L), 0);
			Select(num5, -1);
			return num5;
		}
		return -1L;
	}

	internal void Disconnect(string[] arguments)
	{
		INWLImplementationObject implementationObject = GetImplementationObject(bToModify: false);
		if (implementationObject == null)
		{
			return;
		}
		NWLCurrentSelection nWLCurrentSelection = new NWLCurrentSelection(arguments, 0, implementationObject, bCloneNetwork: true);
		if (nWLCurrentSelection.IndexCurrentNetwork == -1)
		{
			return;
		}
		for (int i = 0; i < nWLCurrentSelection.SelectedItems.Length; i++)
		{
			if (nWLCurrentSelection.TypeOfSelectedItems[i] != 17592186044416L && nWLCurrentSelection.TypeOfSelectedItems[i] != 35184372088832L)
			{
				continue;
			}
			INWLItem val = nWLCurrentSelection.SelectedItems[i];
			IOperand val2 = (IOperand)(object)((val is IOperand) ? val : null);
			if (val2 == null)
			{
				IBoxTreeOperand val3 = (IBoxTreeOperand)(object)((val is IBoxTreeOperand) ? val : null);
				if (val3 != null)
				{
					val2 = val3.Operand;
				}
			}
			if (val2 == null)
			{
				continue;
			}
			for (int j = 0; j < nWLCurrentSelection.CurrentNetwork.NetworkItemCount; j++)
			{
				IOperand splitPoint = nWLCurrentSelection.CurrentNetwork.GetSplitPoint(j);
				if (splitPoint != null && splitPoint.OperandExpr == val2.OperandExpr)
				{
					val2.OperandExpr = "???";
					break;
				}
			}
		}
		NormalizeNetwork(nWLCurrentSelection.CurrentNetwork);
		PerformAction((IUndoableAction)(object)new ReplaceNetworkAction(this, nWLCurrentSelection.IndexCurrentNetwork, nWLCurrentSelection.CurrentNetwork));
		RestoreSelection(arguments);
	}

	internal void Connect(string[] arguments)
	{
		INWLImplementationObject implementationObject = GetImplementationObject(bToModify: false);
		if (implementationObject == null)
		{
			return;
		}
		NWLCurrentSelection nWLCurrentSelection = new NWLCurrentSelection(arguments, 0, implementationObject, bCloneNetwork: false);
		if (nWLCurrentSelection.IndexCurrentNetwork == -1)
		{
			return;
		}
		INWLItem val = null;
		int num = -1;
		int num2 = 0;
		int num3 = -1;
		for (int i = 0; i < nWLCurrentSelection.SelectedItems.Length; i++)
		{
			long num4 = nWLCurrentSelection.TypeOfSelectedItems[i];
			if (num4 != 17592186044416L && num4 != 35184372088832L)
			{
				continue;
			}
			INWLItem val2 = nWLCurrentSelection.SelectedItems[i];
			if (val2 is IOperand)
			{
				if (num4 == 17592186044416L)
				{
					val = val2;
					num3 = i;
				}
				else
				{
					num2++;
				}
				continue;
			}
			IBoxTreeOperand val3 = (IBoxTreeOperand)(object)((val2 is IBoxTreeOperand) ? val2 : null);
			if (val3 != null && val3.Operand != null)
			{
				num2++;
				continue;
			}
			IBoxTreeBox val4 = (IBoxTreeBox)(object)((val2 is IBoxTreeBox) ? val2 : null);
			if (val4 == null)
			{
				continue;
			}
			for (int j = 0; j < nWLCurrentSelection.CurrentNetwork.NetworkItemCount; j++)
			{
				if (val4 == nWLCurrentSelection.CurrentNetwork.GetTree(j))
				{
					num = j;
					val = val2;
					num3 = i;
					break;
				}
			}
		}
		if (val == null || num2 == 0)
		{
			((IEngine)APEnvironment.Engine).Frame.MessageService.Error(Strings.NWLCmdErrConnect);
			return;
		}
		string[] array = new string[arguments.Length];
		arguments.CopyTo(array, 0);
		array[1] = arguments[num3 + 2];
		nWLCurrentSelection = new NWLCurrentSelection(array, 0, implementationObject, bCloneNetwork: true);
		IOperand val5 = null;
		object workObject = nWLCurrentSelection.WorkObject;
		IBoxTreeBox val6 = (IBoxTreeBox)((workObject is IBoxTreeBox) ? workObject : null);
		if (val6 != null)
		{
			IOperand[] list = val6.Outputs.List;
			if (list.Length != 0)
			{
				for (int k = 0; k < list.Length; k++)
				{
					if (list[k] == null)
					{
						val5 = APEnvironment.CreateOperand();
						val6.Outputs.InsertOutputItem(k, val5);
						val6.Outputs.RemoveOutputItem(k + 1);
					}
				}
			}
			else
			{
				val5 = APEnvironment.CreateOperand();
				IBoxTreeAssign val7 = APEnvironment.CreateBoxTreeAssign();
				val7.RValue = (IBoxTree)(object)val6;
				val7.Outputs.AppendOutputItem(val5);
				nWLCurrentSelection.CurrentNetwork.SetTree(num, (IBoxTree)(object)val7);
			}
		}
		else
		{
			object workObject2 = nWLCurrentSelection.WorkObject;
			val5 = (IOperand)((workObject2 is IOperand) ? workObject2 : null);
			if (val5 == null)
			{
				return;
			}
		}
		string text = null;
		for (int l = nWLCurrentSelection.IndexNetworkItem + 1; l < nWLCurrentSelection.CurrentNetwork.NetworkItemCount; l++)
		{
			IOperand splitPoint = nWLCurrentSelection.CurrentNetwork.GetSplitPoint(l);
			if (splitPoint != null && splitPoint.OperandExpr == val5.OperandExpr)
			{
				text = splitPoint.OperandExpr;
				break;
			}
		}
		INWLImplementationObject implementationObject2 = GetImplementationObject(bToModify: true);
		if (implementationObject2 == null)
		{
			return;
		}
		if (text == null)
		{
			text = implementationObject2.GetNextBranchCounter().ToString("_B0000");
			int m;
			for (m = nWLCurrentSelection.IndexNetworkItem + 1; m < nWLCurrentSelection.CurrentNetwork.NetworkItemCount && nWLCurrentSelection.CurrentNetwork.GetSplitPoint(m) == null; m++)
			{
			}
			IOperand val8 = APEnvironment.CreateOperand();
			val8.OperandExpr = text;
			nWLCurrentSelection.CurrentNetwork.InsertSplitPoint(m, val8);
			val5.OperandExpr = text;
		}
		for (int n = 0; n < nWLCurrentSelection.SelectedItems.Length; n++)
		{
			INWLItem val9 = nWLCurrentSelection.SelectedItems[n];
			IOperand val10 = (IOperand)(object)((val9 is IOperand) ? val9 : null);
			if (val10 != null)
			{
				val10.OperandExpr = text;
				continue;
			}
			IBoxTreeOperand val11 = (IBoxTreeOperand)(object)((val9 is IBoxTreeOperand) ? val9 : null);
			if (val11 != null && val11.Operand != null)
			{
				val11.Operand.OperandExpr = text;
			}
		}
		SortBranches(nWLCurrentSelection.CurrentNetwork);
		NormalizeNetwork(nWLCurrentSelection.CurrentNetwork);
		PerformAction((IUndoableAction)(object)new ReplaceNetworkAction(this, nWLCurrentSelection.IndexCurrentNetwork, nWLCurrentSelection.CurrentNetwork));
		RestoreSelection(arguments);
	}

	public long ModifyPositionForBreakpoint(long nPosition)
	{
		//IL_008e: Unknown result type (might be due to invalid IL or missing references)
		//IL_00fc: Unknown result type (might be due to invalid IL or missing references)
		//IL_0103: Invalid comparison between Unknown and I4
		//IL_009c: Unknown result type (might be due to invalid IL or missing references)
		//IL_0121: Unknown result type (might be due to invalid IL or missing references)
		//IL_0128: Invalid comparison between Unknown and I4
		//IL_0146: Unknown result type (might be due to invalid IL or missing references)
		//IL_014d: Invalid comparison between Unknown and I4
		long result = nPosition;
		INWLImplementationObject implementationObject = GetImplementationObject(bToModify: false);
		if (implementationObject != null)
		{
			long nPositionId = -1L;
			short nPositionOffset = 0;
			PositionHelper.SplitPosition(nPosition, out nPositionId, out nPositionOffset);
			NWLElementPosition.Split(nPositionId, out var idElement, out var _);
			INWLItem val = null;
			INetwork[] networkList = implementationObject.NetworkList;
			foreach (INetwork val2 in networkList)
			{
				val = val2.GetItemById(idElement);
				if (val != null)
				{
					break;
				}
			}
			if (val != null)
			{
				if (_adapter.IsIBoxTreeBox8((IBoxTreeBox)(object)((val is IBoxTreeBox) ? val : null)) && _adapter.ProvidesSTSnippet((IBoxTreeBox)(object)((val is IBoxTreeBox) ? val : null)) && ((IBoxTreeBox7)val).STSnippet != null)
				{
					result = ((IBoxTreeBox7)val).STSnippet.Snippet.TextDocument.GetLineId(0);
				}
				else if (val is IBoxTreeBox)
				{
					IBoxTreeBox val3 = (IBoxTreeBox)(object)((val is IBoxTreeBox) ? val : null);
					if (val3.Instance != null && val3.Instance.OperandExpr != null)
					{
						result = ((INWLItem)val3.Instance).Id;
					}
					else if ((int)val3.CallType == 93)
					{
						result = PositionHelper.CombinePosition(NWLElementPosition.Combine(((INWLItem)val3).Id, 0L), 0);
					}
					else if ((int)val3.CallType == 87)
					{
						result = PositionHelper.CombinePosition(NWLElementPosition.Combine(((INWLItem)val3).Id, 0L), 0);
					}
					else if ((int)val3.CallType == 60)
					{
						result = PositionHelper.CombinePosition(NWLElementPosition.Combine(((INWLItem)val3).Id, 0L), 0);
					}
				}
				else if (val is IILStatement)
				{
					IILStatement val4 = (IILStatement)(object)((val is IILStatement) ? val : null);
					if (val4.Operator.ToUpperInvariant() == "CAL" || val4.Operator.ToUpperInvariant() == "CALC" || val4.Operator.ToUpperInvariant() == "CALCN" || val4.Operator.ToUpperInvariant() == "ST")
					{
						result = ((INWLItem)val4.Operand).Id;
					}
				}
				else if (!(val is IOperand) && val is INetworkWithIL)
				{
					INetworkWithIL val5 = (INetworkWithIL)(object)((val is INetworkWithIL) ? val : null);
					ISnippet3 val6 = (ISnippet3)(object)APEnvironment.CreateSnippetHelper();
					Debug.Assert(val6 != null);
					if (val6 is ISnippet6 && !val5.ILActive)
					{
						ISnippet6 val7 = (ISnippet6)(object)((val6 is ISnippet6) ? val6 : null);
						val7.SetImplObject(implementationObject);
						IBoxTree tree = ((INetwork)val5).GetTree(0);
						ISequenceStatement val8 = null;
						if (tree != null)
						{
							val8 = val7.GetStructuredSnippet(tree, (SnippetParams)0);
							if (val8 != null && val8.Statements.Length != 0)
							{
								result = ((IExprement)val8.Statements[0]).Position.Position;
							}
						}
					}
					else
					{
						string text = string.Empty;
						long num = -1L;
						try
						{
							if (!val5.ILActive)
							{
								if (((INetwork)val5).NetworkItemCount > 0)
								{
									text = ((ISnippet2)val6).GetSnippet(((INetwork)val5).GetTree(0), false, true, true, false, false);
								}
							}
							else
							{
								text = val6.GetSnippetIL(val5, false, true);
							}
							while (true)
							{
								int num2 = text.IndexOf("{nobp}");
								if (num2 < 0)
								{
									break;
								}
								int num3 = text.IndexOf("{bp}", num2);
								if (num3 < 0)
								{
									break;
								}
								text = text.Remove(num2, num3 + 4 - num2);
							}
							int num4 = text.IndexOf("{p ");
							int num5 = text.IndexOf("}", num4);
							if (num4 >= 0 && num5 > 1 && num5 > num4 + 2)
							{
								num = long.Parse(text.Substring(num4 + 2, num5 - num4 - 2));
							}
						}
						catch
						{
						}
						if (num != -1)
						{
							result = num;
						}
					}
				}
			}
		}
		return result;
	}

	public void SelectPositionForBreakpoint(long nPosition, int nLength)
	{
		Select(nPosition, nLength);
	}

	public void InvalidateToolBoxItems()
	{
		_bUpdateToolBox = true;
	}

	public void InvalidateSymbols()
	{
		_bUpdateSymbols = true;
	}

	public bool NotifyOnly()
	{
		return false;
	}

	public void TryToInsertPlaceholderOrLibrary(string stPlaceholderOrFixVersionLibrary, bool bSystemLibrary)
	{
		if (string.IsNullOrEmpty(stPlaceholderOrFixVersionLibrary))
		{
			return;
		}
		stPlaceholderOrFixVersionLibrary = stPlaceholderOrFixVersionLibrary.Trim();
		int projectHandle = _pouEditor.ProjectHandle;
		Guid guid = _pouEditor.ObjectGuid;
		while (guid != Guid.Empty)
		{
			IMetaObjectStub metaObjectStub = ((IObjectManager)APEnvironment.ObjectMgr).GetMetaObjectStub(projectHandle, guid);
			if (typeof(IApplicationObject).IsAssignableFrom(metaObjectStub.ObjectType))
			{
				break;
			}
			guid = metaObjectStub.ParentObjectGuid;
		}
		try
		{
			if (stPlaceholderOrFixVersionLibrary.StartsWith("#"))
			{
				int num = stPlaceholderOrFixVersionLibrary.IndexOf(':');
				if (num != -1)
				{
					string text = stPlaceholderOrFixVersionLibrary.Substring(1, num - 1).Trim();
					string text2 = stPlaceholderOrFixVersionLibrary.Substring(num + 1, stPlaceholderOrFixVersionLibrary.Length - num - 1).Trim();
					APEnvironment.LibraryLoader.LoadPlaceholderLibrary(text, text2, projectHandle, guid, Guid.Empty, bSystemLibrary);
				}
			}
			else
			{
				((ILibraryLoader)APEnvironment.LibraryLoader).LoadLibrary(stPlaceholderOrFixVersionLibrary, projectHandle, guid, bSystemLibrary);
			}
		}
		catch
		{
		}
	}

	public void GoTo()
	{
		INWLImplementationObject implementationObject = GetImplementationObject(bToModify: false);
		if (implementationObject == null)
		{
			return;
		}
		int num = implementationObject.NetworkList.Length;
		if (num <= 0)
		{
			return;
		}
		LDictionary<string, int> lDictionary = new LDictionary<string, int>();
		for (int i = 0; i < num; i++)
		{
			INetwork network = implementationObject.GetNetwork(i);
			if (!string.IsNullOrEmpty(network.Label))
			{
				lDictionary.Add(network.Label.Trim(), i + 1);
			}
		}
		GoToDialog goToDialog = new GoToDialog(num, lDictionary);
		if (goToDialog.ShowDialog((IWin32Window)APEnvironment.FrameForm) == DialogResult.OK)
		{
			string targetNetwork = goToDialog.TargetNetwork;
			int value = -1;
			if (!lDictionary.TryGetValue(targetNetwork, out value))
			{
				int.TryParse(targetNetwork, out value);
			}
			if (value <= num && value > 0)
			{
				Select(PositionHelper.CombinePosition(NWLElementPosition.Combine(((INWLItem)implementationObject.GetNetwork(value - 1)).Id, 0L), 0), 0);
			}
		}
	}

	internal IBoxTree NormalizeBoxTree(IBoxTree ibt, bool bWiredOrToParallel = false)
	{
		return NormalizeBoxTreeRec(ibt, bWiredOrToParallel, null, -1);
	}

	internal IBoxTree NormalizeBoxTreeRec(IBoxTree ibt, bool bWiredOrToParallel, IBoxTree parentTree, int nIndexInParent)
	{
		if (ibt is IBoxTreeOperand)
		{
			return ibt;
		}
		if (ibt is IBoxTreeTerminator)
		{
			return ibt;
		}
		IBoxTreeAssign val = (IBoxTreeAssign)(object)((ibt is IBoxTreeAssign) ? ibt : null);
		if (val != null)
		{
			IBoxTree rValue = val.RValue;
			IBoxTreeBox val2 = (IBoxTreeBox)(object)((rValue is IBoxTreeBox) ? rValue : null);
			if (val2 != null && (val2.BoxType.ToUpperInvariant().Trim() == "AND" || val2.BoxType.ToUpperInvariant().Trim() == "OR") && val2.InputItemList.Length == 0)
			{
				IBoxTreeOperand val3 = APEnvironment.CreateBoxTreeOperand();
				val3.Operand.OperandExpr = "TRUE";
				val3.Operand.Type = Ad.DefaultBooleanType;
				val.RValue = (IBoxTree)(object)val3;
			}
			else
			{
				IBoxTree val4 = NormalizeBoxTreeRec(val.RValue, bWiredOrToParallel, (IBoxTree)(object)val, 0);
				if (val4 != val.RValue)
				{
					val.RValue = val4;
				}
			}
			return (IBoxTree)(object)val;
		}
		IBoxTreeBox val5 = (IBoxTreeBox)(object)((ibt is IBoxTreeBox) ? ibt : null);
		if (val5 != null)
		{
			IBoxTree[] inputItemList = val5.InputItemList;
			bool flag = val5 is IBoxTreeBox4 && ((IBoxTreeBox4)((val5 is IBoxTreeBox4) ? val5 : null)).Ordinary;
			if (Common.GetEnByPropertyOrParam(val5))
			{
				flag = true;
			}
			int num = val5.InputItemList.Length;
			while (num-- > 0)
			{
				IBoxTree val6 = val5.InputItemList[num];
				IBoxTree val7 = NormalizeBoxTreeRec(val6, bWiredOrToParallel, (IBoxTree)(object)val5, num);
				if (val6 != val7)
				{
					num = Array.IndexOf(val5.InputItemList, val6);
					((IBoxTree)val5).SetInputTree(num, val7);
					if (val5.InputItemList[num] is IBoxTreeBox6 && ((IBoxTreeBox6)/*isinst with value type is only supported in some contexts*/).InputFlags.Length == 1)
					{
						IFlags2 destination = ((IBoxTreeBox6)((val5 is IBoxTreeBox6) ? val5 : null)).InputFlags[num];
						IBoxTree obj = val5.InputItemList[num];
						CopyFlags((IFlags)(object)destination, (IFlags)(object)((IBoxTreeBox6)((obj is IBoxTreeBox6) ? obj : null)).InputFlags[0]);
					}
				}
			}
			string text = val5.BoxType.ToUpperInvariant().Trim();
			if (text == "AND" || text == "OR")
			{
				if (bWiredOrToParallel && text == "OR")
				{
					IBoxTreeBox val8 = (IBoxTreeBox)(object)((parentTree is IBoxTreeBox) ? parentTree : null);
					Debug.Assert(val8 != null, $"Parent should be IBoxTreeBox, but it is {((object)parentTree).GetType().ToString()}");
					IBoxTree val9 = null;
					IBoxTreeBox val10 = (IBoxTreeBox)(object)APEnvironment.CreateBoxTreeBox();
					val10.BoxType = "AND";
					val10.CallType = (Operator)127;
					val10.Instance.OperandExpr = null;
					int num2 = nIndexInParent;
					while (num2-- > 0)
					{
						val10.AppendInputItem(val8.InputItemList[num2]);
						val8.RemoveInputItem(num2);
					}
					val9 = (IBoxTree)(object)val10;
					IBoxTreeParallel val11 = APEnvironment.CreateBoxTreeParallel();
					val11.Mode = (OperationMode)0;
					((IBoxTree)APEnvironment.CreateBoxTreeTerminator()).SetInputTree(0, (IBoxTree)null);
					IBoxTree[] inputItemList2 = val5.InputItemList;
					foreach (IBoxTree val12 in inputItemList2)
					{
						val11.Append(val12);
					}
					((IBoxTree)val11).SetInputTree(0, val9);
					return (IBoxTree)(object)val11;
				}
				val5.Instance.OperandExpr = null;
				for (int num3 = inputItemList.Length - 1; num3 >= 0; num3--)
				{
					if (!(inputItemList[num3] is IBoxTreeOperand))
					{
						IBoxTree obj2 = inputItemList[num3];
						IBoxTreeBox val13 = (IBoxTreeBox)(object)((obj2 is IBoxTreeBox) ? obj2 : null);
						if (val13 != null && (val13.BoxType.ToUpperInvariant().Trim() == "AND" || val13.BoxType.ToUpperInvariant().Trim() == "OR") && val13.InputItemList.Length == 0)
						{
							val5.RemoveInputItem(num3);
						}
					}
				}
				inputItemList = val5.InputItemList;
				for (int num4 = inputItemList.Length - 1; num4 >= 0; num4--)
				{
					IBoxTree obj3 = inputItemList[num4];
					IBoxTreeBox val14 = (IBoxTreeBox)(object)((obj3 is IBoxTreeBox) ? obj3 : null);
					if (val14 != null && val14.BoxType.ToUpperInvariant().Trim() == val5.BoxType.ToUpperInvariant().Trim() && !flag && !Common.GetEnByPropertyOrParam(val14))
					{
						bool flag2 = false;
						if (val14 is IBoxTreeBox4)
						{
							flag2 = ((IBoxTreeBox4)((val14 is IBoxTreeBox4) ? val14 : null)).Ordinary;
						}
						if (!flag2)
						{
							val5.RemoveInputItem(num4);
							IBoxTree[] inputItemList3 = val14.InputItemList;
							for (int j = 0; j < inputItemList3.Length; j++)
							{
								val5.InsertInputItem(num4 + j, inputItemList3[j]);
								if (val5 is IBoxTreeBox6 && val14 is IBoxTreeBox6)
								{
									CopyFlags((IFlags)(object)((IBoxTreeBox6)((val5 is IBoxTreeBox6) ? val5 : null)).InputFlags[num4 + j], (IFlags)(object)((IBoxTreeBox6)((val14 is IBoxTreeBox6) ? val14 : null)).InputFlags[j]);
								}
							}
						}
					}
				}
				if (inputItemList.Length == 1)
				{
					return inputItemList[0];
				}
				if (inputItemList.Length == 0)
				{
					return null;
				}
				if (inputItemList.Length == 2 && inputItemList[0] is IBoxTreeTerminator && inputItemList[1] is IBoxTreeOperand)
				{
					return inputItemList[1];
				}
			}
			else
			{
				inputItemList = val5.InputItemList;
				for (int num5 = inputItemList.Length - 1; num5 >= 0; num5--)
				{
					IBoxTree obj4 = inputItemList[num5];
					IBoxTreeBox val15 = (IBoxTreeBox)(object)((obj4 is IBoxTreeBox) ? obj4 : null);
					if (val15 != null && (val15.BoxType.ToUpperInvariant().Trim() == "AND" || val15.BoxType.ToUpperInvariant().Trim() == "OR") && val15.InputItemList.Length == 0)
					{
						val5.RemoveInputItem(num5);
						IBoxTreeOperand val16 = APEnvironment.CreateBoxTreeOperand();
						val16.Operand.OperandExpr = "TRUE";
						val16.Operand.Type = Ad.DefaultBooleanType;
						val5.InsertInputItem(num5, (IBoxTree)(object)val16);
					}
				}
			}
			return (IBoxTree)(object)val5;
		}
		IBoxTreeDemux val17 = (IBoxTreeDemux)(object)((ibt is IBoxTreeDemux) ? ibt : null);
		if (val17 != null)
		{
			if (val17.Input != null)
			{
				IBoxTree val18 = NormalizeBoxTreeRec(val17.Input, bWiredOrToParallel, (IBoxTree)(object)val17, 0);
				((IBoxTree)val17).SetInputTree(0, val18);
			}
			return ibt;
		}
		IBoxTreeParallel val19 = (IBoxTreeParallel)(object)((ibt is IBoxTreeParallel) ? ibt : null);
		if (val19 != null)
		{
			for (int num6 = val19.Trees.Length - 1; num6 >= 0; num6--)
			{
				IBoxTree tree = val19.GetTree(num6);
				IBoxTree val20 = NormalizeBoxTreeRec(tree, bWiredOrToParallel, (IBoxTree)(object)val19, num6);
				if (val20 == null)
				{
					val19.Remove(num6);
				}
				else if (val20 != tree)
				{
					val19.Set(num6, val20);
				}
			}
			IBoxTree input = val19.Input;
			IBoxTree val21 = ((!(input is IBoxTreeTerminator)) ? NormalizeBoxTreeRec(val19.Input, bWiredOrToParallel, (IBoxTree)(object)val19, -1) : null);
			if (input != val21)
			{
				((IBoxTree)val19).SetInputTree(0, val21);
			}
			for (int k = 0; k < val19.Trees.Length; k++)
			{
				IBoxTree tree2 = val19.GetTree(k);
				if (!(tree2 is IBoxTreeParallel))
				{
					continue;
				}
				IBoxTreeParallel val22 = (IBoxTreeParallel)(object)((tree2 is IBoxTreeParallel) ? tree2 : null);
				if (val22.Input != null && !(val22.Input is IBoxTreeTerminator))
				{
					continue;
				}
				val19.Set(k, val22.Trees[0]);
				int l;
				for (l = 1; l < val22.Trees.Length; l++)
				{
					IBoxTree val23 = val22.Trees[l];
					if (val19.Trees.Length < k + l)
					{
						val19.Insert(k + l, val23);
					}
					else
					{
						val19.Append(val23);
					}
				}
				k += l;
			}
			return (IBoxTree)(object)val19;
		}
		return null;
	}

	internal void NormalizeNetwork(INetwork inw)
	{
		//IL_001c: Unknown result type (might be due to invalid IL or missing references)
		for (int num = inw.NetworkItemCount - 1; num >= 0; num--)
		{
			IBoxTree tree = inw.GetTree(num);
			if (tree is IBoxTreeOperand)
			{
				if ((int)_dmView != 0 || ((IBoxTreeOperand)((tree is IBoxTreeOperand) ? tree : null)).Operand.OperandExpr == "BOOL")
				{
					inw.RemoveNetworkItem(num);
					break;
				}
			}
			else if (tree is IBoxTreeTerminator)
			{
				inw.RemoveNetworkItem(num);
			}
		}
		new DanglingBranchRemover(inw);
		LegacyBranchExplorer legacyBranchExplorer = new LegacyBranchExplorer(inw);
		if (legacyBranchExplorer.BranchInfo != null)
		{
			for (int num2 = legacyBranchExplorer.BranchInfo.Length - 1; num2 >= 0; num2--)
			{
				if (legacyBranchExplorer.BranchInfo[num2]._iopTo == null)
				{
					inw.RemoveNetworkItem(legacyBranchExplorer.BranchInfo[num2]._index);
					legacyBranchExplorer.UpdateIndexes(legacyBranchExplorer.BranchInfo[num2]._index);
					for (int i = 0; i < legacyBranchExplorer.BranchInfo[num2]._opFrom.Count; i++)
					{
						legacyBranchExplorer.BranchInfo[num2]._opFrom[i].OperandExpr = "???";
					}
				}
				else if (legacyBranchExplorer.BranchInfo[num2]._stReplaceOperand != null)
				{
					inw.RemoveNetworkItem(legacyBranchExplorer.BranchInfo[num2]._index);
					legacyBranchExplorer.UpdateIndexes(legacyBranchExplorer.BranchInfo[num2]._index);
					for (int j = 0; j < legacyBranchExplorer.BranchInfo[num2]._opFrom.Count; j++)
					{
						legacyBranchExplorer.BranchInfo[num2]._opFrom[j].OperandExpr = legacyBranchExplorer.BranchInfo[num2]._stReplaceOperand;
					}
				}
				else if (legacyBranchExplorer.BranchInfo[num2]._opFrom.Count == 0)
				{
					inw.RemoveNetworkItem(legacyBranchExplorer.BranchInfo[num2]._index);
					legacyBranchExplorer.UpdateIndexes(legacyBranchExplorer.BranchInfo[num2]._index);
					legacyBranchExplorer.BranchInfo[num2]._iopTo.OperandExpr = "???";
				}
			}
			for (int k = 0; k < legacyBranchExplorer.BranchInfo.Length; k++)
			{
				if (legacyBranchExplorer.BranchInfo[k]._stReplaceOperand == null)
				{
					continue;
				}
				for (int l = 0; l < inw.NetworkItemCount; l++)
				{
					IBoxTree tree2 = inw.GetTree(l);
					IBoxTreeAssign val = (IBoxTreeAssign)(object)((tree2 is IBoxTreeAssign) ? tree2 : null);
					if (val != null && val.Outputs.List.Length == 1 && val.Outputs.List[0] != null && val.Outputs.List[0].OperandExpr == legacyBranchExplorer.BranchInfo[k]._iopTo.OperandExpr)
					{
						inw.RemoveNetworkItem(l);
						legacyBranchExplorer.UpdateIndexes(l);
						break;
					}
				}
			}
		}
		legacyBranchExplorer = new LegacyBranchExplorer(inw);
		if (legacyBranchExplorer.BranchInfo != null)
		{
			for (int m = 0; m < legacyBranchExplorer.BranchInfo.Length; m++)
			{
				if (legacyBranchExplorer.BranchInfo[m]._opFrom.Count != 1 || legacyBranchExplorer.BranchInfo[m]._ibtDestination.Count != 1)
				{
					continue;
				}
				IBoxTree ibtSource = legacyBranchExplorer.BranchInfo[m]._ibtSource;
				IBoxTree val2 = legacyBranchExplorer.BranchInfo[m]._ibtDestination[0];
				if (ibtSource == null || val2 == null)
				{
					continue;
				}
				inw.RemoveNetworkItem(legacyBranchExplorer.BranchInfo[m]._index);
				legacyBranchExplorer.UpdateIndexes(legacyBranchExplorer.BranchInfo[m]._index);
				int num3 = -1;
				IBoxTreeBox val3 = (IBoxTreeBox)(object)((val2 is IBoxTreeBox) ? val2 : null);
				if (val3 != null)
				{
					IBoxTree[] inputItemList = val3.InputItemList;
					for (int n = 0; n < inputItemList.Length; n++)
					{
						IBoxTree obj = inputItemList[n];
						IBoxTreeOperand val4 = (IBoxTreeOperand)(object)((obj is IBoxTreeOperand) ? obj : null);
						if (val4 != null)
						{
							IOperand operand = val4.Operand;
							if (operand != null && operand.OperandExpr == legacyBranchExplorer.BranchInfo[m]._stName)
							{
								num3 = n;
								break;
							}
						}
					}
				}
				else
				{
					num3 = 0;
				}
				if (num3 != -1)
				{
					val2.SetInputTree(num3, ibtSource);
				}
				for (int num4 = 0; num4 < inw.NetworkItemCount; num4++)
				{
					IBoxTree tree3 = inw.GetTree(num4);
					if (tree3 != null && ((INWLItem)tree3).Id == legacyBranchExplorer.BranchInfo[m]._idSourceNetworkItem)
					{
						inw.RemoveNetworkItem(num4);
						legacyBranchExplorer.UpdateIndexes(num4);
						break;
					}
				}
			}
		}
		if (inw.NetworkItemCount > 0)
		{
			IBoxTree tree4 = inw.GetTree(inw.NetworkItemCount - 1);
			IBoxTreeBox val5 = (IBoxTreeBox)(object)((tree4 is IBoxTreeBox) ? tree4 : null);
			if (val5 != null && val5.Outputs.List.Length > 1)
			{
				int num5 = -1;
				bool flag = false;
				for (int num6 = 0; num6 < val5.Outputs.List.Length; num6++)
				{
					IOperand val6 = val5.Outputs.List[num6];
					if (val6 == null)
					{
						flag = true;
						break;
					}
					if (num5 == -1 && (val6.OperandExpr == null || val6.OperandExpr == "" || val6.OperandExpr == "???"))
					{
						num5 = num6;
					}
				}
				if (!flag && num5 != -1)
				{
					val5.Outputs.InsertOutputItem(num5, (IOperand)null);
					val5.Outputs.RemoveOutputItem(num5 + 1);
				}
			}
		}
		Common.NormalizeNetwork(inw);
	}

	internal void ProcessNetworkCut(NWLCurrentSelection nwlcursel, IBoxTreeBox ibtb, LList<int> nSubnetworksToRemove, bool bBoxLosesMainOutput)
	{
		bool flag = false;
		bool flag2 = false;
		if (ibtb.InputParams.Names.Length == 0 && ibtb.InputItemList.Length == 0)
		{
			flag = true;
		}
		if (ibtb.OutputParams.Names.Length == 0)
		{
			flag2 = true;
		}
		if (!flag && !flag2 && !bBoxLosesMainOutput)
		{
			return;
		}
		int indexNetworkItem = nwlcursel.IndexNetworkItem;
		nwlcursel.CurrentNetwork.GetTree(indexNetworkItem);
		LDictionary<int, BranchInformation> branches = new BranchExplorer(nwlcursel.CurrentNetwork).Branches;
		if (branches != null)
		{
			if (flag2 || bBoxLosesMainOutput)
			{
				CollectDestinations(branches, indexNetworkItem, nSubnetworksToRemove);
			}
			if (flag)
			{
				CollectSources(branches, indexNetworkItem, nSubnetworksToRemove);
			}
		}
	}

	private void CollectDestinations(LDictionary<int, BranchInformation> branches, int nNetwork, LList<int> destinations)
	{
		if (branches == null)
		{
			return;
		}
		BranchInformation outputBranchBySource = Common.GetOutputBranchBySource(branches, nNetwork);
		if (outputBranchBySource == null)
		{
			return;
		}
		int[] destinations2 = outputBranchBySource.Destinations;
		foreach (int num in destinations2)
		{
			if (!destinations.Contains(num))
			{
				destinations.Add(num);
			}
			Common.GetOutputBranchBySource(branches, num);
			CollectDestinations(branches, num, destinations);
		}
	}

	private void CollectSources(LDictionary<int, BranchInformation> branches, int nNetwork, LList<int> sources)
	{
		if (branches == null)
		{
			return;
		}
		BranchInformation inputBranchBySource = Common.GetInputBranchBySource(branches, nNetwork);
		if (inputBranchBySource == null)
		{
			return;
		}
		int[] destinations = inputBranchBySource.Destinations;
		foreach (int num in destinations)
		{
			if (num != nNetwork)
			{
				if (!sources.Contains(num))
				{
					sources.Add(num);
				}
				CollectDestinations(branches, num, sources);
			}
		}
		if (!sources.Contains(inputBranchBySource.Source))
		{
			sources.Add(inputBranchBySource.Source);
		}
		CollectSources(branches, inputBranchBySource.Source, sources);
	}

	internal INetwork SortSubnetworks(INetwork inw)
	{
		return new SubnetworkSorter(inw).GetSortedNetwork();
	}

	internal void SortBranches(INetwork inw)
	{
		//IL_0001: Unknown result type (might be due to invalid IL or missing references)
		//IL_0007: Invalid comparison between Unknown and I4
		//IL_01a3: Unknown result type (might be due to invalid IL or missing references)
		if ((int)View == 1)
		{
			int i = 0;
			for (int j = 0; j < inw.NetworkItemCount; j++)
			{
				IBoxTree tree = inw.GetTree(j);
				if (tree == null)
				{
					continue;
				}
				for (; i <= j || (i < inw.NetworkItemCount && inw.GetSplitPoint(i) == null); i++)
				{
				}
				if (i >= inw.NetworkItemCount)
				{
					break;
				}
				IOperand[] array = null;
				IBoxTreeBox val = (IBoxTreeBox)(object)((tree is IBoxTreeBox) ? tree : null);
				if (val != null)
				{
					array = val.Outputs.List;
				}
				else
				{
					IBoxTreeAssign val2 = (IBoxTreeAssign)(object)((tree is IBoxTreeAssign) ? tree : null);
					if (val2 != null)
					{
						array = val2.Outputs.List;
					}
				}
				if (array == null)
				{
					continue;
				}
				for (int k = 0; k < array.Length; k++)
				{
					if (array[k] == null)
					{
						continue;
					}
					for (int l = i; l < inw.NetworkItemCount && inw.GetSplitPoint(l) != null; l++)
					{
						IOperand splitPoint = inw.GetSplitPoint(l);
						if (array[k].OperandExpr == splitPoint.OperandExpr)
						{
							if (l != i)
							{
								inw.RemoveNetworkItem(l);
								inw.InsertSplitPoint(i, splitPoint);
							}
							i++;
							break;
						}
					}
				}
			}
			for (int m = 0; m < inw.NetworkItemCount; m++)
			{
				IBoxTree tree2 = inw.GetTree(m);
				if (tree2 == null)
				{
					continue;
				}
				LegacyBranchReferenceFinder legacyBranchReferenceFinder = new LegacyBranchReferenceFinder(inw);
				tree2.Visit((IBoxTreeVisitor)(object)legacyBranchReferenceFinder);
				if (legacyBranchReferenceFinder.HighestBranchIndex > m && legacyBranchReferenceFinder.HighestBranchIndex != -1)
				{
					int n;
					for (n = legacyBranchReferenceFinder.HighestBranchIndex; n < inw.NetworkItemCount && inw.GetSplitPoint(n) != null; n++)
					{
					}
					inw.RemoveNetworkItem(m);
					if (n < inw.NetworkItemCount)
					{
						inw.InsertTree(n, tree2);
					}
					else
					{
						inw.AppendTree(tree2);
					}
				}
			}
		}
		if ((int)View != 0)
		{
			return;
		}
		int num = 0;
		int num2 = inw.NetworkItemCount - 1;
		while (num2 >= 0 && inw.GetTree(num2) != null)
		{
			num2--;
		}
		num2++;
		for (int num3 = 0; num3 < num2 - num; num3++)
		{
			IBoxTree tree3 = inw.GetTree(num3);
			IBoxTreeAssign val3 = (IBoxTreeAssign)(object)((tree3 is IBoxTreeAssign) ? tree3 : null);
			if (val3 == null)
			{
				continue;
			}
			IOperand[] list = val3.Outputs.List;
			if (list.Length != 0 && (list[0].OperandExpr.Length < 5 || list[0].OperandExpr.Substring(0, 2) != "_B"))
			{
				if (num2 < inw.NetworkItemCount)
				{
					inw.InsertTree(num2, (IBoxTree)(object)val3);
				}
				else
				{
					inw.AppendTree((IBoxTree)(object)val3);
				}
				inw.RemoveNetworkItem(num3);
				num3--;
				num++;
			}
		}
	}

	internal void AddEN(string[] arguments)
	{
		//IL_02ad: Unknown result type (might be due to invalid IL or missing references)
		//IL_0049: Unknown result type (might be due to invalid IL or missing references)
		//IL_004f: Invalid comparison between Unknown and I4
		//IL_0137: Unknown result type (might be due to invalid IL or missing references)
		//IL_013e: Invalid comparison between Unknown and I4
		//IL_0141: Unknown result type (might be due to invalid IL or missing references)
		//IL_0148: Invalid comparison between Unknown and I4
		//IL_0213: Unknown result type (might be due to invalid IL or missing references)
		//IL_021a: Invalid comparison between Unknown and I4
		//IL_014b: Unknown result type (might be due to invalid IL or missing references)
		//IL_0152: Invalid comparison between Unknown and I4
		//IL_00bb: Unknown result type (might be due to invalid IL or missing references)
		//IL_00c2: Invalid comparison between Unknown and I4
		//IL_021d: Unknown result type (might be due to invalid IL or missing references)
		//IL_0224: Invalid comparison between Unknown and I4
		//IL_0155: Unknown result type (might be due to invalid IL or missing references)
		//IL_015c: Invalid comparison between Unknown and I4
		//IL_00c8: Unknown result type (might be due to invalid IL or missing references)
		//IL_00cf: Invalid comparison between Unknown and I4
		//IL_0227: Unknown result type (might be due to invalid IL or missing references)
		//IL_022e: Invalid comparison between Unknown and I4
		//IL_015f: Unknown result type (might be due to invalid IL or missing references)
		//IL_0166: Invalid comparison between Unknown and I4
		//IL_00d5: Unknown result type (might be due to invalid IL or missing references)
		//IL_00dc: Invalid comparison between Unknown and I4
		INWLImplementationObject implementationObject = GetImplementationObject(bToModify: false);
		if (implementationObject == null)
		{
			return;
		}
		NWLCurrentSelection nWLCurrentSelection = new NWLCurrentSelection(arguments, 0, implementationObject, bCloneNetwork: true);
		object workObject = nWLCurrentSelection.WorkObject;
		IBoxTreeBox val = (IBoxTreeBox)((workObject is IBoxTreeBox) ? workObject : null);
		if (val == null)
		{
			return;
		}
		IOperand[] list = val.Outputs.List;
		bool enByPropertyOrParam = Common.GetEnByPropertyOrParam(val);
		Common.GetEnoByPropertyOrParam(val);
		if (!enByPropertyOrParam)
		{
			if ((int)View == 1)
			{
				IBoxTreeBox val2 = null;
				if (val.InputItemList.Length != 0)
				{
					IBoxTree obj = val.InputItemList[0];
					val2 = (IBoxTreeBox)(object)((obj is IBoxTreeBox) ? obj : null);
					if (val2 != null && !Common.GetEnoByPropertyOrParam(val2))
					{
						val2 = null;
					}
				}
				if (val2 != null)
				{
					val.InsertInputItem(1, (IBoxTree)(object)APEnvironment.CreateBoxTreeOperand());
				}
				else
				{
					val.InsertInputItem(0, (IBoxTree)(object)APEnvironment.CreateBoxTreeOperand());
				}
				val.InputParams.InsertParam(0, "EN", "BOOL");
				if (list.Length == 0 && (int)val.CallType != 93 && (int)val.CallType != 88 && (int)val.CallType != 60)
				{
					val.OutputParams.InsertParam(0, "", "");
					val.Outputs.InsertOutputItem(0, APEnvironment.CreateOperand());
				}
			}
			else
			{
				if (val.InputItemList.Length != 0)
				{
					val.InsertInputItem(0, val.InputItemList[0]);
					if (val.InputParams.Names.Length != 0 || ((int)val.CallType != 93 && (int)val.CallType != 88 && (int)val.CallType != 60 && (int)val.CallType != 87 && (int)val.CallType != 118))
					{
						if (val.InputItemList[0] is IBoxTreeOperand)
						{
							((IBoxTree)val).SetInputTree(0, (IBoxTree)(object)APEnvironment.CreateBoxTreeOperand());
						}
						else
						{
							((IBoxTree)val).SetInputTree(1, (IBoxTree)(object)APEnvironment.CreateBoxTreeOperand());
						}
					}
					else
					{
						val.RemoveInputItem(1);
					}
				}
				else
				{
					val.InsertInputItem(0, (IBoxTree)(object)APEnvironment.CreateBoxTreeOperand());
				}
				val.InputParams.InsertParam(0, "EN", "BOOL");
			}
			if (val.Outputs.List.Length != 0)
			{
				val.Outputs.InsertOutputItem(0, val.Outputs.List[0]);
				val.Outputs.RemoveOutputItem(1);
				if (val.OutputParams.Names.Length != 0)
				{
					val.Outputs.InsertOutputItem(1, APEnvironment.CreateOperand());
				}
			}
			else
			{
				if ((int)val.CallType != 93 && (int)val.CallType != 88 && (int)val.CallType != 60)
				{
					val.OutputParams.InsertParam(0, "", "");
					val.Outputs.InsertOutputItem(0, APEnvironment.CreateOperand());
				}
				val.Outputs.InsertOutputItem(0, (IOperand)null);
			}
			val.OutputParams.InsertParam(0, "ENO", "BOOL");
			if (val is IBoxTreeBox5)
			{
				((IBoxTreeBox5)((val is IBoxTreeBox5) ? val : null)).En = true;
				((IBoxTreeBox5)((val is IBoxTreeBox5) ? val : null)).Eno = true;
			}
		}
		else
		{
			if ((int)View == 0 && val.InputItemList.Length > 1)
			{
				if (val.InputItemList[0] is IBoxTreeOperand)
				{
					val.RemoveInputItem(0);
				}
				else
				{
					val.RemoveInputItem(1);
				}
			}
			else
			{
				IBoxTree val3 = val.InputItemList[0];
				val.RemoveInputItem(0);
				if (val3 != null && val3 is IBoxTreeBox && val.InputItemList.Length >= 1)
				{
					Common.ReplaceBoxInput(val, 0, val3);
				}
			}
			val.InputParams.RemoveParam(0);
			val.Outputs.RemoveOutputItem(0);
			if (val.Outputs.List.Length != 0)
			{
				val.Outputs.RemoveOutputItem(0);
				val.Outputs.InsertOutputItem(0, (IOperand)null);
			}
			val.OutputParams.RemoveParam(0);
			if (val is IBoxTreeBox5)
			{
				((IBoxTreeBox5)((val is IBoxTreeBox5) ? val : null)).En = false;
				((IBoxTreeBox5)((val is IBoxTreeBox5) ? val : null)).Eno = false;
			}
		}
		PerformAction((IUndoableAction)(object)new ReplaceNetworkAction(this, nWLCurrentSelection.IndexCurrentNetwork, nWLCurrentSelection.CurrentNetwork));
		Select(PositionHelper.CombinePosition(NWLElementPosition.Combine(((INWLItem)val).Id, 105553116266496L), 0), -1);
	}

	internal INWLImplementationObject GetImplementationObject(bool bToModify)
	{
		//IL_0011: Unknown result type (might be due to invalid IL or missing references)
		//IL_0017: Expected O, but got Unknown
		object implementationObject = Adapter.GetImplementationObject(bToModify);
		if (implementationObject != null)
		{
			return (INWLImplementationObject)implementationObject;
		}
		return null;
	}

	public bool CanExecuteStandardCommand(Guid commandGuid)
	{
		//IL_015a: Unknown result type (might be due to invalid IL or missing references)
		//IL_0161: Expected O, but got Unknown
		//IL_0171: Unknown result type (might be due to invalid IL or missing references)
		//IL_0178: Invalid comparison between Unknown and I4
		//IL_017c: Unknown result type (might be due to invalid IL or missing references)
		//IL_0183: Invalid comparison between Unknown and I4
		//IL_0187: Unknown result type (might be due to invalid IL or missing references)
		//IL_018e: Invalid comparison between Unknown and I4
		//IL_0192: Unknown result type (might be due to invalid IL or missing references)
		//IL_0199: Invalid comparison between Unknown and I4
		INWLImplementationObject implementationObject = GetImplementationObject(bToModify: false);
		if (implementationObject != null)
		{
			bool bReplaceCell = false;
			AbstractNWLCell abstractNWLCell = _gfxEdControl.FocusedCell as AbstractNWLCell;
			if (abstractNWLCell == null && (commandGuid == Common.GUID_EDITDELETE || commandGuid == Common.GUID_EDITCUT || commandGuid == Common.GUID_EDITCOPY))
			{
				return false;
			}
			if (abstractNWLCell is NWLNavigationConnectorCell)
			{
				if (commandGuid == Common.GUID_EDITDELETE || commandGuid == Common.GUID_EDITCUT || commandGuid == Common.GUID_EDITCOPY)
				{
					return false;
				}
				bReplaceCell = true;
			}
			if (_curSel == null)
			{
				string[] selectionAsArgument = GetSelectionAsArgument(new LList<string>(), bReplaceCell);
				_curSel = new NWLCurrentSelection(selectionAsArgument, 0, implementationObject, bCloneNetwork: false);
			}
			if ((commandGuid == Common.GUID_EDITDELETE || commandGuid == Common.GUID_EDITCUT) && !IsOnline && _curSel.CurrentNetwork != null)
			{
				if (abstractNWLCell is AbstractNWLConnectorCell)
				{
					return (abstractNWLCell as AbstractNWLConnectorCell).CanDelete;
				}
				if (_curSel.TypeOfFocusedElement == 140737488355328L || _curSel.TypeOfFocusedElement == 158329674399744L)
				{
					return false;
				}
				if (_curSel.TypeOfFocusedElement == 0L && _curSel.WorkObject is IOperand && _curSel.Parent is IBoxTreeBox)
				{
					IBoxTreeBox val = (IBoxTreeBox)_curSel.Parent;
					if (val.Instance.OperandExpr == null && (int)val.CallType != 93 && (int)val.CallType != 60 && (int)val.CallType != 118 && (int)val.CallType != 87)
					{
						return false;
					}
				}
				if (_curSel.WorkObject is IBoxTreeBox && _curSel.TypeOfFocusedElement == 0L)
				{
					return false;
				}
				return true;
			}
			if (commandGuid == Common.GUID_EDITCOPY && _curSel.CurrentNetwork != null)
			{
				if (_curSel.WorkObject is IBoxTreeDemux)
				{
					return false;
				}
				if (_curSel.WorkObject is IBoxTreeBox && (_curSel.TypeOfFocusedElement == 158329674399744L || _curSel.TypeOfFocusedElement == 140737488355328L))
				{
					return false;
				}
				if (_curSel.WorkObject is IBoxTreeTerminator)
				{
					return false;
				}
				if (_curSel.SelectedNetworkItems.Distinct().Skip(1).Any())
				{
					return false;
				}
				return true;
			}
			if (commandGuid == Common.GUID_EDITPASTE && !IsOnline)
			{
				return Adapter.CanPaste(_curSel);
			}
			if (commandGuid == Common.GUID_EDITUNDO && !IsOnline)
			{
				return _undoMgr.CanUndo;
			}
			if (commandGuid == Common.GUID_EDITREDO && !IsOnline)
			{
				return _undoMgr.CanRedo;
			}
		}
		return false;
	}

	public void ExecuteStandardCommand(Guid commandGuid)
	{
		//IL_18aa: Unknown result type (might be due to invalid IL or missing references)
		//IL_18b1: Expected O, but got Unknown
		//IL_01bf: Unknown result type (might be due to invalid IL or missing references)
		//IL_1a0d: Unknown result type (might be due to invalid IL or missing references)
		//IL_22e8: Unknown result type (might be due to invalid IL or missing references)
		//IL_235d: Unknown result type (might be due to invalid IL or missing references)
		//IL_25bf: Unknown result type (might be due to invalid IL or missing references)
		//IL_2b26: Unknown result type (might be due to invalid IL or missing references)
		//IL_237f: Unknown result type (might be due to invalid IL or missing references)
		//IL_2456: Unknown result type (might be due to invalid IL or missing references)
		//IL_1c8a: Unknown result type (might be due to invalid IL or missing references)
		//IL_2b3e: Unknown result type (might be due to invalid IL or missing references)
		//IL_2520: Unknown result type (might be due to invalid IL or missing references)
		//IL_2731: Unknown result type (might be due to invalid IL or missing references)
		//IL_23cb: Unknown result type (might be due to invalid IL or missing references)
		//IL_23d5: Expected O, but got Unknown
		//IL_1132: Unknown result type (might be due to invalid IL or missing references)
		//IL_24a2: Unknown result type (might be due to invalid IL or missing references)
		//IL_24ac: Expected O, but got Unknown
		//IL_1af1: Unknown result type (might be due to invalid IL or missing references)
		//IL_16a4: Unknown result type (might be due to invalid IL or missing references)
		//IL_1736: Unknown result type (might be due to invalid IL or missing references)
		//IL_1187: Unknown result type (might be due to invalid IL or missing references)
		//IL_15b4: Unknown result type (might be due to invalid IL or missing references)
		//IL_0961: Unknown result type (might be due to invalid IL or missing references)
		//IL_07dc: Unknown result type (might be due to invalid IL or missing references)
		//IL_078d: Unknown result type (might be due to invalid IL or missing references)
		//IL_073a: Unknown result type (might be due to invalid IL or missing references)
		//IL_06f1: Unknown result type (might be due to invalid IL or missing references)
		//IL_13c6: Unknown result type (might be due to invalid IL or missing references)
		//IL_0a15: Unknown result type (might be due to invalid IL or missing references)
		//IL_0f9b: Unknown result type (might be due to invalid IL or missing references)
		//IL_14e8: Unknown result type (might be due to invalid IL or missing references)
		//IL_0ce1: Unknown result type (might be due to invalid IL or missing references)
		//IL_1539: Unknown result type (might be due to invalid IL or missing references)
		//IL_0e9f: Unknown result type (might be due to invalid IL or missing references)
		//IL_0e88: Unknown result type (might be due to invalid IL or missing references)
		//IL_0e92: Expected O, but got Unknown
		//IL_0d0b: Unknown result type (might be due to invalid IL or missing references)
		//IL_1012: Unknown result type (might be due to invalid IL or missing references)
		if (commandGuid == Common.GUID_EDITCUT)
		{
			ExecuteStandardCommand(Common.GUID_EDITCOPY);
			ExecuteStandardCommand(Common.GUID_EDITDELETE);
			return;
		}
		INWLImplementationObject implementationObject = GetImplementationObject(bToModify: false);
		if (implementationObject == null)
		{
			return;
		}
		if (commandGuid != Common.GUID_EDITCOPY)
		{
			GeneralActionsBeforeCommand();
		}
		string[] selectionAsArgument = GetSelectionAsArgument(new LList<string>(), bReplaceCell: true);
		if (commandGuid == Common.GUID_EDITDELETE)
		{
			NWLCurrentSelection nWLCurrentSelection = new NWLCurrentSelection(selectionAsArgument, 0, implementationObject, bCloneNetwork: true);
			long num = -1L;
			if (nWLCurrentSelection.CurrentNetwork == null)
			{
				return;
			}
			long id = ((INWLItem)nWLCurrentSelection.CurrentNetwork).Id;
			try
			{
				if (Ad.IsSafetyEditor && nWLCurrentSelection.TypeOfFocusedElement == 87960930222080L)
				{
					nWLCurrentSelection.CurrentNetwork.RemoveNetworkItem(nWLCurrentSelection.IndexNetworkItem);
					PerformAction((IUndoableAction)(object)new ReplaceNetworkAction(this, nWLCurrentSelection.IndexCurrentNetwork, nWLCurrentSelection.CurrentNetwork));
					Select(PositionHelper.CombinePosition(NWLElementPosition.Combine(((INWLItem)nWLCurrentSelection.CurrentNetwork).Id, 0L), 0), -1);
				}
				else if (nWLCurrentSelection.WorkObject == null && (nWLCurrentSelection.TypeOfFocusedElement == 123145302310912L || nWLCurrentSelection.TypeOfFocusedElement == 17592186044416L || nWLCurrentSelection.TypeOfFocusedElement == 35184372088832L))
				{
					_gfxEdControl.FocusedCell.Text = "";
					Select(PositionHelper.CombinePosition(NWLElementPosition.Combine(((INWLItem)nWLCurrentSelection.CurrentNetwork).Id, 0L), 0), -1);
				}
				else if (nWLCurrentSelection.WorkObject is IBoxTreeDemux)
				{
					nWLCurrentSelection.CurrentNetwork.RemoveNetworkItem(nWLCurrentSelection.IndexNetworkItem);
					NormalizeNetwork(nWLCurrentSelection.CurrentNetwork);
					PerformAction((IUndoableAction)(object)new ReplaceNetworkAction(this, nWLCurrentSelection.IndexCurrentNetwork, nWLCurrentSelection.CurrentNetwork));
					IBoxTree topLevelTreeAfterDelete = GetTopLevelTreeAfterDelete(nWLCurrentSelection.CurrentNetwork, nWLCurrentSelection.IndexNetworkItem);
					if (topLevelTreeAfterDelete != null)
					{
						Select(PositionHelper.CombinePosition(Common.GetElementPos(topLevelTreeAfterDelete, _dmView), 0), -1);
					}
					else
					{
						Select(PositionHelper.CombinePosition(NWLElementPosition.Combine(((INWLItem)nWLCurrentSelection.CurrentNetwork).Id, 0L), 0), -1);
					}
				}
				else if (nWLCurrentSelection.TypeOfFocusedElement == 193514046488576L)
				{
					nWLCurrentSelection.CurrentNetwork.RemoveNetworkItem(nWLCurrentSelection.IndexNetworkItem);
					NormalizeNetwork(nWLCurrentSelection.CurrentNetwork);
					PerformAction((IUndoableAction)(object)new ReplaceNetworkAction(this, nWLCurrentSelection.IndexCurrentNetwork, nWLCurrentSelection.CurrentNetwork));
					IBoxTree topLevelTreeAfterDelete2 = GetTopLevelTreeAfterDelete(nWLCurrentSelection.CurrentNetwork, nWLCurrentSelection.IndexNetworkItem);
					if (topLevelTreeAfterDelete2 != null)
					{
						Select(PositionHelper.CombinePosition(NWLElementPosition.Combine(((INWLItem)topLevelTreeAfterDelete2).Id, 193514046488576L), 0), -1);
					}
					else
					{
						Select(PositionHelper.CombinePosition(NWLElementPosition.Combine(((INWLItem)nWLCurrentSelection.CurrentNetwork).Id, 0L), 0), -1);
					}
				}
				else if (nWLCurrentSelection.WorkObject == null && nWLCurrentSelection.IndexCurrentNetwork != -1)
				{
					INetwork[] networkList = implementationObject.NetworkList;
					int num2 = -1;
					LList<int> lList = new LList<int>();
					for (int i = 0; i < networkList.Length; i++)
					{
						INetwork val = networkList[i];
						for (int num3 = nWLCurrentSelection.SelectedItems.Length - 1; num3 >= 0; num3--)
						{
							if (((INWLItem)val).Id == nWLCurrentSelection.SelectedItems[num3].Id)
							{
								if (_startPointSel != null && ((INWLItem)_startPointSel.CurrentNetwork).Id == ((INWLItem)val).Id)
								{
									_startPointSel = null;
								}
								if (num2 == -1)
								{
									num2 = i;
								}
								lList.Add(i);
							}
						}
					}
					if (num2 == -1)
					{
						num2 = nWLCurrentSelection.IndexCurrentNetwork;
					}
					if (lList.Count > 0)
					{
						PerformAction((IUndoableAction)(object)new RemoveMultipleNetworksAction(this, lList));
					}
					implementationObject = GetImplementationObject(bToModify: false);
					int num4 = implementationObject.NetworkList.Length;
					if (num2 >= num4)
					{
						num2 = num4 - 1;
					}
					long num5 = -1L;
					if (num2 >= 0)
					{
						num5 = ((INWLItem)implementationObject.GetNetwork(num2)).Id;
					}
					if (num5 != -1)
					{
						Select(PositionHelper.CombinePosition(NWLElementPosition.Combine(num5, 0L), 0), -1);
					}
				}
				else if (nWLCurrentSelection.WorkObject != null && nWLCurrentSelection.CurrentNetwork is INetworkWithIL && ((INetworkWithIL)/*isinst with value type is only supported in some contexts*/).ILActive)
				{
					INetwork currentNetwork = nWLCurrentSelection.CurrentNetwork;
					INetworkWithIL val2 = (INetworkWithIL)(object)((currentNetwork is INetworkWithIL) ? currentNetwork : null);
					int[] iLStatementSelection = GetILStatementSelection(val2);
					if (iLStatementSelection.Length == 0)
					{
						return;
					}
					int num6 = nWLCurrentSelection.IndexInParent;
					for (int num7 = iLStatementSelection.Length - 1; num7 >= 0; num7--)
					{
						if (iLStatementSelection[num7] < num6)
						{
							num6--;
						}
						val2.RemoveILLine(iLStatementSelection[num7]);
					}
					PerformAction((IUndoableAction)(object)new ReplaceNetworkAction(this, nWLCurrentSelection.IndexCurrentNetwork, nWLCurrentSelection.CurrentNetwork));
					if (val2.ILLineCount > num6)
					{
						SelectILLine(nWLCurrentSelection.IndexCurrentNetwork, ((INWLItem)val2.GetILLine(num6)).Id, bOpenForEdit: true);
					}
					else if (val2.ILLineCount > 1)
					{
						SelectILLine(nWLCurrentSelection.IndexCurrentNetwork, ((INWLItem)val2.GetILLine(val2.ILLineCount - 1)).Id, bOpenForEdit: true);
					}
				}
				else
				{
					if (nWLCurrentSelection.IndexCurrentNetwork == -1)
					{
						return;
					}
					BoxTreeRangeSelection boxTreeRangeSelection = new BoxTreeRangeSelection(nWLCurrentSelection);
					if (boxTreeRangeSelection.RangeParent != null)
					{
						IBoxTree rangeParent = boxTreeRangeSelection.RangeParent;
						IBoxTreeBox val3 = (IBoxTreeBox)(object)((rangeParent is IBoxTreeBox) ? rangeParent : null);
						if (val3 != null)
						{
							string text = val3.BoxType.ToUpperInvariant().Trim();
							if ((text == "AND" || text == "OR") && boxTreeRangeSelection.StartIndex >= 0 && boxTreeRangeSelection.EndIndex > boxTreeRangeSelection.StartIndex)
							{
								for (int num8 = boxTreeRangeSelection.EndIndex; num8 >= boxTreeRangeSelection.StartIndex; num8--)
								{
									val3.RemoveInputItem(num8);
								}
								if (NormalizeBoxTree(nWLCurrentSelection.CurrentNetwork.GetTree(nWLCurrentSelection.IndexNetworkItem)) == null)
								{
									nWLCurrentSelection.CurrentNetwork.RemoveNetworkItem(nWLCurrentSelection.IndexNetworkItem);
								}
								NormalizeNetwork(nWLCurrentSelection.CurrentNetwork);
								PerformAction((IUndoableAction)(object)new ReplaceNetworkAction(this, nWLCurrentSelection.IndexCurrentNetwork, nWLCurrentSelection.CurrentNetwork));
								return;
							}
						}
					}
					if (nWLCurrentSelection.WorkObject is IOperand)
					{
						if (nWLCurrentSelection.TypeOfFocusedElement == 123145302310912L || nWLCurrentSelection.TypeOfFocusedElement == 0L)
						{
							if (_gfxEdControl.FocusedCell is NWLTextCell && (_gfxEdControl.FocusedCell as NWLTextCell).Editable)
							{
								_gfxEdControl.FocusedCell.Text = "";
							}
							return;
						}
						object workObject = nWLCurrentSelection.WorkObject;
						IOperand val4 = (IOperand)((workObject is IOperand) ? workObject : null);
						IBoxTree obj = nWLCurrentSelection.Parent;
						IBoxTreeAssign val5 = (IBoxTreeAssign)(object)((obj is IBoxTreeAssign) ? obj : null);
						if (val5 != null)
						{
							for (int num9 = val5.Outputs.List.Length - 1; num9 >= 0; num9--)
							{
								IOperand val6 = val5.Outputs.List[num9];
								for (int j = 0; j < nWLCurrentSelection.SelectedItems.Length; j++)
								{
									if (nWLCurrentSelection.SelectedItems[j].Id == ((INWLItem)val6).Id)
									{
										if (val5.Outputs.List.Length > 1)
										{
											val5.Outputs.RemoveOutputItem(num9);
											num = ((num9 >= val5.Outputs.List.Length) ? NWLElementPosition.Combine(((INWLItem)val5.Outputs.List[val5.Outputs.List.Length - 1]).Id, ((int)_dmView == 0) ? 105553116266496L : 52776558133248L) : NWLElementPosition.Combine(((INWLItem)val5.Outputs.List[num9]).Id, ((int)_dmView == 0) ? 105553116266496L : 52776558133248L));
										}
										else if (nWLCurrentSelection.ParentParent != null)
										{
											nWLCurrentSelection.ParentParent.SetInputTree(nWLCurrentSelection.IndexInParentParent, val5.RValue);
											num = Common.GetVisibleElementOfTree(ProjectHandle, ObjectGuid, _dmView, nWLCurrentSelection.ParentParent, -1, bInput: true, bPreferBoxed: true, bText: false);
										}
										else
										{
											nWLCurrentSelection.CurrentNetwork.InsertTree(nWLCurrentSelection.IndexNetworkItem, val5.RValue);
											nWLCurrentSelection.CurrentNetwork.RemoveNetworkItem(nWLCurrentSelection.IndexNetworkItem + 1);
											num = Common.GetVisibleElementOfTree(ProjectHandle, ObjectGuid, _dmView, val5.RValue, -1, bInput: true, bPreferBoxed: true, bText: false);
										}
										break;
									}
								}
							}
							NormalizeNetwork(nWLCurrentSelection.CurrentNetwork);
							PerformAction((IUndoableAction)(object)new ReplaceNetworkAction(this, nWLCurrentSelection.IndexCurrentNetwork, nWLCurrentSelection.CurrentNetwork));
							if (num != -1)
							{
								Select(PositionHelper.CombinePosition(num, 0), -1);
							}
							return;
						}
						IBoxTree obj2 = nWLCurrentSelection.Parent;
						IBoxTreeBox val7 = (IBoxTreeBox)(object)((obj2 is IBoxTreeBox) ? obj2 : null);
						if (val7 == null)
						{
							return;
						}
						if (nWLCurrentSelection.TypeOfFocusedElement == 0L)
						{
							val4.OperandExpr = string.Empty;
							IOperand5 val8 = (IOperand5)(object)((val4 is IOperand5) ? val4 : null);
							if (val8 != null)
							{
								string text2 = (val8.TheSymbolComment = string.Empty);
								string theAddress = (((IOperand)val8).Comment = text2);
								val8.TheAddress = theAddress;
							}
							else
							{
								string text2 = (val4.SymbolComment = string.Empty);
								string theAddress = (val4.Comment = text2);
								val4.Address = theAddress;
							}
							PerformAction((IUndoableAction)(object)new ReplaceNetworkAction(this, nWLCurrentSelection.IndexCurrentNetwork, nWLCurrentSelection.CurrentNetwork));
							Select(PositionHelper.CombinePosition(NWLElementPosition.Combine(((INWLItem)val4).Id, 0L), 0), -1);
						}
						else if (val7.Outputs.List.Length > nWLCurrentSelection.IndexInParent)
						{
							val7.Outputs.RemoveOutputItem(nWLCurrentSelection.IndexInParent);
							if (val7.OutputParams.Names.Length > nWLCurrentSelection.IndexInParent)
							{
								val7.OutputParams.RemoveParam(nWLCurrentSelection.IndexInParent);
							}
							if ((int)_dmView == 0)
							{
								NormalizeBoxTree(nWLCurrentSelection.CurrentNetwork.GetTree(nWLCurrentSelection.IndexNetworkItem));
							}
							NormalizeNetwork(nWLCurrentSelection.CurrentNetwork);
							PerformAction((IUndoableAction)(object)new ReplaceNetworkAction(this, nWLCurrentSelection.IndexCurrentNetwork, nWLCurrentSelection.CurrentNetwork));
							int num10 = ((nWLCurrentSelection.IndexInParent >= val7.Outputs.List.Length) ? (val7.Outputs.List.Length - 1) : nWLCurrentSelection.IndexInParent);
							num = ((num10 <= 0 || val7.Outputs.List[num10] == null) ? Common.GetElementPos((IBoxTree)(object)val7, _dmView) : NWLElementPosition.Combine(((INWLItem)val7.Outputs.List[num10]).Id, 52776558133248L));
							Select(PositionHelper.CombinePosition(num, 0), -1);
						}
						return;
					}
					if (nWLCurrentSelection.WorkObject is IBoxTreeBox)
					{
						IList<long> list = new LList<long>();
						if (_gfxEdControl.SelectedCells.Count > 0)
						{
							foreach (GfxCell selectedCell in _gfxEdControl.SelectedCells)
							{
								if (selectedCell is NWLBoxCell)
								{
									long getItemId = (selectedCell as NWLBoxCell).GetItemId;
									if (selectedCell.Focused)
									{
										list.Insert(0, getItemId);
									}
									else
									{
										list.Add(getItemId);
									}
								}
							}
						}
						object workObject2 = nWLCurrentSelection.WorkObject;
						long id2 = ((INWLItem)((workObject2 is IBoxTreeBox) ? workObject2 : null)).Id;
						if (!list.Contains(id2))
						{
							list.Add(id2);
						}
						_gfxEdControl.BeginUpdate();
						_undoMgr.BeginCompoundAction("Multipe Box Deletion");
						try
						{
							for (int k = 0; k < list.Count; k++)
							{
								if (k > 0)
								{
									implementationObject = GetImplementationObject(bToModify: false);
									nWLCurrentSelection = new NWLCurrentSelection(GetSelectionAsArgument(new LList<string>()), 0, implementationObject, bCloneNetwork: true);
								}
								INWLItem itemById = nWLCurrentSelection.CurrentNetwork.GetItemById(list[k]);
								IBoxTreeBox val9 = (IBoxTreeBox)(object)((itemById is IBoxTreeBox) ? itemById : null);
								if (val9 != null)
								{
									if (nWLCurrentSelection.TypeOfFocusedElement == 0L)
									{
										_gfxEdControl.FocusedCell.Text = "";
										break;
									}
									int num11 = Adapter.MainInput(val9);
									IBoxTree val10 = null;
									if (nWLCurrentSelection.Parent == null)
									{
										if (val9.InputItemList.Length > num11 && nWLCurrentSelection.TypeOfFocusedElement == 105553116266496L)
										{
											int num12 = Adapter.SmartDelete(val9);
											if (num12 > 0 && nWLCurrentSelection.IndexNetworkItem < nWLCurrentSelection.CurrentNetwork.NetworkItemCount - 1)
											{
												IBoxTree[] inputItemList = val9.InputItemList;
												IOperand[] list2 = val9.Outputs.List;
												for (int l = 0; l < num12 && l < inputItemList.Length && l < list2.Length; l++)
												{
													if (inputItemList[l] != null && list2[l] != null)
													{
														IBoxTreeAssign val11 = APEnvironment.CreateBoxTreeAssign();
														APEnvironment.CreateOperand();
														val11.RValue = inputItemList[l];
														val11.Outputs.AppendOutputItem(list2[l]);
														nWLCurrentSelection.CurrentNetwork.InsertTree(nWLCurrentSelection.IndexNetworkItem + l + 1, (IBoxTree)(object)val11);
													}
												}
												nWLCurrentSelection.CurrentNetwork.RemoveNetworkItem(nWLCurrentSelection.IndexNetworkItem);
											}
											else if (val9.InputItemList[num11] is IBoxTreeOperand && string.IsNullOrEmpty(((IBoxTreeOperand)/*isinst with value type is only supported in some contexts*/).Operand.OperandExpr))
											{
												nWLCurrentSelection.CurrentNetwork.RemoveNetworkItem(nWLCurrentSelection.IndexNetworkItem);
											}
											else
											{
												nWLCurrentSelection.CurrentNetwork.SetTree(nWLCurrentSelection.IndexNetworkItem, (val9 is IBoxTreeBox7 && ((IBoxTreeBox7)val9).MainInputIndex.HasValue) ? val9.InputItemList[((IBoxTreeBox7)val9).MainInputIndex.Value] : val9.InputItemList[num11]);
											}
										}
										else if (nWLCurrentSelection.TypeOfFocusedElement == 105553116266496L)
										{
											nWLCurrentSelection.CurrentNetwork.RemoveNetworkItem(nWLCurrentSelection.IndexNetworkItem);
										}
										else
										{
											IOperand[] list3 = val9.Outputs.List;
											if (list3.Length != 0)
											{
												for (int m = 0; m < list3.Length; m++)
												{
													if (list3[m] == null)
													{
														val9.Outputs.RemoveOutputItem(m);
														if (val9.OutputParams.Names.Length > m)
														{
															val9.OutputParams.RemoveParam(m);
														}
														break;
													}
												}
											}
											else
											{
												nWLCurrentSelection.CurrentNetwork.RemoveNetworkItem(nWLCurrentSelection.IndexNetworkItem);
											}
										}
										val10 = GetTopLevelTreeAfterDelete(nWLCurrentSelection.CurrentNetwork, nWLCurrentSelection.IndexNetworkItem);
									}
									else
									{
										if (nWLCurrentSelection.Parent is IBoxTreeParallel && nWLCurrentSelection.IndexInParent >= 0)
										{
											RemoveElementInParallelBranch(nWLCurrentSelection);
											break;
										}
										if (val9.InputItemList.Length > num11 && nWLCurrentSelection.TypeOfFocusedElement == 105553116266496L)
										{
											if (val9.InputItemList[num11] is IBoxTreeOperand && _bKeepInputOperand)
											{
												nWLCurrentSelection.Parent.SetInputTree(nWLCurrentSelection.IndexInParent, (IBoxTree)(object)APEnvironment.CreateBoxTreeOperand());
											}
											else
											{
												nWLCurrentSelection.Parent.SetInputTree(nWLCurrentSelection.IndexInParent, val9.InputItemList[num11]);
											}
											val10 = val9.InputItemList[num11];
											if (nWLCurrentSelection.Parent is IBoxTreeBox)
											{
												CheckInputsForEmptyPin((IBoxTreeBox)nWLCurrentSelection.Parent);
											}
											num = Common.GetVisibleElementOfTree(ProjectHandle, ObjectGuid, _dmView, val9.InputItemList[num11], -1, bInput: true, bPreferBoxed: true, bText: false);
										}
										else if (!Common.BranchHelper.Value.ConnectedToSourceDemuxMayBeIndirect(((INWLItem)val9).Id))
										{
											IBoxTreeOperand val12 = APEnvironment.CreateBoxTreeOperand();
											val12.Operand.OperandExpr = "???";
											val10 = (IBoxTree)(object)val12;
											nWLCurrentSelection.Parent.SetInputTree(nWLCurrentSelection.IndexInParent, (IBoxTree)(object)val12);
										}
										else
										{
											LDictionary<int, BranchInformation> branches = new BranchExplorer(nWLCurrentSelection.CurrentNetwork).Branches;
											LList<int> lList2 = new LList<int>();
											if (branches != null)
											{
												CollectSources(branches, nWLCurrentSelection.IndexNetworkItem, lList2);
											}
											IBoxTreeOperand val13 = APEnvironment.CreateBoxTreeOperand();
											val10 = (IBoxTree)(object)val13;
											nWLCurrentSelection.Parent.SetInputTree(nWLCurrentSelection.IndexInParent, (IBoxTree)(object)val13);
											lList2.Sort();
											lList2.Reverse();
											foreach (int item in lList2)
											{
												nWLCurrentSelection.CurrentNetwork.RemoveNetworkItem(item);
											}
										}
									}
									if ((int)_dmView == 0 && nWLCurrentSelection.IndexNetworkItem != -1 && nWLCurrentSelection.IndexNetworkItem < nWLCurrentSelection.CurrentNetwork.NetworkItemCount)
									{
										NormalizeBoxTree(nWLCurrentSelection.CurrentNetwork.GetTree(nWLCurrentSelection.IndexNetworkItem));
									}
									NormalizeNetwork(nWLCurrentSelection.CurrentNetwork);
									PerformAction((IUndoableAction)(object)new ReplaceNetworkAction(this, nWLCurrentSelection.IndexCurrentNetwork, nWLCurrentSelection.CurrentNetwork));
									if (val10 != null)
									{
										if (num != -1)
										{
											Select(num, -1);
										}
										else
										{
											Select(PositionHelper.CombinePosition(Common.GetElementPos(val10, _dmView), 0), -1);
										}
									}
									else
									{
										Select(PositionHelper.CombinePosition(NWLElementPosition.Combine(((INWLItem)nWLCurrentSelection.CurrentNetwork).Id, 0L), 0), -1);
									}
								}
								if (k < list.Count - 1)
								{
									long idItem = list[k + 1];
									Select(NWLElementPosition.Combine(idItem, 105553116266496L), 1);
								}
							}
							return;
						}
						catch
						{
							return;
						}
						finally
						{
							_undoMgr.EndCompoundAction();
							_gfxEdControl.EndUpdate();
						}
					}
					if (nWLCurrentSelection.WorkObject is IBoxTreeAssign)
					{
						object workObject3 = nWLCurrentSelection.WorkObject;
						IBoxTreeAssign val14 = (IBoxTreeAssign)((workObject3 is IBoxTreeAssign) ? workObject3 : null);
						IBoxTree val15 = null;
						if (nWLCurrentSelection.Parent == null && nWLCurrentSelection.IndexNetworkItem != -1)
						{
							nWLCurrentSelection.CurrentNetwork.RemoveNetworkItem(nWLCurrentSelection.IndexNetworkItem);
							val15 = GetTopLevelTreeAfterDelete(nWLCurrentSelection.CurrentNetwork, nWLCurrentSelection.IndexNetworkItem);
						}
						else if (nWLCurrentSelection.Parent != null)
						{
							nWLCurrentSelection.Parent.SetInputTree(nWLCurrentSelection.IndexInParent, val14.RValue);
							val15 = val14.RValue;
						}
						if ((int)_dmView == 0 && nWLCurrentSelection.IndexNetworkItem != -1)
						{
							NormalizeBoxTree(nWLCurrentSelection.CurrentNetwork.GetTree(nWLCurrentSelection.IndexNetworkItem));
						}
						NormalizeNetwork(nWLCurrentSelection.CurrentNetwork);
						PerformAction((IUndoableAction)(object)new ReplaceNetworkAction(this, nWLCurrentSelection.IndexCurrentNetwork, nWLCurrentSelection.CurrentNetwork));
						if (val15 != null)
						{
							Select(PositionHelper.CombinePosition(Common.GetElementPos(val15, _dmView), 0), -1);
						}
						else
						{
							Select(PositionHelper.CombinePosition(NWLElementPosition.Combine(((INWLItem)nWLCurrentSelection.CurrentNetwork).Id, 0L), 0), -1);
						}
					}
					else if (nWLCurrentSelection.WorkObject is IBoxTreeOperand)
					{
						object workObject4 = nWLCurrentSelection.WorkObject;
						IBoxTreeOperand val16 = (IBoxTreeOperand)((workObject4 is IBoxTreeOperand) ? workObject4 : null);
						int num13 = 0;
						if (nWLCurrentSelection.Parent != null)
						{
							if (nWLCurrentSelection.Parent is IBoxTreeBox2)
							{
								IBoxTree obj4 = nWLCurrentSelection.Parent;
								IBoxTreeBox2 val17 = (IBoxTreeBox2)(object)((obj4 is IBoxTreeBox2) ? obj4 : null);
								string text5 = ((IBoxTreeBox)val17).BoxType.ToUpperInvariant().Trim();
								if (Common.GetEnByPropertyOrParam((IBoxTreeBox)(object)val17))
								{
									num13 = 1;
								}
								if ((nWLCurrentSelection.IndexInParent == 0 && num13 == 1) || (nWLCurrentSelection.TypeOfFocusedElement == 105553116266496L && text5 != "AND" && text5 != "OR"))
								{
									IBoxTreeTerminator val18 = APEnvironment.CreateBoxTreeTerminator();
									((IBoxTree)val18).SetInputTree(0, (IBoxTree)null);
									((IBoxTree)val17).SetInputTree(nWLCurrentSelection.IndexInParent, (IBoxTree)(object)val18);
									PerformAction((IUndoableAction)(object)new ReplaceNetworkAction(this, nWLCurrentSelection.IndexCurrentNetwork, nWLCurrentSelection.CurrentNetwork));
									Select(PositionHelper.CombinePosition(NWLElementPosition.Combine(((INWLItem)val18).Id, 0L), 0), -1);
								}
								else if (nWLCurrentSelection.TypeOfFocusedElement == 70368744177664L)
								{
									val16.Operand.OperandExpr = string.Empty;
									IOperand operand = val16.Operand;
									IOperand5 val19 = (IOperand5)(object)((operand is IOperand5) ? operand : null);
									if (val19 != null)
									{
										string text2 = (val19.TheSymbolComment = string.Empty);
										string theAddress = (((IOperand)val19).Comment = text2);
										val19.TheAddress = theAddress;
									}
									else
									{
										IOperand operand2 = val16.Operand;
										IOperand operand3 = val16.Operand;
										string text2 = (val16.Operand.SymbolComment = string.Empty);
										string theAddress = (operand3.Comment = text2);
										operand2.Address = theAddress;
									}
									Adapter.SetItemSafe((INWLItem)(object)val16, bSafe: false);
									PerformAction((IUndoableAction)(object)new ReplaceNetworkAction(this, nWLCurrentSelection.IndexCurrentNetwork, nWLCurrentSelection.CurrentNetwork));
									Select(PositionHelper.CombinePosition(NWLElementPosition.Combine(((INWLItem)val16.Operand).Id, 0L), 0), -1);
								}
								else if (val16 != null && ((IBoxTreeBox)val17).InputItemList.Length > val17.MinInputPinCount + num13)
								{
									long nPositionId = RemoveBoxInput((IBoxTreeBox)(object)val17, nWLCurrentSelection.IndexInParent);
									if ((int)_dmView == 0 && nWLCurrentSelection.IndexNetworkItem != -1)
									{
										NormalizeBoxTree(nWLCurrentSelection.CurrentNetwork.GetTree(nWLCurrentSelection.IndexNetworkItem));
									}
									NormalizeNetwork(nWLCurrentSelection.CurrentNetwork);
									PerformAction((IUndoableAction)(object)new ReplaceNetworkAction(this, nWLCurrentSelection.IndexCurrentNetwork, nWLCurrentSelection.CurrentNetwork));
									Select(PositionHelper.CombinePosition(nPositionId, 0), -1);
								}
								else
								{
									if (val16 == null || ((IBoxTreeBox)val17).InputItemList.Length != 2 || (!(text5 == "AND") && !(text5 == "OR")))
									{
										return;
									}
									int num14 = 1 - nWLCurrentSelection.IndexInParent;
									IBoxTree val20 = ((IBoxTreeBox)val17).InputItemList[num14];
									if (nWLCurrentSelection.ParentParent != null)
									{
										if (nWLCurrentSelection.ParentParent is IBoxTreeParallel)
										{
											int indexInParentParent = nWLCurrentSelection.IndexInParentParent;
											if (indexInParentParent == -1)
											{
												IBoxTree parentParent = nWLCurrentSelection.ParentParent;
												((parentParent is IBoxTreeParallel) ? parentParent : null).SetInputTree(0, val20);
											}
											else
											{
												IBoxTree parentParent2 = nWLCurrentSelection.ParentParent;
												((IBoxTreeParallel)((parentParent2 is IBoxTreeParallel) ? parentParent2 : null)).Set(indexInParentParent, val20);
											}
										}
										else
										{
											nWLCurrentSelection.ParentParent.SetInputTree(nWLCurrentSelection.IndexInParentParent, val20);
										}
									}
									else
									{
										nWLCurrentSelection.CurrentNetwork.SetTree(nWLCurrentSelection.IndexNetworkItem, val20);
									}
									if ((int)_dmView == 0 && nWLCurrentSelection.IndexNetworkItem != -1)
									{
										NormalizeBoxTree(nWLCurrentSelection.CurrentNetwork.GetTree(nWLCurrentSelection.IndexNetworkItem));
									}
									NormalizeNetwork(nWLCurrentSelection.CurrentNetwork);
									PerformAction((IUndoableAction)(object)new ReplaceNetworkAction(this, nWLCurrentSelection.IndexCurrentNetwork, nWLCurrentSelection.CurrentNetwork));
									Select(PositionHelper.CombinePosition(Common.GetElementPos(val20, _dmView), 0), -1);
								}
							}
							else if (nWLCurrentSelection.Parent is IBoxTreeAssign)
							{
								if (nWLCurrentSelection.TypeOfFocusedElement != 70368744177664L)
								{
									IBoxTree obj5 = nWLCurrentSelection.Parent;
									IBoxTree obj6 = ((obj5 is IBoxTreeAssign) ? obj5 : null);
									IBoxTreeTerminator val21 = APEnvironment.CreateBoxTreeTerminator();
									((IBoxTree)val21).SetInputTree(0, (IBoxTree)null);
									obj6.SetInputTree(0, (IBoxTree)(object)val21);
									PerformAction((IUndoableAction)(object)new ReplaceNetworkAction(this, nWLCurrentSelection.IndexCurrentNetwork, nWLCurrentSelection.CurrentNetwork));
									Select(PositionHelper.CombinePosition(Common.GetElementPos((IBoxTree)(object)val21, _dmView), 0), -1);
								}
							}
							else if (nWLCurrentSelection.Parent is IBoxTreeDemux)
							{
								IBoxTreeTerminator val22 = APEnvironment.CreateBoxTreeTerminator();
								((IBoxTree)val22).SetInputTree(0, (IBoxTree)null);
								nWLCurrentSelection.Parent.SetInputTree(nWLCurrentSelection.IndexInParent, (IBoxTree)(object)val22);
								PerformAction((IUndoableAction)(object)new ReplaceNetworkAction(this, nWLCurrentSelection.IndexCurrentNetwork, nWLCurrentSelection.CurrentNetwork));
								Select(PositionHelper.CombinePosition(NWLElementPosition.Combine(((INWLItem)val22).Id, 0L), 0), -1);
							}
							else if (nWLCurrentSelection.Parent is IBoxTreeParallel)
							{
								RemoveElementInParallelBranch(nWLCurrentSelection);
							}
						}
						else
						{
							nWLCurrentSelection.CurrentNetwork.RemoveNetworkItem(nWLCurrentSelection.IndexNetworkItem);
							NormalizeNetwork(nWLCurrentSelection.CurrentNetwork);
							PerformAction((IUndoableAction)(object)new ReplaceNetworkAction(this, nWLCurrentSelection.IndexCurrentNetwork, nWLCurrentSelection.CurrentNetwork));
							IBoxTree topLevelTreeAfterDelete3 = GetTopLevelTreeAfterDelete(nWLCurrentSelection.CurrentNetwork, nWLCurrentSelection.IndexNetworkItem);
							if (topLevelTreeAfterDelete3 != null)
							{
								Select(PositionHelper.CombinePosition(Common.GetElementPos(topLevelTreeAfterDelete3, _dmView), 0), -1);
							}
							else
							{
								Select(PositionHelper.CombinePosition(NWLElementPosition.Combine(((INWLItem)nWLCurrentSelection.CurrentNetwork).Id, 0L), 0), -1);
							}
						}
					}
					else
					{
						if (!(nWLCurrentSelection.WorkObject is IBoxTreeTerminator))
						{
							return;
						}
						long nPositionId2 = -1L;
						IBoxTree obj7 = nWLCurrentSelection.Parent;
						IBoxTreeBox val23 = (IBoxTreeBox)(object)((obj7 is IBoxTreeBox) ? obj7 : null);
						if (val23 != null)
						{
							if (nWLCurrentSelection.TypeOfFocusedElement == 17592186044416L)
							{
								IBoxTree obj8 = nWLCurrentSelection.Parent;
								nPositionId2 = RemoveBoxInput((IBoxTreeBox)(object)((obj8 is IBoxTreeBox) ? obj8 : null), nWLCurrentSelection.IndexInParent);
								if ((int)_dmView == 0 && nWLCurrentSelection.IndexNetworkItem != -1)
								{
									NormalizeBoxTree(nWLCurrentSelection.CurrentNetwork.GetTree(nWLCurrentSelection.IndexNetworkItem));
								}
							}
							else
							{
								IBoxTreeOperand val24 = APEnvironment.CreateBoxTreeOperand();
								val24.Operand.OperandExpr = "";
								if (val24.Operand is IOperand2)
								{
									IOperand operand4 = val24.Operand;
									((IOperand2)((operand4 is IOperand2) ? operand4 : null)).Boolean = false;
								}
								if (nWLCurrentSelection.IndexInParent < val23.InputItemList.Length)
								{
									((IBoxTree)val23).SetInputTree(nWLCurrentSelection.IndexInParent, (IBoxTree)(object)val24);
									nPositionId2 = ((INWLItem)val23).Id;
								}
							}
						}
						NormalizeNetwork(nWLCurrentSelection.CurrentNetwork);
						PerformAction((IUndoableAction)(object)new ReplaceNetworkAction(this, nWLCurrentSelection.IndexCurrentNetwork, nWLCurrentSelection.CurrentNetwork));
						Select(PositionHelper.CombinePosition(nPositionId2, 0), -1);
					}
				}
				return;
			}
			finally
			{
				if (_gfxEdControl.SelectedCells.Count == 0)
				{
					Select(PositionHelper.CombinePosition((nWLCurrentSelection.CurrentNetwork == null) ? id : ((INWLItem)nWLCurrentSelection.CurrentNetwork).Id, 0), -1);
				}
			}
		}
		if (commandGuid == Common.GUID_EDITCOPY)
		{
			if (_gfxEdControl.FocusedCell is NWLTextCell)
			{
				string value = (_gfxEdControl.FocusedCell as NWLTextCell).Text;
				if (!string.IsNullOrEmpty(value))
				{
					Clipboard.SetText(value);
				}
				return;
			}
			NWLCurrentSelection nWLCurrentSelection2 = new NWLCurrentSelection(selectionAsArgument, 0, implementationObject, bCloneNetwork: false);
			if (nWLCurrentSelection2.CurrentNetwork == null)
			{
				return;
			}
			if (nWLCurrentSelection2.WorkObject == null)
			{
				INWLImplementationObject val25 = (INWLImplementationObject)Adapter.CreateNWLImplementationObject();
				((IEmbeddedObject)val25).OwnerObject = GetObjectToRead().Object;
				INetwork[] networkList2 = implementationObject.NetworkList;
				foreach (INetwork val26 in networkList2)
				{
					for (int num15 = nWLCurrentSelection2.SelectedItems.Length - 1; num15 >= 0; num15--)
					{
						if (((INWLItem)val26).Id == nWLCurrentSelection2.SelectedItems[num15].Id)
						{
							val25.AppendNetwork(val26);
						}
					}
				}
				PutObjectToClipboard(val25, Adapter.ClipboardNetworkList);
			}
			else if (nWLCurrentSelection2.TypeOfFocusedElement == 193514046488576L)
			{
				PutObjectToClipboard(nWLCurrentSelection2.CurrentNetwork.GetTree(nWLCurrentSelection2.IndexNetworkItem), Adapter.ClipboardTree);
			}
			else if (nWLCurrentSelection2.WorkObject != null && nWLCurrentSelection2.CurrentNetwork is INetworkWithIL && ((INetworkWithIL)/*isinst with value type is only supported in some contexts*/).ILActive)
			{
				INetwork currentNetwork2 = nWLCurrentSelection2.CurrentNetwork;
				INetworkWithIL val27 = (INetworkWithIL)(object)((currentNetwork2 is INetworkWithIL) ? currentNetwork2 : null);
				int[] iLStatementSelection2 = GetILStatementSelection(val27);
				if (iLStatementSelection2.Length != 0)
				{
					INetwork obj9 = APEnvironment.CreateNetwork();
					INetworkWithIL val28 = (INetworkWithIL)(object)((obj9 is INetworkWithIL) ? obj9 : null);
					for (int num16 = 0; num16 < iLStatementSelection2.Length; num16++)
					{
						val28.AppendILLine(val27.GetILLine(iLStatementSelection2[num16]));
					}
					PutObjectToClipboard(val28, "NWL_ILStatements");
				}
			}
			else
			{
				if (nWLCurrentSelection2.WorkObject == null)
				{
					return;
				}
				RangeCreator rangeCreator = new RangeCreator(nWLCurrentSelection2, Adapter, _dmView);
				if (nWLCurrentSelection2.SelectedItems.Length > 1 && rangeCreator.TreeRange != null)
				{
					BoxTreeRangeSelection boxTreeRangeSelection2 = new BoxTreeRangeSelection(nWLCurrentSelection2);
					if (boxTreeRangeSelection2.RangeParent != null && nWLCurrentSelection2.SelectedItems.All((INWLItem p) => p is IBoxTreeOperand))
					{
						IBoxTree rangeParent2 = boxTreeRangeSelection2.RangeParent;
						IBoxTreeBox val29 = (IBoxTreeBox)(object)((rangeParent2 is IBoxTreeBox) ? rangeParent2 : null);
						if (val29 != null)
						{
							string text8 = val29.BoxType.ToUpperInvariant().Trim();
							if ((text8 == "AND" || text8 == "OR") && boxTreeRangeSelection2.StartIndex >= 0 && boxTreeRangeSelection2.EndIndex > boxTreeRangeSelection2.StartIndex)
							{
								IBoxTreeBox val30 = (IBoxTreeBox)(object)APEnvironment.CreateBoxTreeBox();
								val30.BoxType = text8;
								val30.CallType = val29.CallType;
								val30.Instance.OperandExpr = null;
								IBoxTree[] inputItemList2 = val29.InputItemList;
								for (int num17 = boxTreeRangeSelection2.StartIndex; num17 <= boxTreeRangeSelection2.EndIndex; num17++)
								{
									val30.AppendInputItem(inputItemList2[num17]);
								}
								PutObjectToClipboard(val30, Adapter.ClipboardTree);
								return;
							}
						}
					}
					if ((rangeCreator.NetworkRange == null || nWLCurrentSelection2.SelectedItems.Length > 1) && rangeCreator.TreeRange != null)
					{
						PutObjectToClipboard(rangeCreator.TreeRange, Adapter.ClipboardTree);
					}
					else if (nWLCurrentSelection2.WorkObject is IBoxTree)
					{
						if (nWLCurrentSelection2.WorkObject is IBoxTreeBox && nWLCurrentSelection2.TypeOfFocusedElement == 105553116266496L)
						{
							PutObjectToClipboard(rangeCreator.TreeRange, Adapter.ClipboardTreeInLine);
						}
						else
						{
							PutObjectToClipboard(rangeCreator.TreeRange, Adapter.ClipboardTree);
						}
					}
					else
					{
						PutObjectToClipboard(nWLCurrentSelection2.WorkObject, Adapter.ClipboardOperand);
					}
					return;
				}
				BoxTreeRangeSelection boxTreeRangeSelection3 = new BoxTreeRangeSelection(nWLCurrentSelection2);
				if (boxTreeRangeSelection3.RangeParent != null)
				{
					IBoxTree rangeParent3 = boxTreeRangeSelection3.RangeParent;
					IBoxTreeBox val31 = (IBoxTreeBox)(object)((rangeParent3 is IBoxTreeBox) ? rangeParent3 : null);
					if (val31 != null)
					{
						string text9 = val31.BoxType.ToUpperInvariant().Trim();
						if ((text9 == "AND" || text9 == "OR") && boxTreeRangeSelection3.StartIndex >= 0 && boxTreeRangeSelection3.EndIndex > boxTreeRangeSelection3.StartIndex)
						{
							IBoxTreeBox val32 = (IBoxTreeBox)(object)APEnvironment.CreateBoxTreeBox();
							val32.BoxType = text9;
							val32.CallType = val31.CallType;
							val32.Instance.OperandExpr = null;
							IBoxTree[] inputItemList3 = val31.InputItemList;
							for (int num18 = boxTreeRangeSelection3.StartIndex; num18 <= boxTreeRangeSelection3.EndIndex; num18++)
							{
								val32.AppendInputItem(inputItemList3[num18]);
							}
							PutObjectToClipboard(val32, Adapter.ClipboardTree);
							return;
						}
					}
				}
				if (nWLCurrentSelection2.WorkObject is IBoxTree)
				{
					if (nWLCurrentSelection2.WorkObject is IBoxTreeBox && nWLCurrentSelection2.TypeOfFocusedElement == 105553116266496L)
					{
						if (nWLCurrentSelection2.Parent != null && nWLCurrentSelection2.Parent is IBoxTreeAssign && nWLCurrentSelection2.ParentParent == null)
						{
							PutObjectToClipboard(nWLCurrentSelection2.Parent, Adapter.ClipboardTreeInLine);
						}
						else
						{
							PutObjectToClipboard(nWLCurrentSelection2.WorkObject, Adapter.ClipboardTreeInLine);
						}
					}
					else
					{
						PutObjectToClipboard(nWLCurrentSelection2.WorkObject, Adapter.ClipboardTree);
					}
				}
				else if (nWLCurrentSelection2.WorkObject is IOperand)
				{
					PutObjectToClipboard(nWLCurrentSelection2.WorkObject, Adapter.ClipboardOperand);
				}
			}
		}
		else if (commandGuid == Common.GUID_EDITPASTE)
		{
			NWLCurrentSelection nWLCurrentSelection3 = new NWLCurrentSelection(selectionAsArgument, 0, implementationObject, bCloneNetwork: true);
			if (Clipboard.ContainsText())
			{
				string stText = Clipboard.GetText();
				if (nWLCurrentSelection3.WorkObject == null)
				{
					if (nWLCurrentSelection3.TypeOfFocusedElement == 17592186044416L)
					{
						PerformAction((IUndoableAction)(object)new ChangeTextAction(this, nWLCurrentSelection3.IndexCurrentNetwork, ((INWLItem)nWLCurrentSelection3.CurrentNetwork).Id, NWLTextType.Title, stText));
						Select(PositionHelper.CombinePosition(NWLElementPosition.Combine(((INWLItem)nWLCurrentSelection3.CurrentNetwork).Id, 17592186044416L), 0), -1);
					}
					else if (nWLCurrentSelection3.TypeOfFocusedElement == 123145302310912L)
					{
						PerformAction((IUndoableAction)(object)new ChangeTextAction(this, nWLCurrentSelection3.IndexCurrentNetwork, ((INWLItem)nWLCurrentSelection3.CurrentNetwork).Id, NWLTextType.NetworkComment, stText));
						Select(PositionHelper.CombinePosition(NWLElementPosition.Combine(((INWLItem)nWLCurrentSelection3.CurrentNetwork).Id, 123145302310912L), 0), -1);
					}
					else if (nWLCurrentSelection3.TypeOfFocusedElement == 35184372088832L)
					{
						PerformAction((IUndoableAction)(object)new ChangeTextAction(this, nWLCurrentSelection3.IndexCurrentNetwork, ((INWLItem)nWLCurrentSelection3.CurrentNetwork).Id, NWLTextType.Label, stText));
						Select(PositionHelper.CombinePosition(NWLElementPosition.Combine(((INWLItem)nWLCurrentSelection3.CurrentNetwork).Id, 35184372088832L), 0), -1);
					}
				}
				else if (nWLCurrentSelection3.WorkObject is IOperand)
				{
					object workObject5 = nWLCurrentSelection3.WorkObject;
					IOperand val33 = (IOperand)((workObject5 is IOperand) ? workObject5 : null);
					if (nWLCurrentSelection3.TypeOfFocusedElement == 0L)
					{
						PerformAction((IUndoableAction)(object)new ChangeTextAction(this, nWLCurrentSelection3.IndexCurrentNetwork, ((INWLItem)val33).Id, NWLTextType.Operand, stText));
						Select(PositionHelper.CombinePosition(NWLElementPosition.Combine(((INWLItem)val33).Id, 0L), 0), -1);
					}
					else if (nWLCurrentSelection3.TypeOfFocusedElement == 123145302310912L)
					{
						PerformAction((IUndoableAction)(object)new ChangeTextAction(this, nWLCurrentSelection3.IndexCurrentNetwork, ((INWLItem)val33).Id, NWLTextType.OperandComment, stText));
						Select(PositionHelper.CombinePosition(NWLElementPosition.Combine(((INWLItem)val33).Id, 123145302310912L), 0), -1);
					}
				}
			}
			object objectFromClipboard = GetObjectFromClipboard(Adapter.ClipboardNetworkList);
			INWLImplementationObject val34 = (INWLImplementationObject)((objectFromClipboard is INWLImplementationObject) ? objectFromClipboard : null);
			IModification2 val35 = (IModification2)(object)new Modification();
			((IModification)val35).Changed = false;
			val35.Inserted = false;
			IBoxTreeVisitor processor = Adapter.CreateTreeModificationProcessor(val35, null);
			INetwork network;
			if (val34 != null)
			{
				LList<INetwork> lList3 = new LList<INetwork>();
				int num19 = 0;
				while ((network = val34.GetNetwork(num19)) != null)
				{
					if (network != null)
					{
						((INWLItem)network).Id = -1L;
						for (int num20 = 0; num20 < network.NetworkItemCount; num20++)
						{
							IBoxTree tree = network.GetTree(num20);
							if (tree != null)
							{
								Adapter.AcceptModificationProcessor(tree, processor);
								tree.ClearID();
							}
						}
						INetworkWithIL val36 = (INetworkWithIL)(object)((network is INetworkWithIL) ? network : null);
						if (val36 != null)
						{
							for (int num21 = 0; num21 < val36.ILLineCount; num21++)
							{
								IILStatement iLLine = val36.GetILLine(num21);
								((INWLItem)iLLine).Id = -1L;
								((INWLItem)iLLine.Operand).Id = -1L;
							}
						}
						lList3.Add(network);
					}
					num19++;
				}
				PerformAction((IUndoableAction)(object)new InsertMultipleNetworksAction(this, nWLCurrentSelection3.IndexCurrentNetwork, lList3));
				network = val34.GetNetwork(0);
				if (network != null)
				{
					Select(PositionHelper.CombinePosition(NWLElementPosition.Combine(((INWLItem)network).Id, 0L), 0), -1);
				}
				return;
			}
			object objectFromClipboard2 = GetObjectFromClipboard(Adapter.ClipboardNetwork);
			network = (INetwork)((objectFromClipboard2 is INetwork) ? objectFromClipboard2 : null);
			if (network != null)
			{
				((INWLItem)network).Id = -1L;
				for (int num22 = 0; num22 < network.NetworkItemCount; num22++)
				{
					IBoxTree tree2 = network.GetTree(num22);
					if (tree2 != null)
					{
						Adapter.AcceptModificationProcessor(tree2, processor);
						tree2.ClearID();
					}
				}
				INetworkWithIL val36 = (INetworkWithIL)(object)((network is INetworkWithIL) ? network : null);
				if (val36 != null)
				{
					for (int num23 = 0; num23 < val36.ILLineCount; num23++)
					{
						IILStatement iLLine2 = val36.GetILLine(num23);
						((INWLItem)iLLine2).Id = -1L;
						((INWLItem)iLLine2.Operand).Id = -1L;
					}
				}
				PerformAction((IUndoableAction)(object)new InsertNetworkAction(this, nWLCurrentSelection3.IndexCurrentNetwork, network));
				Select(PositionHelper.CombinePosition(NWLElementPosition.Combine(((INWLItem)network).Id, 0L), 0), -1);
			}
			else
			{
				if (nWLCurrentSelection3.CurrentNetwork == null)
				{
					return;
				}
				object objectFromClipboard3 = GetObjectFromClipboard("NWL_ILStatements");
				INetworkWithIL val36 = (INetworkWithIL)((objectFromClipboard3 is INetworkWithIL) ? objectFromClipboard3 : null);
				INetwork currentNetwork3 = nWLCurrentSelection3.CurrentNetwork;
				INetworkWithIL val37 = (INetworkWithIL)(object)((currentNetwork3 is INetworkWithIL) ? currentNetwork3 : null);
				if (val36 != null && val37 != null && val37.ILActive)
				{
					int num24 = nWLCurrentSelection3.IndexInParent;
					if (num24 == -1 || num24 > val37.ILLineCount)
					{
						num24 = val37.ILLineCount;
					}
					for (int num25 = 0; num25 < val36.ILLineCount; num25++)
					{
						IILStatement iLLine3 = val36.GetILLine(num25);
						if (iLLine3 != null)
						{
							((INWLItem)iLLine3).Id = -1L;
							((INWLItem)iLLine3.Operand).Id = -1L;
							val37.InsertILLine(num24 + num25, iLLine3);
						}
					}
					PerformAction((IUndoableAction)(object)new ReplaceNetworkAction(this, nWLCurrentSelection3.IndexCurrentNetwork, (INetwork)(object)val37));
					SelectILLine(nWLCurrentSelection3.IndexCurrentNetwork, ((INWLItem)val37.GetILLine(num24)).Id, bOpenForEdit: true);
					return;
				}
				object objectFromClipboard4 = GetObjectFromClipboard(Adapter.ClipboardTree);
				IBoxTree val38 = (IBoxTree)((objectFromClipboard4 is IBoxTree) ? objectFromClipboard4 : null);
				if (val38 != null)
				{
					val38.ClearID();
					if (nWLCurrentSelection3.TypeOfFocusedElement == 193514046488576L)
					{
						if ((int)_dmView == 0 && PasteIfPossible(nWLCurrentSelection3, val38, Pos.Right))
						{
							return;
						}
					}
					else if (nWLCurrentSelection3.WorkObject == null)
					{
						if (val38 is IBoxTreeParallel)
						{
							IBoxTreeOperand val39 = APEnvironment.CreateBoxTreeOperand();
							val39.Operand.OperandExpr = "???";
							val39.Operand.Type = "BOOL";
							val38.SetInputTree(0, (IBoxTree)(object)val39);
						}
						Adapter.AppendOrSetTree(nWLCurrentSelection3, val38);
					}
					else
					{
						if ((int)_dmView == 0 && PasteIfPossible(nWLCurrentSelection3, val38, Pos.Left))
						{
							return;
						}
						if (nWLCurrentSelection3.Parent == null)
						{
							if ((int)_dmView == 0 && val38 is IBoxTreeOperand && nWLCurrentSelection3.WorkObject is IBoxTreeOperand)
							{
								IBoxTreeBox val40 = (IBoxTreeBox)(object)APEnvironment.CreateBoxTreeBox();
								val40.BoxType = "AND";
								val40.CallType = (Operator)127;
								val40.AppendInputItem(val38);
								val40.AppendInputItem((IBoxTree)nWLCurrentSelection3.WorkObject);
								nWLCurrentSelection3.CurrentNetwork.InsertTree(nWLCurrentSelection3.IndexNetworkItem, (IBoxTree)(object)val40);
								nWLCurrentSelection3.CurrentNetwork.RemoveNetworkItem(nWLCurrentSelection3.IndexNetworkItem + 1);
							}
							else if (!PasteIfPossible(nWLCurrentSelection3, val38, Pos.None))
							{
								nWLCurrentSelection3.CurrentNetwork.InsertTree(nWLCurrentSelection3.IndexNetworkItem, val38);
								nWLCurrentSelection3.CurrentNetwork.RemoveNetworkItem(nWLCurrentSelection3.IndexNetworkItem + 1);
							}
						}
						else
						{
							IBoxTree obj10 = nWLCurrentSelection3.Parent;
							IBoxTreeAssign val41 = (IBoxTreeAssign)(object)((obj10 is IBoxTreeAssign) ? obj10 : null);
							if (val41 != null)
							{
								if ((int)_dmView == 0 && val38 is IBoxTreeOperand && nWLCurrentSelection3.WorkObject is IBoxTreeOperand)
								{
									IBoxTreeBox val42 = (IBoxTreeBox)(object)APEnvironment.CreateBoxTreeBox();
									val42.BoxType = "AND";
									val42.CallType = (Operator)127;
									val42.AppendInputItem(val38);
									val42.AppendInputItem((IBoxTree)nWLCurrentSelection3.WorkObject);
									val41.RValue = (IBoxTree)(object)val42;
								}
								else
								{
									val41.RValue = val38;
								}
							}
							else
							{
								IBoxTree obj11 = nWLCurrentSelection3.Parent;
								IBoxTreeBox2 val43 = (IBoxTreeBox2)(object)((obj11 is IBoxTreeBox2) ? obj11 : null);
								IBoxTree obj12 = nWLCurrentSelection3.Parent;
								IBoxTreeDemux val44 = (IBoxTreeDemux)(object)((obj12 is IBoxTreeDemux) ? obj12 : null);
								if (val43 != null)
								{
									((IBoxTreeBox)val43).InsertInputItem(nWLCurrentSelection3.IndexInParent, val38);
									if (val43.MaxInputPinCount < ((IBoxTreeBox)val43).InputItemList.Length)
									{
										((IBoxTreeBox)val43).RemoveInputItem(nWLCurrentSelection3.IndexInParent + 1);
									}
								}
								else
								{
									if ((int)_dmView != 0 || !(val38 is IBoxTreeOperand) || !(nWLCurrentSelection3.WorkObject is IBoxTreeOperand) || val44 == null)
									{
										return;
									}
									IBoxTreeBox val45 = (IBoxTreeBox)(object)APEnvironment.CreateBoxTreeBox();
									val45.BoxType = "AND";
									val45.CallType = (Operator)127;
									val45.Instance.OperandExpr = null;
									_003F val46 = val45;
									object workObject6 = nWLCurrentSelection3.WorkObject;
									((IBoxTreeBox)val46).AppendInputItem((IBoxTree)((workObject6 is IBoxTreeOperand) ? workObject6 : null));
									val45.AppendInputItem(val38);
									((IBoxTree)val44).SetInputTree(0, (IBoxTree)(object)val45);
								}
							}
						}
					}
					NormalizeNetwork(nWLCurrentSelection3.CurrentNetwork);
					PerformAction((IUndoableAction)(object)new ReplaceNetworkAction(this, nWLCurrentSelection3.IndexCurrentNetwork, nWLCurrentSelection3.CurrentNetwork));
					Select(PositionHelper.CombinePosition(Common.GetElementPos(val38, _dmView), 0), -1);
					return;
				}
				object objectFromClipboard5 = GetObjectFromClipboard(Adapter.ClipboardTreeInLine);
				IBoxTreeBox val47 = (IBoxTreeBox)((objectFromClipboard5 is IBoxTreeBox) ? objectFromClipboard5 : null);
				object objectFromClipboard6 = GetObjectFromClipboard(Adapter.ClipboardTreeInLine);
				IBoxTreeAssign val48 = (IBoxTreeAssign)((objectFromClipboard6 is IBoxTreeAssign) ? objectFromClipboard6 : null);
				if (val47 != null || val48 != null)
				{
					long idItem2 = 0L;
					if (val47 == null && val48 != null && nWLCurrentSelection3.CurrentNetwork.NetworkItemCount != 0)
					{
						IBoxTree rValue = val48.RValue;
						val47 = (IBoxTreeBox)(object)((rValue is IBoxTreeBox) ? rValue : null);
					}
					if (val47 != null)
					{
						int num26 = Adapter.MainInput(val47);
						if (val47.InputItemList.Length > num26 && !(val47.InputItemList[num26] is IBoxTreeOperand))
						{
							((IBoxTree)val47).SetInputTree(num26, (IBoxTree)(object)APEnvironment.CreateBoxTreeOperand());
						}
						((IBoxTree)val47).ClearID();
						if (nWLCurrentSelection3.WorkObject == null)
						{
							Adapter.AppendOrSetTree(nWLCurrentSelection3, (IBoxTree)(object)val47);
						}
						else if (nWLCurrentSelection3.Parent == null)
						{
							if (val47.InputItemList.Length > num26)
							{
								((IBoxTree)val47).SetInputTree(num26, nWLCurrentSelection3.CurrentNetwork.GetTree(nWLCurrentSelection3.IndexNetworkItem));
							}
							Adapter.ReplaceOrSetTree(nWLCurrentSelection3, nWLCurrentSelection3.IndexNetworkItem, (IBoxTree)(object)val47);
						}
						else
						{
							IBoxTree obj13 = nWLCurrentSelection3.Parent;
							IBoxTreeAssign val49 = (IBoxTreeAssign)(object)((obj13 is IBoxTreeAssign) ? obj13 : null);
							if (val49 != null)
							{
								IBoxTree rValue2 = val49.RValue;
								val49.RValue = (IBoxTree)(object)val47;
								if (val47.InputItemList.Length > num26)
								{
									((IBoxTree)val47).SetInputTree(num26, rValue2);
								}
							}
							else
							{
								if ((int)_dmView == 0 && PasteIfPossible(nWLCurrentSelection3, (IBoxTree)(object)val47, Pos.Left))
								{
									return;
								}
								IBoxTree obj14 = nWLCurrentSelection3.Parent;
								IBoxTreeBox val50 = (IBoxTreeBox)(object)((obj14 is IBoxTreeBox) ? obj14 : null);
								if (val50 == null)
								{
									return;
								}
								IBoxTree val51 = val50.InputItemList[nWLCurrentSelection3.IndexInParent];
								((IBoxTree)val50).SetInputTree(nWLCurrentSelection3.IndexInParent, (IBoxTree)(object)val47);
								if (val47.InputItemList.Length > num26 && (!val51.IsOperand() || (!string.IsNullOrEmpty(((IBoxTreeOperand)((val51 is IBoxTreeOperand) ? val51 : null)).Operand.OperandExpr) && !((IBoxTreeOperand)((val51 is IBoxTreeOperand) ? val51 : null)).Operand.OperandExpr.Contains("?"))))
								{
									((IBoxTree)val47).SetInputTree(num26, val51);
								}
							}
						}
						idItem2 = ((INWLItem)val47).Id;
					}
					else if (val48 != null && val48.RValue is IBoxTreeBox && nWLCurrentSelection3.CurrentNetwork.NetworkItemCount == 0)
					{
						((IBoxTree)val48).ClearID();
						IBoxTree rValue3 = val48.RValue;
						IBoxTreeBox val52 = (IBoxTreeBox)(object)((rValue3 is IBoxTreeBox) ? rValue3 : null);
						if (!(val52.InputItemList[0] is IBoxTreeOperand))
						{
							((IBoxTree)val52).SetInputTree(0, (IBoxTree)(object)APEnvironment.CreateBoxTreeOperand());
						}
						nWLCurrentSelection3.CurrentNetwork.AppendTree((IBoxTree)(object)val48);
						idItem2 = ((INWLItem)val52).Id;
					}
					CheckInputsForEmptyPin(val47);
					NormalizeNetwork(nWLCurrentSelection3.CurrentNetwork);
					PerformAction((IUndoableAction)(object)new ReplaceNetworkAction(this, nWLCurrentSelection3.IndexCurrentNetwork, nWLCurrentSelection3.CurrentNetwork));
					Select(PositionHelper.CombinePosition(NWLElementPosition.Combine(idItem2, 105553116266496L), 0), -1);
					return;
				}
				object objectFromClipboard7 = GetObjectFromClipboard(Adapter.ClipboardOperand);
				IOperand val53 = (IOperand)((objectFromClipboard7 is IOperand) ? objectFromClipboard7 : null);
				if (val53 != null && nWLCurrentSelection3.Parent != null && nWLCurrentSelection3.WorkObject is IOperand)
				{
					if (val53 == null)
					{
						return;
					}
					((INWLItem)val53).Id = -1L;
					IBoxTree obj15 = nWLCurrentSelection3.Parent;
					IBoxTreeAssign val54 = (IBoxTreeAssign)(object)((obj15 is IBoxTreeAssign) ? obj15 : null);
					if (val54 != null)
					{
						val54.Outputs.InsertOutputItem(nWLCurrentSelection3.IndexInParent, val53);
					}
					else
					{
						IBoxTree obj16 = nWLCurrentSelection3.Parent;
						IBoxTreeBox val55 = (IBoxTreeBox)(object)((obj16 is IBoxTreeBox) ? obj16 : null);
						IOperand5 val56 = (IOperand5)(object)((val53 is IOperand5) ? val53 : null);
						if (val55 == null)
						{
							return;
						}
						switch (nWLCurrentSelection3.PositionInBox)
						{
						case PositionInBox.Input:
						{
							Debug.Assert(nWLCurrentSelection3.IndexInParent < val55.InputItemList.Length);
							IBoxTreeOperand val58 = APEnvironment.CreateBoxTreeOperand();
							IOperand operand5 = val58.Operand;
							IOperand5 val59 = (IOperand5)(object)((operand5 is IOperand5) ? operand5 : null);
							if (val59 != null && val56 != null)
							{
								val59.TheAddress = val56.TheAddress;
								val59.TheSymbolComment = val56.TheSymbolComment;
							}
							else
							{
								val58.Operand.Address = val53.Address;
								val58.Operand.SymbolComment = val53.SymbolComment;
							}
							val58.Operand.Comment = val53.Comment;
							val58.Operand.OperandExpr = val53.OperandExpr;
							CopyFlags(val58.Operand.Flags, val53.Flags);
							((IBoxTree)val55).SetInputTree(nWLCurrentSelection3.IndexInParent, (IBoxTree)(object)val58);
							break;
						}
						case PositionInBox.Output:
							val55.Outputs.InsertOutputItem(nWLCurrentSelection3.IndexInParent, val53);
							val55.Outputs.RemoveOutputItem(nWLCurrentSelection3.IndexInParent + 1);
							break;
						case PositionInBox.Instance:
						{
							IOperand instance = val55.Instance;
							IOperand5 val57 = (IOperand5)(object)((instance is IOperand5) ? instance : null);
							if (val57 != null && val56 != null)
							{
								val57.TheAddress = val56.TheAddress;
								val57.TheSymbolComment = val56.TheSymbolComment;
							}
							val55.Instance.Address = val53.Address;
							val55.Instance.SymbolComment = val53.SymbolComment;
							val55.Instance.Comment = val53.Comment;
							CopyFlags(val55.Instance.Flags, val53.Flags);
							val55.Instance.OperandExpr = val53.OperandExpr;
							break;
						}
						}
					}
					PerformAction((IUndoableAction)(object)new ReplaceNetworkAction(this, nWLCurrentSelection3.IndexCurrentNetwork, nWLCurrentSelection3.CurrentNetwork));
					Select(PositionHelper.CombinePosition(NWLElementPosition.Combine(((INWLItem)val53).Id, 52776558133248L), 0), -1);
				}
				else if (val53 != null && (int)View == 0 && val53 is IOperand2 && ((IOperand2)val53).Boolean)
				{
					string[] array = new InsertLDAssignmentCommand().CreateBatchArguments();
					if (array != null && array.Length > 2)
					{
						array[1] = val53.OperandExpr;
					}
					InsertAssign(array);
				}
			}
		}
		else if (commandGuid == Common.GUID_EDITUNDO)
		{
			if (_undoMgr.CanUndo)
			{
				_gfxEdControl.BeginUpdate();
				_undoMgr.Undo();
				MessageIndicationController.SetUpdateLanguageModelRequired();
				_gfxEdControl.EndUpdate();
			}
		}
		else if (commandGuid == Common.GUID_EDITREDO && _undoMgr.CanRedo)
		{
			_gfxEdControl.BeginUpdate();
			_undoMgr.Redo();
			MessageIndicationController.SetUpdateLanguageModelRequired();
			_gfxEdControl.EndUpdate();
		}
	}

	public void InvalidateEditorContent(bool bImmediateUpdate)
	{
		GetSelection(out var nPosition, out var nLength);
		_nVisibleNetworkFirst = -1;
		_nVisibleNetworkLast = -1;
		_bViewportChanged = true;
		_bUpdate = true;
		if (bImmediateUpdate)
		{
			OnUpdateTick(null, null);
		}
		Select(nPosition, nLength);
	}

	public void ApplyMonitorState(IOnlineVarRef onlineVarRef, ulong ulCurrentCycle)
	{
		GfxCell cell = _monitor.GetCell(onlineVarRef);
		Debug.Assert(cell != null);
		NWLTextCell nWLTextCell = cell as NWLTextCell;
		NWLMonitoringTextCell nWLMonitoringTextCell = nWLTextCell as NWLMonitoringTextCell;
		IHasOnlineValue hasOnlineValue = cell as IHasOnlineValue;
		bool flag = false;
		if (_bFlowControlEnabled)
		{
			IOnlineVarRef[] array = (IOnlineVarRef[])(object)new IOnlineVarRef[1] { onlineVarRef };
			IMonitoringExpression[] monitoringExpressions = APEnvironment.OnlineMgr.GetMonitoringExpressions(array);
			if (monitoringExpressions != null && monitoringExpressions.Length != 0)
			{
				IMonitoringExpression val = monitoringExpressions[0];
				if (val.VarRef != null)
				{
					IVarRef varRef = val.VarRef;
					IFlowVarRef val2 = (IFlowVarRef)(object)((varRef is IFlowVarRef) ? varRef : null);
					if (val2 != null && hasOnlineValue.Online != null)
					{
						if (val2.Reached)
						{
							hasOnlineValue.Online.FlowState = FlowControlState.FlowReached;
							if (nWLMonitoringTextCell != null && nWLMonitoringTextCell.RelatedContact != null)
							{
								nWLMonitoringTextCell.RelatedContact.Online.FlowState = FlowControlState.FlowReached;
							}
							flag = true;
						}
						else
						{
							hasOnlineValue.Online.FlowState = FlowControlState.FlowNotReached;
							if (nWLMonitoringTextCell != null && nWLMonitoringTextCell.RelatedContact != null)
							{
								nWLMonitoringTextCell.RelatedContact.Online.FlowState = FlowControlState.FlowNotReached;
							}
						}
					}
				}
			}
		}
		else if (hasOnlineValue.Online != null)
		{
			hasOnlineValue.Online.FlowState = FlowControlState.Monitored;
		}
		if (nWLTextCell != null)
		{
			bool bMonitoredValueShorten = false;
			bool bShorten = false;
			string text = _adapter.MonitorValueToDisplay(onlineVarRef, nWLMonitoringTextCell, ConverterTable.Singleton.GetConverter(onlineVarRef, _onlineState.OnlineApplication), ulCurrentCycle, ref bMonitoredValueShorten);
			string text2 = string.Empty;
			if (nWLMonitoringTextCell != null && onlineVarRef.PreparedValue != null)
			{
				if (onlineVarRef.PreparedValue == PreparedValues.Unforce)
				{
					text2 = "<Unforce>";
				}
				else if (onlineVarRef.PreparedValue == PreparedValues.UnforceAndRestore)
				{
					text2 = "<UnforceRestore>";
				}
				else
				{
					bShorten = true;
					text2 = "<" + Common.GetTextDisplay(onlineVarRef.PreparedValue, onlineVarRef.Expression.Type, null, ConverterTable.Singleton.GetConverter(onlineVarRef, _onlineState.OnlineApplication), ref bShorten) + ">";
				}
			}
			if (nWLMonitoringTextCell != null)
			{
				if (bMonitoredValueShorten || bShorten)
				{
					nWLMonitoringTextCell.Shortened = true;
				}
				else
				{
					nWLMonitoringTextCell.Shortened = false;
				}
			}
			string empty = string.Empty;
			string empty2 = string.Empty;
			if (nWLMonitoringTextCell.AuxMonitoringCell != null)
			{
				empty = "";
				empty2 = text2;
			}
			else
			{
				empty = ((nWLMonitoringTextCell.Forced || nWLMonitoringTextCell.Constant) ? " " : "") + text + text2;
				empty2 = "";
			}
			if ((text == "TRUE" || text == "FALSE") && nWLMonitoringTextCell.AuxMonitoringCell != null)
			{
				nWLTextCell.Text = empty;
				bool flag2 = false;
				if (nWLMonitoringTextCell.ContactModifier == '/')
				{
					flag2 = true;
				}
				if (text == "TRUE")
				{
					nWLTextCell.Attributes = (flag2 ? Attrs.White : Attrs.True);
				}
				else if (text == "FALSE")
				{
					nWLTextCell.Attributes = (flag2 ? Attrs.True : Attrs.White);
				}
				nWLMonitoringTextCell.Forced = onlineVarRef.Forced;
				nWLMonitoringTextCell.Prepared = onlineVarRef.PreparedValue;
				nWLMonitoringTextCell.AuxMonitoringCell.Prepared = onlineVarRef.PreparedValue;
				if (onlineVarRef.PreparedValue != null)
				{
					nWLMonitoringTextCell.AuxMonitoringCell.Text = empty2;
					if (onlineVarRef.PreparedValue is bool)
					{
						if ((bool)onlineVarRef.PreparedValue)
						{
							nWLMonitoringTextCell.AuxMonitoringCell.Attributes = Attrs.True;
						}
						else
						{
							nWLMonitoringTextCell.AuxMonitoringCell.Attributes = Attrs.False;
						}
					}
					else
					{
						nWLMonitoringTextCell.AuxMonitoringCell.Attributes = Attrs.MonitoringBox;
					}
					nWLMonitoringTextCell.AuxMonitoringCell.Size = nWLMonitoringTextCell.AuxMonitoringCell.SizeOriginal;
				}
				else if (onlineVarRef.PreparedValue == null && !nWLMonitoringTextCell.Forced && !nWLMonitoringTextCell.Constant)
				{
					nWLMonitoringTextCell.AuxMonitoringCell.Size = Size.Empty;
				}
			}
			else if (nWLTextCell is NWLUnselectableTextCell)
			{
				if (text == "TRUE")
				{
					nWLTextCell.Attributes = Attrs.Active;
				}
				else
				{
					nWLTextCell.Attributes = Attrs.Operand;
				}
			}
			else
			{
				nWLTextCell.Text = empty;
				if (text == "TRUE")
				{
					if (_bFlowControlEnabled)
					{
						if (flag)
						{
							nWLTextCell.Attributes = Attrs.TrueReached;
						}
						else
						{
							nWLTextCell.Attributes = Attrs.Gray;
						}
					}
					else
					{
						nWLTextCell.Attributes = Attrs.True;
					}
				}
				else if (text == "FALSE")
				{
					if (_bFlowControlEnabled)
					{
						if (flag)
						{
							nWLTextCell.Attributes = Attrs.FalseReached;
						}
						else
						{
							nWLTextCell.Attributes = Attrs.Gray;
						}
					}
					else
					{
						nWLTextCell.Attributes = Attrs.False;
					}
				}
				else if (_bFlowControlEnabled)
				{
					if (flag)
					{
						nWLTextCell.Attributes = Attrs.FlowControlBox;
					}
					else
					{
						nWLTextCell.Attributes = Attrs.Gray;
					}
				}
				else
				{
					nWLTextCell.Attributes = Attrs.MonitoringBox;
				}
				nWLMonitoringTextCell.Forced = onlineVarRef.Forced;
				nWLMonitoringTextCell.Prepared = onlineVarRef.PreparedValue;
			}
			if (nWLMonitoringTextCell.AuxMonitoringCell != null)
			{
				nWLMonitoringTextCell.AuxMonitoringCell.Prepared = onlineVarRef.PreparedValue;
				nWLMonitoringTextCell.AuxMonitoringCell.Text = empty2;
				UpdateTextCellSize(nWLMonitoringTextCell.AuxMonitoringCell, nWLMonitoringTextCell.AuxMonitoringCell.SizeOriginal, onlineVarRef.PreparedValue != null, onlineVarRef.Forced || nWLMonitoringTextCell.Constant);
			}
			else
			{
				UpdateTextCellSize(nWLMonitoringTextCell, nWLMonitoringTextCell.SizeOriginal, onlineVarRef.PreparedValue != null, onlineVarRef.Forced || nWLMonitoringTextCell.Constant);
			}
		}
		if (cell == null)
		{
			return;
		}
		cell.Invalidate();
		NWLNetworkCell nWLNetworkCell = cell.TopLevelParent as NWLNetworkCell;
		if (nWLNetworkCell != null && _nCurrentlyPaintedNetwork != nWLNetworkCell.Number)
		{
			_ovTable.Clear();
		}
		if (nWLNetworkCell != null)
		{
			if (!flag && _bFlowControlEnabled)
			{
				flag = HasFlowControlReachedCells(nWLNetworkCell);
			}
			nWLNetworkCell.FlowReached = flag;
			nWLNetworkCell.Invalidate();
		}
	}

	public void OnVisibilityChanged(bool bVisible)
	{
		//IL_002d: Unknown result type (might be due to invalid IL or missing references)
		_bVisible = bVisible;
		if (_adapter.AllowUpdate(_bViewOpened))
		{
			_adapter.VisibilityChanged(bVisible);
			_adapter.ApplyOnlineStateForSTSnippets(_onlineState, _bVisible);
		}
	}

	public void EnableVisibilityChangeNotification()
	{
	}

	public void ViewVisibilityChanged(bool bVisible, bool bSmallPOU)
	{
		if (bVisible)
		{
			if (!_bUpdate)
			{
				_bUpdate = true;
			}
			_nVisibleNetworkFirst = (_nVisibleNetworkLast = -1);
			_bViewportChanged = true;
			_updateTimer.Start();
			OnUpdateTick(null, null);
			if (bSmallPOU && _gfxEdControl.Cells.Count == 0)
			{
				UpdateEditorContent(-1, -1L, (NetworkOperation)0);
			}
		}
		else
		{
			_monitor.SetMonitoringArea(-1, -1);
			_updateTimer.Stop();
		}
	}

	public void MarkEverythingAsChanged()
	{
		_adapter.MarkEverythingAsChanged();
	}

	public void ClearChangeMarkings()
	{
		_adapter.ClearChangeMarkings();
	}

	public void Perform(IRefactoringUpdatePinsContext context)
	{
		GfxCell focusedCell = _gfxEdControl.FocusedCell;
		if (!(focusedCell is NWLBoxCell) && focusedCell is AbstractNWLBasicCell && (focusedCell as AbstractNWLBasicCell).LowerCell is NWLTextCell)
		{
			GfxCell lowerCell = (focusedCell as AbstractNWLBasicCell).LowerCell;
			if (lowerCell.Parent is NWLBoxCell)
			{
				lowerCell.Parent.Focus();
				lowerCell.Parent.Selected = true;
				focusedCell.Selected = false;
			}
		}
		_refactoringContext = context;
		LList<string> arguments = new LList<string>();
		UpdateFBParams(GetSelectionAsArgument(arguments));
		_refactoringContext = null;
	}

	public void PrepareOperation(IRefactoringUpdatePinsContext context)
	{
		if (_gfxEdControl.Cells.Count == 0)
		{
			OnUpdateTick(this, EventArgs.Empty);
		}
	}

	public IEnumerable<SourceRange> GetSelection()
	{
		long[] selectedNetworks = SelectedNetworks;
		for (int i = 0; i < selectedNetworks.Length; i++)
		{
			long num = PositionHelper.CombinePosition(selectedNetworks[i], 0);
			yield return new SourceRange(num, 0);
		}
	}

	public void Select(IEnumerable<SourceRange> selection)
	{
	}

	internal void ProcessConversionBox(string[] arguments)
	{
		string text = string.Empty;
		string text2 = string.Empty;
		INWLImplementationObject implementationObject = GetImplementationObject(bToModify: false);
		if (implementationObject == null)
		{
			return;
		}
		NWLCurrentSelection nWLCurrentSelection = new NWLCurrentSelection(arguments, 4, implementationObject, bCloneNetwork: true);
		if (nWLCurrentSelection.IndexCurrentNetwork == -1)
		{
			return;
		}
		object workObject = nWLCurrentSelection.WorkObject;
		IBoxTree val = (IBoxTree)((workObject is IBoxTree) ? workObject : null);
		IBoxTree val2 = nWLCurrentSelection.Parent;
		if (val2 == null && nWLCurrentSelection.ParentParent == null)
		{
			if (val != null && val is IBoxTreeBox)
			{
				Common.GetBoxTypes((IBoxTreeBox)(object)((val is IBoxTreeBox) ? val : null), ObjectGuid, out var stInputTypes, out var stOutputTypes);
				if (stInputTypes != null && stInputTypes.Length != 0)
				{
					text = stOutputTypes[0];
				}
				text2 = "???";
			}
		}
		else
		{
			TypeAnalyzer typeAnalyzer = new TypeAnalyzer(nWLCurrentSelection);
			val.Visit((IBoxTreeVisitor)(object)typeAnalyzer);
			text = typeAnalyzer.Type;
			if (val2 is IBoxTreeAssign)
			{
				if (((IBoxTreeAssign)((val2 is IBoxTreeAssign) ? val2 : null)).Outputs.List[0] != null)
				{
					text2 = ((IBoxTreeAssign)((val2 is IBoxTreeAssign) ? val2 : null)).Outputs.List[0].Type;
				}
			}
			else if (val2 is IBoxTreeBox)
			{
				Common.GetBoxTypes((IBoxTreeBox)(object)((val2 is IBoxTreeBox) ? val2 : null), ObjectGuid, out var stInputTypes2, out var stOutputTypes2);
				switch (nWLCurrentSelection.PositionInBox)
				{
				case PositionInBox.Input:
					if (stInputTypes2 != null && stInputTypes2.Length > nWLCurrentSelection.IndexInParent)
					{
						text2 = stInputTypes2[nWLCurrentSelection.IndexInParent];
					}
					break;
				case PositionInBox.Output:
					if (stOutputTypes2 != null && stOutputTypes2.Length > nWLCurrentSelection.IndexInParent)
					{
						text2 = stOutputTypes2[nWLCurrentSelection.IndexInParent];
					}
					break;
				case PositionInBox.None:
					if (nWLCurrentSelection.TypeOfFocusedElement == 17592186044416L && stInputTypes2 != null && stInputTypes2.Length > nWLCurrentSelection.IndexInParent)
					{
						text2 = stInputTypes2[nWLCurrentSelection.IndexInParent];
					}
					break;
				}
			}
		}
		if (string.IsNullOrEmpty(text))
		{
			text = "???";
		}
		if (string.IsNullOrEmpty(text2))
		{
			text2 = "???";
		}
		arguments[0] = text + "_TO_" + text2;
	}

	private void OnControlClick(object sender, EventArgs e)
	{
		if (_gfxEdControl.FocusedCell is NWLTextCell && (_gfxEdControl.FocusedCell as NWLTextCell).AutoTextPrepared)
		{
			return;
		}
		GfxCell focusedCell = _gfxEdControl.FocusedCell;
		if (_autoNameTextCell != null && _autoNameTextCell != focusedCell)
		{
			_autoNameTextCell.EndEdit(bCancel: false);
			if (!string.IsNullOrEmpty(LastAutoName) && !string.IsNullOrEmpty(_autoNameTextCell.Text) && LastAutoName == _autoNameTextCell.Text)
			{
				_autoNameTextCell.Focus();
				DeclareAutoname();
				focusedCell?.Focus();
			}
		}
		_gfxEdControl.Click -= OnControlClick;
	}

	internal void Repair(string[] arguments)
	{
		_adapter.RepairImplementation();
	}

	private void AutoPrepareInstance(IBoxTreeBox ibtbToInsert)
	{
		if (ibtbToInsert.Instance != null && ibtbToInsert.Instance.OperandExpr == "???" && ibtbToInsert.BoxType != "???" && SmartCodingOptionsHelper.EnableFBAutoName && !IsExcludedFromBuild)
		{
			IAutoNameServiceProvider val = APEnvironment.TryCreateAutoNameServiceProvider();
			if (val != null)
			{
				string nameProposal = val.AutoNameSerice.GetNameProposal(ProjectHandle, ObjectGuid, ibtbToInsert.BoxType);
				ibtbToInsert.Instance.OperandExpr = nameProposal;
				LastAutoName = nameProposal;
			}
		}
	}

	internal bool HasFlowControlReachedCells(GfxCell cell)
	{
		for (int i = 0; i < cell.Cells.Count; i++)
		{
			GfxCell gfxCell = cell.Cells[i];
			if (gfxCell is IHasOnlineValue && (gfxCell as IHasOnlineValue).Online != null)
			{
				if (!(gfxCell is NWLConnectionCell) && !(gfxCell is AbstractNWLConnectorCell) && !(gfxCell is NWLBraceConnectorCell) && (gfxCell as IHasOnlineValue).Online.FlowState == FlowControlState.FlowReached)
				{
					return true;
				}
			}
			else if (gfxCell is GfxContainerCell && HasFlowControlReachedCells(gfxCell))
			{
				return true;
			}
		}
		return false;
	}

	private void UpdateTextCellSize(NWLTextCell textCell, Size szOriginal, bool bPrepared, bool bForcedOrConstant)
	{
		if (textCell is NWLComplexMonitoringTextCell || textCell.Control == null)
		{
			return;
		}
		Debug.Assert(textCell != null);
		Size size = szOriginal;
		using (Graphics graphics = textCell.Control.CreateGraphics())
		{
			size.Width = graphics.MeasureString(textCell.Text, Font).ToSize().Width;
			size.Width += size.Height;
		}
		if (bForcedOrConstant)
		{
			size.Width += size.Height + 1;
		}
		if (bPrepared)
		{
			if (textCell.Size != size)
			{
				textCell.Size = size;
			}
		}
		else if (bForcedOrConstant)
		{
			if (textCell.Size != size)
			{
				textCell.Size = size;
			}
		}
		else if (textCell.Size != szOriginal)
		{
			textCell.Size = szOriginal;
		}
	}

	private void CreateNewNetworkIfNecessary(ref LList<string> args, ref INWLImplementationObject implObjDisplay, GfxCell cell, Pos dropPosition, object droppedObject)
	{
		if (cell is NWLNetworkCell && (dropPosition == Pos.Down || dropPosition == Pos.Up) && droppedObject != NWLToolBoxItem.Network && !(droppedObject is INetwork))
		{
			LList<string> lList = new LList<string>();
			ExecuteCommand(Common.GUID_COMMANDINSERTNETWORK, dropPosition.ToString());
			GetSelectionAsArgument(lList);
			implObjDisplay = GetImplementationObject(bToModify: false);
			args = lList;
		}
	}

	public bool UndoableReplace(long nPosition, int nLength, string stReplacement)
	{
		bool result = false;
		PositionHelper.SplitPosition(nPosition, out var nPositionId, out var nPositionOffset);
		NWLElementPosition.GetItemId(nPositionId);
		GetSelection(out var nPosition2, out var _);
		PositionHelper.SplitPosition(nPosition2, out var nPositionId2, out var _);
		string text = null;
		if (nPositionId2 == nPositionId && !(_gfxEdControl.FocusedCell is NWLSTSnippetCell))
		{
			text = TextOfSelectedElement;
		}
		else
		{
			GfxCell gfxCell = null;
			for (int i = 0; i < _gfxEdControl.Cells.Count; i++)
			{
				if (!(_gfxEdControl.Cells[i] is NWLNetworkCell nWLNetworkCell))
				{
					continue;
				}
				nWLNetworkCell.Focus();
				gfxCell = FindCell(nPositionId, nWLNetworkCell);
				if (gfxCell is NWLSTSnippetCell)
				{
					Adapter.ReplaceInSTSnippets((long)gfxCell.Tag, nPosition, nLength, stReplacement);
				}
				else if (gfxCell != null)
				{
					if (gfxCell is NWLExecutionControlCell)
					{
						gfxCell = (gfxCell as NWLExecutionControlCell).GetTextCell();
					}
					text = gfxCell.Text;
					_gfxEdControl.DeselectAll();
					_gfxEdControl.FocusedCell = null;
					gfxCell.Focus();
					_gfxEdControl.Focus();
					break;
				}
			}
		}
		if (!string.IsNullOrEmpty(text))
		{
			text = text.Remove(nPositionOffset, nLength);
			text = text.Insert(nPositionOffset, stReplacement);
			try
			{
				GeneralActionsBeforeCommand();
				_bTextChangedByReplaceCommand = true;
				LList<string> lList = new LList<string>();
				GetSelectionAsArgument(lList);
				lList.Insert(0, text);
				result = ChangeText(lList.ToArray());
			}
			finally
			{
				_bTextChangedByReplaceCommand = false;
			}
			Select(nPosition2, -1);
			return result;
		}
		return false;
	}

	private void OnOnlineEnVarRefChanged(IOnlineVarRef varEnRef)
	{
		//IL_003a: Unknown result type (might be due to invalid IL or missing references)
		//IL_003f: Unknown result type (might be due to invalid IL or missing references)
		//IL_0041: Unknown result type (might be due to invalid IL or missing references)
		if (varEnRef == null)
		{
			return;
		}
		GfxCell eNCell = _monitor.GetENCell(varEnRef);
		Debug.Assert(eNCell != null);
		NWLTextCell obj = eNCell as NWLTextCell;
		NWLBoxCell nWLBoxCell = eNCell.Parent as NWLBoxCell;
		if (obj != null)
		{
			string empty = string.Empty;
			VarRefState val = varEnRef.State;
			if ((int)val == 0)
			{
				bool bShorten = true;
				empty = Common.GetTextDisplay(varEnRef.Value, varEnRef.Expression.Type, null, ConverterTable.Singleton.GetConverter(varEnRef, _onlineState.OnlineApplication), ref bShorten);
			}
			else
			{
				empty = "???";
			}
			_ = Attrs.Operand;
			bool flag = empty == "TRUE";
			if (nWLBoxCell != null)
			{
				foreach (GfxCell cell in nWLBoxCell.Cells)
				{
					if (cell is NWLUnselectableTextCell nWLUnselectableTextCell)
					{
						if (nWLUnselectableTextCell.Text == "EN" || nWLUnselectableTextCell.Text == "ENO")
						{
							nWLUnselectableTextCell.Attributes = (flag ? Attrs.Active : Attrs.Operand);
							continue;
						}
						nWLUnselectableTextCell.Attributes = (flag ? Attrs.Operand : Attrs.Inactive);
					}
					if (cell is NWLTextCell)
					{
						cell.Attributes = (flag ? Attrs.Operand : Attrs.Inactive);
					}
				}
				if (flag)
				{
					(nWLBoxCell.Online as NWLConstantOnlineValue).Value = 1u;
				}
				else
				{
					(nWLBoxCell.Online as NWLConstantOnlineValue).Value = null;
				}
			}
		}
		if (eNCell == null)
		{
			return;
		}
		eNCell.Invalidate();
		if (eNCell.TopLevelParent is NWLNetworkCell nWLNetworkCell)
		{
			if (_nCurrentlyPaintedNetwork != nWLNetworkCell.Number)
			{
				_ovTable.Clear();
			}
			nWLNetworkCell.Invalidate();
		}
	}

	private bool CellSelectionHandler(GfxCell lastFocusedCell, GfxCell clickedCell, bool bShift, bool bCtrl, GfxSelectionEvent selectionEvent)
	{
		if (clickedCell is NWLMonitoringTextCell)
		{
			RemoveToolTip();
			NWLContactCell relatedContact = (clickedCell as NWLMonitoringTextCell).RelatedContact;
			if (relatedContact != null)
			{
				_gfxEdControl.FocusedCell = relatedContact;
				MoveToCell(relatedContact);
			}
			_cellLastHover = null;
			return true;
		}
		if (clickedCell is NWLTextCell)
		{
			if (!(clickedCell.Parent is NWLNetworkCell nWLNetworkCell))
			{
				return false;
			}
			long itemId = NWLElementPosition.GetItemId((long)nWLNetworkCell.Tag);
			INWLImplementationObject implementationObject = GetImplementationObject(bToModify: false);
			if (implementationObject == null)
			{
				return false;
			}
			INetworkWithIL val = null;
			int num = 0;
			while (true)
			{
				INetwork network = implementationObject.GetNetwork(num);
				if (network == null)
				{
					break;
				}
				if (((INWLItem)network).Id == itemId)
				{
					val = (INetworkWithIL)(object)((network is INetworkWithIL) ? network : null);
					if (val == null || !val.ILActive)
					{
						return false;
					}
				}
				num++;
			}
			if (val == null)
			{
				return false;
			}
			IILStatement illine = null;
			int iIndex = -1;
			FindILLineById(val, (long)clickedCell.Tag, ref illine, ref iIndex);
			if (illine == null)
			{
				return false;
			}
			if (selectionEvent == GfxSelectionEvent.MouseDown)
			{
				IILStatement illine2 = null;
				int iIndex2 = -1;
				if (bShift && lastFocusedCell is NWLTextCell)
				{
					FindILLineById(val, (long)lastFocusedCell.Tag, ref illine2, ref iIndex2);
				}
				if (!bShift && !bCtrl)
				{
					_gfxEdControl.DeselectAll();
					_gfxEdControl.FocusedCell = null;
				}
				bool bNewState = (!bShift && !bCtrl) || !clickedCell.Selected;
				if (illine2 == null)
				{
					SelectCellsOfILLine(nWLNetworkCell, illine, bNewState);
				}
				else
				{
					int num2 = Math.Min(iIndex2, iIndex);
					int num3 = Math.Max(iIndex2, iIndex);
					for (int i = num2; i <= num3; i++)
					{
						SelectCellsOfILLine(nWLNetworkCell, val.GetILLine(i), bNewState);
					}
				}
				_gfxEdControl.FocusedCell = clickedCell;
			}
			else
			{
				_ = 1;
			}
			return true;
		}
		if (clickedCell is NWLNetworkCell && selectionEvent == GfxSelectionEvent.MouseDown && bShift && lastFocusedCell != null)
		{
			NWLNetworkCell nWLNetworkCell2 = lastFocusedCell.TopLevelParent as NWLNetworkCell;
			int val2 = 0;
			int val3 = 0;
			for (int j = 0; j < _gfxEdControl.Cells.Count; j++)
			{
				if (_gfxEdControl.Cells[j] == clickedCell)
				{
					val3 = j;
				}
				if (_gfxEdControl.Cells[j] == nWLNetworkCell2)
				{
					val2 = j;
				}
			}
			int num4 = Math.Min(val2, val3);
			int num5 = Math.Max(val2, val3);
			if (num4 < 0)
			{
				return false;
			}
			for (int k = num4; k <= num5; k++)
			{
				_gfxEdControl.Cells[k].Selected = true;
			}
			_gfxEdControl.FocusedCell = clickedCell;
			return true;
		}
		if (clickedCell is NWLContactCell && lastFocusedCell is NWLContactCell && selectionEvent == GfxSelectionEvent.MouseDown && (bShift || bCtrl))
		{
			INWLImplementationObject implementationObject2 = GetImplementationObject(bToModify: false);
			if (implementationObject2 == null)
			{
				return false;
			}
			NWLContactCell nWLContactCell = clickedCell as NWLContactCell;
			NWLContactCell nWLContactCell2 = lastFocusedCell as NWLContactCell;
			if (nWLContactCell.Coil || nWLContactCell2.Coil || nWLContactCell.Parent != nWLContactCell2.Parent)
			{
				return false;
			}
			lastFocusedCell.Selected = true;
			clickedCell.Selected = true;
			LList<string> arguments = new LList<string>();
			BoxTreeRangeSelection boxTreeRangeSelection = new BoxTreeRangeSelection(new NWLCurrentSelection(GetSelectionAsArgument(arguments), 0, implementationObject2, bCloneNetwork: false));
			if (boxTreeRangeSelection.RangeParent != null)
			{
				IBoxTree rangeParent = boxTreeRangeSelection.RangeParent;
				IBoxTreeBox val4 = (IBoxTreeBox)(object)((rangeParent is IBoxTreeBox) ? rangeParent : null);
				if (val4 != null)
				{
					string text = val4.BoxType.ToUpperInvariant().Trim();
					if ((text == "AND" || text == "OR") && boxTreeRangeSelection.StartIndex >= 0 && boxTreeRangeSelection.EndIndex > boxTreeRangeSelection.StartIndex)
					{
						IBoxTree[] inputItemList = val4.InputItemList;
						for (int l = boxTreeRangeSelection.StartIndex; l <= boxTreeRangeSelection.EndIndex; l++)
						{
							SelectContactsOfBoxTree(inputItemList[l], nWLContactCell.Parent);
						}
					}
				}
			}
			_gfxEdControl.FocusedCell = clickedCell;
			return true;
		}
		return false;
	}

	public void SetEmptyOperandText(string stText)
	{
		NWLOptions.EmptyOperand = stText;
	}

	private void OnUpdateTick(object sender, EventArgs e)
	{
		//IL_00c6: Unknown result type (might be due to invalid IL or missing references)
		//IL_01ef: Unknown result type (might be due to invalid IL or missing references)
		//IL_0288: Unknown result type (might be due to invalid IL or missing references)
		//IL_035f: Unknown result type (might be due to invalid IL or missing references)
		//IL_02d6: Unknown result type (might be due to invalid IL or missing references)
		//IL_030f: Unknown result type (might be due to invalid IL or missing references)
		//IL_0330: Unknown result type (might be due to invalid IL or missing references)
		if (SuppressUpdate)
		{
			return;
		}
		if (_stToolTip != null && _iToolTipState <= 1 && base.IsHandleCreated)
		{
			switch (_iToolTipState)
			{
			case 0:
				_iToolTipState = 1;
				break;
			case 1:
				_iToolTipState = 2;
				_controlToolTip.Show(_stToolTip, _win32windowEdControl, _xPosToolTip, _yPosToolTip);
				break;
			}
		}
		if (_adapter.AllLibrariesLoaded && _bUpdate && !_bUpdateSymbols)
		{
			_bUpdate = false;
			_bSelectionChangedWhileUpdating = false;
			UpdateEditorContent(-1, -1L, (NetworkOperation)0);
			if (_nPositionDeferred != -1)
			{
				Select(_nPositionDeferred, _nLengthDeferred);
			}
			_nPositionDeferred = -1L;
			_nLengthDeferred = -1;
			if (OnlineState.InstancePath != null)
			{
				_monitor.SetMonitoringArea(_nVisibleNetworkFirst, _nVisibleNetworkLast);
			}
		}
		Point pScrollOffset = Point.Empty;
		if (_bViewModeChanged)
		{
			_bViewModeChanged = false;
			pScrollOffset = Point.Subtract(_pLastPosition, new Size(_gfxEdControl.AutoScrollPosition));
		}
		if (_gfxEdControl.AutoScrollPosition != _pLastPosition)
		{
			_bViewportChanged = true;
		}
		_pLastPosition = _gfxEdControl.AutoScrollPosition;
		if (!_adapter.AllLibrariesLoaded)
		{
			if (((ILanguageModelManager21)APEnvironment.LanguageModelMgr).PendingLibrariesInLoadQueue == 0)
			{
				_gfxEdControl.DeselectAll();
				_gfxEdControl.FocusedCell = null;
				_gfxEdControl.Update();
				_bUpdate = false;
				_bSelectionChangedWhileUpdating = false;
				_bUpdateSymbols = false;
				UpdateEditorContent(-1, -1L, (NetworkOperation)0);
				_adapter.AllLibrariesLoaded = true;
				if (_nPositionDeferred != -1)
				{
					Select(_nPositionDeferred, _nLengthDeferred);
				}
				_nPositionDeferred = -1L;
				_nLengthDeferred = -1;
				return;
			}
		}
		else
		{
			_adapter.AllLibrariesLoaded = true;
		}
		if ((int)View == 0 && !_adapter.AllLibrariesLoaded)
		{
			return;
		}
		if (_bUpdateToolBox)
		{
			_toolBoxView.InvalidateItems((IHasToolBoxItems)(object)this);
			_bUpdateToolBox = false;
		}
		if ((!_bVisible && Common.NWLEditorInFront != this) || (!_bViewportChanged && !_bUpdateSymbols))
		{
			return;
		}
		bool bUpdateSymbols = _bUpdateSymbols;
		_bViewportChanged = false;
		_bUpdateSymbols = false;
		GetVisibleNetworks(pScrollOffset, out var iStart, out var iEnd);
		if (iStart == -1)
		{
			return;
		}
		if (iEnd < iStart)
		{
			iEnd = iStart;
		}
		if (_nVisibleNetworkFirst != iStart || _nVisibleNetworkLast != iEnd)
		{
			if (OnlineState.InstancePath != null)
			{
				_monitor.SetMonitoringArea(iStart, iEnd);
			}
			_nVisibleNetworkFirst = iStart;
			_nVisibleNetworkLast = iEnd;
		}
		INWLImplementationObject implementationObject = GetImplementationObject(bToModify: false);
		SymbolInfoChange[] array;
		if (bUpdateSymbols)
		{
			GetSelection(out var nPosition, out var nLength);
			GeneralActionsBeforeCommand();
			array = UpdateSymbols(implementationObject, -1, -1, View);
			_gfxEdControl.DeselectAll();
			_gfxEdControl.FocusedCell = null;
			_gfxEdControl.Update();
			UpdateEditorContent(-1, -1L, (NetworkOperation)0);
			if (OnlineState.InstancePath != null)
			{
				_monitor.SetMonitoringArea(iStart, iEnd);
				_adapter.ApplyOnlineStateForSTSnippets(_onlineState, _bVisible);
			}
			if (_gfxEdControl.Focused)
			{
				Select(nPosition, nLength);
			}
			return;
		}
		array = UpdateSymbols(implementationObject, iStart, iEnd, View);
		int num = 0;
		SymbolInfoChange[] array2 = array;
		for (int i = 0; i < array2.Length; i++)
		{
			switch (array2[i])
			{
			case SymbolInfoChange.NewLayoutChange:
				UpdateEditorContent(iStart + num, -1L, (NetworkOperation)3);
				break;
			case SymbolInfoChange.AttributeChange:
				UpdateElementContent(iStart + num, -1L);
				break;
			}
			num++;
		}
	}

	private SymbolInfoChange[] UpdateSymbols(INWLImplementationObject nwlImplObject, int iStart, int iEnd, NWLDisplayMode dm)
	{
		//IL_005f: Unknown result type (might be due to invalid IL or missing references)
		Debug.Assert(nwlImplObject != null);
		INetwork[] networkList = nwlImplObject.NetworkList;
		Debug.Assert(networkList != null);
		if (iStart == -1 && iEnd == -1)
		{
			_symbolInfoValid.Clear();
			_bSafetyInfoSet.Clear();
		}
		if (iStart == -1)
		{
			iStart = 0;
		}
		if (iEnd == -1)
		{
			iEnd = networkList.Length;
		}
		SymbolInfoChange[] array = new SymbolInfoChange[iEnd - iStart];
		for (int i = iStart; i < iEnd; i++)
		{
			INetwork inw = networkList[i];
			array[i - iStart] = UpdateSymbolInfoOfNetworkIfRequired(inw, i, dm);
		}
		return array;
	}

	private SymbolInfoChange UpdateSymbolInfoOfNetworkIfRequired(INetwork inw, int nNetworkNum, NWLDisplayMode dm)
	{
		//IL_0061: Unknown result type (might be due to invalid IL or missing references)
		INetworkWithIL val = (INetworkWithIL)(object)((inw is INetworkWithIL) ? inw : null);
		bool flag = _symbolInfoValid.ContainsKey(((INWLItem)inw).Id);
		if (!flag || (flag && !_symbolInfoValid[((INWLItem)inw).Id]))
		{
			IPreCompileContext precom = null;
			ISignature val2 = ((ILanguageModelManager21)APEnvironment.LanguageModelMgr).FindSignature(ObjectGuid, ref precom);
			BoxTreeSymbolInfoSetter boxTreeSymbolInfoSetter = new BoxTreeSymbolInfoSetter(ProjectHandle, ObjectGuid, _adapter, val2, precom, dm, IsExcludedFromBuild, _pinGroupsOfObject);
			boxTreeSymbolInfoSetter.TogglePinGroupState(OnBoxPinGroupStateToggled);
			if (val != null && val.ILActive)
			{
				for (int i = 0; i < val.ILLineCount; i++)
				{
					IOperand operand = val.GetILLine(i).Operand;
					boxTreeSymbolInfoSetter.SetOperandInfo(operand);
				}
			}
			else
			{
				for (int j = 0; j < inw.NetworkItemCount; j++)
				{
					IBoxTree tree = inw.GetTree(j);
					if (tree != null)
					{
						boxTreeSymbolInfoSetter.OutCommented = inw.OutCommented;
						tree.Visit((IBoxTreeVisitor)(object)boxTreeSymbolInfoSetter);
					}
				}
				if (!_bSafetyInfoSet.ContainsKey(((INWLItem)inw).Id))
				{
					for (int k = 0; k < inw.NetworkItemCount; k++)
					{
						IBoxTree tree2 = inw.GetTree(k);
						if (tree2 != null)
						{
							IBoxTreeVisitor val3 = _adapter.CreateSafetySetter(val2, precom, inw, k);
							tree2.Visit(val3);
						}
					}
					_bSafetyInfoSet[((INWLItem)inw).Id] = true;
				}
			}
			if (flag)
			{
				_symbolInfoValid[((INWLItem)inw).Id] = true;
			}
			else
			{
				_symbolInfoValid.Add(((INWLItem)inw).Id, value: true);
			}
			_pinGroupsOfObject = boxTreeSymbolInfoSetter.PinGroupsOfObject;
			if (boxTreeSymbolInfoSetter.LayoutChangeRequired)
			{
				return SymbolInfoChange.NewLayoutChange;
			}
			if (boxTreeSymbolInfoSetter.AttributeChange)
			{
				return SymbolInfoChange.AttributeChange;
			}
		}
		return SymbolInfoChange.NoChange;
	}

	internal void UpdateEditorContentCommon(int iNetwork, long lNetworkID, NetworkOperation nwop, object oldImplObj, bool bMarkEverythingAsChanged)
	{
		//IL_0037: Unknown result type (might be due to invalid IL or missing references)
		//IL_0039: Invalid comparison between Unknown and I4
		//IL_010e: Unknown result type (might be due to invalid IL or missing references)
		//IL_00ec: Unknown result type (might be due to invalid IL or missing references)
		//IL_0052: Unknown result type (might be due to invalid IL or missing references)
		//IL_006c: Expected I4, but got Unknown
		//IL_0136: Unknown result type (might be due to invalid IL or missing references)
		//IL_0085: Unknown result type (might be due to invalid IL or missing references)
		//IL_00cf: Unknown result type (might be due to invalid IL or missing references)
		_xWindowWidth = _gfxEdControl.Right - SystemInformation.VerticalScrollBarWidth;
		if (_xWindowWidth < 500)
		{
			_xWindowWidth = 500;
		}
		INWLImplementationObject implementationObject = GetImplementationObject(bToModify: false);
		if ((int)nwop != 4)
		{
			if (iNetwork != -1)
			{
				Debug.Assert(lNetworkID != -1);
				switch ((int)nwop)
				{
				case 1:
					_symbolInfoValid.Add(lNetworkID, value: false);
					UpdateSymbols(implementationObject, iNetwork, iNetwork + 1, View);
					break;
				case 2:
					_symbolInfoValid.Remove(lNetworkID);
					_bSafetyInfoSet.Remove(lNetworkID);
					break;
				case 3:
					_symbolInfoValid[lNetworkID] = false;
					_bSafetyInfoSet.Remove(lNetworkID);
					UpdateSymbols(implementationObject, iNetwork, iNetwork + 1, View);
					break;
				case 0:
					throw new ArgumentException("nwop");
				}
			}
			else
			{
				UpdateSymbols(implementationObject, -1, -1, View);
			}
		}
		using (Graphics gMeasure = _gfxEdControl.CreateGraphics())
		{
			UpdateEditorContent(implementationObject, oldImplObj, _gfxEdControl, iNetwork, nwop, _xWindowWidth, 32768, gMeasure, bPrint: false, bMarkEverythingAsChanged);
		}
		_adapter.ApplyOnlineStateForSTSnippets(_onlineState, _bVisible);
	}

	internal void UpdateEditorContent(int iNetwork, long lNetworkID, NetworkOperation nwop)
	{
		//IL_0003: Unknown result type (might be due to invalid IL or missing references)
		UpdateEditorContentCommon(iNetwork, lNetworkID, nwop, null, bMarkEverythingAsChanged: false);
	}

	public void UpdateEditorContent(INWLImplementationObject nwlImplObject, object inwlOldImplObject, GfxEdControl gfxEdControl, int iNetwork, NetworkOperation nwop, int xWindowWidth, int xNetworkWidth, Graphics gMeasure, bool bPrint, bool bMarkEverythingAsChanged)
	{
		//IL_001f: Unknown result type (might be due to invalid IL or missing references)
		//IL_04c1: Unknown result type (might be due to invalid IL or missing references)
		//IL_0169: Unknown result type (might be due to invalid IL or missing references)
		//IL_0188: Unknown result type (might be due to invalid IL or missing references)
		//IL_00c1: Unknown result type (might be due to invalid IL or missing references)
		//IL_00c4: Invalid comparison between Unknown and I4
		//IL_01e8: Unknown result type (might be due to invalid IL or missing references)
		//IL_019d: Unknown result type (might be due to invalid IL or missing references)
		//IL_01a1: Unknown result type (might be due to invalid IL or missing references)
		//IL_01a4: Invalid comparison between Unknown and I4
		//IL_028d: Unknown result type (might be due to invalid IL or missing references)
		//IL_02b2: Unknown result type (might be due to invalid IL or missing references)
		//IL_02b8: Invalid comparison between Unknown and I4
		//IL_0585: Unknown result type (might be due to invalid IL or missing references)
		//IL_02c7: Unknown result type (might be due to invalid IL or missing references)
		//IL_0594: Unknown result type (might be due to invalid IL or missing references)
		//IL_0598: Unknown result type (might be due to invalid IL or missing references)
		//IL_059b: Invalid comparison between Unknown and I4
		//IL_02f1: Unknown result type (might be due to invalid IL or missing references)
		//IL_05f5: Unknown result type (might be due to invalid IL or missing references)
		//IL_05f8: Invalid comparison between Unknown and I4
		Debug.Assert(nwlImplObject != null);
		INetwork[] networkList = nwlImplObject.NetworkList;
		Debug.Assert(networkList != null);
		INetwork[] inwlOld = null;
		if (inwlOldImplObject != null)
		{
			inwlOld = ((INWLImplementationObject)inwlOldImplObject).NetworkList;
		}
		string stActionName = null;
		if (APEnvironment.CompilerVersionMgr.CompilerVersionGreaterEq((ushort)3, (ushort)5, (ushort)11, (ushort)0))
		{
			stActionName = ((IEmbeddedObject)nwlImplObject).OwnerObject.MetaObject.Name + "__";
		}
		else if (typeof(IActionObject).IsAssignableFrom(((object)((IEmbeddedObject)nwlImplObject).OwnerObject).GetType()))
		{
			stActionName = ((IEmbeddedObject)nwlImplObject).OwnerObject.MetaObject.Name;
		}
		if (_adapter.IsLocalizationActive)
		{
			stActionName = _adapter.GetNeutralActionName();
		}
		Common.BranchHelper.Value.Clear();
		gfxEdControl.BeginUpdate();
		if (iNetwork != -1 && iNetwork >= networkList.Length && (int)nwop == 2)
		{
			while (gfxEdControl.Cells.Count > networkList.Length)
			{
				gfxEdControl.Cells.RemoveAt(gfxEdControl.Cells.Count - 1);
			}
			gfxEdControl.EndUpdate();
			return;
		}
		int num = 0;
		int nPageBreakIndex = 1;
		MetricsHelper metricsHelper = new MetricsHelper(gMeasure, Attrs.Label);
		int standardHeight = metricsHelper.StandardHeight;
		_adapter.SafetySpecificUpdate(gfxEdControl, networkList, inwlOld, xNetworkWidth, standardHeight, bMarkEverythingAsChanged);
		EventsHandlerHelper ehHelper = new EventsHandlerHelper(OnTextChanged, OnCellDoubleClick);
		TextContextFactory textContextFactory = (textContextFactory = new TextContextFactory(Adapter, ProjectHandle, ObjectGuid));
		_adapter.PickBreakpoints(_onlineState);
		if (Ad.IsSafetyEditor)
		{
			_adapter.ReconnectMonitoringEvent(bDisconnectOnly: false);
			OnlineState val = default(OnlineState);
			val.InstancePath = null;
		}
		else if (iNetwork == -1 || (int)nwop == 0 || (int)nwop == 4)
		{
			gfxEdControl.Cells.Clear();
			if (!bPrint)
			{
				_monitor.UninstallAll();
				ConverterTable.Singleton.Clear();
			}
		}
		for (int i = 0; i < networkList.Length; i++)
		{
			INetwork val2 = networkList[i];
			NWLNetworkCell nWLNetworkCell = null;
			if (!(_adapter.CreateNetworkCell(gfxEdControl, networkList, inwlOld, i, iNetwork, nwop, standardHeight, xNetworkWidth, ref num) is NWLNetworkCell nWLNetworkCell2))
			{
				continue;
			}
			if (APEnvironment.BookmarkMgr.GetBookmark(ProjectHandle, ObjectGuid, PositionHelper.CombinePosition(((INWLItem)val2).Id, 0)) != null)
			{
				nWLNetworkCell2.HasBookmark = true;
			}
			_nCurrentlyPaintedNetwork = nWLNetworkCell2.Number;
			NWLCurrentSelection nWLCurrentSelection = null;
			if (_ovTable != null && !bPrint)
			{
				_ovTable.Clear();
				if (_startPointSel != null && _startPointSel.IndexCurrentNetwork == i)
				{
					nWLCurrentSelection = _startPointSel;
				}
			}
			NetworkPainter networkPainter = new NetworkPainter(_adapter, nWLNetworkCell2, ProjectHandle, ObjectGuid, val2, View, nWLCurrentSelection, metricsHelper, ehHelper, textContextFactory, _monitor, _ovTable, _bFlowControlEnabled, xWindowWidth, bPrint, bReadOnly: false, ((int)_dmView == 1 && Options.Singleton.NetworkLinebreaksFBD) || ((int)_dmView == 0 && Options.Singleton.NetworkLinebreaksLD), stActionName, nPageBreakIndex, _pinGroupsOfObject);
			networkPainter.OnlineState = OnlineState;
			networkPainter.InOnlineView = _bShowOnlineView;
			try
			{
				networkPainter.Paint();
			}
			catch (Exception ex)
			{
				nWLNetworkCell2.Cells.Clear();
				int num2 = metricsHelper.NetworkLabelWidth + NWLNetworkCell.DECORATION_SIZE + metricsHelper.StandardHeight / 2;
				NWLTextCell nWLTextCell = new NWLTextCell();
				nWLTextCell.Text = Strings.NWLErrNetworkPaintError;
				nWLTextCell.Tag = NWLElementPosition.Combine(((INWLItem)val2).Id, 0L);
				nWLTextCell.Attributes = Attrs.CriticalError;
				nWLTextCell.Editable = false;
				nWLTextCell.Alignment = StringAlignment.Near;
				nWLTextCell.MultiLine = true;
				nWLTextCell.Location = new Point(num2, metricsHelper.StandardHeight);
				nWLTextCell.Size = new Size(xWindowWidth - num2 - metricsHelper.StandardHeight, metricsHelper.StandardHeight * 2);
				nWLNetworkCell2.Cells.Add(nWLTextCell);
				NWLTextCell nWLTextCell2 = new NWLTextCell();
				nWLTextCell2.Text = ex.Message + "\r\n" + Strings.StackTrace + "\r\n" + ex.StackTrace;
				nWLTextCell2.Tag = NWLElementPosition.Combine(((INWLItem)val2).Id, 0L);
				nWLTextCell2.Attributes = Attrs.Inactive;
				nWLTextCell2.Editable = true;
				nWLTextCell2.Alignment = StringAlignment.Near;
				nWLTextCell2.MultiLine = true;
				nWLTextCell2.Location = new Point(num2, metricsHelper.StandardHeight * 4);
				Size size = metricsHelper.GetSize(nWLTextCell2);
				size.Height = metricsHelper.StandardHeight * 3;
				nWLTextCell2.Size = size;
				nWLNetworkCell2.Cells.Add(nWLTextCell2);
			}
			nPageBreakIndex = networkPainter.PageBreakIndex;
			if (nWLCurrentSelection != null && !networkPainter.MarkStartPointSuccessful && !bPrint)
			{
				_startPointSel = null;
			}
			if (OnlineState.InstancePath != null && !bPrint)
			{
				_monitor.InvokePending();
				_adapter.ShowBreakpoint(val2);
			}
			num += nWLNetworkCell2.Height;
		}
		INeighborCells upperNeighbor = null;
		GfxCellCollection cells = _gfxEdControl.Cells;
		for (int j = 0; j < cells.Count; j++)
		{
			if (cells[j] is NWLNetworkCell nWLNetworkCell3)
			{
				if (j == 0)
				{
					nWLNetworkCell3.UpperCell = nWLNetworkCell3;
					upperNeighbor = nWLNetworkCell3;
				}
				if (j == networkList.Length - 1)
				{
					nWLNetworkCell3.LowerCell = nWLNetworkCell3;
				}
				BoxTreePainter.SetMutualVerticalNeighborLinks(nWLNetworkCell3, upperNeighbor);
				nWLNetworkCell3.LeftCell = nWLNetworkCell3;
				upperNeighbor = nWLNetworkCell3;
			}
		}
		_nCurrentlyPaintedNetwork = -1;
		if (!bPrint && OnlineState.InstancePath != null)
		{
			if ((int)nwop == 0 || (int)nwop == 4)
			{
				NWLNetworkCell nWLNetworkCell4 = new NWLNetworkCell(-1L);
				nWLNetworkCell4.Bounds = new Rectangle(0, num, xNetworkWidth, standardHeight * 2);
				nWLNetworkCell4.Number = -1;
				nWLNetworkCell4.Attributes = Attrs.Network;
				gfxEdControl.Cells.Add(nWLNetworkCell4);
				_adapter.ShowImplicitReturnPosition(nWLNetworkCell4);
				_adapter.ShowCurrentStatement();
			}
			else if ((int)nwop == 3)
			{
				if (gfxEdControl.Cells[networkList.Length] is NWLNetworkCell nWLNetworkCell5)
				{
					nWLNetworkCell5.Location = new Point(0, num);
				}
				_adapter.ShowCurrentStatement();
			}
		}
		gfxEdControl.EndUpdate();
	}

	public void Initialize(IEditor pouEditor, INWLImplementationObjectProvider implObjectProvider)
	{
		//IL_0032: Unknown result type (might be due to invalid IL or missing references)
		//IL_003e: Unknown result type (might be due to invalid IL or missing references)
		//IL_0048: Expected O, but got Unknown
		//IL_0048: Expected O, but got Unknown
		if (pouEditor == null)
		{
			throw new ArgumentNullException("pouEditor");
		}
		if (implObjectProvider == null)
		{
			throw new ArgumentNullException("implObjectProvider");
		}
		_pouEditor = pouEditor;
		_implObjectProvider = implObjectProvider;
		_monitor = new MonitoringHelper(new OnlineVarRefEventHandler(OnOnlineVarRefChanged), new OnlineVarRefEventHandler(OnOnlineEnVarRefChanged));
	}

	private void OnOnlineVarRefChanged(IOnlineVarRef onlineVarRef)
	{
		if (onlineVarRef != null)
		{
			ApplyMonitorState(onlineVarRef, 0uL);
		}
	}

	public void SetLocalizedObject(IMetaObject obj, bool bLocalizationActive)
	{
		Adapter.SetLocalizedObject(obj, bLocalizationActive);
	}

	public bool IsComment(long nPositionCombined, string stText)
	{
		return Adapter.IsComment(nPositionCombined, stText);
	}

	public string GetInstancePath(long nPosition)
	{
		//IL_003b: Unknown result type (might be due to invalid IL or missing references)
		//IL_004d: Unknown result type (might be due to invalid IL or missing references)
		//IL_00c7: Unknown result type (might be due to invalid IL or missing references)
		PositionHelper.SplitPosition(nPosition, out var nPositionId, out var _);
		NWLElementPosition.Split(nPositionId, out var idElement, out var _);
		INWLImplementationObject implementationObject = GetImplementationObject(bToModify: false);
		bool flag = typeof(IActionObject).IsAssignableFrom(((object)((IEmbeddedObject)implementationObject).OwnerObject).GetType());
		IPreCompileContext precompileContext = Common.GetPrecompileContext(OnlineState.OnlineApplication);
		string instancePath = OnlineState.InstancePath;
		if (precompileContext != null && instancePath != null)
		{
			try
			{
				for (int i = 0; i < implementationObject.NetworkList.Length; i++)
				{
					INWLItem itemById = implementationObject.NetworkList[i].GetItemById(idElement);
					IBoxTreeBox val = (IBoxTreeBox)(object)((itemById is IBoxTreeBox) ? itemById : null);
					if (val == null || val.Instance == null)
					{
						continue;
					}
					IIdentifierInfo[] identifierInfo = precompileContext.GetIdentifierInfo(ObjectGuid, val.Instance.OperandExpr);
					if (identifierInfo == null || identifierInfo.Length == 0)
					{
						continue;
					}
					if (((Enum)identifierInfo[0].Flags).HasFlag((Enum)(object)(IdentifierInfoFlag)128) && !flag)
					{
						int num = val.Instance.OperandExpr.IndexOf('.');
						if (num < 0)
						{
							return $"{instancePath}.{val.Instance.OperandExpr}";
						}
						return $"{instancePath}.{val.Instance.OperandExpr.Substring(num + 1)}";
					}
					int length = instancePath.LastIndexOf('.');
					return $"{instancePath.Substring(0, length)}.{val.Instance.OperandExpr}";
				}
			}
			catch
			{
			}
		}
		return string.Empty;
	}

	public string GetPreselectedType(long nPosition)
	{
		GetOnlinePreselection(nPosition, out var stPreselectedType, out var _);
		return stPreselectedType;
	}

	private void GetOnlinePreselection(long nPosition, out string stPreselectedType, out string stInstancePath)
	{
		//IL_0052: Unknown result type (might be due to invalid IL or missing references)
		//IL_0067: Unknown result type (might be due to invalid IL or missing references)
		//IL_00b6: Unknown result type (might be due to invalid IL or missing references)
		//IL_013f: Unknown result type (might be due to invalid IL or missing references)
		//IL_0159: Unknown result type (might be due to invalid IL or missing references)
		//IL_0117: Unknown result type (might be due to invalid IL or missing references)
		//IL_00f2: Unknown result type (might be due to invalid IL or missing references)
		stPreselectedType = (stInstancePath = string.Empty);
		PositionHelper.SplitPosition(nPosition, out var nPositionId, out var _);
		NWLElementPosition.Split(nPositionId, out var idElement, out var _);
		try
		{
			INWLImplementationObject implementationObject = GetImplementationObject(bToModify: false);
			for (int i = 0; i < implementationObject.NetworkList.Length; i++)
			{
				INWLItem itemById = implementationObject.NetworkList[i].GetItemById(idElement);
				IBoxTreeBox val = (IBoxTreeBox)(object)((itemById is IBoxTreeBox) ? itemById : null);
				if (val == null || string.IsNullOrEmpty(OnlineState.InstancePath))
				{
					continue;
				}
				IPreCompileContext precompileContext = Common.GetPrecompileContext(OnlineState.OnlineApplication);
				if (precompileContext == null)
				{
					continue;
				}
				stPreselectedType = val.BoxType;
				IIdentifierInfo[] identifierInfo = precompileContext.GetIdentifierInfo(ObjectGuid, val.Instance.OperandExpr);
				if (identifierInfo == null || identifierInfo.Length == 0)
				{
					continue;
				}
				if (((Enum)identifierInfo[0].Flags).HasFlag((Enum)(object)(IdentifierInfoFlag)128))
				{
					int num = val.Instance.OperandExpr.IndexOf('.');
					if (num < 0)
					{
						stInstancePath = $"{OnlineState.InstancePath}.{val.Instance.OperandExpr}";
					}
					else
					{
						stInstancePath = $"{OnlineState.InstancePath}.{val.Instance.OperandExpr.Substring(num + 1)}";
					}
				}
				else
				{
					int length = OnlineState.InstancePath.LastIndexOf('.');
					stInstancePath = $"{OnlineState.InstancePath.Substring(0, length)}.{val.Instance.OperandExpr}";
				}
			}
		}
		catch
		{
		}
	}
}
