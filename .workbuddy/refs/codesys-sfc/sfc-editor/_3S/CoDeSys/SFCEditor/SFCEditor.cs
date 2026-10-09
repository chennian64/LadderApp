#define DEBUG
using System;
using System.Collections;
using System.Collections.Generic;
using System.ComponentModel;
using System.Diagnostics;
using System.Drawing;
using System.IO;
using System.Linq;
using System.Runtime.CompilerServices;
using System.Text;
using System.Threading;
using System.Windows.Forms;
using _3S.CoDeSys.ActionObject;
using _3S.CoDeSys.AutoDeclare;
using _3S.CoDeSys.CommonUtility.GenericValue;
using _3S.CoDeSys.Controls.Controls;
using _3S.CoDeSys.Core;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.Core.LanguageModel;
using _3S.CoDeSys.Core.Objects;
using _3S.CoDeSys.Core.OnlineHelp;
using _3S.CoDeSys.Core.Options;
using _3S.CoDeSys.Core.Printing;
using _3S.CoDeSys.Core.Views;
using _3S.CoDeSys.ObjectCommands;
using _3S.CoDeSys.OnlineUI;
using _3S.CoDeSys.ProjectLocalization;
using _3S.CoDeSys.PropertyView;
using _3S.CoDeSys.SFCObject;
using _3S.CoDeSys.ToolBox;
using _3S.CoDeSys.TransitionObject;
using _3S.CoDeSys.Utilities;

namespace _3S.CoDeSys.SFCEditor;

[TypeGuid("{CEC97D2C-10C5-4d64-8B6D-42672F1A08ED}")]
[AssociatedOnlineHelpTopic("codesys.chm::/_cds_f_programming_in_sfc.htm")]
[AssociatedOnlineHelpTopic("codesys.chm::/core_sfceditor_editor_home.htm")]
[AssociatedOnlineHelpTopic("core.SFCeditor.Editor.chm::/home.htm")]
public class SFCEditor : UserControl, IEditor, IEditorView, IView, IHasOnlineMode, IPropertyViewModelProvider, IPrintableEx, IHasToolBoxItems2, IHasToolBoxItems, IEditorBasedFindReplace, ISupportsMultiSelection, ILocalizableEditor
{
	private CompoundAction _ca;

	private LList<long> _selection = new LList<long>();

	private IEditor _pouEditor;

	private InfoBarControl _headerPanel = new InfoBarControl();

	private ISFCImplementationObjectProvider _implSFCProvider;

	private GfxEdControl _gfxEdControl;

	private SFCGfxAdapter _adapter;

	private long _lCurrentSegment = -1L;

	private IUndoManager _undoMgr = APEnvironment.CreateUndoMgr();

	private ISFCElementFactory _elementFactory;

	private EventHandler<GfxCellTextChangedEventArgs> _ehTextChanged;

	private EventHandler _ehDblClick;

	private OnlineState _onlineState;

	private bool _bDisablePropertyUpdate;

	private IPropertyView _propertyView;

	private IPropertyViewNodeItemFactory _propertyFactory;

	private LDictionary<long, IPropertyViewNode> _propertyNodes = new LDictionary<long, IPropertyViewNode>();

	private long[] _cachedSelection;

	private IMetaObject _localizedObject;

	private bool _bLocalizationActive;

	private IToolBoxItem[] _toolBoxItems;

	private static IToolBoxItem s_stepToolBoxItem = (IToolBoxItem)(object)new SFCStepToolBoxItem();

	private static IToolBoxItem s_transitionToolBoxItem = (IToolBoxItem)(object)new SFCTransitionToolBoxItem();

	private static IToolBoxItem s_actionToolBoxItem = (IToolBoxItem)(object)new SFCActionToolBoxItem();

	private static IToolBoxItem s_jumpToolBoxItem = (IToolBoxItem)(object)new SFCJumpToolBoxItem();

	private static IToolBoxItem s_macroToolBoxItem = (IToolBoxItem)(object)new SFCMacroToolBoxItem();

	private static IToolBoxItem s_branchToolBoxItem = (IToolBoxItem)(object)new SFCBranchToolBoxItem();

	private Rectangle _toolTipRectangle = Rectangle.Empty;

	private ToolTip _toolTip;

	private System.Windows.Forms.Timer _timer;

	private Point _currentMousePosition = Point.Empty;

	private Point _currentHoverPosition = Point.Empty;

	private long _hoverStartTicks;

	private bool _bHovered;

	private IContainer components;

	private bool _bHangingDropMode;

	[CompilerGenerated]
	private PropertyViewModelEventHandler m_ChangedProperties;

	public MessageIndicationController MessageIndicationController { get; private set; }

	public string ProviderName => "";

	public IPropertyViewNode[] PropertyRootNodes
	{
		get
		{
			_propertyNodes.Clear();
			if (_propertyView == null)
			{
				return (IPropertyViewNode[])(object)new IPropertyViewNode[0];
			}
			try
			{
				ISFCImplementationObject implementationObject = GetImplementationObject(bToModify: false);
				LList<IPropertyViewNode> lList = new LList<IPropertyViewNode>();
				LDictionary<long, ISFCElement> lDictionary = new LDictionary<long, ISFCElement>();
				foreach (SFCCell selectedCell in _gfxEdControl.SelectedCells)
				{
					ISFCElement element = implementationObject.GetElement(GetId(implementationObject, selectedCell));
					if (!lDictionary.ContainsKey(((ISFCItem)element).Id))
					{
						lList.Add(GetPropertyRootNode(implementationObject, element));
						lDictionary.Add(((ISFCItem)element).Id, element);
					}
				}
				return lList.ToArray();
			}
			catch (InvalidProjectHandleException)
			{
				return (IPropertyViewNode[])(object)new IPropertyViewNode[0];
			}
		}
	}

	public IPropertyViewComparer PropertyComparer => null;

	public IPropertyViewFilter PropertyFilter => null;

	public IPropertyView PropertyView => _propertyView;

	public Guid ObjectGuid
	{
		get
		{
			if (_pouEditor == null)
			{
				throw new InvalidOperationException("This instance has not been initialized yet.");
			}
			return _pouEditor.ObjectGuid;
		}
	}

	public int ProjectHandle => _pouEditor.ProjectHandle;

	public IEditor Editor => (IEditor)(object)this;

	public OnlineState OnlineState
	{
		get
		{
			//IL_0001: Unknown result type (might be due to invalid IL or missing references)
			return _onlineState;
		}
		set
		{
			//IL_0001: Unknown result type (might be due to invalid IL or missing references)
			//IL_0002: Unknown result type (might be due to invalid IL or missing references)
			_onlineState = value;
			RefreshEditorContent(bReset: false);
		}
	}

	private bool CanUndo
	{
		get
		{
			if (_bHangingDropMode)
			{
				return false;
			}
			return _undoMgr.CanUndo;
		}
	}

	private bool CanRedo
	{
		get
		{
			if (_bHangingDropMode)
			{
				return false;
			}
			return _undoMgr.CanRedo;
		}
	}

	private bool CanCut
	{
		get
		{
			if (_bHangingDropMode)
			{
				return false;
			}
			if (CanCopy)
			{
				return CanDelete;
			}
			return false;
		}
	}

	private bool CanCopy
	{
		get
		{
			if (_bHangingDropMode)
			{
				return false;
			}
			return _gfxEdControl.SelectedCells.Count > 0;
		}
	}

	private bool CanPaste
	{
		get
		{
			if (_bHangingDropMode)
			{
				return false;
			}
			IDataObject dataObject = Clipboard.GetDataObject();
			if (dataObject != null)
			{
				if (!(dataObject.GetData(Common.CLIPBOARDDATA_SFCSEGMENT) is byte[]))
				{
					return dataObject.GetData(Common.CLIPBOARDDATA_SFCACTIONLIST) is byte[];
				}
				return true;
			}
			return false;
		}
	}

	public bool CanPasteAfter => CanPaste;

	private bool CanDelete
	{
		get
		{
			if (_bHangingDropMode)
			{
				return false;
			}
			return _gfxEdControl.SelectedCells.Count > 0;
		}
	}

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

	public Icon SmallIcon => APEnvironment.Engine.ResourceManager.GetIcon(GetType(), "_3S.CoDeSys.SFCEditor.Resources.SFCSmall.ico");

	public DockingPosition PossibleDockingPositions => (DockingPosition)63;

	private ISFCSegment CurrentSegment
	{
		get
		{
			ISFCSegment result = null;
			ISFCImplementationObject implementationObject = GetImplementationObject(bToModify: false);
			if (implementationObject != null && _lCurrentSegment != implementationObject.IDVOID)
			{
				ISFCElement element = implementationObject.GetElement(_lCurrentSegment);
				result = (ISFCSegment)(object)((element is ISFCSegment) ? element : null);
			}
			return result;
		}
	}

	private ISFCSegment RootSegment
	{
		get
		{
			ISFCSegment result = null;
			ISFCImplementationObject implementationObject = GetImplementationObject(bToModify: false);
			if (implementationObject != null)
			{
				result = implementationObject.Root;
			}
			return result;
		}
	}

	private ISFCElementFactory ElementFactory
	{
		get
		{
			if (_elementFactory == null)
			{
				_elementFactory = (ISFCElementFactory)(object)APEnvironment.CreateSFCElementFactory();
			}
			return _elementFactory;
		}
	}

	public bool HasToolBoxItems => true;

	public IToolBoxItem[] ToolBoxItems => _toolBoxItems;

	internal GfxEdControl GfxEdControl => _gfxEdControl;

	public long[] SelectedElements
	{
		get
		{
			if (_cachedSelection == null)
			{
				LList<long> lList = new LList<long>();
				foreach (GfxCell cell in _gfxEdControl.Cells)
				{
					if (cell is SFCCell { Selected: not false } sFCCell)
					{
						long item = PositionHelper.CombinePosition(sFCCell.ItemId, 0);
						lList.Add(item);
					}
				}
				_cachedSelection = lList.ToArray();
			}
			return _cachedSelection;
		}
	}

	public event PropertyViewModelEventHandler ChangedProperties
	{
		[CompilerGenerated]
		add
		{
			//IL_0010: Unknown result type (might be due to invalid IL or missing references)
			//IL_0016: Expected O, but got Unknown
			PropertyViewModelEventHandler val = this.m_ChangedProperties;
			PropertyViewModelEventHandler val2;
			do
			{
				val2 = val;
				PropertyViewModelEventHandler value2 = (PropertyViewModelEventHandler)Delegate.Combine((Delegate)(object)val2, (Delegate)(object)value);
				val = Interlocked.CompareExchange(ref this.m_ChangedProperties, value2, val2);
			}
			while (val != val2);
		}
		[CompilerGenerated]
		remove
		{
			//IL_0010: Unknown result type (might be due to invalid IL or missing references)
			//IL_0016: Expected O, but got Unknown
			PropertyViewModelEventHandler val = this.m_ChangedProperties;
			PropertyViewModelEventHandler val2;
			do
			{
				val2 = val;
				PropertyViewModelEventHandler value2 = (PropertyViewModelEventHandler)Delegate.Remove((Delegate)(object)val2, (Delegate)(object)value);
				val = Interlocked.CompareExchange(ref this.m_ChangedProperties, value2, val2);
			}
			while (val != val2);
		}
	}

	public SFCEditor()
	{
		InitializeComponent();
		_adapter = new SFCGfxAdapter(_gfxEdControl, bPrintMode: false);
		_gfxEdControl.SelectionChanged += OnSelectionChanged;
		_ehTextChanged = OnTextChanged;
		_ehDblClick = OnCellDoubleClick;
		_propertyFactory = APEnvironment.CreatePropertyViewNodeItemFactory();
		MessageIndicationController = new MessageIndicationController(this);
	}

	public void Initialize(IEditor pouEditor, ISFCImplementationObjectProvider implSFCProvider)
	{
		if (pouEditor == null)
		{
			throw new ArgumentNullException("pouEditor");
		}
		if (implSFCProvider == null)
		{
			throw new ArgumentNullException("implSFCProvider");
		}
		_pouEditor = pouEditor;
		_implSFCProvider = implSFCProvider;
		_headerPanel.HeaderVisible = false;
		_headerPanel.ContentControl = _gfxEdControl;
		_headerPanel.Dock = DockStyle.Fill;
		base.Controls.Clear();
		base.Controls.Add(_headerPanel);
		_toolBoxItems = (IToolBoxItem[])(object)new IToolBoxItem[6] { s_stepToolBoxItem, s_transitionToolBoxItem, s_actionToolBoxItem, s_jumpToolBoxItem, s_macroToolBoxItem, s_branchToolBoxItem };
	}

	protected override void Dispose(bool disposing)
	{
		if (disposing && components != null)
		{
			components.Dispose();
		}
		base.Dispose(disposing);
	}

	protected override void OnLoad(EventArgs e)
	{
		base.OnLoad(e);
		_gfxEdControl.ZoomFactor = OptionsEditorView.GetZoomFactor(ObjectGuid);
	}

	protected override void OnHandleCreated(EventArgs e)
	{
		//IL_006d: Unknown result type (might be due to invalid IL or missing references)
		//IL_0077: Expected O, but got Unknown
		//IL_0025: Unknown result type (might be due to invalid IL or missing references)
		//IL_002f: Expected O, but got Unknown
		//IL_0035: Unknown result type (might be due to invalid IL or missing references)
		//IL_0041: Unknown result type (might be due to invalid IL or missing references)
		//IL_004b: Expected O, but got Unknown
		base.OnHandleCreated(e);
		if (_propertyView == null)
		{
			_propertyView = (IPropertyView)APEnvironment.Engine.Frame.OpenView(Common.GUID_PROPERTYVIEWFACTORY, (string)null);
			((IPropertyViewEx2)_propertyView).ChangedViewProperties += new PropertyViewModelEventHandler(OnPropertiesChanged);
		}
		APEnvironment.Engine.Frame.OpenView(Common.GUID_TOOLBOXVIEWFACTORY, (string)null);
		APEnvironment.OptionStorage.OptionChanged += new OptionEventHandler(OnOptionChanged);
		base.Enter += OnEditorEnter;
		_gfxEdControl.ZoomFactorChanged += OnZoomFactorChanged;
		MessageIndicationController.Initialize();
	}

	protected override void OnHandleDestroyed(EventArgs e)
	{
		//IL_0013: Unknown result type (might be due to invalid IL or missing references)
		//IL_001d: Expected O, but got Unknown
		//IL_002b: Unknown result type (might be due to invalid IL or missing references)
		//IL_0037: Unknown result type (might be due to invalid IL or missing references)
		//IL_0041: Expected O, but got Unknown
		base.OnHandleDestroyed(e);
		APEnvironment.OptionStorage.OptionChanged -= new OptionEventHandler(OnOptionChanged);
		if (_propertyView != null)
		{
			((IPropertyViewEx2)_propertyView).ChangedViewProperties -= new PropertyViewModelEventHandler(OnPropertiesChanged);
			IPropertyView propertyView = _propertyView;
			_propertyView = null;
			propertyView.UpdateModel();
		}
		base.Enter -= OnEditorEnter;
		_gfxEdControl.ZoomFactorChanged -= OnZoomFactorChanged;
		if (MessageIndicationController != null)
		{
			MessageIndicationController.Uninitialize();
		}
	}

	private void OnKeyDown(object sender, KeyEventArgs e)
	{
		if (sender != _gfxEdControl)
		{
			return;
		}
		switch (e.KeyData)
		{
		case Keys.Home | Keys.Control:
			if (((ISFCContainer)CurrentSegment).Count > 0)
			{
				_gfxEdControl.DeselectAll();
				ISFCElement element = (ISFCElement)(object)CurrentSegment.GetElement(0);
				GfxCell cell2 = _adapter.GetCell(((ISFCItem)element).Id);
				if (cell2 != null)
				{
					cell2.Selected = true;
					_gfxEdControl.FocusedCell = cell2;
					_gfxEdControl.EnsureVisible(cell2);
				}
			}
			break;
		case Keys.End | Keys.Control:
			if (((ISFCContainer)CurrentSegment).Count > 0)
			{
				_gfxEdControl.DeselectAll();
				SFCLastCell sFCLastCell = new SFCLastCell(_adapter);
				((ISFCElement)CurrentSegment.GetElement(((ISFCContainer)CurrentSegment).Count - 1)).Accept((ISFCElementVisitor)(object)sFCLastCell);
				GfxCell cell = sFCLastCell.Cell;
				if (cell != null)
				{
					cell.Selected = true;
					_gfxEdControl.FocusedCell = cell;
					_gfxEdControl.EnsureVisible(cell);
				}
			}
			break;
		case Keys.Return:
			if (_gfxEdControl.FocusedCell is SFCCell sender2)
			{
				OnCellDoubleClick(sender2, new EventArgs());
			}
			break;
		case Keys.Escape:
			if (_bHangingDropMode)
			{
				_adapter.HangingDropStartCell = null;
				_adapter.HangingDropStartPos = Pos.None;
				_adapter.HangingDropItem = null;
				_bHangingDropMode = false;
				_gfxEdControl.Invalidate();
			}
			break;
		}
	}

	public IPrintPainterEx CreatePrintPainter(long nPosition, int nLength)
	{
		//IL_000c: Unknown result type (might be due to invalid IL or missing references)
		//IL_0012: Expected O, but got Unknown
		ISFCImplementationObject implObj = (ISFCImplementationObject)((ICloneable)GetImplementationObject(bToModify: false)).Clone();
		IMetaObject objectToRead = GetObjectToRead();
		SFCGfxAdapter sFCGfxAdapter = new SFCGfxAdapter(new GfxEdControl(), bPrintMode: true);
		sFCGfxAdapter.SetObject(objectToRead.ProjectHandle, objectToRead.ObjectGuid, implObj);
		return (IPrintPainterEx)(object)new SFCPrintPainter(sFCGfxAdapter, this);
	}

	public IPropertyViewNode GetPropertyRootNode()
	{
		return null;
	}

	private void UpdatePropertyView()
	{
		if (!_bDisablePropertyUpdate && _propertyView != null)
		{
			_propertyView.UpdateModel();
		}
	}

	private void PropertiesChanged(PropertyViewModelEventArgs e)
	{
		if (this.ChangedProperties != null)
		{
			this.ChangedProperties.Invoke((object)this, e);
		}
	}

	private void OnPropertiesChanged(object sender, PropertyViewModelEventArgs e)
	{
		if (_pouEditor == null || _pouEditor != APEnvironment.Engine.Frame.EditorViewInFront)
		{
			return;
		}
		ISFCImplementationObject implementationObject = GetImplementationObject(bToModify: true);
		if (implementationObject == null)
		{
			UpdatePropertyView();
			return;
		}
		try
		{
			SetCompoundAction(new CompoundAction(this, bSelection: true, bSelectOnUndoRedoOnly: true));
			for (int i = 0; i < e.Nodes.Length; i++)
			{
				object tag = e.Nodes[i].Item.Tag;
				ISFCAttribute val = (ISFCAttribute)((tag is ISFCAttribute) ? tag : null);
				if (val == null)
				{
					continue;
				}
				if (val.AttributeId == Common.GUID_ATTRIBUTE_DUPLICATION)
				{
					ToggleDuplicationMode();
				}
				else
				{
					if (!(val.Value.Value != e.Values[i].ToString()))
					{
						continue;
					}
					string text = e.Values[i].ToString();
					ISFCElement element = _adapter.Implementation.GetElement(((ISFCItem)val).IdParent);
					if (element is ISFCStep)
					{
						CheckInternalStepActions((ISFCStep)(object)((element is ISFCStep) ? element : null), out var _, out var bStepHasEmbeddedAction);
						if (bStepHasEmbeddedAction)
						{
							ProcessStepNameChanged((ISFCStep)(object)((element is ISFCStep) ? element : null), text);
						}
					}
					PerformAction(new ChangeAttributeAction(this, ((ISFCItem)val).Id, text, bSelection: false, bSuppressFirstSelectionOnly: true));
					IAutoDeclare[] adResults = Autodeclare(implementationObject, val, text);
					RefactorTextFromAutoDeclare(text, val, adResults);
				}
			}
		}
		finally
		{
			SetCompoundAction(null);
			UpdatePropertyView();
		}
	}

	private IPropertyViewNode GetPropertyRootNode(ISFCImplementationObject impl, ISFCElement element)
	{
		//IL_0027: Unknown result type (might be due to invalid IL or missing references)
		//IL_002c: Unknown result type (might be due to invalid IL or missing references)
		//IL_00c5: Unknown result type (might be due to invalid IL or missing references)
		//IL_00d9: Unknown result type (might be due to invalid IL or missing references)
		//IL_00de: Unknown result type (might be due to invalid IL or missing references)
		//IL_00e3: Unknown result type (might be due to invalid IL or missing references)
		//IL_017e: Unknown result type (might be due to invalid IL or missing references)
		//IL_0180: Unknown result type (might be due to invalid IL or missing references)
		ISFCAttribute[] attributes = ((ISFCAttributeContainer)element).Attributes;
		IPropertyViewItem item = _propertyFactory.CreatePropertyViewItem();
		IPropertyViewNode val = _propertyFactory.CreatePropertyViewNode();
		if (val is IPropertyViewNode4)
		{
			IPropertyViewNode4 val2 = (IPropertyViewNode4)val;
			val2.AdditionalFlag |= 1;
		}
		val.Item = item;
		LDictionary<Guid, IPropertyViewNode> lDictionary = new LDictionary<Guid, IPropertyViewNode>();
		ISFCAttribute[] array = attributes;
		foreach (ISFCAttribute val3 in array)
		{
			ISFCAttributeDescription attributeDescription = impl.GetAttributeDescription(val3.AttributeId);
			if (attributeDescription != null && !attributeDescription.Hidden)
			{
				InsertCategoryNodes(impl, val, lDictionary, attributeDescription);
				IPropertyViewNode val4 = val;
				string stCategory = null;
				if (attributeDescription.ParentCategory != Guid.Empty && lDictionary.TryGetValue(attributeDescription.ParentCategory, out var value))
				{
					val4 = value;
					stCategory = impl.GetCategory(attributeDescription.ParentCategory).Identifier;
				}
				PropertyViewAccess access = (PropertyViewAccess)2;
				if (attributeDescription.ReadOnly || IsOnline())
				{
					access = (PropertyViewAccess)1;
				}
				PropertyViewType propertyType = GetPropertyType(impl, val3);
				object propertyData = GetPropertyData(val3.Value);
				IPropertyViewObjectWrapper propertyObjectWrapper = GetPropertyObjectWrapper(val3.Value);
				string text = attributeDescription.Title;
				if (_adapter.DebugMode)
				{
					text = text + " [" + ((ISFCItem)val3).Id.ToString("d") + " (" + ((ISFCItem)val3).IdParent.ToString("d") + ")]";
				}
				IPropertyViewNode val5 = CreatePropertyNode(impl, text, attributeDescription.Description, stCategory, access, propertyType, propertyData, propertyObjectWrapper, val3, element);
				if (val5 != null)
				{
					_propertyNodes.Add(((ISFCItem)val3).Id, val5);
					val4.AppendChild(val5);
				}
			}
		}
		return val;
	}

	private static IPropertyViewObjectWrapper GetPropertyObjectWrapper(IGenericValue attributevalue)
	{
		if (attributevalue is IEnumValue)
		{
			IEnumValue val = (IEnumValue)(object)((attributevalue is IEnumValue) ? attributevalue : null);
			string[] array = new string[((IEnumValueBase)val).Count];
			for (int i = 0; i < ((IEnumValueBase)val).Count; i++)
			{
				array[i] = ((IEnumValueBase)val).GetDisplayIdentifierAt(i);
			}
			return (IPropertyViewObjectWrapper)(object)new EnumPropertyWrapper(array)
			{
				StandardObject = ((IEnumValueBase)val).GetDisplayIdentifier(val.LongValue)
			};
		}
		return null;
	}

	private static object GetPropertyData(IGenericValue attributevalue)
	{
		//IL_0009: Unknown result type (might be due to invalid IL or missing references)
		if (attributevalue is IBoolValue)
		{
			return ((IBoolValue)attributevalue).TypedValue;
		}
		return attributevalue.Value;
	}

	private static PropertyViewType GetPropertyType(ISFCImplementationObject impl, ISFCAttribute attribute)
	{
		if (Common.GetInputAssistentCategories(impl, (ISFCItem)(object)attribute) == null)
		{
			if (!(attribute.Value is IBoolValue))
			{
				if (!(attribute.Value is IEnumValue))
				{
					ISFCAttributeDescription attributeDescription = impl.GetAttributeDescription(attribute.AttributeId);
					ISFCAttributeDescription3 val = (ISFCAttributeDescription3)(object)((attributeDescription is ISFCAttributeDescription3) ? attributeDescription : null);
					if (val != null && val.MultiLineEdit)
					{
						return (PropertyViewType)21;
					}
					return (PropertyViewType)13;
				}
				return (PropertyViewType)14;
			}
			return (PropertyViewType)1;
		}
		return (PropertyViewType)19;
	}

	private void InsertCategoryNodes(ISFCImplementationObject impl, IPropertyViewNode parent, LDictionary<Guid, IPropertyViewNode> dictCategories, ISFCAttributeDescription desc)
	{
		ISFCAttributeCategory category = impl.GetCategory(desc.ParentCategory);
		InsertCategoryNodes(impl, parent, dictCategories, category);
	}

	private IPropertyViewNode InsertCategoryNodes(ISFCImplementationObject impl, IPropertyViewNode parent, LDictionary<Guid, IPropertyViewNode> dictCategories, ISFCAttributeCategory category)
	{
		if (!dictCategories.TryGetValue(category.Id, out var value))
		{
			value = CreatePropertyNode(impl, category.Title, category.Description, null, (PropertyViewAccess)1, (PropertyViewType)18, null, null, category, null);
			dictCategories[category.Id] = value;
			if (category.ParentCategory != Guid.Empty)
			{
				ISFCAttributeCategory category2 = impl.GetCategory(category.ParentCategory);
				parent = InsertCategoryNodes(impl, parent, dictCategories, category2);
			}
			parent.AppendChild(value);
		}
		return value;
	}

	private IPropertyViewNode CreatePropertyNode(ISFCImplementationObject impl, string stName, string stDesc, string stCategory, PropertyViewAccess access, PropertyViewType type, object dataObject, IPropertyViewObjectWrapper wrapper, object tag, ISFCElement sfcElement)
	{
		//IL_006b: Unknown result type (might be due to invalid IL or missing references)
		//IL_0073: Unknown result type (might be due to invalid IL or missing references)
		//IL_007b: Unknown result type (might be due to invalid IL or missing references)
		//IL_0082: Invalid comparison between Unknown and I4
		//IL_03d3: Unknown result type (might be due to invalid IL or missing references)
		//IL_03d8: Unknown result type (might be due to invalid IL or missing references)
		//IL_0359: Unknown result type (might be due to invalid IL or missing references)
		//IL_035e: Unknown result type (might be due to invalid IL or missing references)
		//IL_0383: Unknown result type (might be due to invalid IL or missing references)
		//IL_0396: Expected I4, but got Unknown
		if (stName == null)
		{
			stName = string.Empty;
		}
		if (stDesc == null)
		{
			stDesc = string.Empty;
		}
		if (stCategory == null)
		{
			stCategory = string.Empty;
		}
		if (dataObject == null)
		{
			dataObject = string.Empty;
		}
		IPropertyViewItem val = _propertyFactory.CreatePropertyViewItem();
		Debug.Assert(val != null);
		IPropertyViewNode val2 = _propertyFactory.CreatePropertyViewNode();
		Debug.Assert(val2 != null);
		val.Name = stName;
		val.Description = stDesc;
		val.Category = stCategory;
		val.Access = access;
		val.Type = type;
		if ((int)val.Type == 19)
		{
			val.EditorFactory = (IPropertyViewEditorFactory)(object)new InputAssistantTextBoxEditorFactory(Common.GetInputAssistentCategories(impl, (ISFCItem)((tag is ISFCItem) ? tag : null)), IsOnline(), _pouEditor.ProjectHandle, _pouEditor.ObjectGuid);
		}
		val.DataObject = dataObject;
		val.ObjectWrapper = wrapper;
		val.Tag = tag;
		if (sfcElement is ISFCStep)
		{
			ISFCAttribute val3 = (ISFCAttribute)((tag is ISFCAttribute) ? tag : null);
			if (val3 != null)
			{
				if (val3.AttributeId == Common.GUID_ATTRIBUTE_DUPLICATION)
				{
					ISFCStep val4 = (ISFCStep)(object)((sfcElement is ISFCStep) ? sfcElement : null);
					IMetaObjectStub actionSubObject = Common.GetActionSubObject(ProjectHandle, ObjectGuid, val4.MainAction);
					IMetaObjectStub actionSubObject2 = Common.GetActionSubObject(ProjectHandle, ObjectGuid, val4.EntryAction);
					IMetaObjectStub actionSubObject3 = Common.GetActionSubObject(ProjectHandle, ObjectGuid, val4.ExitAction);
					if (actionSubObject == null && actionSubObject2 == null && actionSubObject3 == null)
					{
						return null;
					}
					if (ObjectOfElementIsEmbedded(sfcElement))
					{
						val.DataObject = true;
					}
					else
					{
						val.DataObject = false;
					}
				}
				else if (val3.AttributeId == Common.GUID_ATTRIBUTE_MAINACTION || val3.AttributeId == Common.GUID_ATTRIBUTE_ENTRYACTION || val3.AttributeId == Common.GUID_ATTRIBUTE_EXITACTION)
				{
					IMetaObjectStub actionSubObject4 = Common.GetActionSubObject(ProjectHandle, ObjectGuid, val3);
					if (actionSubObject4 != null && Common.IsActionObjectEmbedded(actionSubObject4))
					{
						val.RendererGuid = EmbeddedObjectPropertyViewRenderer.Guid;
						val.RendererFactory = (IPropertyViewRendererFactory)(object)new EmbeddedObjectPropertyViewRendererFactory();
						val.EditorFactory = (IPropertyViewEditorFactory)(object)new InputAssistantTextBoxEditorFactory(null, bReadOnly: true, _pouEditor.ProjectHandle, _pouEditor.ObjectGuid);
					}
				}
			}
		}
		else if (sfcElement is ISFCTransition)
		{
			ISFCAttribute val5 = (ISFCAttribute)((tag is ISFCAttribute) ? tag : null);
			if (val5.AttributeId == Common.GUID_ATTRIBUTE_DUPLICATION)
			{
				ISFCTransition val6 = (ISFCTransition)(object)((sfcElement is ISFCTransition) ? sfcElement : null);
				if (Common.GetTransitionSubObject(ProjectHandle, ObjectGuid, ((ISFCElement)val6).Name) == null)
				{
					return null;
				}
				if (ObjectOfElementIsEmbedded(sfcElement))
				{
					val.DataObject = true;
				}
				else
				{
					val.DataObject = false;
				}
			}
			else if (val5.AttributeId == Common.GUID_ATTRIBUTE_NAME)
			{
				IMetaObjectStub transitionSubObject = Common.GetTransitionSubObject(ProjectHandle, ObjectGuid, val5);
				if (transitionSubObject != null && Common.IsTransitionObjectEmbedded(transitionSubObject))
				{
					val.RendererGuid = EmbeddedObjectPropertyViewRenderer.Guid;
					val.RendererFactory = (IPropertyViewRendererFactory)(object)new EmbeddedObjectPropertyViewRendererFactory();
					val.EditorFactory = (IPropertyViewEditorFactory)(object)new InputAssistantTextBoxEditorFactory(null, bReadOnly: true, _pouEditor.ProjectHandle, _pouEditor.ObjectGuid);
				}
			}
			else if (val5.AttributeId == Common.GUID_ATTRIBUTE_MONITORING)
			{
				ISFCTransition val7 = (ISFCTransition)(object)((sfcElement is ISFCTransition) ? sfcElement : null);
				IMetaObjectStub transitionSubObject2 = Common.GetTransitionSubObject(ProjectHandle, ObjectGuid, ((ISFCElement)val7).Name);
				if (transitionSubObject2 == null)
				{
					return null;
				}
				TransitionMonitoringType val8 = Common.MonitoringType(transitionSubObject2);
				val.EditorFactory = (IPropertyViewEditorFactory)(object)new InputAssistantTextBoxEditorFactory(null, bReadOnly: true, _pouEditor.ProjectHandle, _pouEditor.ObjectGuid);
				switch ((int)val8)
				{
				case 0:
					wrapper.StandardObject = 0;
					break;
				case 1:
					wrapper.StandardObject = 1;
					break;
				case 2:
					wrapper.StandardObject = 2;
					break;
				}
			}
		}
		val2.Item = val;
		if (val2 is IPropertyViewNode4)
		{
			IPropertyViewNode4 val9 = (IPropertyViewNode4)val2;
			val9.AdditionalFlag |= 1;
		}
		return val2;
	}

	private void InitializeComponent()
	{
		this.components = new System.ComponentModel.Container();
		System.ComponentModel.ComponentResourceManager componentResourceManager = new System.ComponentModel.ComponentResourceManager(typeof(_3S.CoDeSys.SFCEditor.SFCEditor));
		this._gfxEdControl = new _3S.CoDeSys.Controls.Controls.GfxEdControl();
		this._toolTip = new System.Windows.Forms.ToolTip(this.components);
		this._timer = new System.Windows.Forms.Timer(this.components);
		base.SuspendLayout();
		this._gfxEdControl.AllowDrop = true;
		componentResourceManager.ApplyResources(this._gfxEdControl, "_gfxEdControl");
		this._gfxEdControl.AutoUpdateCanvasSize = true;
		this._gfxEdControl.BackColor = System.Drawing.SystemColors.Window;
		this._gfxEdControl.CanvasSize = new System.Drawing.Size(32, 32);
		this._gfxEdControl.CellSelectionHandler = null;
		this._gfxEdControl.CenterPoint = new System.Drawing.Point(148, 144);
		this._gfxEdControl.DanglingCellsArea = null;
		this._gfxEdControl.FocusedCell = null;
		this._gfxEdControl.MinimumCanvasSize = new System.Drawing.Size(0, 0);
		this._gfxEdControl.MouseTool = _3S.CoDeSys.Controls.Controls.MouseTool.Pointer;
		this._gfxEdControl.Name = "_gfxEdControl";
		this._gfxEdControl.NeighborCellHandler = null;
		this._gfxEdControl.ZoomButtonVisible = true;
		this._gfxEdControl.ZoomFactor = 1f;
		this._gfxEdControl.DragDrop += new System.Windows.Forms.DragEventHandler(OnDragDrop);
		this._gfxEdControl.DragEnter += new System.Windows.Forms.DragEventHandler(OnDragEnter);
		this._gfxEdControl.DragOver += new System.Windows.Forms.DragEventHandler(OnDragOver);
		this._gfxEdControl.DragLeave += new System.EventHandler(OnDragLeave);
		this._gfxEdControl.KeyDown += new System.Windows.Forms.KeyEventHandler(OnKeyDown);
		this._gfxEdControl.MouseDown += new System.Windows.Forms.MouseEventHandler(OnControlMouseDown);
		this._gfxEdControl.MouseLeave += new System.EventHandler(OnMouseLeave);
		this._gfxEdControl.MouseMove += new System.Windows.Forms.MouseEventHandler(OnControlMouseMove);
		this._gfxEdControl.MouseWheel += new System.Windows.Forms.MouseEventHandler(OnMouseWheel);
		this._timer.Enabled = true;
		this._timer.Interval = 200;
		this._timer.Tick += new System.EventHandler(_timer_Tick);
		base.Controls.Add(this._gfxEdControl);
		base.Name = "SFCEditor";
		componentResourceManager.ApplyResources(this, "$this");
		base.KeyUp += new System.Windows.Forms.KeyEventHandler(OnKeyDown);
		base.ResumeLayout(false);
	}

	public IMetaObject GetObjectToRead()
	{
		if (_pouEditor == null)
		{
			throw new InvalidOperationException("This instance has not been initialized yet.");
		}
		return _pouEditor.GetObjectToRead();
	}

	public void Reload()
	{
		ISFCImplementationObject implementationObject = GetImplementationObject(bToModify: false);
		if (implementationObject != null)
		{
			_lCurrentSegment = ((ISFCItem)implementationObject.Root).Id;
		}
		else
		{
			_lCurrentSegment = implementationObject.IDVOID;
		}
		RefreshEditorContent(bReset: true);
	}

	public void SetObject(int nProjectHandle, Guid objectGuid)
	{
	}

	public void Save(bool bCommit)
	{
		_adapter.Save(bCommit);
	}

	private void SaveItself(bool bCommit)
	{
		_pouEditor.Save(bCommit);
	}

	public void GetSelection(out long nPosition, out int nLength)
	{
		nPosition = -1L;
		nLength = 0;
		if (_gfxEdControl.FocusedCell != null)
		{
			SFCCell sFCCell = _gfxEdControl.FocusedCell as SFCCell;
			if (sFCCell is SFCTextCell)
			{
				SFCTextCell sFCTextCell = sFCCell as SFCTextCell;
				nPosition = PositionHelper.CombinePosition(sFCTextCell.ItemId, (short)(sFCTextCell.SelectionStart & 0x7FFF));
				nLength = sFCTextCell.SelectionLength;
			}
			else if (sFCCell is SFCStepCell)
			{
				SFCStepCell sFCStepCell = sFCCell as SFCStepCell;
				if (sFCStepCell.MainAction)
				{
					ISFCItem item = sFCStepCell.Item;
					ISFCStep val = (ISFCStep)(object)((item is ISFCStep) ? item : null);
					Debug.Assert(val != null);
					nPosition = PositionHelper.CombinePosition(((ISFCItem)val.MainAction).Id, 0);
					nLength = 0;
				}
				else
				{
					nPosition = PositionHelper.CombinePosition(sFCCell.ItemId, 0);
					nLength = 0;
				}
			}
			else if (sFCCell != null)
			{
				nPosition = PositionHelper.CombinePosition(sFCCell.ItemId, 0);
				nLength = 0;
			}
			return;
		}
		IPropertyView propertyView = _propertyView;
		IPropertyViewEx3 val2 = (IPropertyViewEx3)(object)((propertyView is IPropertyViewEx3) ? propertyView : null);
		if (val2 == null)
		{
			return;
		}
		IPropertyViewNode[] selectedNodes = val2.GetSelectedNodes();
		if (selectedNodes.Length != 0)
		{
			object tag = selectedNodes[0].Item.Tag;
			ISFCAttribute val3 = (ISFCAttribute)((tag is ISFCAttribute) ? tag : null);
			if (val3 != null)
			{
				long editPositionOffset = val2.GetEditPositionOffset(selectedNodes[0], 1);
				int nOffset = 0;
				ControlPositionHelper.SplitPosition(editPositionOffset, out nOffset, out nLength);
				nPosition = PositionHelper.CombinePosition(((ISFCItem)val3).Id, (short)nOffset);
			}
		}
	}

	public void Select(long nPosition, int nLength)
	{
		PositionHelper.SplitPosition(nPosition, out var nPositionId, out var nPositionOffset);
		ISFCImplementationObject implementationObject = GetImplementationObject(bToModify: false);
		ISFCElement element = implementationObject.GetElement(nPositionId);
		GfxCell gfxCell = null;
		IPropertyViewEx3 val = null;
		if (element == null)
		{
			return;
		}
		try
		{
			BeginUpdate();
			DeselectAll();
			ISFCSegment parentEditorSegment = GetParentEditorSegment(implementationObject, element);
			if (parentEditorSegment != null && ((ISFCItem)parentEditorSegment).Id != ((ISFCItem)CurrentSegment).Id)
			{
				DisplaySegment(implementationObject, ((ISFCItem)parentEditorSegment).Id);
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
			if (((ISFCItem)element).Id != nPositionId)
			{
				IPropertyView obj = AssurePropertyViewShown();
				val = (IPropertyViewEx3)(object)((obj is IPropertyViewEx3) ? obj : null);
			}
		}
		finally
		{
			if (gfxCell != null)
			{
				_gfxEdControl.EnsureVisible(gfxCell);
				_gfxEdControl.Focus();
			}
			EndUpdate();
			if (val != null)
			{
				Focus();
				val.CheckEditorViewInFront();
				if (_propertyNodes.TryGetValue(nPositionId, out var value))
				{
					((IPropertyViewEx2)val).ChangeSelection((IPropertyViewNode[])(object)new IPropertyViewNode[1] { value });
					try
					{
						val.SetEditPositionOffset(value, 1, ControlPositionHelper.CombinePosition(nPositionOffset, nLength), false);
					}
					catch
					{
						((IPropertyViewEx2)val).ChangeSelection((IPropertyViewNode[])(object)new IPropertyViewNode[1] { value });
					}
				}
			}
		}
	}

	public void UnmarkAll(object tag)
	{
	}

	public void Mark(long nPosition, int nLength, object tag)
	{
	}

	public bool CanExecuteStandardCommand(Guid commandGuid)
	{
		if (GetImplementationObject(bToModify: false) != null)
		{
			if (!IsOnline())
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
			}
			if (commandGuid == Common.GUID_EDITCOPY)
			{
				return CanCopy;
			}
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
			Paste(bPasteAfter: false);
		}
		else if (commandGuid == Common.GUID_EDITDELETE)
		{
			Delete();
		}
		else if (commandGuid == Common.GUID_EDITSELECTALL)
		{
			SelectAll();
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

	internal bool IsOnline()
	{
		//IL_0001: Unknown result type (might be due to invalid IL or missing references)
		return OnlineState.OnlineApplication != Guid.Empty;
	}

	private void Undo()
	{
		if (CanUndo)
		{
			BeginUpdate();
			LList<long> ids = _undoMgr.Undo() as LList<long>;
			if (!SelectIds(GetImplementationObject(bToModify: false), ids))
			{
				UpdatePropertyView();
			}
			EndUpdate();
			MessageIndicationController.SetUpdateLanguageModelRequired();
		}
	}

	private void Redo()
	{
		if (CanRedo)
		{
			BeginUpdate();
			LList<long> ids = _undoMgr.Redo() as LList<long>;
			if (!SelectIds(GetImplementationObject(bToModify: false), ids))
			{
				UpdatePropertyView();
			}
			EndUpdate();
			MessageIndicationController.SetUpdateLanguageModelRequired();
		}
	}

	private void Delete()
	{
		if (!CanDelete)
		{
			return;
		}
		ISFCImplementationObject implementationObject = GetImplementationObject(bToModify: true);
		if (implementationObject == null)
		{
			return;
		}
		IEmbeddedObjectsReferenceCollector val = APEnvironment.CreateSFCEmbeddedObjectsReferenceCollector();
		val.Initialize(ProjectHandle, ObjectGuid, (ObjectsCollectorModes)31, true);
		((ISFCElement)implementationObject.Root).Accept((ISFCElementVisitor)(object)val);
		IList<ISFCObjectReference> references = val.References;
		GfxCellCollection selectedCells = _gfxEdControl.SelectedCells;
		if (selectedCells.Count <= 0)
		{
			return;
		}
		long num = GetId(implementationObject, _gfxEdControl.FocusedCell);
		if (num != implementationObject.IDVOID)
		{
			ISFCElement val2 = implementationObject.GetElement(num);
			num = implementationObject.IDVOID;
			if (val2 != null)
			{
				if (_gfxEdControl.FocusedCell is SFCInternalActionCell)
				{
					if (_adapter.GetCell(((ISFCItem)val2).Id) is SFCCell { Selected: not false })
					{
						val2 = GetSuccessorElement(implementationObject, val2);
					}
				}
				else
				{
					val2 = GetSuccessorElement(implementationObject, val2);
				}
				if (val2 != null)
				{
					num = ((ISFCItem)val2).Id;
				}
			}
		}
		try
		{
			SetCompoundAction(new CompoundAction(this, bSelection: true));
			foreach (GfxCell item in selectedCells)
			{
				long id = GetId(implementationObject, item);
				if (id == implementationObject.IDVOID)
				{
					continue;
				}
				if (item is SFCInternalActionCell)
				{
					if (implementationObject.GetElement(id) is ISFCStep)
					{
						PerformAction(new ChangeAttributeAction(this, id, "", bSelection: true));
					}
					continue;
				}
				ISFCElement element = implementationObject.GetElement(id);
				if (element != null && implementationObject.FindItem(((ISFCItem)element).IdParent) is ISFCContainer)
				{
					PerformAction(new RemoveElementAction(this, id, bSelection: true));
				}
			}
			SFCCleaner sFCCleaner = new SFCCleaner(this);
			((ISFCElement)CurrentSegment).Accept((ISFCElementVisitor)(object)sFCCleaner);
			IEmbeddedObjectsReferenceCollector val3 = APEnvironment.CreateSFCEmbeddedObjectsReferenceCollector();
			val3.Initialize(ProjectHandle, ObjectGuid, (ObjectsCollectorModes)31, true);
			((ISFCElement)implementationObject.Root).Accept((ISFCElementVisitor)(object)val3);
			IList<ISFCObjectReference> references2 = val3.References;
			ISFCObjectReference[] array = references.Except(references2, new RefNameComparer()).ToArray();
			foreach (ISFCObjectReference val4 in array)
			{
				IMetaObjectStub metaObjectStub = APEnvironment.ObjectMgr.GetMetaObjectStub(ProjectHandle, val4.ObjectGuid);
				if (metaObjectStub != null)
				{
					PerformAction(new RemoveEmbeddedObjectAction(this, -1L, metaObjectStub, bSelection: true));
				}
			}
			SFCInitStepHandler sFCInitStepHandler = new SFCInitStepHandler(this, SFCInitStepMode.Contains);
			((ISFCElement)implementationObject.Root).Accept((ISFCElementVisitor)(object)sFCInitStepHandler);
			if (!sFCInitStepHandler.ContainsInit)
			{
				sFCInitStepHandler = new SFCInitStepHandler(this, SFCInitStepMode.SetFirst);
				((ISFCElement)implementationObject.Root).Accept((ISFCElementVisitor)(object)sFCInitStepHandler);
			}
		}
		finally
		{
			SetCompoundAction(null);
		}
		SetFocusCell(implementationObject, num);
	}

	private void Cut()
	{
		if (Copy())
		{
			Delete();
		}
	}

	private bool Copy()
	{
		GfxCellCollection selectedCells = _gfxEdControl.SelectedCells;
		if (selectedCells.Count <= 0)
		{
			return false;
		}
		ISFCImplementationObject implementationObject = GetImplementationObject(bToModify: false);
		if (implementationObject == null)
		{
			return false;
		}
		bool bActionsOnly = true;
		bool bNoActions = true;
		GetSelectionInfo(implementationObject, selectedCells, out bActionsOnly, out bNoActions);
		if (!bActionsOnly && !bNoActions)
		{
			APEnvironment.Engine.MessageService.Warning(Strings.GetString("Editor.Warning.InconsistentCopySelection"));
			return false;
		}
		try
		{
			Cursor = Cursors.WaitCursor;
			ClipboardSelection clipboardSelection = GetClipboardSelection(implementationObject, selectedCells);
			IArchiveWriter obj = APEnvironment.CreateBinaryArchiveWriter();
			Debug.Assert(obj != null);
			MemoryStream memoryStream = new MemoryStream();
			obj.Initialize((Stream)memoryStream, Encoding.Unicode);
			obj.Save((IArchivable)(object)clipboardSelection);
			memoryStream.Close();
			byte[] buffer = memoryStream.GetBuffer();
			Clipboard.SetDataObject(new DataObject(clipboardSelection.DataId, buffer), copy: true);
		}
		finally
		{
			Cursor = Cursors.Default;
		}
		return true;
	}

	internal void Paste(bool bPasteAfter)
	{
		try
		{
			Cursor = Cursors.WaitCursor;
			IDataObject dataObject = Clipboard.GetDataObject();
			if (dataObject == null)
			{
				return;
			}
			bool flag = false;
			byte[] array = dataObject.GetData(Common.CLIPBOARDDATA_SFCSEGMENT) as byte[];
			if (array == null)
			{
				array = dataObject.GetData(Common.CLIPBOARDDATA_SFCACTIONLIST) as byte[];
				flag = true;
			}
			if (array == null || (_gfxEdControl.FocusedCell == null && CurrentSegment == null))
			{
				return;
			}
			ISFCImplementationObject implementationObject = GetImplementationObject(bToModify: false);
			if (implementationObject == null)
			{
				return;
			}
			long iDVOID = implementationObject.IDVOID;
			iDVOID = ((_gfxEdControl.FocusedCell == null) ? ((ISFCItem)CurrentSegment).Id : GetId(implementationObject, _gfxEdControl.FocusedCell));
			ISFCElement element = implementationObject.GetElement(iDVOID);
			if (flag)
			{
				if (!typeof(ISFCStep).IsAssignableFrom(((object)element).GetType()) && !typeof(ISFCActionAssociation).IsAssignableFrom(((object)element).GetType()))
				{
					APEnvironment.Engine.MessageService.Warning(Strings.GetString("Editor.Warning.InvalidPasteSelection"));
					return;
				}
			}
			else if (typeof(ISFCActionAssociation).IsAssignableFrom(((object)element).GetType()))
			{
				APEnvironment.Engine.MessageService.Warning(Strings.GetString("Editor.Warning.InvalidPasteSelection"));
				return;
			}
			implementationObject = GetImplementationObject(bToModify: true);
			element = implementationObject.GetElement(iDVOID);
			if (implementationObject == null)
			{
				return;
			}
			try
			{
				SetCompoundAction(new CompoundAction(this, bSelection: true));
				MemoryStream memoryStream = new MemoryStream(array);
				IArchiveReader obj = APEnvironment.CreateBinaryArchiveReader();
				Debug.Assert(obj != null);
				obj.Initialize((Stream)memoryStream);
				ClipboardSelection clipboardSelection = obj.Load() as ClipboardSelection;
				if (flag)
				{
					ISFCStep val = null;
					int num = 0;
					if (typeof(ISFCActionAssociation).IsAssignableFrom(((object)element).GetType()))
					{
						ISFCElement element2 = implementationObject.GetElement(((ISFCItem)element).IdParent);
						val = (ISFCStep)(object)((element2 is ISFCStep) ? element2 : null);
						num = ((ISFCContainer)val).Find(element);
						if (num < 0)
						{
							num = 0;
						}
					}
					else if (typeof(ISFCStep).IsAssignableFrom(((object)element).GetType()))
					{
						val = (ISFCStep)(object)((element is ISFCStep) ? element : null);
						num = val.ActionCount;
					}
					if (val != null)
					{
						ISFCElement[] elements = clipboardSelection.Elements;
						if (bPasteAfter && num < val.ActionCount)
						{
							num++;
						}
						ISFCElement[] array2 = elements;
						foreach (ISFCElement element3 in array2)
						{
							PerformAction(new InsertElementAction(this, ((ISFCItem)val).Id, num, element3, bSelection: true));
							num++;
						}
					}
					return;
				}
				ISFCElement[] elements2 = clipboardSelection.Elements;
				Debug.Assert(elements2.Length == 1);
				ISFCElement obj2 = elements2[0];
				ISFCSegment val2 = (ISFCSegment)(object)((obj2 is ISFCSegment) ? obj2 : null);
				Debug.Assert(val2 != null);
				IMetaObjectStub pOUObject = Common.GetPOUObject(implementationObject);
				SFCEmbeddedObjectsDeserializer sFCEmbeddedObjectsDeserializer = new SFCEmbeddedObjectsDeserializer(ProjectHandle, pOUObject.ObjectGuid, this);
				((ISFCElement)val2).Accept((ISFCElementVisitor)(object)sFCEmbeddedObjectsDeserializer);
				if (clipboardSelection.UnselectedBranch && typeof(ISFCBranch).IsAssignableFrom(((object)element).GetType()))
				{
					ISFCSegmentElement element4 = val2.GetElement(0);
					ISFCBranch val3 = (ISFCBranch)(object)((element4 is ISFCBranch) ? element4 : null);
					if (val3 == null)
					{
						return;
					}
					for (int num2 = val3.SegmentCount - 1; num2 >= 0; num2--)
					{
						ISFCSegment element5 = ElementFactory.CreateSegment();
						long idParent = PerformAction(new InsertElementAction(this, ((ISFCItem)element).Id, 0, (ISFCElement)(object)element5, bSelection: false));
						for (int num3 = val3.GetSegment(num2).ElementCount - 1; num3 >= 0; num3--)
						{
							PerformAction(new InsertElementAction(this, idParent, 0, (ISFCElement)(object)val3.GetSegment(num2).GetElement(num3), bSelection: true));
						}
					}
					return;
				}
				ISFCContainer val4 = (ISFCContainer)(object)CurrentSegment;
				int num4 = val4.Count;
				if (((ISFCItem)element).Id != ((ISFCItem)val4).Id)
				{
					ISFCElement element6 = implementationObject.GetElement(((ISFCItem)element).IdParent);
					val4 = (ISFCContainer)(object)((element6 is ISFCContainer) ? element6 : null);
					num4 = val4.Find(element);
					if (num4 < 0)
					{
						num4 = val4.Count;
					}
				}
				if (val4 != null)
				{
					if (bPasteAfter && num4 < val4.Count)
					{
						num4++;
					}
					for (int num5 = val2.ElementCount - 1; num5 >= 0; num5--)
					{
						PerformAction(new InsertElementAction(this, ((ISFCItem)val4).Id, num4, (ISFCElement)(object)val2.GetElement(num5), bSelection: true));
					}
				}
			}
			finally
			{
				SetCompoundAction(null);
			}
		}
		finally
		{
			Cursor = Cursors.Default;
		}
	}

	public void SelectAll()
	{
		try
		{
			BeginUpdate();
			foreach (GfxCell cell in _gfxEdControl.Cells)
			{
				cell.Selected = true;
			}
			if (_gfxEdControl.FocusedCell == null && _gfxEdControl.SelectedCells.Count > 0)
			{
				_gfxEdControl.FocusedCell = _gfxEdControl.Cells[0];
				_gfxEdControl.EnsureVisible(_gfxEdControl.FocusedCell);
			}
		}
		finally
		{
			EndUpdate();
		}
	}

	public void DeselectAll()
	{
		_gfxEdControl.DeselectAll();
	}

	public int ComparePositions(long nPosition1, long nPosition2)
	{
		return (int)(nPosition1 - nPosition2);
	}

	public IMetaObject GetObjectToModify()
	{
		return _pouEditor.GetObjectToModify();
	}

	private ISFCImplementationObject GetNeutralImplementationObject()
	{
		if (_implSFCProvider == null || !_bLocalizationActive)
		{
			return null;
		}
		try
		{
			IMetaObject objectToRead = APEnvironment.ObjectMgr.GetObjectToRead(ProjectHandle, ObjectGuid);
			if (objectToRead != null)
			{
				return _implSFCProvider.GetSFCImplementationObject(objectToRead.Object);
			}
			return null;
		}
		catch
		{
		}
		return null;
	}

	internal ISFCImplementationObject GetImplementationObject(bool bToModify)
	{
		IMetaObject val = null;
		if (_bLocalizationActive)
		{
			if (bToModify)
			{
				return null;
			}
			val = _localizedObject;
		}
		else if (bToModify)
		{
			if (_onlineState.OnlineApplication == Guid.Empty)
			{
				val = GetObjectToModify();
			}
		}
		else
		{
			val = GetObjectToRead();
		}
		if (val != null)
		{
			ISFCImplementationObject sFCImplementationObject = _implSFCProvider.GetSFCImplementationObject(val.Object);
			_adapter.SetObject(val.ProjectHandle, val.ObjectGuid, sFCImplementationObject);
			return sFCImplementationObject;
		}
		return null;
	}

	public bool InsertBranchEnabledNoCheck(bool bAfter)
	{
		if (_gfxEdControl.SelectedCells.Count <= 0)
		{
			return false;
		}
		if (_gfxEdControl.FocusedCell != null && !IsOnline())
		{
			ISFCImplementationObject implementationObject = GetImplementationObject(bToModify: false);
			if (implementationObject != null)
			{
				if (GetId(implementationObject, _gfxEdControl.FocusedCell) == implementationObject.IDVOID)
				{
					return false;
				}
				return true;
			}
		}
		return false;
	}

	public bool InsertBranchEnabled(bool bAfter)
	{
		if (_bHangingDropMode)
		{
			return false;
		}
		return InsertBranchEnabledNoCheck(bAfter);
	}

	public void InsertBranch(bool bRight)
	{
		GfxCellCollection selectedCells = _gfxEdControl.SelectedCells;
		if (selectedCells.Count <= 0)
		{
			return;
		}
		ISFCImplementationObject implementationObject = GetImplementationObject(bToModify: true);
		if (implementationObject == null)
		{
			return;
		}
		int nStart = -1;
		int nEnd = -1;
		ISFCContainer compoundSelection = GetCompoundSelection(implementationObject, selectedCells, out nStart, out nEnd, bNoActions: true);
		if (compoundSelection == null)
		{
			return;
		}
		ISFCSegment element = ElementFactory.CreateSegment();
		ISFCBranch fatherBranch = GetFatherBranch(implementationObject, compoundSelection, ref nStart, ref nEnd);
		int num = nStart;
		if (bRight)
		{
			num = nEnd;
		}
		try
		{
			SetCompoundAction(new CompoundAction(this, bSelection: true));
			ISFCBranch val2;
			if (fatherBranch == null)
			{
				ISFCSegment val = (ISFCSegment)(object)((compoundSelection is ISFCSegment) ? compoundSelection : null);
				if (val == null)
				{
					throw new InvalidOperationException("Internal state corrupted");
				}
				val2 = ElementFactory.CreateBranch();
				SFCDefaultIdentifierCreator sFCDefaultIdentifierCreator = new SFCDefaultIdentifierCreator(DefaultIdentifierType.Branch);
				sFCDefaultIdentifierCreator.Suffix = ((((IEmbeddedObject)implementationObject).OwnerObject is IActionObject) ? ("_" + ((IEmbeddedObject)implementationObject).OwnerObject.MetaObject.Name) : string.Empty);
				((ISFCElement)RootSegment).Accept((ISFCElementVisitor)(object)sFCDefaultIdentifierCreator);
				((ISFCElement)val2).Name.Value.Value = sFCDefaultIdentifierCreator.DefaultIdentifier;
				ISFCElement element2 = (ISFCElement)(object)val.GetElement(nStart);
				if (element2 is ISFCMacro || element2 is ISFCStep || element2 is ISFCJump)
				{
					val2.Parallel = true;
				}
				ISFCSegment element3 = ElementFactory.CreateSegment();
				long num2 = PerformAction(new InsertElementAction(this, ((ISFCItem)val).Id, nStart, (ISFCElement)(object)val2, bSelection: false));
				long idParent = PerformAction(new InsertElementAction(this, num2, 0, (ISFCElement)(object)element3, bSelection: false));
				nStart++;
				nEnd++;
				for (int num3 = nEnd; num3 >= nStart; num3--)
				{
					ISFCSegmentElement element4 = val.GetElement(num3);
					PerformAction(new RemoveElementAction(this, ((ISFCItem)element4).Id, bSelection: false));
					PerformAction(new InsertElementAction(this, idParent, 0, (ISFCElement)(object)element4, bSelection: false));
				}
				ISFCElement element5 = implementationObject.GetElement(num2);
				val2 = (ISFCBranch)(object)((element5 is ISFCBranch) ? element5 : null);
				Debug.Assert(val2 != null);
				num = 0;
			}
			else
			{
				val2 = fatherBranch;
			}
			if (bRight)
			{
				num++;
			}
			long idParent2 = PerformAction(new InsertElementAction(this, ((ISFCItem)val2).Id, num, (ISFCElement)(object)element, bSelection: false));
			ISFCStep val3 = ElementFactory.CreateStep();
			SFCDefaultIdentifierCreator sFCDefaultIdentifierCreator2 = new SFCDefaultIdentifierCreator(DefaultIdentifierType.Step);
			sFCDefaultIdentifierCreator2.Suffix = ((((IEmbeddedObject)implementationObject).OwnerObject is IActionObject) ? ("_" + ((IEmbeddedObject)implementationObject).OwnerObject.MetaObject.Name) : string.Empty);
			((ISFCElement)RootSegment).Accept((ISFCElementVisitor)(object)sFCDefaultIdentifierCreator2);
			((ISFCElement)val3).Name.Value.Value = sFCDefaultIdentifierCreator2.DefaultIdentifier;
			if (val2.Parallel)
			{
				PerformAction(new InsertElementAction(this, idParent2, 0, (ISFCElement)(object)val3, bSelection: true));
				return;
			}
			SFCDefaultIdentifierCreator sFCDefaultIdentifierCreator3 = new SFCDefaultIdentifierCreator(DefaultIdentifierType.Transition);
			sFCDefaultIdentifierCreator3.Suffix = ((((IEmbeddedObject)implementationObject).OwnerObject is IActionObject) ? ("_" + ((IEmbeddedObject)implementationObject).OwnerObject.MetaObject.Name) : string.Empty);
			((ISFCElement)RootSegment).Accept((ISFCElementVisitor)(object)sFCDefaultIdentifierCreator3);
			int defaultIdentifierNumber = sFCDefaultIdentifierCreator3.DefaultIdentifierNumber;
			ISFCTransition val4 = ElementFactory.CreateTransition();
			((ISFCElement)val4).Name.Value.Value = sFCDefaultIdentifierCreator3.BuildDefaultIdentifier(defaultIdentifierNumber);
			defaultIdentifierNumber++;
			PerformAction(new InsertElementAction(this, idParent2, 0, (ISFCElement)(object)val4, bSelection: true));
			PerformAction(new InsertElementAction(this, idParent2, 1, (ISFCElement)(object)val3, bSelection: true));
			val4 = ElementFactory.CreateTransition();
			((ISFCElement)val4).Name.Value.Value = sFCDefaultIdentifierCreator3.BuildDefaultIdentifier(defaultIdentifierNumber);
			PerformAction(new InsertElementAction(this, idParent2, 2, (ISFCElement)(object)val4, bSelection: true));
		}
		finally
		{
			SetCompoundAction(null);
		}
	}

	public bool InsertTransStepEnabled(bool bAfter)
	{
		if (_bHangingDropMode)
		{
			return false;
		}
		if (!IsOnline())
		{
			if (_gfxEdControl.FocusedCell != null)
			{
				ISFCImplementationObject implementationObject = GetImplementationObject(bToModify: false);
				if (implementationObject != null)
				{
					long id = GetId(implementationObject, _gfxEdControl.FocusedCell);
					if (id == implementationObject.IDVOID)
					{
						return false;
					}
					if (!(implementationObject.GetElement(id) is ISFCSegmentElement))
					{
						return false;
					}
					return true;
				}
			}
			else if (CurrentSegment != null && ((ISFCContainer)CurrentSegment).Count <= 0)
			{
				return true;
			}
		}
		return false;
	}

	public bool InsertTransEnabled(bool bAfter)
	{
		return InsertTransStepEnabled(bAfter);
	}

	public bool InsertStepEnabled(bool bAfter)
	{
		return InsertTransStepEnabled(bAfter);
	}

	public void InsertTransStep(bool bAfter)
	{
		if (_gfxEdControl.FocusedCell == null && (CurrentSegment == null || ((ISFCContainer)CurrentSegment).Count > 0))
		{
			return;
		}
		ISFCImplementationObject implementationObject = GetImplementationObject(bToModify: true);
		if (implementationObject == null)
		{
			return;
		}
		long num = implementationObject.IDVOID;
		if (_gfxEdControl.FocusedCell != null)
		{
			num = GetId(implementationObject, _gfxEdControl.FocusedCell);
		}
		SFCInitStepHandler sFCInitStepHandler = new SFCInitStepHandler(this, SFCInitStepMode.Contains);
		((ISFCElement)implementationObject.Root).Accept((ISFCElementVisitor)(object)sFCInitStepHandler);
		bool containsInit = sFCInitStepHandler.ContainsInit;
		SFCDefaultIdentifierCreator sFCDefaultIdentifierCreator = new SFCDefaultIdentifierCreator(DefaultIdentifierType.Step);
		sFCDefaultIdentifierCreator.Suffix = ((((IEmbeddedObject)implementationObject).OwnerObject is IActionObject) ? ("_" + ((IEmbeddedObject)implementationObject).OwnerObject.MetaObject.Name) : string.Empty);
		((ISFCElement)RootSegment).Accept((ISFCElementVisitor)(object)sFCDefaultIdentifierCreator);
		ISFCStep val = ElementFactory.CreateStep();
		((ISFCElement)val).Name.Value.Value = sFCDefaultIdentifierCreator.DefaultIdentifier;
		SFCDefaultIdentifierCreator sFCDefaultIdentifierCreator2 = new SFCDefaultIdentifierCreator(DefaultIdentifierType.Transition);
		sFCDefaultIdentifierCreator2.Suffix = ((((IEmbeddedObject)implementationObject).OwnerObject is IActionObject) ? ("_" + ((IEmbeddedObject)implementationObject).OwnerObject.MetaObject.Name) : string.Empty);
		((ISFCElement)RootSegment).Accept((ISFCElementVisitor)(object)sFCDefaultIdentifierCreator2);
		ISFCTransition val2 = ElementFactory.CreateTransition();
		((ISFCElement)val2).Name.Value.Value = sFCDefaultIdentifierCreator2.DefaultIdentifier;
		ISFCElement element = implementationObject.GetElement(num);
		ISFCSegmentElement val3 = (ISFCSegmentElement)(object)((element is ISFCSegmentElement) ? element : null);
		ISFCSegment val4 = null;
		if (val3 != null)
		{
			ISFCItem obj = implementationObject.FindItem(((ISFCItem)val3).IdParent);
			val4 = (ISFCSegment)(object)((obj is ISFCSegment) ? obj : null);
		}
		else
		{
			bAfter = false;
			val4 = CurrentSegment;
		}
		if (val4 == null)
		{
			return;
		}
		int num2 = 0;
		if (val3 != null)
		{
			num2 = ((ISFCContainer)val4).Find((ISFCElement)(object)val3);
		}
		if (num2 < 0)
		{
			return;
		}
		try
		{
			SetCompoundAction(new CompoundAction(this, bSelection: true));
			if (bAfter)
			{
				num2++;
			}
			long iDVOID = implementationObject.IDVOID;
			if (val3 == null || val3 is ISFCMacro || val3 is ISFCStep || val3 is ISFCJump || (val3 is ISFCBranch && ((ISFCBranch)((val3 is ISFCBranch) ? val3 : null)).Parallel))
			{
				if (bAfter)
				{
					PerformAction(new InsertElementAction(this, ((ISFCItem)val4).Id, num2, (ISFCElement)(object)val2, bSelection: true));
					iDVOID = PerformAction(new InsertElementAction(this, ((ISFCItem)val4).Id, num2 + 1, (ISFCElement)(object)val, bSelection: true));
				}
				else
				{
					PerformAction(new InsertElementAction(this, ((ISFCItem)val4).Id, num2, (ISFCElement)(object)val2, bSelection: true));
					iDVOID = PerformAction(new InsertElementAction(this, ((ISFCItem)val4).Id, num2, (ISFCElement)(object)val, bSelection: true));
				}
			}
			else
			{
				if (!(val3 is ISFCTransition) && (!(val3 is ISFCBranch) || ((ISFCBranch)((val3 is ISFCBranch) ? val3 : null)).Parallel))
				{
					return;
				}
				if (bAfter)
				{
					iDVOID = PerformAction(new InsertElementAction(this, ((ISFCItem)val4).Id, num2, (ISFCElement)(object)val, bSelection: true));
					PerformAction(new InsertElementAction(this, ((ISFCItem)val4).Id, num2 + 1, (ISFCElement)(object)val2, bSelection: true));
				}
				else
				{
					iDVOID = PerformAction(new InsertElementAction(this, ((ISFCItem)val4).Id, num2, (ISFCElement)(object)val, bSelection: true));
					PerformAction(new InsertElementAction(this, ((ISFCItem)val4).Id, num2, (ISFCElement)(object)val2, bSelection: true));
				}
			}
			if (!containsInit && iDVOID != implementationObject.IDVOID)
			{
				sFCInitStepHandler = new SFCInitStepHandler(this, SFCInitStepMode.SetFirst);
				ISFCElement element2 = implementationObject.GetElement(iDVOID);
				if (element2 != null)
				{
					element2.Accept((ISFCElementVisitor)(object)sFCInitStepHandler);
				}
			}
		}
		finally
		{
			SetCompoundAction(null);
		}
	}

	public void InsertTrans(bool bAfter)
	{
		if (_gfxEdControl.FocusedCell == null && (CurrentSegment == null || ((ISFCContainer)CurrentSegment).Count > 0))
		{
			return;
		}
		ISFCImplementationObject implementationObject = GetImplementationObject(bToModify: true);
		if (implementationObject == null)
		{
			return;
		}
		long num = implementationObject.IDVOID;
		if (_gfxEdControl.FocusedCell != null)
		{
			num = GetId(implementationObject, _gfxEdControl.FocusedCell);
		}
		SFCDefaultIdentifierCreator sFCDefaultIdentifierCreator = new SFCDefaultIdentifierCreator(DefaultIdentifierType.Transition);
		sFCDefaultIdentifierCreator.Suffix = ((((IEmbeddedObject)implementationObject).OwnerObject is IActionObject) ? ("_" + ((IEmbeddedObject)implementationObject).OwnerObject.MetaObject.Name) : string.Empty);
		((ISFCElement)RootSegment).Accept((ISFCElementVisitor)(object)sFCDefaultIdentifierCreator);
		ISFCTransition val = ElementFactory.CreateTransition();
		((ISFCElement)val).Name.Value.Value = sFCDefaultIdentifierCreator.DefaultIdentifier;
		ISFCElement element = implementationObject.GetElement(num);
		ISFCSegmentElement val2 = (ISFCSegmentElement)(object)((element is ISFCSegmentElement) ? element : null);
		ISFCSegment val3 = null;
		if (val2 != null)
		{
			ISFCItem obj = implementationObject.FindItem(((ISFCItem)val2).IdParent);
			val3 = (ISFCSegment)(object)((obj is ISFCSegment) ? obj : null);
		}
		else
		{
			bAfter = false;
			val3 = CurrentSegment;
		}
		if (val3 == null)
		{
			return;
		}
		int num2 = 0;
		if (val2 != null)
		{
			num2 = ((ISFCContainer)val3).Find((ISFCElement)(object)val2);
		}
		if (num2 < 0)
		{
			return;
		}
		try
		{
			SetCompoundAction(new CompoundAction(this, bSelection: true));
			if (bAfter)
			{
				num2++;
			}
			PerformAction(new InsertElementAction(this, ((ISFCItem)val3).Id, num2, (ISFCElement)(object)val, bSelection: true));
		}
		finally
		{
			SetCompoundAction(null);
		}
	}

	public void InsertStep(bool bAfter)
	{
		if (_gfxEdControl.FocusedCell == null && (CurrentSegment == null || ((ISFCContainer)CurrentSegment).Count > 0))
		{
			return;
		}
		ISFCImplementationObject implementationObject = GetImplementationObject(bToModify: true);
		if (implementationObject == null)
		{
			return;
		}
		long num = implementationObject.IDVOID;
		if (_gfxEdControl.FocusedCell != null)
		{
			num = GetId(implementationObject, _gfxEdControl.FocusedCell);
		}
		SFCInitStepHandler sFCInitStepHandler = new SFCInitStepHandler(this, SFCInitStepMode.Contains);
		((ISFCElement)implementationObject.Root).Accept((ISFCElementVisitor)(object)sFCInitStepHandler);
		bool containsInit = sFCInitStepHandler.ContainsInit;
		SFCDefaultIdentifierCreator sFCDefaultIdentifierCreator = new SFCDefaultIdentifierCreator(DefaultIdentifierType.Step);
		sFCDefaultIdentifierCreator.Suffix = ((((IEmbeddedObject)implementationObject).OwnerObject is IActionObject) ? ("_" + ((IEmbeddedObject)implementationObject).OwnerObject.MetaObject.Name) : string.Empty);
		((ISFCElement)RootSegment).Accept((ISFCElementVisitor)(object)sFCDefaultIdentifierCreator);
		ISFCStep val = ElementFactory.CreateStep();
		((ISFCElement)val).Name.Value.Value = sFCDefaultIdentifierCreator.DefaultIdentifier;
		ISFCElement element = implementationObject.GetElement(num);
		ISFCSegmentElement val2 = (ISFCSegmentElement)(object)((element is ISFCSegmentElement) ? element : null);
		ISFCSegment val3 = null;
		if (val2 != null)
		{
			ISFCItem obj = implementationObject.FindItem(((ISFCItem)val2).IdParent);
			val3 = (ISFCSegment)(object)((obj is ISFCSegment) ? obj : null);
		}
		else
		{
			bAfter = false;
			val3 = CurrentSegment;
		}
		if (val3 == null)
		{
			return;
		}
		int num2 = 0;
		if (val2 != null)
		{
			num2 = ((ISFCContainer)val3).Find((ISFCElement)(object)val2);
		}
		if (num2 < 0)
		{
			return;
		}
		try
		{
			SetCompoundAction(new CompoundAction(this, bSelection: true));
			if (bAfter)
			{
				num2++;
			}
			long iDVOID = implementationObject.IDVOID;
			iDVOID = PerformAction(new InsertElementAction(this, ((ISFCItem)val3).Id, num2, (ISFCElement)(object)val, bSelection: true));
			if (!containsInit && iDVOID != implementationObject.IDVOID)
			{
				sFCInitStepHandler = new SFCInitStepHandler(this, SFCInitStepMode.SetFirst);
				ISFCElement element2 = implementationObject.GetElement(iDVOID);
				if (element2 != null)
				{
					element2.Accept((ISFCElementVisitor)(object)sFCInitStepHandler);
				}
			}
		}
		finally
		{
			SetCompoundAction(null);
		}
	}

	public bool InsertJumpEnabled(bool bAfter, bool bContextMenu = false)
	{
		if (_bHangingDropMode)
		{
			return false;
		}
		if (!IsOnline())
		{
			if (_gfxEdControl.FocusedCell != null)
			{
				ISFCImplementationObject implementationObject = GetImplementationObject(bToModify: false);
				if (implementationObject != null)
				{
					long id = GetId(implementationObject, _gfxEdControl.FocusedCell);
					if (id == implementationObject.IDVOID)
					{
						return false;
					}
					ISFCElement element = implementationObject.GetElement(id);
					if (!(element is ISFCSegmentElement))
					{
						return false;
					}
					if (bContextMenu)
					{
						if (bAfter)
						{
							if (element is ISFCTransition || (element is ISFCBranch && !((ISFCBranch)((element is ISFCBranch) ? element : null)).Parallel))
							{
								return true;
							}
							return false;
						}
						ISFCSegment val = null;
						ISFCItem obj = implementationObject.FindItem(((ISFCItem)element).IdParent);
						val = (ISFCSegment)(object)((obj is ISFCSegment) ? obj : null);
						if (val != null)
						{
							int num = 0;
							num = ((ISFCContainer)val).Find(element);
							if (num >= 1)
							{
								ISFCElement val2 = ((ISFCContainer)val).Get(num - 1);
								if (val2 is ISFCTransition || (val2 is ISFCBranch && !((ISFCBranch)((val2 is ISFCBranch) ? val2 : null)).Parallel))
								{
									return true;
								}
							}
							return false;
						}
					}
					return true;
				}
			}
			else if (CurrentSegment != null && ((ISFCContainer)CurrentSegment).Count <= 0)
			{
				return true;
			}
		}
		return false;
	}

	public void InsertJump(bool bAfter)
	{
		if (_gfxEdControl.FocusedCell == null && (CurrentSegment == null || ((ISFCContainer)CurrentSegment).Count > 0))
		{
			return;
		}
		ISFCImplementationObject implementationObject = GetImplementationObject(bToModify: true);
		if (implementationObject == null)
		{
			return;
		}
		long num = implementationObject.IDVOID;
		if (_gfxEdControl.FocusedCell != null)
		{
			num = GetId(implementationObject, _gfxEdControl.FocusedCell);
		}
		ISFCJump val = ElementFactory.CreateJump();
		((ISFCElement)val).Name.Value.Value = "Step";
		ISFCElement element = implementationObject.GetElement(num);
		ISFCSegmentElement val2 = (ISFCSegmentElement)(object)((element is ISFCSegmentElement) ? element : null);
		ISFCSegment val3 = null;
		val3 = (ISFCSegment)((val2 == null) ? ((object)CurrentSegment) : ((object)/*isinst with value type is only supported in some contexts*/));
		if (val3 == null)
		{
			return;
		}
		int num2 = 0;
		if (val2 != null)
		{
			num2 = ((ISFCContainer)val3).Find((ISFCElement)(object)val2);
		}
		if (num2 >= 0)
		{
			if (bAfter && val2 != null)
			{
				num2++;
			}
			PerformAction(new InsertElementAction(this, ((ISFCItem)val3).Id, num2, (ISFCElement)(object)val, bSelection: true));
		}
	}

	public bool InsertActionAssociationEnabled(bool bAfter)
	{
		if (_bHangingDropMode)
		{
			return false;
		}
		if (!IsOnline() && _gfxEdControl.FocusedCell != null)
		{
			ISFCImplementationObject implementationObject = GetImplementationObject(bToModify: false);
			if (implementationObject != null)
			{
				long id = GetId(implementationObject, _gfxEdControl.FocusedCell);
				if (id == implementationObject.IDVOID)
				{
					return false;
				}
				ISFCElement element = implementationObject.GetElement(id);
				if (element != null && (element is ISFCStep || element is ISFCActionAssociation))
				{
					return true;
				}
			}
		}
		return false;
	}

	public void InsertActionAssociation(bool bAfter)
	{
		if (_gfxEdControl.FocusedCell == null)
		{
			return;
		}
		ISFCImplementationObject implementationObject = GetImplementationObject(bToModify: true);
		if (implementationObject == null)
		{
			return;
		}
		long num = implementationObject.IDVOID;
		if (_gfxEdControl.FocusedCell != null)
		{
			num = GetId(implementationObject, _gfxEdControl.FocusedCell);
		}
		ISFCElement element = implementationObject.GetElement(num);
		if (element == null)
		{
			return;
		}
		ISFCActionAssociation val = ElementFactory.CreateActionAssociation();
		val.Qualifier.Value.Value = "N";
		if (element is ISFCStep)
		{
			ISFCStep val2 = (ISFCStep)(object)((element is ISFCStep) ? element : null);
			if (bAfter)
			{
				PerformAction(new InsertElementAction(this, ((ISFCItem)val2).Id, val2.ActionCount, (ISFCElement)(object)val, bSelection: true));
			}
			else
			{
				PerformAction(new InsertElementAction(this, ((ISFCItem)val2).Id, 0, (ISFCElement)(object)val, bSelection: true));
			}
		}
		else
		{
			if (!(element is ISFCActionAssociation))
			{
				return;
			}
			ISFCElement element2 = implementationObject.GetElement(((ISFCItem)element).IdParent);
			ISFCStep val3 = (ISFCStep)(object)((element2 is ISFCStep) ? element2 : null);
			if (val3 != null)
			{
				int num2 = ((ISFCContainer)val3).Find(element);
				if (num2 < 0 || bAfter)
				{
					num2++;
				}
				PerformAction(new InsertElementAction(this, ((ISFCItem)val3).Id, num2, (ISFCElement)(object)val, bSelection: true));
			}
		}
	}

	public bool InsertMacroEnabled(bool bAfter)
	{
		if (_bHangingDropMode)
		{
			return false;
		}
		if (!IsOnline())
		{
			if (_gfxEdControl.FocusedCell != null)
			{
				ISFCImplementationObject implementationObject = GetImplementationObject(bToModify: false);
				if (implementationObject != null)
				{
					long id = GetId(implementationObject, _gfxEdControl.FocusedCell);
					if (id == implementationObject.IDVOID)
					{
						return false;
					}
					if (!(implementationObject.GetElement(id) is ISFCSegmentElement))
					{
						return false;
					}
					return true;
				}
			}
			else if (CurrentSegment != null && ((ISFCContainer)CurrentSegment).Count <= 0)
			{
				return true;
			}
		}
		return false;
	}

	public void InsertMacro(bool bAfter)
	{
		if (_gfxEdControl.FocusedCell == null && (CurrentSegment == null || ((ISFCContainer)CurrentSegment).Count > 0))
		{
			return;
		}
		ISFCImplementationObject implementationObject = GetImplementationObject(bToModify: true);
		if (implementationObject == null)
		{
			return;
		}
		long num = implementationObject.IDVOID;
		if (_gfxEdControl.FocusedCell != null)
		{
			num = GetId(implementationObject, _gfxEdControl.FocusedCell);
		}
		SFCDefaultIdentifierCreator sFCDefaultIdentifierCreator = new SFCDefaultIdentifierCreator(DefaultIdentifierType.Macro);
		((ISFCElement)RootSegment).Accept((ISFCElementVisitor)(object)sFCDefaultIdentifierCreator);
		ISFCMacro val = ElementFactory.CreateMacro();
		((ISFCElement)val).Name.Value.Value = sFCDefaultIdentifierCreator.DefaultIdentifier;
		ISFCElement element = implementationObject.GetElement(num);
		ISFCSegmentElement val2 = (ISFCSegmentElement)(object)((element is ISFCSegmentElement) ? element : null);
		ISFCSegment val3 = null;
		val3 = (ISFCSegment)((val2 == null) ? ((object)CurrentSegment) : ((object)/*isinst with value type is only supported in some contexts*/));
		if (val3 == null)
		{
			return;
		}
		int num2 = 0;
		if (val2 != null)
		{
			num2 = ((ISFCContainer)val3).Find((ISFCElement)(object)val2);
		}
		if (num2 >= 0)
		{
			if (bAfter && val2 != null)
			{
				num2++;
			}
			PerformAction(new InsertElementAction(this, ((ISFCItem)val3).Id, num2, (ISFCElement)(object)val, bSelection: true));
		}
	}

	public bool ZoomMacroEnabled(bool bOut)
	{
		if (_bHangingDropMode)
		{
			return false;
		}
		if (bOut)
		{
			ISFCSegment rootSegment = RootSegment;
			ISFCSegment currentSegment = CurrentSegment;
			if (rootSegment != null && currentSegment != null)
			{
				return ((ISFCItem)rootSegment).Id != ((ISFCItem)currentSegment).Id;
			}
		}
		else if (_gfxEdControl.FocusedCell != null)
		{
			ISFCImplementationObject implementationObject = GetImplementationObject(bToModify: false);
			if (implementationObject != null)
			{
				long id = GetId(implementationObject, _gfxEdControl.FocusedCell);
				if (id == implementationObject.IDVOID)
				{
					return false;
				}
				return implementationObject.GetElement(id) is ISFCMacro;
			}
		}
		return false;
	}

	public void ZoomMacro(bool bOut)
	{
		ISFCImplementationObject implementationObject = GetImplementationObject(bToModify: false);
		if (implementationObject == null || _bHangingDropMode)
		{
			return;
		}
		ISFCSegment rootSegment = RootSegment;
		ISFCSegment currentSegment = CurrentSegment;
		_adapter.EndEdit(bCommit: true);
		if (bOut)
		{
			if (rootSegment == null || currentSegment == null || ((ISFCItem)rootSegment).Id == ((ISFCItem)currentSegment).Id)
			{
				return;
			}
			ISFCSegment val = FindParentEditorSegment(implementationObject, (ISFCElement)(object)currentSegment);
			if (val == null)
			{
				return;
			}
			ISFCElement element = implementationObject.GetElement(((ISFCItem)currentSegment).Id);
			ISFCMacro val2 = null;
			if (element != null)
			{
				ISFCElement element2 = implementationObject.GetElement(((ISFCItem)element).IdParent);
				val2 = (ISFCMacro)(object)((element2 is ISFCMacro) ? element2 : null);
			}
			DisplaySegment(implementationObject, ((ISFCItem)val).Id);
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
		}
		else
		{
			if (_gfxEdControl.FocusedCell == null)
			{
				return;
			}
			long id = GetId(implementationObject, _gfxEdControl.FocusedCell);
			if (id != implementationObject.IDVOID)
			{
				ISFCElement element3 = implementationObject.GetElement(id);
				ISFCMacro val3 = (ISFCMacro)(object)((element3 is ISFCMacro) ? element3 : null);
				if (val3 != null)
				{
					DisplaySegment(implementationObject, ((ISFCItem)val3.GetSegment()).Id);
				}
			}
		}
	}

	public bool BranchModeChecked(bool bParallel)
	{
		if (_gfxEdControl.FocusedCell != null)
		{
			ISFCImplementationObject implementationObject = GetImplementationObject(bToModify: false);
			if (implementationObject == null)
			{
				return false;
			}
			long id = GetId(implementationObject, _gfxEdControl.FocusedCell);
			if (id == implementationObject.IDVOID)
			{
				return false;
			}
			ISFCElement element = implementationObject.GetElement(id);
			ISFCBranch val = (ISFCBranch)(object)((element is ISFCBranch) ? element : null);
			if (val != null)
			{
				return bParallel ^ !val.Parallel;
			}
		}
		return false;
	}

	public bool BranchModeEnabled()
	{
		if (_bHangingDropMode)
		{
			return false;
		}
		if (!IsOnline() && _gfxEdControl.FocusedCell != null)
		{
			ISFCImplementationObject implementationObject = GetImplementationObject(bToModify: false);
			if (implementationObject == null)
			{
				return false;
			}
			long id = GetId(implementationObject, _gfxEdControl.FocusedCell);
			if (id == implementationObject.IDVOID)
			{
				return false;
			}
			return implementationObject.GetElement(id) is ISFCBranch;
		}
		return false;
	}

	public void SetBranchMode(bool bParallel)
	{
		if (_gfxEdControl.FocusedCell == null)
		{
			return;
		}
		ISFCImplementationObject implementationObject = GetImplementationObject(bToModify: false);
		if (implementationObject == null)
		{
			return;
		}
		long id = GetId(implementationObject, _gfxEdControl.FocusedCell);
		if (id != implementationObject.IDVOID)
		{
			ISFCElement element = implementationObject.GetElement(id);
			ISFCBranch val = (ISFCBranch)(object)((element is ISFCBranch) ? element : null);
			if (val != null && val.Parallel != bParallel)
			{
				ISFCAttribute attribute = ((ISFCAttributeContainer)val).GetAttribute(Common.GUID_ATTRIBUTE_PARALLEL);
				Debug.Assert(attribute != null);
				string stText = bParallel.ToString().ToUpperInvariant();
				PerformAction(new ChangeAttributeAction(this, ((ISFCItem)attribute).Id, stText, bSelection: true));
			}
		}
	}

	internal void ProcessHangingDrop(IToolBoxItem tbi, ISFCDropCell dropCell, Pos dropPosition)
	{
		if (_bHangingDropMode)
		{
			BeginUpdate();
			DeselectAll();
			GfxCell gfxCell = _adapter.HangingDropStartCell as GfxCell;
			GfxCell gfxCell2 = dropCell as GfxCell;
			try
			{
				if (gfxCell != null && gfxCell2 != null)
				{
					ISFCImplementationObject implementationObject = GetImplementationObject(bToModify: false);
					if (implementationObject != null)
					{
						LList<LList<long>> lList = new LList<LList<long>>(2);
						ISFCElement element = implementationObject.GetElement(GetId(implementationObject, gfxCell));
						ISFCElement element2 = implementationObject.GetElement(GetId(implementationObject, gfxCell2));
						if (element != null)
						{
							SFCRootPathCreator sFCRootPathCreator = new SFCRootPathCreator(implementationObject, bNoActions: true);
							element.Accept((ISFCElementVisitor)(object)sFCRootPathCreator);
							lList.Add(sFCRootPathCreator.RootPath);
						}
						if (element2 != null)
						{
							SFCRootPathCreator sFCRootPathCreator2 = new SFCRootPathCreator(implementationObject, bNoActions: true);
							element2.Accept((ISFCElementVisitor)(object)sFCRootPathCreator2);
							lList.Add(sFCRootPathCreator2.RootPath);
						}
						int youngestAncestor = GetYoungestAncestor(lList);
						if (youngestAncestor >= 0 && lList.Count > 0 && youngestAncestor <= lList[0].Count)
						{
							int num = youngestAncestor + 1;
							ISFCElement element3 = implementationObject.GetElement(lList[0][youngestAncestor]);
							ISFCContainer val = (ISFCContainer)(object)((element3 is ISFCContainer) ? element3 : null);
							if (val != null && num < lList[0].Count && num < lList[1].Count)
							{
								ISFCElement element4 = implementationObject.GetElement(lList[0][num]);
								ISFCElement element5 = implementationObject.GetElement(lList[1][num]);
								if (element4 != null && element5 != null)
								{
									int num2 = val.Find(element4);
									int num3 = val.Find(element5);
									if (num3 < num2)
									{
										if (_adapter.HangingDropStartPos == Pos.BeforeElement)
										{
											gfxCell = (_adapter.HangingDropStartCell as SFCCell).GetNeighborCell(GfxDirection.Up, bAlternative: false);
										}
									}
									else if (num3 != num2 && dropPosition == Pos.BeforeElement)
									{
										gfxCell2 = (dropCell as SFCCell).GetNeighborCell(GfxDirection.Up, bAlternative: false);
									}
									if (gfxCell2 != null)
									{
										_adapter.Control.SelectCell(gfxCell, bSelect: true);
										_adapter.Control.SelectCell(gfxCell2, bSelect: true);
										_adapter.Control.FocusedCell = gfxCell;
										if (_adapter.HangingDropItem is SFCBranchToolBoxItem && InsertBranchEnabledNoCheck(bAfter: true))
										{
											InsertBranch(bRight: true);
										}
									}
								}
							}
						}
					}
				}
			}
			finally
			{
				_bHangingDropMode = false;
				_adapter.HangingDropStartCell = null;
				_adapter.HangingDropStartPos = Pos.None;
				_adapter.HangingDropItem = null;
				EndUpdate();
			}
		}
		else
		{
			_bHangingDropMode = true;
			_adapter.HangingDropStartCell = dropCell;
			_adapter.HangingDropStartPos = dropPosition;
			_adapter.HangingDropItem = tbi;
		}
		_adapter.HoveredSpecialCell = null;
	}

	public bool InitStepChecked()
	{
		if (_gfxEdControl.FocusedCell != null)
		{
			ISFCImplementationObject implementationObject = GetImplementationObject(bToModify: false);
			if (implementationObject == null)
			{
				return false;
			}
			long id = GetId(implementationObject, _gfxEdControl.FocusedCell);
			if (id == implementationObject.IDVOID)
			{
				return false;
			}
			ISFCElement element = implementationObject.GetElement(id);
			ISFCStep val = (ISFCStep)(object)((element is ISFCStep) ? element : null);
			if (val != null)
			{
				return val.InitStep;
			}
		}
		return false;
	}

	public bool SetInitStepEnabled()
	{
		if (_bHangingDropMode)
		{
			return false;
		}
		if (!IsOnline() && _gfxEdControl.FocusedCell != null)
		{
			ISFCImplementationObject implementationObject = GetImplementationObject(bToModify: false);
			if (implementationObject == null)
			{
				return false;
			}
			long id = GetId(implementationObject, _gfxEdControl.FocusedCell);
			if (id == implementationObject.IDVOID)
			{
				return false;
			}
			return implementationObject.GetElement(id) is ISFCStep;
		}
		return false;
	}

	public void SetInitStep()
	{
		if (_gfxEdControl.FocusedCell == null)
		{
			return;
		}
		ISFCImplementationObject implementationObject = GetImplementationObject(bToModify: false);
		if (implementationObject == null)
		{
			return;
		}
		long id = GetId(implementationObject, _gfxEdControl.FocusedCell);
		if (id == implementationObject.IDVOID)
		{
			return;
		}
		ISFCElement element = implementationObject.GetElement(id);
		ISFCStep val = (ISFCStep)(object)((element is ISFCStep) ? element : null);
		if (val == null)
		{
			return;
		}
		if (val.InitStep)
		{
			SFCInitStepHandler sFCInitStepHandler = new SFCInitStepHandler(this, SFCInitStepMode.Contains, val);
			((ISFCElement)implementationObject.Root).Accept((ISFCElementVisitor)(object)sFCInitStepHandler);
			if (sFCInitStepHandler.ContainsInit)
			{
				implementationObject = GetImplementationObject(bToModify: true);
				if (implementationObject != null)
				{
					ISFCElement element2 = implementationObject.GetElement(id);
					val = (ISFCStep)(object)((element2 is ISFCStep) ? element2 : null);
					ISFCAttribute attribute = ((ISFCAttributeContainer)val).GetAttribute(Common.GUID_ATTRIBUTE_INITSTEP);
					Debug.Assert(attribute != null);
					PerformAction(new ChangeAttributeAction(this, ((ISFCItem)attribute).Id, false.ToString().ToUpperInvariant(), bSelection: true));
				}
			}
			return;
		}
		implementationObject = GetImplementationObject(bToModify: true);
		if (implementationObject == null)
		{
			return;
		}
		try
		{
			SetCompoundAction(new CompoundAction(this, bSelection: true));
			SFCInitStepHandler sFCInitStepHandler2 = new SFCInitStepHandler(this, SFCInitStepMode.Reset);
			((ISFCElement)implementationObject.Root).Accept((ISFCElementVisitor)(object)sFCInitStepHandler2);
			ISFCElement element3 = implementationObject.GetElement(id);
			val = (ISFCStep)(object)((element3 is ISFCStep) ? element3 : null);
			ISFCAttribute attribute2 = ((ISFCAttributeContainer)val).GetAttribute(Common.GUID_ATTRIBUTE_INITSTEP);
			Debug.Assert(attribute2 != null);
			PerformAction(new ChangeAttributeAction(this, ((ISFCItem)attribute2).Id, true.ToString().ToUpperInvariant(), bSelection: true));
		}
		finally
		{
			SetCompoundAction(null);
		}
	}

	public bool AddEntryExitActionEnabled(bool bExit)
	{
		if (_bHangingDropMode)
		{
			return false;
		}
		if (_onlineState.OnlineApplication != Guid.Empty)
		{
			return false;
		}
		if (_gfxEdControl.FocusedCell != null)
		{
			ISFCImplementationObject implementationObject = GetImplementationObject(bToModify: false);
			if (implementationObject == null)
			{
				return false;
			}
			long id = GetId(implementationObject, _gfxEdControl.FocusedCell);
			if (id == implementationObject.IDVOID)
			{
				return false;
			}
			return implementationObject.GetElement(id) is ISFCStep;
		}
		return false;
	}

	public void AddEntryExitAction(bool bExit)
	{
		if (_gfxEdControl.FocusedCell == null)
		{
			return;
		}
		ISFCImplementationObject implementationObject = GetImplementationObject(bToModify: false);
		if (implementationObject == null)
		{
			return;
		}
		long id = GetId(implementationObject, _gfxEdControl.FocusedCell);
		if (id == implementationObject.IDVOID)
		{
			return;
		}
		ISFCElement element = implementationObject.GetElement(id);
		ISFCStep val = (ISFCStep)(object)((element is ISFCStep) ? element : null);
		if (val == null)
		{
			return;
		}
		if (bExit)
		{
			if (_adapter.GetCell(((ISFCItem)val.ExitAction).Id) is SFCCell { LocalVisible: false } sFCCell)
			{
				ZoomOrCreateActionTransition(sFCCell, $"{((ISFCElement)val).Name.Value.Value.Trim()}_{Common.STEP_EXIT_ACTION_SUFFIX}");
			}
		}
		else if (_adapter.GetCell(((ISFCItem)val.EntryAction).Id) is SFCCell { LocalVisible: false } sFCCell2)
		{
			ZoomOrCreateActionTransition(sFCCell2, $"{((ISFCElement)val).Name.Value.Value.Trim()}_{Common.STEP_ENTRY_ACTION_SUFFIX}");
		}
	}

	public bool TransitionFilter(Type objectType)
	{
		return typeof(ITransitionObject).IsAssignableFrom(objectType);
	}

	public bool ActionFilter(Type objectType)
	{
		return typeof(IActionObject).IsAssignableFrom(objectType);
	}

	internal void ZoomOrCreateActionTransition(SFCCell cell, string stAction)
	{
		//IL_0030: Unknown result type (might be due to invalid IL or missing references)
		//IL_0037: Expected O, but got Unknown
		//IL_0089: Unknown result type (might be due to invalid IL or missing references)
		//IL_0090: Expected O, but got Unknown
		//IL_009f: Unknown result type (might be due to invalid IL or missing references)
		//IL_00a5: Expected O, but got Unknown
		//IL_00fc: Unknown result type (might be due to invalid IL or missing references)
		//IL_010e: Unknown result type (might be due to invalid IL or missing references)
		//IL_0114: Expected O, but got Unknown
		//IL_0075: Unknown result type (might be due to invalid IL or missing references)
		//IL_007b: Expected O, but got Unknown
		//IL_012b: Unknown result type (might be due to invalid IL or missing references)
		//IL_013d: Unknown result type (might be due to invalid IL or missing references)
		//IL_0143: Expected O, but got Unknown
		//IL_0277: Unknown result type (might be due to invalid IL or missing references)
		//IL_027f: Unknown result type (might be due to invalid IL or missing references)
		//IL_0286: Invalid comparison between Unknown and I4
		//IL_028c: Unknown result type (might be due to invalid IL or missing references)
		//IL_0293: Invalid comparison between Unknown and I4
		//IL_0349: Unknown result type (might be due to invalid IL or missing references)
		//IL_034f: Invalid comparison between Unknown and I4
		ISFCImplementationObject implementationObject = GetImplementationObject(bToModify: false);
		if (implementationObject == null)
		{
			return;
		}
		ISFCElement element = implementationObject.GetElement(cell.ItemId);
		if (element == null)
		{
			return;
		}
		ValidObjectTypeDelegate val = null;
		ISFCAttribute val2 = null;
		string text = null;
		ISFCStep val3 = null;
		if (cell is SFCInternalActionCell)
		{
			val3 = (ISFCStep)element;
			if ((cell as SFCInternalActionCell).Entry)
			{
				val2 = val3.EntryAction;
				text = Strings.GetString("AddObjectTitle.EntryAction");
			}
			else
			{
				val2 = val3.ExitAction;
				text = Strings.GetString("AddObjectTitle.ExitAction");
			}
			val = new ValidObjectTypeDelegate(ActionFilter);
		}
		else if (cell is SFCStepCell)
		{
			val3 = (ISFCStep)element;
			val2 = val3.MainAction;
			val = new ValidObjectTypeDelegate(ActionFilter);
			text = Strings.GetString("AddObjectTitle.Action");
			if (val2.Value.Value.Trim().Length == 0)
			{
				stAction = $"{element.Name.Value.Value.Trim()}_{Common.STEP_MAIN_ACTION_SUFFIX}";
			}
		}
		else if (cell is SFCTransitionCell)
		{
			val2 = ((ISFCElement)(ISFCTransition)element).Name;
			val = new ValidObjectTypeDelegate(TransitionFilter);
			text = Strings.GetString("AddObjectTitle.Transition");
		}
		else if (cell is SFCActionCell)
		{
			val2 = ((ISFCElement)(ISFCActionAssociation)element).Name;
			val = new ValidObjectTypeDelegate(ActionFilter);
			text = Strings.GetString("AddObjectTitle.Action");
		}
		if (val2 == null)
		{
			return;
		}
		bool flag = false;
		IMetaObjectStub pOUObject = Common.GetPOUObject(implementationObject);
		if (stAction == null)
		{
			stAction = val2.Value.Value.Trim();
			stAction = Common.GetExpressionText(stAction);
		}
		if (stAction.Length > 0)
		{
			if (val2.Value.Value.Trim().Length == 0)
			{
				string text2 = stAction;
				int num = 0;
				while (GetSubObject(implementationObject, pOUObject, text2) != null)
				{
					text2 = stAction + "_" + num.ToString("d");
					num++;
				}
				stAction = text2;
				flag = true;
			}
			else
			{
				IPreCompileContext precom = null;
				ISignature val4 = Common.FindSignature(ObjectGuid, out precom, bForceLoadLibraries: false);
				IIdentifierInfo[] array = null;
				if (val4 != null)
				{
					array = precom.GetIdentifierInfo(val4.ObjectGuid, stAction);
				}
				if (array != null && array.Length != 0 && array[0] != null)
				{
					IVariable variable = array[0].Variable;
					ISignature signature = array[0].Signature;
					if (variable != null && signature != null && !variable.HasAttribute("transition") && !variable.HasAttribute("property"))
					{
						return;
					}
				}
				IToken val5 = null;
				IScanner val6 = ((ILanguageModelManager)APEnvironment.LanguageModelMgr).CreateScanner(stAction, false, false, false, false);
				Debug.Assert(val6 != null);
				val6.GetNext(ref val5);
				flag = (int)val5.Type == 13 && (int)val6.GetNext(ref val5) == 21;
				IMetaObjectStub val7 = null;
				val7 = ((!flag) ? Common.GetTransitionSubObjectByName(ProjectHandle, ObjectGuid, stAction, bForceLoadLibraries: false) : GetSubObject(implementationObject, pOUObject, stAction));
				if (val7 != null)
				{
					APEnvironment.Engine.Frame.OpenEditorView(val7, Guid.Empty, (string)null);
					return;
				}
			}
		}
		if (_onlineState.OnlineApplication != Guid.Empty || !flag)
		{
			return;
		}
		bool flag2 = false;
		if (val3 != null)
		{
			if (!CheckInternalStepActions(val3, out var bStepHasAction, out var bStepHasEmbeddedAction))
			{
				switch (OptionsHelper.StepActionsDefaultInsertionMethod)
				{
				case 2:
				{
					AddStepActionChoiceControl addStepActionChoiceControl = new AddStepActionChoiceControl();
					if ((int)APEnvironment.MessageService.PromptWithCustomControls(Strings.GetString("Message.AskAddMethod"), (ICustomControlProvider)(object)addStepActionChoiceControl, (PromptChoice)1, (PromptResult)0, (EventHandler)null, (EventArgs)null, "AddNewStepAction", new object[0]) == 1)
					{
						return;
					}
					addStepActionChoiceControl.Data(out var bLink, out var bEmbedd, out var bSetAsDefault);
					flag2 = bEmbedd;
					if (bSetAsDefault)
					{
						OptionsHelper.StepActionsDefaultInsertionMethod = ((!bLink) ? 1 : 0);
					}
					break;
				}
				case 1:
					if (!bStepHasAction)
					{
						flag2 = true;
					}
					break;
				}
			}
			else if (bStepHasEmbeddedAction)
			{
				flag2 = true;
			}
		}
		if (flag2)
		{
			IMetaObject val8 = null;
			bool flag3 = false;
			stAction = Common.EMB_A + stAction;
			Guid guid = default(Guid);
			stAction = APEnvironment.ObjectMgr.GetUniqueName(ProjectHandle, pOUObject.ObjectGuid, pOUObject.Namespace, stAction, ref guid);
			try
			{
				SetCompoundAction(new CompoundAction(this, bSelection: true));
				AddEmbeddedActionDialog addEmbeddedActionDialog = new AddEmbeddedActionDialog();
				addEmbeddedActionDialog.Initialize(text);
				if (addEmbeddedActionDialog.ShowDialog((IWin32Window)APEnvironment.FrameForm) != DialogResult.OK)
				{
					return;
				}
				string[] array2 = addEmbeddedActionDialog.CreateBatchArguments();
				if (array2 != null)
				{
					IObject val9 = APEnvironment.ObjectMgr.ObjectFactoryManager.GetFactory(Common.GUID_ACTION_OBJECTFACTORY).Create(array2);
					Guid guid2 = APEnvironment.ObjectMgr.AddObject(pOUObject.ProjectHandle, pOUObject.ObjectGuid, Guid.NewGuid(), val9, stAction, -1);
					val8 = APEnvironment.ObjectMgr.GetObjectToModify(pOUObject.ProjectHandle, guid2);
					if (val8 != null)
					{
						IActionObjectDuplicationModeProperty val10 = APEnvironment.CreateEmbeddedActionProperty();
						val10.Deep = true;
						val8.AddProperty((IObjectProperty)(object)val10);
						flag3 = true;
					}
				}
				return;
			}
			finally
			{
				if (val8 != null)
				{
					APEnvironment.ObjectMgr.SetObject(val8, flag3, (object)null);
					if (val2.Value.Value != val8.Name)
					{
						PerformAction(new ChangeAttributeAction(this, ((ISFCItem)val2).Id, val8.Name, bSelection: true));
					}
					SetCompoundAction(null);
				}
			}
		}
		IAddObjectService val11 = APEnvironment.CreateAddObjectService();
		if (val11.Invoke(text, pOUObject.ObjectGuid, stAction, val, true) == DialogResult.OK && val11.ObjectGuid != Guid.Empty)
		{
			IMetaObjectStub metaObjectStub = APEnvironment.ObjectMgr.GetMetaObjectStub(pOUObject.ProjectHandle, val11.ObjectGuid);
			if (val2.Value.Value != metaObjectStub.Name)
			{
				PerformAction(new ChangeAttributeAction(this, ((ISFCItem)val2).Id, metaObjectStub.Name, bSelection: true));
			}
		}
	}

	internal IMetaObjectStub GetSubObject(ISFCImplementationObject impl, IMetaObjectStub parent, string stChild)
	{
		int projectHandle = ((IEmbeddedObject)impl).OwnerObject.MetaObject.ProjectHandle;
		Guid[] subObjectGuids = parent.SubObjectGuids;
		foreach (Guid guid in subObjectGuids)
		{
			IMetaObjectStub metaObjectStub = APEnvironment.ObjectMgr.GetMetaObjectStub(projectHandle, guid);
			if (string.Compare(metaObjectStub.Name, stChild, StringComparison.OrdinalIgnoreCase) == 0)
			{
				return metaObjectStub;
			}
		}
		return null;
	}

	internal long PerformAction(AbstractAction action)
	{
		if (_ca != null)
		{
			if (action != null)
			{
				_ca.AddAction(action);
				LList<long> lList = action.Redo(bUpdate: false);
				if (lList != null)
				{
					_selection.AddRange(lList);
				}
				return action.Id;
			}
			if (_ca.Count == 0)
			{
				action = _ca;
				_ca = null;
				_bDisablePropertyUpdate = false;
				EndUpdate();
				_selection.Clear();
				return action.Id;
			}
			bool num = !_ca.SelectOnUndoRedoOnly;
			action = _ca;
			_ca = null;
			LayoutCells();
			_bDisablePropertyUpdate = false;
			if (num && !SelectIds(GetImplementationObject(bToModify: false), _selection))
			{
				UpdatePropertyView();
			}
			EndUpdate();
			_selection.Clear();
		}
		else
		{
			try
			{
				BeginUpdate();
				if (action.Redo() is LList<long> ids)
				{
					SelectIds(GetImplementationObject(bToModify: false), ids);
				}
			}
			finally
			{
				EndUpdate();
			}
		}
		_undoMgr.AddAction((IUndoableAction)(object)action);
		return action.Id;
	}

	private void SetFocusCell(ISFCImplementationObject impl, long idFocus)
	{
		DeselectAll();
		if (idFocus != impl.IDVOID)
		{
			GfxCell cell = _adapter.GetCell(idFocus);
			if (cell != null)
			{
				cell.Selected = true;
				_gfxEdControl.FocusedCell = cell;
			}
		}
	}

	internal void BeginUpdate()
	{
		_adapter.BeginUpdate();
	}

	internal void EndUpdate()
	{
		_adapter.EndUpdate();
	}

	private IAutoDeclare[] Autodeclare(ISFCImplementationObject impl, ISFCAttribute attribute, string st)
	{
		//IL_005e: Unknown result type (might be due to invalid IL or missing references)
		//IL_0068: Unknown result type (might be due to invalid IL or missing references)
		//IL_006f: Invalid comparison between Unknown and I4
		//IL_0075: Unknown result type (might be due to invalid IL or missing references)
		//IL_007c: Invalid comparison between Unknown and I4
		ISFCElement element = impl.GetElement((ISFCItem)(object)attribute);
		IAutoDeclare[] result = null;
		if (SmartCodingOptionsHelper.EnableAutoDeclare && attribute.AttributeId.Equals(Common.GUID_ATTRIBUTE_NAME) && (element is ISFCTransition || element is ISFCActionAssociation))
		{
			IAutoDeclareService4 obj = APEnvironment.CreateAutoDeclareService();
			Debug.Assert(obj != null);
			IToken val = null;
			IScanner val2 = ((ILanguageModelManager)APEnvironment.LanguageModelMgr).CreateScanner(st, false, false, false, false);
			val2.GetNext(ref val);
			string text = null;
			if ((int)val.Type == 13 && (int)val2.GetNext(ref val) == 21)
			{
				text = "BOOL";
			}
			result = obj.Invoke2(Editor.ProjectHandle, Editor.ObjectGuid, st, false, text, (string)null);
		}
		return result;
	}

	private void OnControlMouseDown(object sender, MouseEventArgs e)
	{
		switch (e.Button)
		{
		case MouseButtons.Right:
			APEnvironment.Engine.Frame.DisplayContextMenu(Guid.Empty, (Guid[])null, (ContextMenuFilterCallback)null, (Control)_gfxEdControl, new Point(e.X, e.Y));
			break;
		case MouseButtons.Left:
		{
			if (!_bHangingDropMode)
			{
				break;
			}
			Point p = _gfxEdControl.PointToCanvas(new Point(e.X, e.Y));
			ISFCDropCell iSFCDropCell = _adapter.HoveredSpecialCell as ISFCDropCell;
			Debug.Assert(_adapter.HangingDropItem != null);
			if (iSFCDropCell != null)
			{
				Pos dropPosition = iSFCDropCell.GetDropPosition(_adapter.HangingDropItem, p);
				if (dropPosition != 0)
				{
					ProcessHangingDrop(_adapter.HangingDropItem, iSFCDropCell, dropPosition);
				}
			}
			break;
		}
		}
	}

	private void OnMouseLeave(object sender, EventArgs e)
	{
		_toolTip.Hide(_gfxEdControl);
		_toolTipRectangle = Rectangle.Empty;
		_currentMousePosition = Point.Empty;
	}

	private void OnControlMouseMove(object sender, MouseEventArgs e)
	{
		if (!_toolTipRectangle.IsEmpty && !_toolTipRectangle.Contains(e.X, e.Y + 22))
		{
			_toolTip.Hide(_gfxEdControl);
			_toolTipRectangle = Rectangle.Empty;
		}
		_currentMousePosition = new Point(e.X, e.Y);
		if (_bHangingDropMode)
		{
			_adapter.Control.Invalidate();
		}
	}

	private void OnTextChanged(object sender, GfxCellTextChangedEventArgs e)
	{
		if (!(sender is SFCTextCell sFCTextCell) || IsOnline())
		{
			return;
		}
		string text = sFCTextCell.Text;
		ISFCItem item = sFCTextCell.Item;
		if (item == null || !(item is ISFCAttribute))
		{
			return;
		}
		ISFCAttribute val = (ISFCAttribute)(object)((item is ISFCAttribute) ? item : null);
		if (!(val.Value.Value != text))
		{
			return;
		}
		try
		{
			ISFCImplementationObject implementationObject = GetImplementationObject(bToModify: true);
			SetCompoundAction(new CompoundAction(this, bSelection: true, bSelectOnUndoRedoOnly: true));
			if (implementationObject != null)
			{
				item = sFCTextCell.Item;
				val = (ISFCAttribute)(object)((item is ISFCAttribute) ? item : null);
				if (val != null)
				{
					ISFCElement element = _adapter.Implementation.GetElement(item.Id);
					if (element is ISFCStep)
					{
						CheckInternalStepActions((ISFCStep)(object)((element is ISFCStep) ? element : null), out var _, out var bStepHasEmbeddedAction);
						if (bStepHasEmbeddedAction)
						{
							ProcessStepNameChanged((ISFCStep)(object)((element is ISFCStep) ? element : null), text);
						}
					}
					PerformAction(new ChangeAttributeAction(this, ((ISFCItem)val).Id, text, bSelection: true));
					if (sFCTextCell is SFCLeftFatherTextCell)
					{
						string text2 = text.ToUpperInvariant().Trim();
						if (text2 == "FALSE" || text2 == "TRUE")
						{
							sFCTextCell.Attributes = _adapter.BooleanLiteral;
						}
						else if (!Common.CheckInvalidChars(text2))
						{
							sFCTextCell.Attributes = _adapter.ErrorTextAttrs;
							_gfxEdControl.InvalidateCell(sFCTextCell);
						}
						else
						{
							sFCTextCell.Attributes = _adapter.OperandTextAttrs;
						}
					}
					IAutoDeclare[] adResults = Autodeclare(implementationObject, val, text);
					text = RefactorTextFromAutoDeclare(text, val, adResults);
				}
			}
			else
			{
				sFCTextCell.Text = val.Value.Value;
				_gfxEdControl.InvalidateCell(sFCTextCell);
			}
			MessageIndicationController.SetUpdateLanguageModelRequired();
		}
		finally
		{
			SetCompoundAction(null);
			UpdatePropertyView();
		}
	}

	private void ProcessStepNameChanged(ISFCStep step, string stNewName)
	{
		//IL_00e2: Unknown result type (might be due to invalid IL or missing references)
		//IL_00e7: Unknown result type (might be due to invalid IL or missing references)
		//IL_00e9: Unknown result type (might be due to invalid IL or missing references)
		//IL_00fc: Expected I4, but got Unknown
		SaveItself(bCommit: true);
		IMetaObjectStub pOUObject = Common.GetPOUObject(ProjectHandle, ObjectGuid);
		ISFCObjectReference[] array = (from r in Common.FindActionAndTransitionReferences(ProjectHandle, ObjectGuid, (ObjectsCollectorModes)15)
			where r.OwnerObjectGuid == ObjectGuid && r.Step != null && ((ISFCItem)r.Step).Id == ((ISFCItem)step).Id
			select r).ToArray();
		foreach (ISFCObjectReference val in array)
		{
			if (val.OwnerObjectGuid == ObjectGuid && val.Step != null && ((ISFCItem)val.Step).Id == ((ISFCItem)step).Id)
			{
				Debug.Assert(val.ObjectGuid != Guid.Empty);
				IMetaObjectStub metaObjectStub = APEnvironment.ObjectMgr.GetMetaObjectStub(ProjectHandle, val.ObjectGuid);
				string arg = Common.MakeValidIdentifier(stNewName);
				string arg2 = string.Empty;
				SFCReferencedObjectType refType = val.RefType;
				switch ((int)refType)
				{
				case 0:
					arg2 = Common.STEP_MAIN_ACTION_SUFFIX;
					break;
				case 1:
					arg2 = Common.STEP_ENTRY_ACTION_SUFFIX;
					break;
				case 2:
					arg2 = Common.STEP_EXIT_ACTION_SUFFIX;
					break;
				}
				string text = $"{arg}_{arg2}";
				string text2 = Common.EMB_A + text;
				Guid empty = Guid.Empty;
				string uniqueName = APEnvironment.ObjectMgr.GetUniqueName(ProjectHandle, pOUObject.ObjectGuid, pOUObject.Namespace, text2, ref empty);
				PerformAction(new ChangeStepNameAction(this, ((ISFCItem)val.Attribute).Id, metaObjectStub, uniqueName, bSelection: false));
			}
		}
	}

	private string RefactorTextFromAutoDeclare(string st, ISFCAttribute attribute, IAutoDeclare[] adResults)
	{
		//IL_0016: Unknown result type (might be due to invalid IL or missing references)
		//IL_0029: Unknown result type (might be due to invalid IL or missing references)
		if (adResults != null)
		{
			foreach (IAutoDeclare val in adResults)
			{
				if (val is IAutoDeclare5 && !string.IsNullOrEmpty(((IAutoDeclare5)val).OriginalName))
				{
					st = st.Replace(((IAutoDeclare5)val).OriginalName, val.Name);
				}
			}
			PerformAction(new ChangeAttributeAction(this, ((ISFCItem)attribute).Id, st, bSelection: true));
		}
		return st;
	}

	private void OnCellDoubleClick(object sender, EventArgs e)
	{
		if (sender is SFCMacroCell)
		{
			ZoomMacro(bOut: false);
		}
		else if (sender is SFCInternalActionCell || sender is SFCActionCell || sender is SFCStepCell || sender is SFCTransitionCell)
		{
			ZoomOrCreateActionTransition(sender as SFCCell, null);
		}
	}

	private void OnOptionChanged(object sender, OptionEventArgs e)
	{
		if (e.OptionKey != null && (e.OptionKey.Name == OptionsHelper.SUB_KEY || e.OptionKey.Name == TextOptionsHelper.SUB_KEY || e.OptionKey.Name == WatchOptionsHelper.SUB_KEY || e.OptionKey.Name == TextOptionsHelper.SFC_SUB_KEY))
		{
			if (_adapter != null)
			{
				_adapter.UpdateProperties();
			}
			RefreshEditorContent(bReset: true);
		}
	}

	private void GetSelectionInfo(ISFCImplementationObject impl, GfxCellCollection cells, out bool bActionsOnly, out bool bNoActions)
	{
		bActionsOnly = true;
		bNoActions = true;
		foreach (GfxCell cell2 in cells)
		{
			ISFCElement element = impl.GetElement(GetId(impl, cell2));
			if (element != null)
			{
				if (typeof(ISFCActionAssociation).IsAssignableFrom(((object)element).GetType()))
				{
					GfxCell cell = _adapter.GetCell(((ISFCItem)element).IdParent);
					if (cell == null || !cell.Selected)
					{
						bNoActions = false;
					}
				}
				else
				{
					bActionsOnly = false;
				}
			}
			if (!bNoActions && !bActionsOnly)
			{
				break;
			}
		}
	}

	private ClipboardSelection GetClipboardSelection(ISFCImplementationObject impl, GfxCellCollection cells)
	{
		ClipboardSelection clipboardSelection = new ClipboardSelection(ProjectHandle, ObjectGuid);
		if (cells.Count > 0)
		{
			bool bActionsOnly = true;
			bool bNoActions = true;
			GetSelectionInfo(impl, cells, out bActionsOnly, out bNoActions);
			if (bActionsOnly)
			{
				bool flag = true;
				long num = -1L;
				LDictionary<long, ISFCElement> lDictionary = new LDictionary<long, ISFCElement>();
				foreach (GfxCell cell2 in cells)
				{
					ISFCElement element = impl.GetElement(GetId(impl, cell2));
					ISFCActionAssociation val = (ISFCActionAssociation)(object)((element is ISFCActionAssociation) ? element : null);
					Debug.Assert(val != null);
					lDictionary.Add(((ISFCItem)val).Id, (ISFCElement)(object)val);
					if (num == -1)
					{
						num = ((ISFCItem)val).IdParent;
					}
					else if (num != ((ISFCItem)val).IdParent)
					{
						flag = false;
						break;
					}
				}
				if (flag && num != -1)
				{
					ISFCElement element2 = impl.GetElement(num);
					ISFCStep val2 = (ISFCStep)(object)((element2 is ISFCStep) ? element2 : null);
					Debug.Assert(val2 != null);
					for (int i = 0; i < val2.ActionCount; i++)
					{
						long id = ((ISFCItem)val2.GetActionAssociation(i)).Id;
						ISFCElement value = null;
						if (lDictionary.TryGetValue(id, out value))
						{
							clipboardSelection.AddElement(value);
						}
					}
				}
				else
				{
					foreach (GfxCell cell3 in cells)
					{
						ISFCElement element3 = impl.GetElement(GetId(impl, cell3));
						if (element3 != null)
						{
							clipboardSelection.AddElement(element3);
						}
					}
				}
			}
			else if (bNoActions)
			{
				ISFCSegment val3 = CurrentSegment;
				if (_adapter.Control.Cells.Count > 200 && cells.Count < _adapter.Control.Cells.Count / 3)
				{
					LList<LList<long>> lList = new LList<LList<long>>(cells.Count);
					foreach (GfxCell cell4 in cells)
					{
						ISFCElement element4 = impl.GetElement(GetId(impl, cell4));
						if (element4 != null)
						{
							SFCRootPathCreator sFCRootPathCreator = new SFCRootPathCreator(impl, bNoActions: true);
							element4.Accept((ISFCElementVisitor)(object)sFCRootPathCreator);
							lList.Add(sFCRootPathCreator.RootPath);
						}
					}
					int youngestAncestor = GetYoungestAncestor(lList);
					if (youngestAncestor >= 0 && lList.Count > 0 && youngestAncestor < lList[0].Count)
					{
						ISFCElement element5 = impl.GetElement(lList[0][youngestAncestor]);
						if (element5 != null)
						{
							if (element5 is ISFCSegment)
							{
								val3 = (ISFCSegment)(object)((element5 is ISFCSegment) ? element5 : null);
							}
							else if (element5 is ISFCSegmentElement)
							{
								val3 = ElementFactory.CreateSegment();
								val3.AppendElement((ISFCSegmentElement)(object)((element5 is ISFCSegmentElement) ? element5 : null));
							}
						}
					}
				}
				object obj = ((ICloneable)val3).Clone();
				val3 = (ISFCSegment)((obj is ISFCSegment) ? obj : null);
				SFCRemoveUnselected sFCRemoveUnselected = new SFCRemoveUnselected(_adapter);
				((ISFCElement)val3).Accept((ISFCElementVisitor)(object)sFCRemoveUnselected);
				SFCCleaner sFCCleaner = new SFCCleaner(null);
				((ISFCElement)val3).Accept((ISFCElementVisitor)(object)sFCCleaner);
				clipboardSelection.AddElement((ISFCElement)(object)val3);
				if (val3.ElementCount == 1)
				{
					ISFCSegmentElement element6 = val3.GetElement(0);
					ISFCBranch val4 = (ISFCBranch)(object)((element6 is ISFCBranch) ? element6 : null);
					if (val4 != null)
					{
						GfxCell cell = _adapter.GetCell(((ISFCItem)val4).Id);
						clipboardSelection.UnselectedBranch = cell == null || !cell.Selected;
					}
				}
			}
		}
		return clipboardSelection;
	}

	private ISFCContainer GetCompoundSelection(ISFCImplementationObject impl, GfxCellCollection cells, out int nStart, out int nEnd, bool bNoActions)
	{
		nStart = -1;
		nEnd = -1;
		if (cells.Count <= 0)
		{
			return null;
		}
		LList<LList<long>> lList = new LList<LList<long>>(cells.Count);
		foreach (GfxCell cell in cells)
		{
			ISFCElement element = impl.GetElement(GetId(impl, cell));
			if (element != null)
			{
				SFCRootPathCreator sFCRootPathCreator = new SFCRootPathCreator(impl, bNoActions);
				element.Accept((ISFCElementVisitor)(object)sFCRootPathCreator);
				lList.Add(sFCRootPathCreator.RootPath);
			}
		}
		int youngestAncestor = GetYoungestAncestor(lList);
		if (youngestAncestor < 0 || lList.Count == 0 || youngestAncestor >= lList[0].Count)
		{
			return null;
		}
		int num = youngestAncestor + 1;
		ISFCElement element2 = impl.GetElement(lList[0][youngestAncestor]);
		ISFCContainer val = (ISFCContainer)(object)((element2 is ISFCContainer) ? element2 : null);
		if (val != null)
		{
			for (int i = 0; i < lList.Count; i++)
			{
				if (num >= lList[i].Count)
				{
					continue;
				}
				ISFCElement element3 = impl.GetElement(lList[i][num]);
				if (element3 == null)
				{
					continue;
				}
				int num2 = val.Find(element3);
				if (num2 >= 0)
				{
					if (nStart > num2 || nStart < 0)
					{
						nStart = num2;
					}
					if (nEnd < num2)
					{
						nEnd = num2;
					}
				}
			}
			return val;
		}
		return null;
	}

	private ISFCBranch GetFatherBranch(ISFCImplementationObject impl, ISFCContainer container, ref int nStart, ref int nEnd)
	{
		if (container is ISFCBranch)
		{
			return (ISFCBranch)(object)((container is ISFCBranch) ? container : null);
		}
		if (nStart == nEnd && nStart >= 0)
		{
			ISFCElement obj = container.Get(nStart);
			ISFCBranch val = (ISFCBranch)(object)((obj is ISFCBranch) ? obj : null);
			if (val != null)
			{
				nStart = 0;
				nEnd = val.SegmentCount - 1;
				return val;
			}
		}
		if (nStart == 0 && nEnd == container.Count - 1)
		{
			ISFCItem obj2 = impl.FindItem(((ISFCItem)container).IdParent);
			ISFCBranch val2 = (ISFCBranch)(object)((obj2 is ISFCBranch) ? obj2 : null);
			if (val2 != null)
			{
				nStart = (nEnd = ((ISFCContainer)val2).Find((ISFCElement)(object)container));
				return val2;
			}
		}
		return null;
	}

	private int GetYoungestAncestor(IList allrootpaths)
	{
		int num = 0;
		while (allrootpaths.Count > 0)
		{
			for (int i = 0; i < allrootpaths.Count; i++)
			{
				if (((IList)allrootpaths[0]).Count <= num + 1 || ((IList)allrootpaths[i]).Count <= num + 1)
				{
					return num - 1;
				}
				if ((long)((IList)allrootpaths[0])[num] != (long)((IList)allrootpaths[i])[num])
				{
					return num - 1;
				}
			}
			num++;
		}
		return -1;
	}

	private ISFCElement GetSuccessorElement(ISFCImplementationObject impl, ISFCElement element)
	{
		if (element != null)
		{
			ISFCElement element2 = impl.GetElement(((ISFCItem)element).IdParent);
			ISFCContainer val = (ISFCContainer)(object)((element2 is ISFCContainer) ? element2 : null);
			if (val != null)
			{
				int num = val.Find(element);
				if (num >= 0 && num < val.Count - 1)
				{
					return val.Get(num + 1);
				}
			}
		}
		return null;
	}

	private long GetId(ISFCImplementationObject impl, GfxCell cell)
	{
		long result = impl.IDVOID;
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

	private void DisplaySegment(ISFCImplementationObject impl, long idSegment)
	{
		_lCurrentSegment = idSegment;
		RefreshEditorContent(bReset: true);
		ISFCSegment rootSegment = RootSegment;
		ISFCSegment currentSegment = CurrentSegment;
		if (rootSegment != null && ((ISFCItem)rootSegment).Id != ((ISFCItem)currentSegment).Id)
		{
			_headerPanel.HeaderText = impl.GetElementPath((ISFCElement)(object)currentSegment, "", " -> ");
			_headerPanel.HeaderVisible = true;
		}
		else
		{
			_headerPanel.HeaderVisible = false;
		}
	}

	internal ISFCSegment GetParentEditorSegment(ISFCImplementationObject impl, ISFCElement element)
	{
		if (((ISFCItem)element).IdParent != impl.IDVOID)
		{
			for (ISFCElement element2 = impl.GetElement(((ISFCItem)element).IdParent); element2 != null; element2 = impl.GetElement(((ISFCItem)element2).IdParent))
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

	private ISFCSegment FindParentEditorSegment(ISFCImplementationObject impl, ISFCElement element)
	{
		if (((ISFCItem)element).IdParent != impl.IDVOID)
		{
			ISFCElement element2 = impl.GetElement(((ISFCItem)element).IdParent);
			ISFCMacro val = (ISFCMacro)(object)((element2 is ISFCMacro) ? element2 : null);
			if (val != null)
			{
				return GetParentEditorSegment(impl, (ISFCElement)(object)val);
			}
		}
		return RootSegment;
	}

	internal void RefreshEditorContent(bool bReset)
	{
		if (!APEnvironment.ObjectMgr.ExistsObject(_pouEditor.ProjectHandle, _pouEditor.ObjectGuid))
		{
			return;
		}
		try
		{
			BeginUpdate();
			if (bReset)
			{
				UpdateCells((ISFCElement)(object)CurrentSegment, bRemove: false, bReset: true);
			}
			LayoutCells();
		}
		finally
		{
			EndUpdate();
		}
	}

	internal void UpdateCells(ISFCElement element, bool bRemove, bool bReset)
	{
		bool bDisablePropertyUpdate = _bDisablePropertyUpdate;
		_bDisablePropertyUpdate = true;
		GetImplementationObject(bToModify: false);
		if (bRemove)
		{
			SFCCellRemover sFCCellRemover = new SFCCellRemover(_adapter);
			element.Accept((ISFCElementVisitor)(object)sFCCellRemover);
			foreach (SFCCell selectedCell in _gfxEdControl.SelectedCells)
			{
				if (selectedCell.Parent == null)
				{
					_gfxEdControl.SelectCell(selectedCell, bSelect: false);
				}
			}
		}
		else
		{
			SFCCellGenerator sFCCellGenerator = new SFCCellGenerator(_adapter, _ehTextChanged, _ehDblClick);
			if (bReset)
			{
				_adapter.ClearCells();
			}
			element.Accept((ISFCElementVisitor)(object)sFCCellGenerator);
		}
		_bDisablePropertyUpdate = bDisablePropertyUpdate;
		UpdatePropertyView();
	}

	internal void LayoutCells()
	{
		//IL_0033: Unknown result type (might be due to invalid IL or missing references)
		ISFCSegment currentSegment = CurrentSegment;
		ISFCImplementationObject implementationObject = GetImplementationObject(bToModify: false);
		bool bCalcActiveTransOnly = false;
		ISFCImplementationObject2 val = (ISFCImplementationObject2)(object)((implementationObject is ISFCImplementationObject2) ? implementationObject : null);
		if (val != null)
		{
			bCalcActiveTransOnly = val.CalcActiveTransOnly;
		}
		SFCCellLayouter sFCCellLayouter = new SFCCellLayouter(ProjectHandle, ObjectGuid, _adapter, OnlineState, currentSegment == RootSegment, bCalcActiveTransOnly, bReadOnly: false);
		if (currentSegment != null)
		{
			((ISFCElement)currentSegment).Accept((ISFCElementVisitor)(object)sFCCellLayouter);
		}
	}

	private bool SelectIds(ISFCImplementationObject impl, LList<long> ids)
	{
		if (ids != null)
		{
			GfxCell gfxCell = null;
			for (int i = 0; i < ids.Count; i++)
			{
				long num = ids[i];
				if (num == impl.IDVOID)
				{
					continue;
				}
				ISFCElement element = impl.GetElement(num);
				if (element != null)
				{
					ISFCSegment parentEditorSegment = GetParentEditorSegment(impl, element);
					if (parentEditorSegment != null && parentEditorSegment != CurrentSegment)
					{
						DisplaySegment(impl, ((ISFCItem)parentEditorSegment).Id);
					}
					DeselectAll();
					break;
				}
			}
			LList<GfxCell> lList = new LList<GfxCell>();
			for (int j = 0; j < ids.Count; j++)
			{
				long num2 = ids[j];
				if (num2 == impl.IDVOID)
				{
					continue;
				}
				GfxCell cell = _adapter.GetCell(num2);
				if (cell != null && cell.LocalVisible)
				{
					cell.Selected = true;
					gfxCell = cell;
					lList.Add(cell);
					continue;
				}
				ISFCElement element2 = impl.GetElement(num2);
				if (element2 != null)
				{
					cell = _adapter.GetCell(((ISFCItem)element2).Id);
					if (cell != null)
					{
						cell.Selected = true;
						gfxCell = cell;
						lList.Add(cell);
					}
				}
			}
			if (gfxCell != null)
			{
				_gfxEdControl.FocusedCell = gfxCell;
				_gfxEdControl.EnsureVisible(lList.ToArray());
				return true;
			}
		}
		return false;
	}

	private void SetCompoundAction(CompoundAction ca)
	{
		if (ca != null)
		{
			_bDisablePropertyUpdate = true;
		}
		if (_ca != null)
		{
			PerformAction(null);
		}
		else
		{
			BeginUpdate();
		}
		_ca = ca;
		_selection.Clear();
	}

	private void OnSelectionChanged(object sender, EventArgs e)
	{
		UpdatePropertyView();
		_cachedSelection = null;
		_toolTip.Hide(_gfxEdControl);
		_toolTipRectangle = Rectangle.Empty;
	}

	private IPropertyView AssurePropertyViewShown()
	{
		IView val = APEnvironment.Engine.Frame.OpenView(Common.GUID_PROPERTYVIEWFACTORY, (string)null);
		if (val != null)
		{
			APEnvironment.Engine.Frame.ActiveView = val;
		}
		return (IPropertyView)(object)((val is IPropertyView) ? val : null);
	}

	private void OnEditorEnter(object sender, EventArgs e)
	{
		RefreshEditorContent(bReset: false);
	}

	private void ProcessMouseHover()
	{
		Point mousePosition = Control.MousePosition;
		Point point = _gfxEdControl.PointToClient(mousePosition);
		Point point2 = _gfxEdControl.PointToCanvas(point);
		SFCCell sFCCell = _gfxEdControl.GetCellAt(point2) as SFCCell;
		bool flag = _gfxEdControl.Cells.Count == 0;
		if (_adapter.DraggedObject != null && _adapter.HoveredSpecialCell != null)
		{
			sFCCell = _adapter.HoveredSpecialCell;
		}
		if (_adapter.HangingDropStartCell != null)
		{
			ISFCDropCell hangingDropStartCell = _adapter.HangingDropStartCell;
			Debug.Assert(hangingDropStartCell != null);
			if (_adapter.HoveredSpecialCell != null)
			{
				sFCCell = _adapter.HoveredSpecialCell;
			}
			if (hangingDropStartCell.Contains(Pos.BeforeElement, point2, out var r))
			{
				sFCCell = _adapter.HangingDropStartCell as SFCCell;
			}
			else if (hangingDropStartCell.Contains(Pos.AfterElement, point2, out r))
			{
				sFCCell = _adapter.HangingDropStartCell as SFCCell;
			}
		}
		string text = string.Empty;
		if (sFCCell != null)
		{
			ISFCElement element = _adapter.Implementation.GetElement(sFCCell.ItemId);
			if (sFCCell is SFCPropertyTextCell)
			{
				text = (sFCCell as SFCPropertyTextCell).FullText;
			}
			else if (sFCCell.Item != null)
			{
				text = element.Name.Value.Value;
			}
			if (!Common.CheckInvalidChars(text))
			{
				text = Strings.GetString("Check.InvalidChars") + ":\r\n" + text;
			}
			Rectangle r3;
			if (_adapter.DraggedObject != null)
			{
				if (sFCCell is SFCStepTextCell)
				{
					sFCCell = sFCCell.Parent as SFCCell;
				}
				if (sFCCell is ISFCDropCell)
				{
					switch ((sFCCell as ISFCDropCell).GetDropPosition(_adapter.DraggedObject, point2))
					{
					case Pos.StepEntry:
						text = Strings.GetString("DragAndDrop.AddEntryAction");
						break;
					case Pos.StepExit:
						text = Strings.GetString("DragAndDrop.AddExitAction");
						break;
					case Pos.StepActive:
						text = Strings.GetString("DragAndDrop.AddActiveAction");
						break;
					case Pos.StepEmptyActionBlock:
					case Pos.ActionBlockBefore:
					case Pos.ActionBlockAfter:
					case Pos.ActionAssociationBefore:
						text = Strings.GetString("DragAndDrop.AddActionAssociation");
						break;
					case Pos.BeforeElement:
					case Pos.AfterElement:
						text = ((!(_adapter.DraggedObject is SFCBranchToolBoxItem)) ? Strings.GetString("DragAndDrop.InsertElement") : Strings.GetString("DragAndDrop.DefineBranchStart"));
						break;
					}
				}
			}
			else if (sFCCell == _adapter.HangingDropStartCell)
			{
				Debug.Assert(sFCCell is ISFCDropCell);
				text = ((_adapter.HangingDropStartPos == Pos.BeforeElement && (sFCCell as ISFCDropCell).Contains(Pos.BeforeElement, point2, out var r2)) ? Strings.GetString("DragAndDrop.SelectOrLeaveBranch") : ((_adapter.HangingDropStartPos != Pos.AfterElement || !(sFCCell as ISFCDropCell).Contains(Pos.AfterElement, point2, out r2)) ? Strings.GetString("DragAndDrop.SelectEndBranchPosition") : Strings.GetString("DragAndDrop.SelectOrLeaveBranch")));
			}
			else if (_adapter.HangingDropStartCell != null && sFCCell is ISFCDropCell && ((sFCCell as ISFCDropCell).Contains(Pos.BeforeElement, point2, out r3) || (sFCCell as ISFCDropCell).Contains(Pos.AfterElement, point2, out r3)))
			{
				text = Strings.GetString("DragAndDrop.SelectEndBranchPosition");
			}
			if (MessageIndicationController.MessageIndications.Count > 0)
			{
				MessageIndication messageIndication = MessageIndicationController.GetMessageIndication(sFCCell.ItemId);
				MessageIndication messageIndication2 = null;
				if (sFCCell.TopLevelParent is SFCCell)
				{
					messageIndication2 = MessageIndicationController.GetMessageIndication((sFCCell.TopLevelParent as SFCCell).ItemId);
				}
				if (messageIndication != null)
				{
					text = messageIndication.Text;
				}
				else if (messageIndication2 != null)
				{
					text = messageIndication2.Text;
				}
				else
				{
					foreach (GfxCell cell in sFCCell.Cells)
					{
						if (cell is SFCCell)
						{
							messageIndication = MessageIndicationController.GetMessageIndication(((SFCCell)cell).ItemId);
							if (messageIndication != null)
							{
								text = messageIndication.Text;
								break;
							}
						}
					}
				}
			}
		}
		else if (flag && _adapter.DraggedObject != null)
		{
			text = Strings.GetString("DragAndDrop.DropAnywhere");
		}
		if (!string.IsNullOrEmpty(text))
		{
			Point point3 = point;
			point3.Y += 22;
			_toolTipRectangle = new Rectangle(point3, new Size(100, 100));
			_toolTip.Show(text, _gfxEdControl, point3);
		}
	}

	private void _timer_Tick(object sender, EventArgs e)
	{
		if (_currentHoverPosition == _currentMousePosition)
		{
			if (!_bHovered && DateTime.Now.Ticks - _hoverStartTicks >= 2500000)
			{
				ProcessMouseHover();
				_bHovered = true;
			}
		}
		else
		{
			_currentHoverPosition = _currentMousePosition;
			_hoverStartTicks = DateTime.Now.Ticks;
			_bHovered = false;
		}
	}

	private void OnDragEnter(object sender, DragEventArgs e)
	{
		_gfxEdControl.PointToCanvas(new Point(e.X, e.Y));
		_currentMousePosition = new Point(e.X, e.Y);
		SetDragDropEffects(e);
	}

	private void OnDragLeave(object sender, EventArgs e)
	{
		_adapter.SetDropContext(null, _toolBoxItems);
		_toolTip.Hide(_gfxEdControl);
		_toolTipRectangle = Rectangle.Empty;
		_currentMousePosition = Point.Empty;
		_gfxEdControl.Invalidate();
	}

	private void OnDragDrop(object sender, DragEventArgs e)
	{
		Debug.Assert(e != null);
		try
		{
			bool flag = _gfxEdControl.Cells.Count == 0;
			Point point = _gfxEdControl.PointToCanvas(_gfxEdControl.PointToClient(new Point(e.X, e.Y)));
			SFCCell sFCCell = _gfxEdControl.GetCellAt(point) as SFCCell;
			if (_adapter.DraggedObject != null && _adapter.HoveredSpecialCell != null)
			{
				sFCCell = _adapter.HoveredSpecialCell;
			}
			if (sFCCell == null && !flag)
			{
				return;
			}
			if (sFCCell is SFCStepTextCell || sFCCell is SFCPropertyTextCell || sFCCell is SFCActionTextCell || sFCCell is SFCQualifierTextCell)
			{
				sFCCell = sFCCell.Parent as SFCCell;
			}
			AbstractSFCToolBoxItem abstractSFCToolBoxItem = _adapter.ToolBoxItemFromDataObject(e.Data, _toolBoxItems) as AbstractSFCToolBoxItem;
			Pos pos = Pos.None;
			_gfxEdControl.BeginUpdate();
			_gfxEdControl.DeselectAll();
			if (sFCCell != null)
			{
				sFCCell.Selected = true;
				_gfxEdControl.FocusedCell = sFCCell;
			}
			if (abstractSFCToolBoxItem == null)
			{
				return;
			}
			if (sFCCell is ISFCDropCell)
			{
				pos = (sFCCell as ISFCDropCell).GetDropPosition(abstractSFCToolBoxItem, point);
				if (pos == Pos.None)
				{
					return;
				}
				switch (abstractSFCToolBoxItem.KindOf)
				{
				case KindOfToolBoxItem.Action:
					switch (pos)
					{
					case Pos.StepEntry:
						if (AddEntryExitActionEnabled(bExit: false))
						{
							AddEntryExitAction(bExit: false);
						}
						break;
					case Pos.StepExit:
						if (AddEntryExitActionEnabled(bExit: true))
						{
							AddEntryExitAction(bExit: true);
						}
						break;
					case Pos.StepActive:
						ZoomOrCreateActionTransition(sFCCell, null);
						break;
					case Pos.StepEmptyActionBlock:
					case Pos.ActionBlockBefore:
					case Pos.ActionAssociationBefore:
						if (InsertActionAssociationEnabled(bAfter: false))
						{
							InsertActionAssociation(bAfter: false);
						}
						break;
					case Pos.ActionBlockAfter:
						if (InsertActionAssociationEnabled(bAfter: true))
						{
							InsertActionAssociation(bAfter: true);
						}
						break;
					}
					break;
				case KindOfToolBoxItem.Step:
					if (pos == Pos.BeforeElement && InsertStepEnabled(bAfter: false))
					{
						InsertStep(bAfter: false);
					}
					else if (pos == Pos.AfterElement && InsertStepEnabled(bAfter: true))
					{
						InsertStep(bAfter: true);
					}
					break;
				case KindOfToolBoxItem.Transition:
					if (pos == Pos.BeforeElement && InsertTransEnabled(bAfter: false))
					{
						InsertTrans(bAfter: false);
					}
					else if (pos == Pos.AfterElement && InsertTransEnabled(bAfter: true))
					{
						InsertTrans(bAfter: true);
					}
					break;
				case KindOfToolBoxItem.Jump:
					if (pos == Pos.BeforeElement && InsertJumpEnabled(bAfter: false))
					{
						InsertJump(bAfter: false);
					}
					else if (pos == Pos.AfterElement && InsertJumpEnabled(bAfter: true))
					{
						InsertJump(bAfter: true);
					}
					break;
				case KindOfToolBoxItem.Macro:
					if (pos == Pos.BeforeElement && InsertMacroEnabled(bAfter: false))
					{
						InsertMacro(bAfter: false);
					}
					else if (pos == Pos.AfterElement && InsertMacroEnabled(bAfter: true))
					{
						InsertMacro(bAfter: true);
					}
					break;
				case KindOfToolBoxItem.Branch:
					ProcessHangingDrop((IToolBoxItem)(object)abstractSFCToolBoxItem, sFCCell as ISFCDropCell, pos);
					break;
				}
			}
			else if (sFCCell == null && flag)
			{
				switch (abstractSFCToolBoxItem.KindOf)
				{
				case KindOfToolBoxItem.Step:
					InsertStep(bAfter: false);
					break;
				case KindOfToolBoxItem.Transition:
					InsertTrans(bAfter: false);
					break;
				case KindOfToolBoxItem.Jump:
					InsertJump(bAfter: false);
					break;
				case KindOfToolBoxItem.Macro:
					InsertMacro(bAfter: false);
					break;
				case KindOfToolBoxItem.Action:
					break;
				}
			}
		}
		finally
		{
			_adapter.SetDropContext(null, _toolBoxItems);
			if (_adapter.HangingDropStartCell != null)
			{
				_adapter.HoveredSpecialCell = null;
				DeselectAll();
				_gfxEdControl.FocusedCell = null;
				_gfxEdControl.EndUpdate();
			}
			else
			{
				_gfxEdControl.Focus();
				_gfxEdControl.EndUpdate();
				_gfxEdControl.Focus();
			}
		}
	}

	private void OnDragOver(object sender, DragEventArgs e)
	{
		Debug.Assert(e != null);
		_currentMousePosition = new Point(e.X, e.Y);
		SetDragDropEffects(e);
	}

	private void SetDragDropEffects(DragEventArgs e)
	{
		Debug.Assert(e != null);
		e.Effect = DragDropEffects.None;
		if (_onlineState.OnlineApplication != Guid.Empty)
		{
			_adapter.SetDropContext(null, _toolBoxItems);
			return;
		}
		if (_bHangingDropMode)
		{
			_adapter.SetDropContext(null, _toolBoxItems);
			return;
		}
		if (_gfxEdControl.Cells.Count == 0)
		{
			IToolBoxItem val = _adapter.ToolBoxItemFromDataObject(e.Data, _toolBoxItems);
			if (val is SFCStepToolBoxItem || val is SFCMacroToolBoxItem || val is SFCTransitionToolBoxItem || val is SFCJumpToolBoxItem)
			{
				e.Effect = DragDropEffects.Copy;
				_adapter.SetDropContext(e, _toolBoxItems);
				return;
			}
		}
		_adapter.SetDropContext(e, _toolBoxItems);
		_gfxEdControl.Invalidate();
		if (e.Effect == DragDropEffects.None)
		{
			_toolTip.Hide(_gfxEdControl);
			_toolTipRectangle = Rectangle.Empty;
		}
	}

	private void OnZoomFactorChanged(object sender, EventArgs e)
	{
		float zoomFactor = _gfxEdControl.ZoomFactor;
		OptionsEditorView.SetZoomFactor(ObjectGuid, zoomFactor);
		Guid[] getAllEditorViews = OptionsEditorView.GetAllEditorViews;
		foreach (Guid guid in getAllEditorViews)
		{
			if (!APEnvironment.ObjectMgr.ExistsObject(ProjectHandle, guid))
			{
				OptionsEditorView.RemoveObject(guid);
			}
		}
	}

	public bool UndoableReplace(long nPosition, int nLength, string stReplacement)
	{
		PositionHelper.SplitPosition(nPosition, out var nPositionId, out var nPositionOffset);
		ISFCItem obj = GetImplementationObject(bToModify: false).FindItem(nPositionId);
		ISFCAttribute val = (ISFCAttribute)(object)((obj is ISFCAttribute) ? obj : null);
		if (val != null)
		{
			string value = val.Value.Value;
			value = value.Remove(nPositionOffset, nLength);
			value = value.Insert(nPositionOffset, stReplacement);
			PerformAction(new ChangeAttributeAction(this, ((ISFCItem)val).Id, value, bSelection: false));
			return true;
		}
		return false;
	}

	public IEnumerable<SourceRange> GetSelection()
	{
		long[] selectedElements = SelectedElements;
		for (int i = 0; i < selectedElements.Length; i++)
		{
			long num = PositionHelper.CombinePosition(selectedElements[i], 0);
			yield return new SourceRange(num, 0);
		}
	}

	public void Select(IEnumerable<SourceRange> selection)
	{
	}

	private void OnMouseWheel(object sender, MouseEventArgs e)
	{
		_currentHoverPosition = _currentMousePosition;
		_bHovered = false;
	}

	public bool ObjectOfElementIsEmbedded(ISFCElement sfcElement)
	{
		if (sfcElement is ISFCStep)
		{
			ISFCStep val = (ISFCStep)(object)((sfcElement is ISFCStep) ? sfcElement : null);
			IMetaObjectStub actionSubObject = Common.GetActionSubObject(ProjectHandle, ObjectGuid, val.MainAction);
			if (actionSubObject != null && Common.IsActionObjectEmbedded(actionSubObject))
			{
				return true;
			}
			IMetaObjectStub actionSubObject2 = Common.GetActionSubObject(ProjectHandle, ObjectGuid, val.EntryAction);
			if (actionSubObject2 != null && Common.IsActionObjectEmbedded(actionSubObject2))
			{
				return true;
			}
			IMetaObjectStub actionSubObject3 = Common.GetActionSubObject(ProjectHandle, ObjectGuid, val.ExitAction);
			if (actionSubObject3 != null && Common.IsActionObjectEmbedded(actionSubObject3))
			{
				return true;
			}
		}
		else if (sfcElement is ISFCTransition)
		{
			IMetaObjectStub transitionSubObject = Common.GetTransitionSubObject(ProjectHandle, ObjectGuid, ((sfcElement is ISFCTransition) ? sfcElement : null).Name);
			if (transitionSubObject != null && Common.IsTransitionObjectEmbedded(transitionSubObject))
			{
				return true;
			}
		}
		return false;
	}

	public bool StepActionsAreEmbedded()
	{
		if (_gfxEdControl.FocusedCell != null)
		{
			ISFCImplementationObject implementationObject = GetImplementationObject(bToModify: false);
			if (implementationObject == null)
			{
				return false;
			}
			long id = GetId(implementationObject, _gfxEdControl.FocusedCell);
			if (id == implementationObject.IDVOID)
			{
				return false;
			}
			ISFCElement element = implementationObject.GetElement(id);
			ISFCStep sfcElement = (ISFCStep)(object)((element is ISFCStep) ? element : null);
			return ObjectOfElementIsEmbedded((ISFCElement)(object)sfcElement);
		}
		return false;
	}

	internal void ToggleDuplicationMode()
	{
		if (_gfxEdControl.FocusedCell == null)
		{
			return;
		}
		ISFCImplementationObject implementationObject = GetImplementationObject(bToModify: false);
		if (implementationObject == null)
		{
			return;
		}
		long id = GetId(implementationObject, _gfxEdControl.FocusedCell);
		if (id == implementationObject.IDVOID)
		{
			return;
		}
		implementationObject = GetImplementationObject(bToModify: true);
		if (implementationObject != null)
		{
			ISFCElement element = implementationObject.GetElement(id);
			if (element is ISFCStep)
			{
				ISFCStep val = (ISFCStep)(object)((element is ISFCStep) ? element : null);
				string value = ((ISFCElement)val).Name.Value.Value;
				ISFCObjectReference[] allRefs = Common.FindActionAndTransitionReferences(ProjectHandle, ObjectGuid, (ObjectsCollectorModes)31);
				IMetaObjectStub pOUObject = Common.GetPOUObject(implementationObject);
				string stProposedBaseName = $"{value}_{Common.STEP_MAIN_ACTION_SUFFIX}";
				string stProposedBaseName2 = $"{value}_{Common.STEP_ENTRY_ACTION_SUFFIX}";
				string stProposedBaseName3 = $"{value}_{Common.STEP_EXIT_ACTION_SUFFIX}";
				ToggleActionType(pOUObject, val, val.MainAction, stProposedBaseName, allRefs);
				ToggleActionType(pOUObject, val, val.EntryAction, stProposedBaseName2, allRefs);
				ToggleActionType(pOUObject, val, val.ExitAction, stProposedBaseName3, allRefs);
			}
			else if (element is ISFCTransition)
			{
				ISFCTransition val2 = (ISFCTransition)(object)((element is ISFCTransition) ? element : null);
				_ = ((ISFCElement)val2).Name.Value.Value;
				ISFCObjectReference[] allRefs2 = Common.FindActionAndTransitionReferences(ProjectHandle, ObjectGuid, (ObjectsCollectorModes)31);
				IMetaObjectStub pOUObject2 = Common.GetPOUObject(implementationObject);
				ToggleTransitionType(pOUObject2, val2, allRefs2);
			}
		}
	}

	private void ToggleActionType(IMetaObjectStub mosPOU, ISFCStep step, ISFCAttribute sfcActionAttribute, string stProposedBaseName, ISFCObjectReference[] allRefs)
	{
		Debug.Assert(mosPOU != null);
		string stCurrentActionObjectName = Common.GetIdentifier(sfcActionAttribute);
		if (stCurrentActionObjectName.Length <= 0)
		{
			return;
		}
		IMetaObjectStub subObjectOfPOU = Common.GetSubObjectOfPOU(mosPOU, stCurrentActionObjectName);
		if (subObjectOfPOU != null && typeof(IActionObject).IsAssignableFrom(subObjectOfPOU.ObjectType))
		{
			bool bDuplicate = false;
			if (allRefs.Count((ISFCObjectReference reff) => reff.Name.Equals(stCurrentActionObjectName)) > 1)
			{
				bDuplicate = true;
			}
			string text = stCurrentActionObjectName;
			if (text.StartsWith(Common.EMB_A))
			{
				text = text.Substring(Common.EMB_A.Length);
			}
			if (!Common.IsActionObjectEmbedded(subObjectOfPOU))
			{
				text = Common.EMB_A + stProposedBaseName;
			}
			Guid empty = Guid.Empty;
			text = APEnvironment.ObjectMgr.GetUniqueName(ProjectHandle, mosPOU.ObjectGuid, subObjectOfPOU.Namespace, text, ref empty);
			PerformAction(new ChangeEmbeddedObjectAction(this, subObjectOfPOU, mosPOU.ObjectGuid, text, bDuplicate, EmbeddedChangeMode.Toggle, bSelection: true));
			PerformAction(new ChangeAttributeAction(this, ((ISFCItem)sfcActionAttribute).Id, text, bSelection: false));
		}
	}

	private void ToggleTransitionType(IMetaObjectStub mosPOU, ISFCTransition trans, ISFCObjectReference[] allRefs)
	{
		Debug.Assert(mosPOU != null);
		string stCurrentTransitionObjectName = Common.GetIdentifier(((ISFCElement)trans).Name);
		if (stCurrentTransitionObjectName.Length <= 0)
		{
			return;
		}
		string text = stCurrentTransitionObjectName;
		IMetaObjectStub subObjectOfPOU = Common.GetSubObjectOfPOU(mosPOU, stCurrentTransitionObjectName);
		if (subObjectOfPOU != null && typeof(ITransitionObject).IsAssignableFrom(subObjectOfPOU.ObjectType))
		{
			bool bDuplicate = false;
			if (allRefs.Count((ISFCObjectReference reff) => reff.Name.Equals(stCurrentTransitionObjectName)) > 1)
			{
				bDuplicate = true;
			}
			string text2 = stCurrentTransitionObjectName;
			if (text2.StartsWith(Common.EMB_T))
			{
				text2 = text2.Substring(Common.EMB_T.Length);
			}
			if (!Common.IsTransitionObjectEmbedded(subObjectOfPOU))
			{
				text2 = Common.EMB_T + text;
			}
			Guid empty = Guid.Empty;
			text2 = APEnvironment.ObjectMgr.GetUniqueName(ProjectHandle, mosPOU.ObjectGuid, subObjectOfPOU.Namespace, text2, ref empty);
			PerformAction(new ChangeEmbeddedObjectAction(this, subObjectOfPOU, mosPOU.ObjectGuid, text2, bDuplicate, EmbeddedChangeMode.Toggle, bSelection: true));
			PerformAction(new ChangeAttributeAction(this, ((ISFCItem)((ISFCElement)trans).Name).Id, text2, bSelection: false));
		}
	}

	public void SetLocalizedObject(IMetaObject obj, bool bLocalizationActive)
	{
		_localizedObject = obj;
		_bLocalizationActive = bLocalizationActive;
		_adapter.SetNeutralImplementationObject(GetNeutralImplementationObject());
	}

	public bool CheckInternalStepActions(ISFCStep sfcStep, out bool bStepHasAction, out bool bStepHasEmbeddedAction)
	{
		Debug.Assert(sfcStep != null);
		bStepHasAction = false;
		bStepHasEmbeddedAction = false;
		IMetaObjectStub pOUObject = Common.GetPOUObject(ProjectHandle, ObjectGuid);
		if (pOUObject != null)
		{
			IMetaObjectStub subObjectOfPOU = Common.GetSubObjectOfPOU(pOUObject, Common.GetIdentifier(sfcStep.MainAction));
			IMetaObjectStub subObjectOfPOU2 = Common.GetSubObjectOfPOU(pOUObject, Common.GetIdentifier(sfcStep.EntryAction));
			IMetaObjectStub subObjectOfPOU3 = Common.GetSubObjectOfPOU(pOUObject, Common.GetIdentifier(sfcStep.ExitAction));
			if (subObjectOfPOU != null && typeof(IActionObject).IsAssignableFrom(subObjectOfPOU.ObjectType))
			{
				bStepHasAction = true;
				if (Common.IsActionObjectEmbedded(subObjectOfPOU))
				{
					bStepHasEmbeddedAction = true;
				}
				return true;
			}
			if (subObjectOfPOU2 != null && typeof(IActionObject).IsAssignableFrom(subObjectOfPOU2.ObjectType))
			{
				bStepHasAction = true;
				if (Common.IsActionObjectEmbedded(subObjectOfPOU2))
				{
					bStepHasEmbeddedAction = true;
				}
				return true;
			}
			if (subObjectOfPOU3 != null && typeof(IActionObject).IsAssignableFrom(subObjectOfPOU3.ObjectType))
			{
				bStepHasAction = true;
				if (Common.IsActionObjectEmbedded(subObjectOfPOU3))
				{
					bStepHasEmbeddedAction = true;
				}
				return true;
			}
		}
		return false;
	}

	public bool IsComment(long nPositionCombined, string stText)
	{
		PositionHelper.SplitPosition(nPositionCombined, out var nPositionId, out var _);
		ISFCImplementationObject implementationObject = GetImplementationObject(bToModify: false);
		ISFCItem obj = implementationObject.FindItem(nPositionId);
		ISFCAttribute val = (ISFCAttribute)(object)((obj is ISFCAttribute) ? obj : null);
		if (val != null)
		{
			ISFCItem obj2 = implementationObject.FindItem(((ISFCItem)val).IdParent);
			ISFCElement val2 = (ISFCElement)(object)((obj2 is ISFCElement) ? obj2 : null);
			if (val2 != null)
			{
				return val2.Comment.AttributeId == val.AttributeId;
			}
		}
		return false;
	}

	public void ChangeObjectDuplicationMode(bool bSet)
	{
		SaveItself(bCommit: true);
		ISFCObjectReference[] array = Common.FindActionAndTransitionReferences(ProjectHandle, ObjectGuid, (ObjectsCollectorModes)23);
		try
		{
			SetCompoundAction(new CompoundAction(this, bSelection: true, bSelectOnUndoRedoOnly: true));
			ISFCObjectReference[] array2 = array;
			foreach (ISFCObjectReference val in array2)
			{
				if (!(val.ObjectGuid != Guid.Empty) || (val.Step == null && val.Transition == null))
				{
					continue;
				}
				IMetaObjectStub mos = APEnvironment.ObjectMgr.GetMetaObjectStub(ProjectHandle, val.ObjectGuid);
				IMetaObjectStub metaObjectStub = APEnvironment.ObjectMgr.GetMetaObjectStub(ProjectHandle, val.OwnerObjectGuid);
				bool flag = false;
				if (array.Count((ISFCObjectReference reff) => reff.Name.Equals(mos.Name)) > 1)
				{
					flag = true;
				}
				string text = mos.Name;
				string text2 = ((val.Step != null) ? Common.EMB_A : Common.EMB_T);
				if (bSet)
				{
					if (!text.StartsWith(text2))
					{
						text = text2 + text;
					}
				}
				else if (text.StartsWith(text2))
				{
					text = text.Substring(text2.Length);
				}
				Guid empty = Guid.Empty;
				if (flag)
				{
					text = APEnvironment.ObjectMgr.GetUniqueName(ProjectHandle, metaObjectStub.ObjectGuid, mos.Namespace, text, ref empty);
				}
				val.Name = text;
				EmbeddedChangeMode mode = ((!bSet) ? EmbeddedChangeMode.Remove : EmbeddedChangeMode.Set);
				PerformAction(new ChangeEmbeddedObjectAction(this, mos, metaObjectStub.ObjectGuid, text, flag, mode, bSelection: true));
				if (ObjectGuid == metaObjectStub.ObjectGuid)
				{
					PerformAction(new ChangeAttributeAction(this, ((ISFCItem)val.Attribute).Id, text, bSelection: false));
				}
				else
				{
					PerformAction(new ChangeExternalAttributeAction(this, ((ISFCItem)val.Attribute).Id, metaObjectStub, text, bSelection: false));
				}
			}
		}
		finally
		{
			SetCompoundAction(null);
			UpdatePropertyView();
		}
	}
}
