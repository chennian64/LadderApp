#define DEBUG
using System;
using System.Collections;
using System.Collections.Generic;
using System.ComponentModel;
using System.Diagnostics;
using System.Drawing;
using System.IO;
using System.Linq;
using System.Text;
using System.Windows.Forms;
using _3S.CoDeSys.Bookmarks;
using _3S.CoDeSys.Breakpoints;
using _3S.CoDeSys.CFCObject;
using _3S.CoDeSys.Controls.Controls;
using _3S.CoDeSys.Core;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.Core.LanguageModel;
using _3S.CoDeSys.Core.Objects;
using _3S.CoDeSys.Core.OnlineHelp;
using _3S.CoDeSys.Core.Options;
using _3S.CoDeSys.Core.Printing;
using _3S.CoDeSys.Core.Views;
using _3S.CoDeSys.InputAssistant;
using _3S.CoDeSys.OnlineUI;
using _3S.CoDeSys.ProjectLocalization;
using _3S.CoDeSys.Refactoring;
using _3S.CoDeSys.ToolBox;
using _3S.CoDeSys.Utilities;

namespace _3S.CoDeSys.CFCEditor;

[TypeGuid("{44136842-C994-41fb-84C3-9324748D94B3}")]
public class CFCEditor : UserControl, ICFCEditor, IEditorView, IView, IEditor, IHasToolBoxItems, IHasOnlineMode3, IHasOnlineMode2, IHasOnlineMode, IHasBookmarks, IInputAssistantTarget, IPrintableEx, INotifyOnVisibilityChanged, IHost, ISupportsMultiSelection, IHasAssociatedOnlineHelpTopic, IEditorBasedFindReplace, ISupportsUpdatePins, ILocalizableEditor, ISupportOnlineInstancePreselection
{
	private IEditor _parentEditor;

	private ICFCImplementationObjectProvider _implementationObjectProvider;

	private ICFCImplementationObject _currentImplementationObject;

	private IToolBoxView _toolBoxView;

	private UIAdaptionLayer _uial = new UIAdaptionLayer();

	private IUndoManager _undoMgr = APEnvironment.CreateUndoMgr();

	private OnlineState _onlineState;

	private bool _handleDestroyed;

	private LList<IToolBoxItem> _toolBoxItems;

	private AdviseToRoutingMode _bAdviseToRoutingMode;

	private static IToolBoxItem s_pointerToolBoxItem = (IToolBoxItem)(object)new CFCPointerToolBoxItem();

	private static IToolBoxItem s_controlpointPointerToolBoxItem = (IToolBoxItem)(object)new CFCControlpointPointerToolBoxItem();

	private static IToolBoxItem s_pageToolBoxItem = (IToolBoxItem)(object)new CFCPageToolBoxItem();

	private static IToolBoxItem s_inputToolBoxItem = (IToolBoxItem)(object)new CFCInputToolBoxItem();

	private static IToolBoxItem s_outputToolBoxItem = (IToolBoxItem)(object)new CFCOutputToolBoxItem();

	private static IToolBoxItem s_boxToolBoxItem = (IToolBoxItem)(object)new CFCBoxToolBoxItem();

	private static IToolBoxItem s_jumpToolBoxItem = (IToolBoxItem)(object)new CFCJumpToolBoxItem();

	private static IToolBoxItem s_labelToolBoxItem = (IToolBoxItem)(object)new CFCLabelToolBoxItem();

	private static IToolBoxItem s_returnToolBoxItem = (IToolBoxItem)(object)new CFCReturnToolBoxItem();

	private static IToolBoxItem s_composerToolBoxItem = (IToolBoxItem)(object)new CFCComposerToolBoxItem();

	private static IToolBoxItem s_selectorToolBoxItem = (IToolBoxItem)(object)new CFCSelectorToolBoxItem();

	private static IToolBoxItem s_commentToolBoxItem = (IToolBoxItem)(object)new CFCCommentToolBoxItem();

	private static IToolBoxItem s_sourceConnectionMarkToolBoxItem = (IToolBoxItem)(object)new CFCSourceConnectionMarkToolBoxItem();

	private static IToolBoxItem s_sinkConnectionMarkToolBoxItem = (IToolBoxItem)(object)new CFCSinkConnectionMarkToolBoxItem();

	private static IToolBoxItem s_inputPinToolBoxItem = (IToolBoxItem)(object)new CFCInputPinToolBoxItem();

	private static IToolBoxItem s_outputPinToolBoxItem = (IToolBoxItem)(object)new CFCOutputPinToolBoxItem();

	private ListView _pageSelectionListView;

	private ImageList _pageSelectionImageList;

	private Timer _timer;

	private CFCGfxEdControl _gfxEdControl;

	private Panel _pageSelectionPanel;

	private Splitter _pageSelectionSplitter;

	private IContainer components;

	private string _stLastAutoName = string.Empty;

	private bool _bRoutingWithTimeout = true;

	private long[] _lastSelectedPagesIds = new long[1];

	private bool _bFlowControlEnabled;

	private bool _bInRefactorungUpdatePinsOperation;

	private IMetaObject _localizedObject;

	private IMetaObject _neutralObject;

	private bool _bLocalizationActive;

	public MessageIndicationController MessageIndicationController { get; private set; }

	public ICFCImplementationObject ImplementationObject
	{
		get
		{
			if (_currentImplementationObject == null)
			{
				GetImplementationObject(toModify: false);
			}
			Debug.Assert(_currentImplementationObject != null);
			return _currentImplementationObject;
		}
	}

	internal GfxEdControl GfxEdControl => _gfxEdControl;

	public ItemType SelectedToolBoxItem
	{
		get
		{
			//IL_001d: Unknown result type (might be due to invalid IL or missing references)
			if (_toolBoxView != null)
			{
				if (_toolBoxView.SelectedItem is AbstractCFCToolBoxItem abstractCFCToolBoxItem)
				{
					return abstractCFCToolBoxItem.ItemType;
				}
				if (_toolBoxView.SelectedItem != null && _toolBoxView.SelectedItem is ICFCCustomToolBoxItem)
				{
					return (ItemType)17;
				}
			}
			return (ItemType)0;
		}
	}

	public ICFCCustomToolBoxItem SelectedCustomToolBoxItem
	{
		get
		{
			if (_toolBoxView != null)
			{
				IToolBoxItem selectedItem = _toolBoxView.SelectedItem;
				return (ICFCCustomToolBoxItem)(object)((selectedItem is ICFCCustomToolBoxItem) ? selectedItem : null);
			}
			return null;
		}
	}

	private bool CanUndo
	{
		get
		{
			if (Offline)
			{
				return _undoMgr.CanUndo;
			}
			return false;
		}
	}

	private bool CanRedo
	{
		get
		{
			if (Offline)
			{
				return _undoMgr.CanRedo;
			}
			return false;
		}
	}

	private bool CanCut => Can(_uial.CutExecutor);

	private bool CanCopy => Can(_uial.CopyExecutor);

	private bool CanPaste => Can(_uial.PasteExecutor);

	private bool CanDelete => Can(_uial.DeleteExecutor);

	internal bool CanNegate => Can(_uial.NegateExeutor);

	internal bool IsNegated => Is(_uial.NegateExeutor);

	internal bool CanConnectSelectedPins => Can(_uial.ConnectSelectedPinsExecutor);

	internal bool CanEnEno => Can(_uial.EnEnoExecutor);

	internal bool IsEnEno => Is(_uial.EnEnoExecutor);

	internal bool CanMoveUp => Can(_uial.MoveUpExecutor);

	internal bool CanMoveDown => Can(_uial.MoveDownExecutor);

	internal bool CanSendToFront => Can(_uial.SendToFrontExecutor);

	internal bool CanSendToBack => Can(_uial.SendToBackExecutor);

	internal bool CanOrderByDataFlow => Can(_uial.OrderByDataFlowExecutor);

	internal bool CanOrderByTopology => Can(_uial.OrderByTopologyExecutor);

	internal bool CanEditWorkingSheet => Can(_uial.EditWorkingSheetExecutor, null);

	internal bool CanEditPageSize => Can(_uial.EditPageSizeExecutor, null);

	internal bool CanSetExecutionOrder => Can(_uial.SetExecutionOrderExecutor, -1);

	internal bool CanEditParameters => Can(_uial.EditParametersExecutor);

	internal bool CanResetPins => Can(_uial.ResetPinsExecutor);

	internal bool CanRemoveUnusedPins => Can(_uial.RemoveUnusedPinsExecutor);

	internal bool IsConnectionMark => Is(_uial.ConnectionMarkExecutor);

	internal bool CanConnectionMark => Can(_uial.ConnectionMarkExecutor);

	internal bool Offline => _onlineState.OnlineApplication == Guid.Empty;

	private bool ReadOnly => _uial.GfxEdAdapter.ReadOnly;

	public IEditor Editor => (IEditor)(object)this;

	public Control[] Panes
	{
		get
		{
			if (!_pageSelectionListView.Visible)
			{
				return new Control[1] { _gfxEdControl };
			}
			return new Control[2] { _pageSelectionListView, _gfxEdControl };
		}
	}

	public Control Control => this;

	public Icon LargeIcon => SmallIcon;

	public string Description => $"{Caption}\r\n{StringHelper.GetOnlineStateString(_onlineState.OnlineApplication, _onlineState.InstancePath)}";

	public string Caption => string.Empty;

	public DockingPosition DefaultDockingPosition => (DockingPosition)32;

	public Icon SmallIcon => ((IEngine)APEnvironment.Engine).ResourceManager.GetIcon(GetType(), "_3S.CoDeSys.CFCEditor.Resources.CFCSmall.ico");

	public DockingPosition PossibleDockingPositions => (DockingPosition)63;

	public Guid ObjectGuid => _parentEditor.ObjectGuid;

	public int ProjectHandle => _parentEditor.ProjectHandle;

	public IToolBoxItem[] ToolBoxItems => _toolBoxItems.ToArray();

	public IInputAssistantArgumentsFormatter ActionArgumentsFormatter => EmptyInputAssistantArgumentsFormatter.SINGLETON;

	public IInputAssistantArgumentsFormatter FunctionArgumentsFormatter => EmptyInputAssistantArgumentsFormatter.SINGLETON;

	public IInputAssistantArgumentsFormatter FunctionBlockArgumentsFormatter => EmptyInputAssistantArgumentsFormatter.SINGLETON;

	public IInputAssistantArgumentsFormatter MethodArgumentsFormatter => EmptyInputAssistantArgumentsFormatter.SINGLETON;

	public IInputAssistantArgumentsFormatter ProgramArgumentsFormatter => EmptyInputAssistantArgumentsFormatter.SINGLETON;

	public bool IsEnabled => _uial.IsInputAssistantEnabled;

	public OnlineState OnlineState
	{
		get
		{
			//IL_0001: Unknown result type (might be due to invalid IL or missing references)
			return _onlineState;
		}
		set
		{
			//IL_0008: Unknown result type (might be due to invalid IL or missing references)
			//IL_0009: Unknown result type (might be due to invalid IL or missing references)
			_neutralObject = null;
			_onlineState = value;
			_uial.AdaptOnlineMode();
			InvokeHandleCurrentStatementChanged();
			OnOnlineStateChanged(EventArgs.Empty);
		}
	}

	internal bool CanSelectConnectedPins => Can(_uial.SelectConnectedPinsExecutor);

	internal bool CanCreateElementGroup
	{
		get
		{
			bool flag = true;
			if (_uial.GfxEdAdapter.SelectedItems != null && _uial.GfxEdAdapter.SelectedItems.Count() > 1)
			{
				long[] selectedItems = _uial.GfxEdAdapter.SelectedItems;
				foreach (long num in selectedItems)
				{
					ICFCItem obj = ImplementationObject.Find(num);
					ICFCItem5 val = (ICFCItem5)(object)((obj is ICFCItem5) ? obj : null);
					if (val != null && val.IsPartOfAGroup && flag)
					{
						flag = false;
					}
				}
				return flag;
			}
			return false;
		}
	}

	internal bool CanUngroupElements => SelectedGroup.HasValue;

	internal bool CanExplicitRouting
	{
		get
		{
			if (ImplementationObject.Items != null && ((IEnumerable)ImplementationObject.Items).OfType<ICFCConnection>() != null && ((IEnumerable)ImplementationObject.Items).OfType<ICFCConnection>().Count() > 0 && _uial.GfxEdAdapter.InlineMonitoring == null)
			{
				return true;
			}
			return false;
		}
	}

	internal bool CanCreateControlpoint
	{
		get
		{
			ICFCImplementationObject reducedImplementationObject = GetReducedImplementationObject(includePage: false);
			ICFCRoutingImplementationObject val = (ICFCRoutingImplementationObject)(object)((reducedImplementationObject is ICFCRoutingImplementationObject) ? reducedImplementationObject : null);
			if (val != null && val.RoutingPaths.Count > 0)
			{
				Point mousePositionOnUp = _uial.GfxEdAdapter.MousePositionOnUp;
				if (_uial.GfxEdAdapter.RoutingTable.GetConnectionIds(mousePositionOnUp.X, mousePositionOnUp.Y).Count() > 0 && !_uial.GfxEdAdapter.RoutingTable.IsJoint(mousePositionOnUp.X, mousePositionOnUp.Y))
				{
					return true;
				}
				return false;
			}
			return false;
		}
	}

	internal bool CanRemoveControlpoint
	{
		get
		{
			ICFCImplementationObject reducedImplementationObject = GetReducedImplementationObject(includePage: false);
			ICFCRoutingImplementationObject val = (ICFCRoutingImplementationObject)(object)((reducedImplementationObject is ICFCRoutingImplementationObject) ? reducedImplementationObject : null);
			if (val != null && val.RoutingPaths.Count > 0)
			{
				Point pointGrid = _uial.GfxEdAdapter.MousePositionOnUp;
				return _uial.GfxEdAdapter.RoutingTable.GetCeckpoints().Any((Point p) => p.X == pointGrid.X && p.Y == pointGrid.Y);
			}
			return false;
		}
	}

	internal bool CanClearControlpoints
	{
		get
		{
			if (GetReducedImplementationObject(includePage: false) is ICFCRoutingImplementationObject)
			{
				return true;
			}
			return false;
		}
	}

	internal bool CanAddInputPin => Can(_uial.AddInputPinToComplexElementExecutor);

	internal bool CanAddOutputPin => Can(_uial.AddOutputPinToComplexElementExecutor);

	internal bool CanUnlockConnections
	{
		get
		{
			long[] selectedItems = _uial.GfxEdAdapter.SelectedItems;
			ICFCRoutingConnection[] connections = RoutingImplementationObject.RoutingPaths.GetConnections((SelectedPageIds != null && SelectedPageIds.Length == 1) ? new long?(SelectedPageIds[0]) : null);
			if (selectedItems == null || !selectedItems.Any())
			{
				return false;
			}
			if (connections == null || !connections.Any())
			{
				return false;
			}
			foreach (ICFCConnection selectedConnection in _uial.GfxEdAdapter.GetSelectedConnections())
			{
				ICFCRoutingConnection obj = connections.FirstOrDefault((ICFCRoutingConnection p) => p.ConnectionId == ((ICFCItem)selectedConnection).Id);
				ICFCRoutingConnection2 val = (ICFCRoutingConnection2)(object)((obj is ICFCRoutingConnection2) ? obj : null);
				if (val != null && val.IsLocked)
				{
					return true;
				}
			}
			return false;
		}
	}

	internal bool CanIncurPreparedParameters => Can(_uial.IncurPreparedParametersExecutor);

	internal bool CanClearPreparedParameters => Can(_uial.ClearPreparedParametersExecutor);

	internal bool CanForceValue => Common.CanForceValue(_uial.GfxEdAdapter);

	internal bool CanPrepareBoxForForce => Can(_uial.PrepareBoxForForceExecutor);

	internal bool IsPrepareBoxForForce => Is(_uial.PrepareBoxForForceExecutor);

	internal bool RoutingWithTimeout
	{
		get
		{
			return _bRoutingWithTimeout;
		}
		set
		{
			_bRoutingWithTimeout = value;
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

	public long[] SelectedPageIds
	{
		get
		{
			return _uial.SelectedPageIds;
		}
		set
		{
			_uial.SelectedPageIds = value;
			if ((_lastSelectedPagesIds == null && value != null) || (_lastSelectedPagesIds != null && value == null) || !_lastSelectedPagesIds.SequenceEqual(value))
			{
				OnSelectedPageIdChanged();
				_lastSelectedPagesIds = value;
			}
		}
	}

	public int[] SelectedPageIndices
	{
		get
		{
			return _uial.SelectedPageIndices;
		}
		set
		{
			_uial.SelectedPageIndices = value;
		}
	}

	public string LastAutoName
	{
		get
		{
			return _stLastAutoName;
		}
		set
		{
			_stLastAutoName = value;
		}
	}

	public ICFCRoutingImplementationObject RoutingImplementationObject
	{
		get
		{
			ICFCImplementationObject implementationObject = ImplementationObject;
			return (ICFCRoutingImplementationObject)(object)((implementationObject is ICFCRoutingImplementationObject) ? implementationObject : null);
		}
	}

	public AdviseToRoutingMode AdviseRoutingMode => _bAdviseToRoutingMode;

	public Guid? SelectedGroup
	{
		get
		{
			return _uial.GfxEdAdapter.SelectedGroup;
		}
		set
		{
			_uial.GfxEdAdapter.SelectedGroup = value;
		}
	}

	public bool FlowControlEnabled
	{
		get
		{
			return _bFlowControlEnabled;
		}
		set
		{
			if (_bFlowControlEnabled != value)
			{
				_uial.Reload();
			}
			_bFlowControlEnabled = value;
		}
	}

	public ICFCViewModel ViewModel => (ICFCViewModel)(object)_uial.GfxEdAdapter;

	public ICFCParameterImplementationObject ParameterImplementationObject
	{
		get
		{
			Debug.Assert(ImplementationObject is ICFCParameterImplementationObject);
			ICFCImplementationObject implementationObject = ImplementationObject;
			return (ICFCParameterImplementationObject)(object)((implementationObject is ICFCParameterImplementationObject) ? implementationObject : null);
		}
	}

	public event SelectedPageIdChangedEventHandler SelectedPageIdChanged;

	public event EventHandler<CFCSelectionChangedEventArgs> SelectionChanged;

	public event EventHandler<CFCItemEventArgs> ItemAdded;

	public event EventHandler<CFCItemEventArgs> ItemRemoved;

	public event EventHandler<EventArgs> OnlineStateChanged;

	public CFCEditor()
	{
		InitializeComponent();
		MessageIndicationController = new MessageIndicationController(this);
	}

	protected override void OnLoad(EventArgs e)
	{
		base.OnLoad(e);
		_gfxEdControl.ZoomFactor = OptionsEditorView.GetZoomFactor(ObjectGuid);
	}

	protected virtual void OnSelectedPageIdChanged()
	{
		if (this.SelectedPageIdChanged != null)
		{
			this.SelectedPageIdChanged(this, new SelectedPageChangedEventArgs(SelectedPageIndices));
		}
	}

	protected virtual void OnSelectionChanged(CFCSelectionChangedEventArgs e)
	{
		if (this.SelectionChanged != null)
		{
			this.SelectionChanged(this, e);
		}
	}

	protected virtual void OnItemAdded(CFCItemEventArgs e)
	{
		if (this.ItemAdded != null)
		{
			this.ItemAdded(this, e);
		}
	}

	protected virtual void OnItemRemoved(CFCItemEventArgs e)
	{
		if (this.ItemRemoved != null)
		{
			this.ItemRemoved(this, e);
		}
	}

	protected virtual void OnOnlineStateChanged(EventArgs e)
	{
		if (this.OnlineStateChanged != null)
		{
			this.OnlineStateChanged(this, e);
		}
	}

	private void InvalidateItems(long[] ids)
	{
		if (ids != null && ids.Count() > 0)
		{
			foreach (long nItemId in ids)
			{
				_uial.GfxEdAdapter.Invalidate(nItemId, bInclConnections: false);
			}
		}
	}

	private void InvalidateAllItems()
	{
		_uial.GfxEdAdapter.InvalidateAll();
	}

	public override bool Equals(object obj)
	{
		//IL_0046: Unknown result type (might be due to invalid IL or missing references)
		if (obj is CFCEditor cFCEditor)
		{
			if (_parentEditor.ProjectHandle == cFCEditor._parentEditor.ProjectHandle && _parentEditor.ObjectGuid == cFCEditor._parentEditor.ObjectGuid)
			{
				return ((object)(OnlineState)(ref _onlineState)).Equals((object)cFCEditor._onlineState);
			}
			return false;
		}
		return false;
	}

	public override int GetHashCode()
	{
		return _parentEditor.ProjectHandle.GetHashCode() ^ _parentEditor.ObjectGuid.GetHashCode() ^ ((object)(OnlineState)(ref _onlineState)).GetHashCode();
	}

	internal void Initialize(IEditor parentEditor, ICFCImplementationObjectProvider implementationObjectProvider, bool pageOriented, GfxEdAdapter adapter)
	{
		//IL_003d: Unknown result type (might be due to invalid IL or missing references)
		//IL_0049: Unknown result type (might be due to invalid IL or missing references)
		//IL_0053: Expected O, but got Unknown
		//IL_0059: Unknown result type (might be due to invalid IL or missing references)
		//IL_0065: Unknown result type (might be due to invalid IL or missing references)
		//IL_006f: Expected O, but got Unknown
		if (parentEditor == null)
		{
			throw new ArgumentNullException("parentEditor");
		}
		if (implementationObjectProvider == null)
		{
			throw new ArgumentNullException("implementationObjectProvider");
		}
		_parentEditor = parentEditor;
		_implementationObjectProvider = implementationObjectProvider;
		if (_undoMgr is IUndoManager5)
		{
			((IUndoManager5)_undoMgr).BeforeActionRedo += new UndoEventHandler(OnUndoMgrBeforeAction);
			((IUndoManager5)_undoMgr).BeforeActionUndo += new UndoEventHandler(OnUndoMgrBeforeAction);
		}
		_uial.Initalize(adapter);
		_gfxEdControl = adapter.Control;
		base.Controls.Clear();
		base.Controls.Add(_pageSelectionSplitter);
		base.Controls.Add(_gfxEdControl);
		base.Controls.Add(_pageSelectionPanel);
		_gfxEdControl.FilterRect = _uial.GfxEdAdapter.ExplicitRoutingButtonBounds;
		_pageSelectionPanel.Visible = pageOriented;
		_pageSelectionSplitter.Visible = pageOriented;
		IEnumerable<ICFCCustomToolBoxItem> collection = APEnvironment.CreateCFCCustomToolBoxItemProviders().SelectMany((ICFCCustomToolBoxItemProvider p) => p.CustomToolBoxItems);
		if (pageOriented)
		{
			_toolBoxItems = new LList<IToolBoxItem>
			{
				s_pointerToolBoxItem, s_controlpointPointerToolBoxItem, s_pageToolBoxItem, s_inputToolBoxItem, s_outputToolBoxItem, s_boxToolBoxItem, s_jumpToolBoxItem, s_labelToolBoxItem, s_returnToolBoxItem, s_composerToolBoxItem,
				s_selectorToolBoxItem, s_commentToolBoxItem, s_sourceConnectionMarkToolBoxItem, s_sinkConnectionMarkToolBoxItem, s_inputPinToolBoxItem, s_outputPinToolBoxItem
			};
			_uial.PageSelectionAdapter = new PageSelectionAdapter(this, _pageSelectionListView);
		}
		else
		{
			_toolBoxItems = new LList<IToolBoxItem>
			{
				s_pointerToolBoxItem, s_controlpointPointerToolBoxItem, s_inputToolBoxItem, s_outputToolBoxItem, s_boxToolBoxItem, s_jumpToolBoxItem, s_labelToolBoxItem, s_returnToolBoxItem, s_composerToolBoxItem, s_selectorToolBoxItem,
				s_commentToolBoxItem, s_sourceConnectionMarkToolBoxItem, s_sinkConnectionMarkToolBoxItem, s_inputPinToolBoxItem, s_outputPinToolBoxItem
			};
			_uial.PageSelectionAdapter = null;
		}
		_toolBoxItems.AddRange((IEnumerable<IToolBoxItem>)collection);
	}

	private void OnUndoMgrBeforeAction(object sender, UndoEventArgs e)
	{
		if (SelectedPageIds != null && e.Action is IPageAffectedAction && ((IPageAffectedAction)e.Action).AffectedPageIds != null && SelectedPageIds != ((IPageAffectedAction)e.Action).AffectedPageIds)
		{
			SelectedPageIds = ((IPageAffectedAction)e.Action).AffectedPageIds;
			Control.Refresh();
		}
	}

	internal void Initialize(IEditor parentEditor, ICFCImplementationObjectProvider implementationObjectProvider, bool pageOriented, bool readOnly)
	{
		GfxEdAdapter adapter = new GfxEdAdapter(this, _gfxEdControl, bPrintMode: false, bPaintRoutingButton: true, readOnly);
		Initialize(parentEditor, implementationObjectProvider, pageOriented, adapter);
	}

	internal bool SetImplementationObject(ICFCImplementationObject impl)
	{
		//IL_001e: Unknown result type (might be due to invalid IL or missing references)
		//IL_0028: Expected O, but got Unknown
		//IL_0035: Unknown result type (might be due to invalid IL or missing references)
		//IL_003f: Expected O, but got Unknown
		//IL_004c: Unknown result type (might be due to invalid IL or missing references)
		//IL_0056: Expected O, but got Unknown
		//IL_0084: Unknown result type (might be due to invalid IL or missing references)
		//IL_008e: Expected O, but got Unknown
		//IL_009b: Unknown result type (might be due to invalid IL or missing references)
		//IL_00a5: Expected O, but got Unknown
		//IL_00b2: Unknown result type (might be due to invalid IL or missing references)
		//IL_00bc: Expected O, but got Unknown
		Debug.Assert(impl != null);
		if (_currentImplementationObject != null)
		{
			_currentImplementationObject.ItemAdded -= new CFCItemEventHandler(OnImplementationObjectItemAdded);
			_currentImplementationObject.ItemChanged -= new CFCItemChangedEventHandler(OnImplementationObjectItemChanged);
			_currentImplementationObject.ItemRemoved -= new CFCItemEventHandler(OnImplementationObjectItemRemoved);
		}
		bool result = _currentImplementationObject != null && !((object)_currentImplementationObject).Equals((object)impl);
		_currentImplementationObject = impl;
		_currentImplementationObject.ItemAdded += new CFCItemEventHandler(OnImplementationObjectItemAdded);
		_currentImplementationObject.ItemChanged += new CFCItemChangedEventHandler(OnImplementationObjectItemChanged);
		_currentImplementationObject.ItemRemoved += new CFCItemEventHandler(OnImplementationObjectItemRemoved);
		return result;
	}

	public ICFCImplementationObject GetReducedImplementationObject(bool includePage)
	{
		if (SelectedPageIds == null)
		{
			return ImplementationObject;
		}
		if (SelectedPageIds.Length == 1)
		{
			ReducedCFCImplementationObjectBuilder reducedCFCImplementationObjectBuilder = new ReducedCFCImplementationObjectBuilder(SelectedPageIds[0], includePage);
			ImplementationObject.Accept((ICFCItemVisitor)(object)reducedCFCImplementationObjectBuilder);
			return (ICFCImplementationObject)(object)new ReducedCFCImplementationObject(ImplementationObject, reducedCFCImplementationObjectBuilder.Items, SelectedPageIds[0], includePage);
		}
		return (ICFCImplementationObject)(object)new ReducedCFCImplementationObject(ImplementationObject, new LList<ICFCItem>(), -1L, includePage);
	}

	public bool AttemptToModify()
	{
		try
		{
			ICFCImplementationObject implementationObject = GetImplementationObject(toModify: true);
			if (SelectedPageIds != null && SelectedPageIds.Count() == 1 && OptionsHelper.AdviseAdvancedRouting)
			{
				if (implementationObject != null && implementationObject.Items.Count > 1)
				{
					_bAdviseToRoutingMode = AdviseToRoutingMode.AdviseUser;
				}
				else if (implementationObject != null && implementationObject.Items.Count > 1 && OptionsHelper.AdviseAdvancedRouting)
				{
					_bAdviseToRoutingMode = AdviseToRoutingMode.AdviseUser;
				}
				else if (implementationObject != null && implementationObject.Items.Count == 1 && OptionsHelper.AdviseAdvancedRouting)
				{
					_bAdviseToRoutingMode = AdviseToRoutingMode.None;
					OptionsHelper.AdviseAdvancedRouting = false;
				}
				else
				{
					_bAdviseToRoutingMode = AdviseToRoutingMode.None;
				}
			}
			else if (OptionsHelper.AdviseAdvancedRouting)
			{
				if (implementationObject != null && implementationObject.Items.Count > 0)
				{
					_bAdviseToRoutingMode = AdviseToRoutingMode.AdviseUser;
				}
				else if (implementationObject != null && implementationObject.Items.Count > 0 && OptionsHelper.AdviseAdvancedRouting)
				{
					_bAdviseToRoutingMode = AdviseToRoutingMode.AdviseUser;
				}
				else if (implementationObject != null && implementationObject.Items.Count == 0 && OptionsHelper.AdviseAdvancedRouting)
				{
					_bAdviseToRoutingMode = AdviseToRoutingMode.None;
					OptionsHelper.AdviseAdvancedRouting = false;
				}
				else
				{
					_bAdviseToRoutingMode = AdviseToRoutingMode.None;
				}
			}
			else
			{
				_bAdviseToRoutingMode = AdviseToRoutingMode.None;
			}
			return implementationObject != null;
		}
		catch
		{
			return false;
		}
	}

	internal ICFCImplementationObject GetImplementationObject(bool toModify)
	{
		if (_implementationObjectProvider == null)
		{
			throw new InvalidOperationException("This editor has not been initialized yet.");
		}
		bool flag = false;
		IMetaObject val;
		if (!_bLocalizationActive)
		{
			val = ((!toModify) ? _parentEditor.GetObjectToRead() : ((!Offline || ReadOnly) ? null : _parentEditor.GetObjectToModify()));
		}
		else
		{
			val = _localizedObject;
			if (toModify)
			{
				return null;
			}
		}
		try
		{
			if (val != null)
			{
				ICFCImplementationObject cFCImplementationObject = _implementationObjectProvider.GetCFCImplementationObject(val.Object);
				if (cFCImplementationObject != _currentImplementationObject)
				{
					flag = SetImplementationObject(cFCImplementationObject);
				}
				return cFCImplementationObject;
			}
			flag = true;
			return null;
		}
		finally
		{
			_uial.HandleCurrentImplementationObjectReplaced(_currentImplementationObject, flag);
			if (flag)
			{
				_undoMgr.Clear();
			}
		}
	}

	public ICFCImplementationObject GetImplementationObjectFromEditor(IEditor editor)
	{
		IMetaObject objectToRead = editor.GetObjectToRead();
		return _implementationObjectProvider.GetCFCImplementationObject(objectToRead.Object);
	}

	private void OnImplementationObjectItemAdded(object sender, CFCItemEventArgs e)
	{
		_uial.HandleItemAdded(e);
		OnItemAdded(e);
	}

	private void OnImplementationObjectItemChanged(object sender, CFCItemChangedEventArgs e)
	{
		_uial.HandleItemChanged(e);
	}

	private void OnImplementationObjectItemRemoved(object sender, CFCItemEventArgs e)
	{
		_uial.HandleItemRemoved(e);
		OnItemRemoved(e);
	}

	protected override void Dispose(bool disposing)
	{
		if (disposing)
		{
			if (components != null)
			{
				components.Dispose();
			}
			OnHandleDestroyed(EventArgs.Empty);
		}
		base.Dispose(disposing);
	}

	public ItemType ToolBoxItemFromDataObject(IDataObject dataObject)
	{
		//IL_0022: Unknown result type (might be due to invalid IL or missing references)
		//IL_007e: Unknown result type (might be due to invalid IL or missing references)
		//IL_005e: Unknown result type (might be due to invalid IL or missing references)
		//IL_0063: Unknown result type (might be due to invalid IL or missing references)
		try
		{
			string format = dataObject.GetFormats().GetValue(0).ToString();
			if (dataObject.GetData(format) is ICFCCustomToolBoxItem)
			{
				return (ItemType)17;
			}
		}
		catch
		{
		}
		if (dataObject != null)
		{
			foreach (IToolBoxItem toolBoxItem in _toolBoxItems)
			{
				if (dataObject.GetDataPresent(((object)toolBoxItem).GetType()) && toolBoxItem is AbstractCFCToolBoxItem)
				{
					return ((AbstractCFCToolBoxItem)(object)toolBoxItem).ItemType;
				}
			}
			return (ItemType)0;
		}
		return (ItemType)0;
	}

	public void SelectPointerTool()
	{
		if (_toolBoxView != null)
		{
			_toolBoxView.SelectedItem = s_pointerToolBoxItem;
		}
	}

	private void Undo()
	{
		long[] array = null;
		try
		{
			_uial.BeginUpdate(structuralChanges: true);
			if (GetImplementationObject(toModify: true) != null)
			{
				Debug.Assert(_undoMgr.CanUndo);
				array = (long[])_undoMgr.Undo();
			}
		}
		catch
		{
		}
		finally
		{
			_uial.EndUpdate(structuralChanges: true);
		}
		if (array != null)
		{
			_uial.DeselectAll();
			_uial.Select(array, ensureVisible: true);
			InvalidateItems(array);
		}
		else
		{
			InvalidateAllItems();
		}
	}

	private void Redo()
	{
		long[] array = null;
		try
		{
			_uial.BeginUpdate(structuralChanges: true);
			if (GetImplementationObject(toModify: true) != null)
			{
				Debug.Assert(_undoMgr.CanRedo);
				array = (long[])_undoMgr.Redo();
			}
		}
		catch
		{
		}
		finally
		{
			_uial.EndUpdate(structuralChanges: true);
		}
		if (array != null)
		{
			_uial.DeselectAll();
			_uial.Select(array, ensureVisible: true);
			InvalidateItems(array);
		}
		else
		{
			InvalidateAllItems();
		}
	}

	private bool Can(ICommandExecutor executor)
	{
		if (!Offline && executor.OfflineOnly)
		{
			return false;
		}
		return executor.Can();
	}

	private bool Can<T>(ICommandExecutor<T> executor, T data)
	{
		if (!Offline && executor.OfflineOnly)
		{
			return false;
		}
		return executor.Can(data);
	}

	private bool Is(ICommandExecutor executor)
	{
		return executor.Is();
	}

	private bool Is<T>(ICommandExecutor<T> executor, T data)
	{
		return executor.Is(data);
	}

	public void PerformActions(ICommandExecutor executor, bool bRecordForUndo, bool restoreOldSelection)
	{
		LList<long> ids = new LList<long>();
		try
		{
			Cursor = Cursors.WaitCursor;
			_uial.BeginUpdate(structuralChanges: true);
			if (bRecordForUndo)
			{
				BeginCompoundAction();
			}
			executor.Do(delegate(IUndoableAction action)
			{
				if (!AttemptToModify())
				{
					bRecordForUndo = false;
				}
				else
				{
					object obj = action.Redo();
					if (obj is long[])
					{
						ids.AddRange((long[])obj);
					}
					if (bRecordForUndo)
					{
						_undoMgr.AddAction(action);
					}
				}
			});
		}
		finally
		{
			if (bRecordForUndo)
			{
				EndCompoundAction();
			}
			_uial.EndUpdate(structuralChanges: true);
			Cursor = Cursors.Default;
			if (ids.Count > 0)
			{
				if (!restoreOldSelection)
				{
					_uial.DeselectAll();
					_uial.Select(ids.ToArray(), ensureVisible: true);
				}
				InvalidateItems(ids.ToArray());
			}
			else
			{
				InvalidateAllItems();
			}
		}
	}

	private void PerformActions<T>(ICommandExecutor<T> executor, T data, bool bRecordForUndo, bool restoreOldSelection)
	{
		LList<long> ids = new LList<long>();
		try
		{
			Cursor = Cursors.WaitCursor;
			_uial.BeginUpdate(structuralChanges: true);
			if (bRecordForUndo)
			{
				BeginCompoundAction();
			}
			executor.Do(data, delegate(IUndoableAction action)
			{
				if (AttemptToModify())
				{
					object obj = action.Redo();
					if (obj is long[])
					{
						ids.AddRange((long[])obj);
					}
					if (bRecordForUndo)
					{
						_undoMgr.AddAction(action);
					}
				}
			});
		}
		finally
		{
			if (bRecordForUndo)
			{
				EndCompoundAction();
			}
			_uial.EndUpdate(structuralChanges: true);
			Cursor = Cursors.Default;
			if (ids.Count > 0)
			{
				if (!restoreOldSelection)
				{
					_uial.DeselectAll();
					_uial.Select(ids.ToArray(), ensureVisible: true);
				}
				InvalidateItems(ids.ToArray());
			}
			else
			{
				InvalidateAllItems();
			}
		}
	}

	private void Cut()
	{
		PerformActions(_uial.CutExecutor, bRecordForUndo: true, restoreOldSelection: false);
	}

	private void Copy()
	{
		PerformActions(_uial.CopyExecutor, bRecordForUndo: false, restoreOldSelection: false);
	}

	private void Paste()
	{
		PerformActions(_uial.PasteExecutor, bRecordForUndo: true, restoreOldSelection: false);
	}

	private void Delete()
	{
		PerformActions(_uial.DeleteExecutor, bRecordForUndo: true, restoreOldSelection: false);
	}

	internal void Negate()
	{
		PerformActions(_uial.NegateExeutor, bRecordForUndo: true, restoreOldSelection: false);
	}

	internal void ConnectSelectedPins()
	{
		PerformActions(_uial.ConnectSelectedPinsExecutor, bRecordForUndo: true, restoreOldSelection: false);
	}

	internal void EnEno()
	{
		PerformActions(_uial.EnEnoExecutor, bRecordForUndo: true, restoreOldSelection: false);
	}

	internal bool CanSetResetRef(SetResetRef srr)
	{
		//IL_000c: Unknown result type (might be due to invalid IL or missing references)
		return Can(_uial.SetResetRefExecutor, srr);
	}

	internal bool IsSetResetRef(SetResetRef srr)
	{
		//IL_000c: Unknown result type (might be due to invalid IL or missing references)
		return Is(_uial.SetResetRefExecutor, srr);
	}

	internal void SetResetRef(SetResetRef srr)
	{
		//IL_000c: Unknown result type (might be due to invalid IL or missing references)
		PerformActions(_uial.SetResetRefExecutor, srr, bRecordForUndo: true, restoreOldSelection: false);
	}

	internal void MoveUp()
	{
		PerformActions(_uial.MoveUpExecutor, bRecordForUndo: true, restoreOldSelection: false);
	}

	internal void MoveDown()
	{
		PerformActions(_uial.MoveDownExecutor, bRecordForUndo: true, restoreOldSelection: false);
	}

	internal void SendToFront()
	{
		PerformActions(_uial.SendToFrontExecutor, bRecordForUndo: true, restoreOldSelection: false);
	}

	internal new void SendToBack()
	{
		PerformActions(_uial.SendToBackExecutor, bRecordForUndo: true, restoreOldSelection: false);
	}

	internal void OrderByDataFlow()
	{
		long[] selectedPageIds = _uial.SelectedPageIds;
		PerformActions(_uial.OrderByDataFlowExecutor, bRecordForUndo: true, restoreOldSelection: true);
		if (selectedPageIds != null)
		{
			_uial.SelectedPageIds = selectedPageIds;
		}
	}

	internal void OrderByTopology()
	{
		PerformActions(_uial.OrderByTopologyExecutor, bRecordForUndo: true, restoreOldSelection: true);
	}

	internal void GetCurrentWorkingSheetSettings(out bool bAutoUpdate, out Size size, out Rectangle boundingRectangle)
	{
		_uial.GetCurrentWorkingSheetSettings(out bAutoUpdate, out size, out boundingRectangle);
	}

	internal void SetCurrentWorkingSheetSettings(bool bAutoUpdate, Size size, Point movement)
	{
		PerformActions(_uial.EditWorkingSheetExecutor, new object[3] { bAutoUpdate, size, movement }, bRecordForUndo: true, restoreOldSelection: true);
	}

	internal void GetCurrentPageSize(out Size pageSize, out int marginWidth)
	{
		_uial.GetCurrentPageSize(out pageSize, out marginWidth);
	}

	internal void SetCurrentPageSize(Size pageSize, int marginWidth)
	{
		PerformActions(_uial.EditPageSizeExecutor, new int[3] { pageSize.Width, pageSize.Height, marginWidth }, bRecordForUndo: true, restoreOldSelection: true);
	}

	internal int SelectExecutionOrder()
	{
		return _uial.SelectExecutionOrder();
	}

	internal void SetExecutionOrder(int nNewOrder)
	{
		PerformActions(_uial.SetExecutionOrderExecutor, nNewOrder, bRecordForUndo: true, restoreOldSelection: false);
	}

	internal void EditParameters()
	{
		PerformActions(_uial.EditParametersExecutor, bRecordForUndo: false, restoreOldSelection: false);
	}

	internal void ResetPins(IRefactoringUpdatePinsContext context)
	{
		_uial.GfxEdAdapter.RefactoringUpdatePinsContext = context;
		PerformActions(_uial.ResetPinsExecutor, bRecordForUndo: true, restoreOldSelection: true);
		_uial.GfxEdAdapter.RefactoringUpdatePinsContext = null;
	}

	internal void RemoveUnusedPins()
	{
		PerformActions(_uial.RemoveUnusedPinsExecutor, bRecordForUndo: true, restoreOldSelection: true);
	}

	internal void ConnectionMark()
	{
		PerformActions(_uial.ConnectionMarkExecutor, bRecordForUndo: true, restoreOldSelection: true);
	}

	protected override void OnHandleCreated(EventArgs e)
	{
		//IL_0013: Unknown result type (might be due to invalid IL or missing references)
		//IL_001d: Expected O, but got Unknown
		//IL_0039: Unknown result type (might be due to invalid IL or missing references)
		//IL_0043: Expected O, but got Unknown
		//IL_004b: Unknown result type (might be due to invalid IL or missing references)
		//IL_0055: Expected O, but got Unknown
		//IL_0066: Unknown result type (might be due to invalid IL or missing references)
		//IL_0070: Expected O, but got Unknown
		//IL_0078: Unknown result type (might be due to invalid IL or missing references)
		//IL_0082: Expected O, but got Unknown
		//IL_008a: Unknown result type (might be due to invalid IL or missing references)
		//IL_0094: Expected O, but got Unknown
		//IL_00df: Unknown result type (might be due to invalid IL or missing references)
		//IL_00e9: Expected O, but got Unknown
		//IL_00fa: Unknown result type (might be due to invalid IL or missing references)
		//IL_0104: Expected O, but got Unknown
		base.OnHandleCreated(e);
		APEnvironment.OptionStorage.OptionChanged += new OptionEventHandler(OnOptionChanged);
		MessageIndicationController.Initialize();
		IBookmarkManager bookmarkMgrOrNull = APEnvironment.BookmarkMgrOrNull;
		if (bookmarkMgrOrNull != null)
		{
			bookmarkMgrOrNull.BookmarkSet += new BookmarkEventHandler(OnBookmarkSet);
			bookmarkMgrOrNull.BookmarkCleared += new BookmarkEventHandler(OnBookmarkCleared);
		}
		IBPManager bPMgrOrNull = (IBPManager)(object)APEnvironment.BPMgrOrNull;
		if (bPMgrOrNull != null)
		{
			bPMgrOrNull.BreakpointSet += new BPEventHandler(OnBreakpointSet);
			bPMgrOrNull.BreakpointCleared += new BPEventHandler(OnBreakpointCleared);
			bPMgrOrNull.BreakpointChanged += new BPEventHandler(OnBreakpointChanged);
			bPMgrOrNull.CurrentStatementChanged += OnCurrentStatementChanged;
		}
		if (!ReadOnly)
		{
			ref IToolBoxView toolBoxView = ref _toolBoxView;
			IView obj = ((IEngine)APEnvironment.Engine).Frame.OpenView(Common.GUID_TOOLBOXVIEWFACTORY, (string)null);
			toolBoxView = (IToolBoxView)(object)((obj is IToolBoxView) ? obj : null);
		}
		((IEngine)APEnvironment.Engine).Frame.ViewOpened += new ViewEventHandler(OnFrameViewOpened);
		((IEngine)APEnvironment.Engine).Frame.ViewClosed += new ViewEventHandler(OnFrameViewClosed);
		_gfxEdControl.ZoomFactorChanged += OnZoomFactorChanged;
		UpdatePendingPreparedParameters();
	}

	private void UpdatePendingPreparedParameters()
	{
		CFCPreparedParameterHandler.Instance.PreparedValuesPending = ParameterImplementationObject.ParameterManager.GetAllParameters((ParameterOrigin)1).Any();
	}

	protected override void OnHandleDestroyed(EventArgs e)
	{
		//IL_001a: Unknown result type (might be due to invalid IL or missing references)
		//IL_0024: Expected O, but got Unknown
		//IL_0048: Unknown result type (might be due to invalid IL or missing references)
		//IL_0052: Expected O, but got Unknown
		//IL_005a: Unknown result type (might be due to invalid IL or missing references)
		//IL_0064: Expected O, but got Unknown
		//IL_00c6: Unknown result type (might be due to invalid IL or missing references)
		//IL_00d0: Expected O, but got Unknown
		//IL_00e1: Unknown result type (might be due to invalid IL or missing references)
		//IL_00eb: Expected O, but got Unknown
		//IL_0075: Unknown result type (might be due to invalid IL or missing references)
		//IL_007f: Expected O, but got Unknown
		//IL_0087: Unknown result type (might be due to invalid IL or missing references)
		//IL_0091: Expected O, but got Unknown
		//IL_0099: Unknown result type (might be due to invalid IL or missing references)
		//IL_00a3: Expected O, but got Unknown
		//IL_0100: Unknown result type (might be due to invalid IL or missing references)
		//IL_010a: Expected O, but got Unknown
		//IL_0117: Unknown result type (might be due to invalid IL or missing references)
		//IL_0121: Expected O, but got Unknown
		//IL_012e: Unknown result type (might be due to invalid IL or missing references)
		//IL_0138: Expected O, but got Unknown
		//IL_015a: Unknown result type (might be due to invalid IL or missing references)
		//IL_0166: Unknown result type (might be due to invalid IL or missing references)
		//IL_0170: Expected O, but got Unknown
		//IL_0176: Unknown result type (might be due to invalid IL or missing references)
		//IL_0182: Unknown result type (might be due to invalid IL or missing references)
		//IL_018c: Expected O, but got Unknown
		_handleDestroyed = true;
		base.OnHandleDestroyed(e);
		APEnvironment.OptionStorage.OptionChanged -= new OptionEventHandler(OnOptionChanged);
		if (MessageIndicationController != null)
		{
			MessageIndicationController.Uninitialize();
		}
		IBookmarkManager bookmarkMgrOrNull = APEnvironment.BookmarkMgrOrNull;
		if (bookmarkMgrOrNull != null)
		{
			bookmarkMgrOrNull.BookmarkSet -= new BookmarkEventHandler(OnBookmarkSet);
			bookmarkMgrOrNull.BookmarkCleared -= new BookmarkEventHandler(OnBookmarkCleared);
		}
		IBPManager bPMgrOrNull = (IBPManager)(object)APEnvironment.BPMgrOrNull;
		if (bPMgrOrNull != null)
		{
			bPMgrOrNull.BreakpointSet -= new BPEventHandler(OnBreakpointSet);
			bPMgrOrNull.BreakpointCleared -= new BPEventHandler(OnBreakpointCleared);
			bPMgrOrNull.BreakpointChanged -= new BPEventHandler(OnBreakpointChanged);
			bPMgrOrNull.CurrentStatementChanged -= OnCurrentStatementChanged;
		}
		((IEngine)APEnvironment.Engine).Frame.ViewOpened -= new ViewEventHandler(OnFrameViewOpened);
		((IEngine)APEnvironment.Engine).Frame.ViewClosed -= new ViewEventHandler(OnFrameViewClosed);
		if (_currentImplementationObject != null)
		{
			_currentImplementationObject.ItemAdded -= new CFCItemEventHandler(OnImplementationObjectItemAdded);
			_currentImplementationObject.ItemChanged -= new CFCItemChangedEventHandler(OnImplementationObjectItemChanged);
			_currentImplementationObject.ItemRemoved -= new CFCItemEventHandler(OnImplementationObjectItemRemoved);
			_currentImplementationObject = null;
		}
		if (_undoMgr != null && _undoMgr is IUndoManager5)
		{
			((IUndoManager5)_undoMgr).BeforeActionRedo -= new UndoEventHandler(OnUndoMgrBeforeAction);
			((IUndoManager5)_undoMgr).BeforeActionUndo -= new UndoEventHandler(OnUndoMgrBeforeAction);
		}
		_gfxEdControl.ZoomFactorChanged -= OnZoomFactorChanged;
		_uial.Dispose();
	}

	private void OnOptionChanged(object sender, OptionEventArgs e)
	{
		if (e.OptionKey != null && e.OptionKey.Name == OnlineOptionsHelper.SUB_KEY)
		{
			_uial.AdaptGlobalDisplayMode();
		}
	}

	private void InitializeComponent()
	{
		this.components = new System.ComponentModel.Container();
		System.ComponentModel.ComponentResourceManager resources = new System.ComponentModel.ComponentResourceManager(typeof(_3S.CoDeSys.CFCEditor.CFCEditor));
		this._timer = new System.Windows.Forms.Timer(this.components);
		this._gfxEdControl = new _3S.CoDeSys.CFCEditor.CFCGfxEdControl();
		this._pageSelectionPanel = new System.Windows.Forms.Panel();
		this._pageSelectionListView = new System.Windows.Forms.ListView();
		this._pageSelectionImageList = new System.Windows.Forms.ImageList(this.components);
		this._pageSelectionSplitter = new System.Windows.Forms.Splitter();
		System.Windows.Forms.ColumnHeader columnHeader = new System.Windows.Forms.ColumnHeader();
		this._pageSelectionPanel.SuspendLayout();
		base.SuspendLayout();
		resources.ApplyResources(columnHeader, "columnHeader1");
		this._timer.Enabled = true;
		this._timer.Interval = 200;
		this._timer.Tick += new System.EventHandler(OnTimerTick);
		this._gfxEdControl.AllowDrop = true;
		resources.ApplyResources(this._gfxEdControl, "_gfxEdControl");
		this._gfxEdControl.AutoUpdateCanvasSize = true;
		this._gfxEdControl.BackColor = System.Drawing.SystemColors.Window;
		this._gfxEdControl.CanvasSize = new System.Drawing.Size(32, 32);
		this._gfxEdControl.CellSelectionHandler = null;
		this._gfxEdControl.CenterPoint = new System.Drawing.Point(161, 165);
		this._gfxEdControl.DanglingCellsArea = null;
		this._gfxEdControl.FilterRect = null;
		this._gfxEdControl.FocusedCell = null;
		this._gfxEdControl.MinimumCanvasSize = new System.Drawing.Size(0, 0);
		this._gfxEdControl.MouseTool = _3S.CoDeSys.Controls.Controls.MouseTool.Pointer;
		this._gfxEdControl.Name = "_gfxEdControl";
		this._gfxEdControl.NeighborCellHandler = null;
		this._gfxEdControl.OppressRubberline = false;
		this._gfxEdControl.ZoomButtonVisible = true;
		this._gfxEdControl.ZoomFactor = 1f;
		this._pageSelectionPanel.Controls.Add(this._pageSelectionListView);
		resources.ApplyResources(this._pageSelectionPanel, "_pageSelectionPanel");
		this._pageSelectionPanel.Name = "_pageSelectionPanel";
		this._pageSelectionListView.AllowDrop = true;
		this._pageSelectionListView.Columns.AddRange(new System.Windows.Forms.ColumnHeader[1] { columnHeader });
		resources.ApplyResources(this._pageSelectionListView, "_pageSelectionListView");
		this._pageSelectionListView.FullRowSelect = true;
		this._pageSelectionListView.HeaderStyle = System.Windows.Forms.ColumnHeaderStyle.None;
		this._pageSelectionListView.HideSelection = false;
		this._pageSelectionListView.LargeImageList = this._pageSelectionImageList;
		this._pageSelectionListView.MultiSelect = false;
		this._pageSelectionListView.Name = "_pageSelectionListView";
		this._pageSelectionListView.OwnerDraw = true;
		this._pageSelectionListView.ShowItemToolTips = true;
		this._pageSelectionListView.SmallImageList = this._pageSelectionImageList;
		this._pageSelectionListView.UseCompatibleStateImageBehavior = false;
		this._pageSelectionListView.View = System.Windows.Forms.View.Details;
		this._pageSelectionImageList.ImageStream = (System.Windows.Forms.ImageListStreamer)resources.GetObject("_pageSelectionImageList.ImageStream");
		this._pageSelectionImageList.TransparentColor = System.Drawing.Color.Transparent;
		this._pageSelectionImageList.Images.SetKeyName(0, "Empty.bmp");
		resources.ApplyResources(this._pageSelectionSplitter, "_pageSelectionSplitter");
		this._pageSelectionSplitter.Name = "_pageSelectionSplitter";
		this._pageSelectionSplitter.TabStop = false;
		base.Controls.Add(this._pageSelectionSplitter);
		base.Controls.Add(this._gfxEdControl);
		base.Controls.Add(this._pageSelectionPanel);
		resources.ApplyResources(this, "$this");
		base.Name = "CFCEditor";
		this._pageSelectionPanel.ResumeLayout(false);
		base.ResumeLayout(false);
	}

	public int ComparePositions(long nPosition1, long nPosition2)
	{
		PositionHelper.SplitPosition(nPosition1, out var nPositionId, out var nPositionOffset);
		PositionHelper.SplitPosition(nPosition2, out var nPositionId2, out var nPositionOffset2);
		ICFCImplementationObject implementationObject = GetImplementationObject(toModify: false);
		Debug.Assert(implementationObject != null);
		ICFCItem val = implementationObject.Find(nPositionId);
		ICFCItem val2 = implementationObject.Find(nPositionId2);
		if (val != null && val2 != null)
		{
			if (val != val2)
			{
				Point location = val.Bounds.Location;
				Point location2 = val2.Bounds.Location;
				if (location.Y == location2.Y)
				{
					return location.X - location2.X;
				}
				return location.Y - location2.Y;
			}
			return nPositionOffset - nPositionOffset2;
		}
		return (int)((nPositionId - nPositionId2) & 0x7FFFFFFF);
	}

	public void GetSelection(out long nPosition, out int nLength)
	{
		_uial.GetSelection(out nPosition, out nLength);
	}

	public void Select(long nPosition, int nLength)
	{
		//IL_0051: Unknown result type (might be due to invalid IL or missing references)
		//IL_006c: Unknown result type (might be due to invalid IL or missing references)
		//IL_0086: Unknown result type (might be due to invalid IL or missing references)
		_uial.Select(nPosition, nLength);
		if (_bInRefactorungUpdatePinsOperation && SelectedPageIds != null && SelectedPageIds.Length == 1)
		{
			PositionHelper.SplitPosition(nPosition, out var nPositionId, out var _);
			ICFCItem val = ImplementationObject.Find(nPositionId);
			if (val is ICFCElement2 && ((ICFCElement2)val).OwningPageId != SelectedPageIds[0])
			{
				_uial.Select(((ICFCElement2)val).OwningPageId, 0);
				SelectedPageIds = new long[1] { ((ICFCElement2)val).OwningPageId };
				_uial.Select(nPosition, nLength);
			}
			else if (val is ICFCText && val.OwningList != null && val.OwningList.Owner is ICFCElement2)
			{
				UIAdaptionLayer uial = _uial;
				object owner = val.OwningList.Owner;
				uial.Select(((ICFCElement2)((owner is ICFCElement2) ? owner : null)).OwningPageId, 0);
				SelectedPageIds = new long[1] { ((ICFCElement2)/*isinst with value type is only supported in some contexts*/).OwningPageId };
				_uial.Select(nPosition, nLength);
			}
		}
	}

	public IEnumerable<SourceRange> GetSelection()
	{
		return _uial.GetSelection();
	}

	public void Select(IEnumerable<SourceRange> selection)
	{
		_uial.Select(selection);
	}

	public void UnmarkAll(object tag)
	{
	}

	public void Mark(long nPosition, int nLength, object tag)
	{
	}

	public bool CanExecuteStandardCommand(Guid commandGuid)
	{
		if (commandGuid == Common.GUID_EDITUNDO)
		{
			return CanUndo;
		}
		if (commandGuid == Common.GUID_EDITREDO)
		{
			return CanRedo;
		}
		if (commandGuid == Common.GUID_EDITCUT)
		{
			return CanCut;
		}
		if (commandGuid == Common.GUID_EDITCOPY)
		{
			return CanCopy;
		}
		if (commandGuid == Common.GUID_EDITPASTE)
		{
			return CanPaste;
		}
		if (commandGuid == Common.GUID_EDITDELETE)
		{
			return CanDelete;
		}
		if (commandGuid == Common.GUID_EDITSELECTALL)
		{
			return true;
		}
		return false;
	}

	public void ExecuteStandardCommand(Guid commandGuid)
	{
		if (commandGuid == Common.GUID_EDITUNDO)
		{
			Undo();
		}
		else if (commandGuid == Common.GUID_EDITREDO)
		{
			Redo();
		}
		else if (commandGuid == Common.GUID_EDITCUT)
		{
			Cut();
		}
		else if (commandGuid == Common.GUID_EDITCOPY)
		{
			Copy();
		}
		else if (commandGuid == Common.GUID_EDITPASTE)
		{
			Paste();
		}
		else if (commandGuid == Common.GUID_EDITDELETE)
		{
			Delete();
		}
		else if (commandGuid == Common.GUID_EDITSELECTALL)
		{
			_uial.SelectAll();
		}
	}

	public IMetaObject GetObjectToRead()
	{
		return _parentEditor.GetObjectToRead();
	}

	public void Reload()
	{
		if (!_handleDestroyed)
		{
			_currentImplementationObject = null;
			GetImplementationObject(toModify: false);
			_uial.Reload();
			_uial.AdaptOnlineMode();
			InvokeHandleCurrentStatementChanged();
		}
	}

	public void SetObject(int nProjectHandle, Guid objectGuid)
	{
	}

	public void Save(bool bCommit)
	{
		if (_parentEditor.GetObjectToRead().IsToModify)
		{
			_uial.Save(bCommit);
			_currentImplementationObject = null;
		}
	}

	public IMetaObject GetObjectToModify()
	{
		return _parentEditor.GetObjectToModify();
	}

	public long ModifyPositionForBookmark(long nPosition)
	{
		return nPosition;
	}

	public IInputAssistantCategory[] GetInputAssistantCategories()
	{
		return _uial.GetInputAssistantCategories();
	}

	public void InputAssistantCompleted(string stText)
	{
		_uial.InputAssistantCompleted(stText);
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

	private void OnEditing(object sender, CancelEventArgsEx e)
	{
		if (!AttemptToModify())
		{
			e.Cancel(new ApplicationException("not modifiable"));
		}
	}

	public bool SelectOnlineState(IOnlineUIServices uiServices, out OnlineState onlineState)
	{
		if (uiServices == null)
		{
			throw new ArgumentNullException("uiServices");
		}
		return uiServices.SelectOnlineState(Editor.ProjectHandle, Editor.ObjectGuid, ref onlineState);
	}

	private void OnBookmarkSet(object sender, BookmarkEventArgs e)
	{
		_gfxEdControl.Repaint();
	}

	private void OnBookmarkCleared(object sender, BookmarkEventArgs e)
	{
		_gfxEdControl.Repaint();
	}

	private void OnBreakpointSet(object sender, BPEventArgs e)
	{
		_gfxEdControl.Repaint();
	}

	private void OnBreakpointCleared(object sender, BPEventArgs e)
	{
		_gfxEdControl.Repaint();
	}

	private void OnBreakpointChanged(object sender, BPEventArgs e)
	{
		_gfxEdControl.Repaint();
	}

	private void OnCurrentStatementChanged(object sender, EventArgs e)
	{
		IBPManager bPMgrOrNull = (IBPManager)(object)APEnvironment.BPMgrOrNull;
		if (bPMgrOrNull != null)
		{
			int num = default(int);
			Guid guid = default(Guid);
			long nPosition = default(long);
			int num2 = default(int);
			string text = default(string);
			string text2 = default(string);
			int num3 = default(int);
			if (bPMgrOrNull.GetCurrentStatement(_onlineState.OnlineApplication, ref num, ref guid, ref nPosition, ref num2, ref text, ref text2, ref num3) && num == Editor.ProjectHandle && guid == Editor.ObjectGuid && text == _onlineState.InstancePath)
			{
				PositionHelper.SplitPosition(nPosition, out var nPositionId, out var _);
				_uial.HandleCurrentStatementChanged(nPositionId);
			}
			else
			{
				_uial.HandleCurrentStatementChanged(-1L);
			}
		}
	}

	public IPrintPainterEx CreatePrintPainter(long nPosition, int nLength)
	{
		//IL_0014: Unknown result type (might be due to invalid IL or missing references)
		//IL_001a: Expected O, but got Unknown
		if (SelectedPageIds == null)
		{
			ICFCImplementationObject val = (ICFCImplementationObject)((ICloneable)GetImplementationObject(toModify: false)).Clone();
			((IEmbeddedObject)val).OwnerObject = ((IEmbeddedObject)GetImplementationObject(toModify: false)).OwnerObject;
			_parentEditor.GetObjectToRead();
			CFCGfxEdControl control = new CFCGfxEdControl();
			GfxEdAdapter gfxEdAdapter = new GfxEdAdapter(this, control, bPrintMode: true, bPaintRoutingButton: false, readOnly: false);
			gfxEdAdapter.HandleCurrentImplementationObjectReplaced(val, changed: true);
			float printScale = OptionsHelper.PrintScale;
			return (IPrintPainterEx)(OptionsHelper.PrintFitMethod switch
			{
				0 => new CFCPosterPrintPainter(gfxEdAdapter, printScale), 
				1 => new CFCPrintPainter(gfxEdAdapter, printScale), 
				_ => new CFCPosterPrintPainter(gfxEdAdapter, printScale), 
			});
		}
		return (IPrintPainterEx)(object)new PageOrientedCFCPrintPainter(this);
	}

	private void OnTimerTick(object sender, EventArgs e)
	{
		_uial.HandleTimer();
	}

	public void OnVisibilityChanged(bool bVisible)
	{
		_uial.SetVisible(bVisible);
		_uial.AdaptOnlineMode();
		InvokeHandleCurrentStatementChanged();
	}

	public void EnableVisibilityChangeNotification()
	{
		_uial.EnableVisibilityChangedNotification();
	}

	internal void SelectConnectedPins()
	{
		PerformActions(_uial.SelectConnectedPinsExecutor, bRecordForUndo: true, restoreOldSelection: false);
	}

	public void BeginCompoundAction()
	{
		_undoMgr.BeginCompoundAction(string.Empty);
	}

	internal void CreateControlpoint()
	{
		Point mousePositionOnUp = _uial.GfxEdAdapter.MousePositionOnUp;
		_uial.GfxEdAdapter.CreateControlPoint(mousePositionOnUp);
	}

	internal void RemoveControlpoint()
	{
		Point mousePositionOnUp = _uial.GfxEdAdapter.MousePositionOnUp;
		_uial.GfxEdAdapter.RemoveControlPoint(mousePositionOnUp);
	}

	internal void CreateElementGroup()
	{
		if (AttemptToModify())
		{
			PerformAction((IUndoableAction)(object)new CreateElementGroupAction(this, _uial.GfxEdAdapter.SelectedItems), recordForUndo: true, restoreOldSelection: false);
			Guid? selectedGroup = SelectedGroup;
			_uial.GfxEdAdapter.DeselectAll();
			_uial.GfxEdAdapter.SelectGroup(selectedGroup);
		}
	}

	internal void UngroupElements()
	{
		if (AttemptToModify() && CanUngroupElements)
		{
			PerformAction((IUndoableAction)(object)new UngroupElementsAction(this), recordForUndo: true, restoreOldSelection: false);
			_uial.GfxEdAdapter.SelectedGroup = null;
			_uial.GfxEdAdapter.DeselectAll();
		}
	}

	internal void AddInputPinToComplexElement()
	{
		PerformActions(_uial.AddInputPinToComplexElementExecutor, bRecordForUndo: true, restoreOldSelection: false);
	}

	internal void AddOutputPinToComplexElement()
	{
		PerformActions(_uial.AddOutputPinToComplexElementExecutor, bRecordForUndo: true, restoreOldSelection: false);
	}

	internal void ForceValue(string[] args)
	{
		PerformAction((IUndoableAction)(object)new ForceValueAction(this, _uial.GfxEdAdapter, long.Parse(args[0]), long.Parse(args[1]), args[2], bool.Parse(args[3])), recordForUndo: false, restoreOldSelection: false, bStructuralChanges: false);
	}

	internal void PrepareBoxForForce()
	{
		PerformActions(_uial.PrepareBoxForForceExecutor, bRecordForUndo: true, restoreOldSelection: true);
	}

	internal void UnlockConnections()
	{
		_uial.GfxEdAdapter.UnlockConnections(_uial.GfxEdAdapter.GetSelectedConnections());
	}

	private static bool _IsExcludedFromBuild(IMetaObject metaObject)
	{
		return ((ILanguageModelManager21)APEnvironment.LanguageModelMgr).IsExcludedFromBuild(metaObject.ProjectHandle, metaObject.ObjectGuid);
	}

	public void EndCompoundAction()
	{
		_undoMgr.EndCompoundAction();
	}

	public void PerformAction(IUndoableAction action, bool recordForUndo, bool restoreOldSelection, bool bStructuralChanges = true)
	{
		long[] array = null;
		try
		{
			Cursor = Cursors.WaitCursor;
			_uial.BeginUpdate(bStructuralChanges);
			object obj = action.Redo();
			if (obj is long[])
			{
				array = (long[])obj;
			}
			if (recordForUndo)
			{
				_undoMgr.AddAction(action);
			}
		}
		finally
		{
			_uial.EndUpdate(bStructuralChanges);
			Cursor = Cursors.Default;
			if (array != null && array.Length != 0)
			{
				if (restoreOldSelection)
				{
					_uial.DeselectAll();
					_uial.Select(array, ensureVisible: true);
				}
				InvalidateItems(array);
			}
			else
			{
				InvalidateAllItems();
			}
		}
	}

	public IDataObject CreateDataObject(ICFCItem[] items, string format)
	{
		CFCClipboardItemList cFCClipboardItemList = new CFCClipboardItemList(items);
		IArchiveWriter obj = APEnvironment.CreateBinaryArchiveWriter();
		Debug.Assert(obj != null);
		ChunkedMemoryStream chunkedMemoryStream = new ChunkedMemoryStream();
		obj.Initialize((Stream)chunkedMemoryStream, Encoding.Unicode);
		obj.Save((IArchivable)(object)cFCClipboardItemList);
		chunkedMemoryStream.Close();
		byte[] data = chunkedMemoryStream.ToArray();
		return new DataObject(format, data);
	}

	public ICFCItem[] ExtractFromDataObject(IDataObject dataObject, string format)
	{
		byte[] array = ((dataObject != null) ? (dataObject.GetData(format) as byte[]) : null);
		if (array == null)
		{
			return null;
		}
		ChunkedMemoryStream chunkedMemoryStream = new ChunkedMemoryStream(array);
		IArchiveReader obj = APEnvironment.CreateBinaryArchiveReader();
		Debug.Assert(obj != null);
		obj.Initialize((Stream)chunkedMemoryStream);
		if (!(obj.Load() is CFCClipboardItemList cFCClipboardItemList))
		{
			return null;
		}
		return cFCClipboardItemList.Items;
	}

	public string GetOnlineHelpKeyword()
	{
		GetSelection(out var nPosition, out var nLength);
		try
		{
			IMetaObject objectToRead = GetObjectToRead();
			if (objectToRead != null)
			{
				return objectToRead.Object.GetContentString(ref nPosition, ref nLength, true);
			}
			return null;
		}
		catch
		{
			return null;
		}
	}

	public string GetOnlineHelpUrl()
	{
		return null;
	}

	internal void RefreshListView()
	{
		if (_pageSelectionListView.Visible)
		{
			_pageSelectionListView.Invalidate();
		}
	}

	internal void ReloadListView()
	{
		if (_pageSelectionListView.Visible)
		{
			_uial.ReloadPageSelectionAdapter();
		}
	}

	public bool NotifyOnly()
	{
		return false;
	}

	private void InvokeHandleCurrentStatementChanged()
	{
		if (_onlineState.InstancePath != null && _uial.GfxEdAdapter.CurrentPositionId < 0)
		{
			OnCurrentStatementChanged(this, EventArgs.Empty);
		}
	}

	public bool UndoableReplace(long nPosition, int nLength, string stReplacement)
	{
		bool result = false;
		PositionHelper.SplitPosition(nPosition, out var nPositionId, out var nPositionOffset);
		ICFCItem obj = ImplementationObject.Find(nPositionId);
		ICFCText val = (ICFCText)(object)((obj is ICFCText) ? obj : null);
		if (val != null && val.Modifiable)
		{
			string text = val.Text;
			text = text.Remove(nPositionOffset, nLength);
			text = text.Insert(nPositionOffset, stReplacement);
			PerformAction((IUndoableAction)(object)new ChangeTextAction(this, nPositionId, text, bNewModifiable: true), recordForUndo: true, restoreOldSelection: true);
			result = true;
		}
		return result;
	}

	internal void ExplicitRouting()
	{
		_uial.GfxEdAdapter.ExplicitRouting();
	}

	internal void ClearCheckpoints()
	{
		_uial.GfxEdAdapter.ClearControlPoints();
	}

	private void OnZoomFactorChanged(object sender, EventArgs e)
	{
		float zoomFactor = _gfxEdControl.ZoomFactor;
		OptionsEditorView.SetZoomFactor(ObjectGuid, zoomFactor);
		Guid[] getAllEditorViews = OptionsEditorView.GetAllEditorViews;
		foreach (Guid guid in getAllEditorViews)
		{
			if (!((IObjectManager)APEnvironment.ObjectMgr).ExistsObject(ProjectHandle, guid))
			{
				OptionsEditorView.RemoveObject(guid);
			}
		}
	}

	public void RaiseSelectionChanged(CFCSelectionChangedEventArgs e)
	{
		if (this.SelectionChanged != null)
		{
			this.SelectionChanged(this, e);
		}
	}

	public void Perform(IRefactoringUpdatePinsContext context)
	{
		if (_gfxEdControl.FocusedCell != null && !(_gfxEdControl.FocusedCell is CFCBasicElementCell))
		{
			_gfxEdControl.FocusedCell.Parent.Focus();
			_gfxEdControl.FocusedCell.Selected = true;
		}
		else if (_gfxEdControl.FocusedCell == null)
		{
			throw new OperationCanceledException(Strings.UpdatePinsOperation_NoCellSelected);
		}
		ResetPins(context);
		_bInRefactorungUpdatePinsOperation = false;
	}

	public void PrepareOperation(IRefactoringUpdatePinsContext context)
	{
		//IL_003b: Unknown result type (might be due to invalid IL or missing references)
		//IL_0041: Expected O, but got Unknown
		if (ImplementationObject is ICFCSupportsPages && (SelectedPageIds == null || !SelectedPageIds.Any()))
		{
			foreach (ICFCItem item in (IEnumerable)ImplementationObject.Items)
			{
				ICFCItem val = item;
				if (val is ICFCPage)
				{
					Select(val.Id, 0);
					SelectedPageIds = new long[1] { val.Id };
					break;
				}
			}
		}
		_bInRefactorungUpdatePinsOperation = true;
	}

	internal void IncurPreparedParameters()
	{
		PerformActions(_uial.IncurPreparedParametersExecutor, bRecordForUndo: true, restoreOldSelection: false);
	}

	internal void ClearPreparedParameters()
	{
		PerformActions(_uial.ClearPreparedParametersExecutor, bRecordForUndo: true, restoreOldSelection: false);
		UpdatePendingPreparedParameters();
	}

	public void SetLocalizedObject(IMetaObject obj, bool bLocalizationActive)
	{
		_localizedObject = obj;
		_bLocalizationActive = bLocalizationActive;
		_neutralObject = null;
	}

	public ICFCImplementationObject GetNeutralImplementationObject()
	{
		if (_implementationObjectProvider == null || !_bLocalizationActive)
		{
			return null;
		}
		if (_neutralObject == null)
		{
			_neutralObject = ((IObjectManager)APEnvironment.ObjectMgr).GetObjectToRead(ProjectHandle, ObjectGuid);
		}
		try
		{
			if (_neutralObject != null)
			{
				return _implementationObjectProvider.GetCFCImplementationObject(_neutralObject.Object);
			}
			return null;
		}
		catch
		{
		}
		return null;
	}

	public bool IsComment(long nPositionCombined, string stText)
	{
		PositionHelper.SplitPosition(nPositionCombined, out var nPositionId, out var _);
		ICFCItem val = ImplementationObject.Find(nPositionId);
		if (val == null)
		{
			return false;
		}
		if (val is ICFCText)
		{
			object owner = val.OwningList.Owner;
			val = (ICFCItem)((owner is ICFCItem) ? owner : null);
		}
		if (val == null)
		{
			return false;
		}
		return TypeGuidAttribute.FromObject((object)val).Guid == Common.GUID_CFCCOMMENTELEMENT;
	}

	public string GetInstancePath(long nPosition)
	{
		return _uial.GetInstancePath(nPosition);
	}

	public string GetPreselectedType(long nPosition)
	{
		return _uial.GetPreselectedType(nPosition);
	}
}
