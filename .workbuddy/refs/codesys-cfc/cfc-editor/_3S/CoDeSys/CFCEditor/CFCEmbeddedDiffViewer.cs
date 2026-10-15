#define DEBUG
using System;
using System.Collections;
using System.Collections.Generic;
using System.ComponentModel;
using System.Diagnostics;
using System.Drawing;
using System.Linq;
using System.Windows.Forms;
using _3S.CoDeSys.CFCObject;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.Core.Objects;
using _3S.CoDeSys.ProjectCompare;
using _3S.CoDeSys.Utilities;

namespace _3S.CoDeSys.CFCEditor;

[TypeGuid("{39F913BE-55A2-4F63-A678-37EBFE9439D7}")]
public class CFCEmbeddedDiffViewer : UserControl, ICFCEmbeddedDiffViewer, IEmbeddedDiffViewer2, IEmbeddedDiffViewer
{
	private int _nLeftProjectHandle;

	private Guid _leftObjectGuid;

	private int _nRightProjectHandle;

	private Guid _rightObjectGuid;

	private bool _bIgnoreWhitespace;

	private bool _bIgnoreComments;

	private bool _bIgnoreProperties;

	private bool _bOpposeChanges;

	private string _stLeftLabel;

	private string _stRightLabel;

	private ICFCImplementationObjectProvider _implObjProvider;

	private ICFCImplementationObject _leftImplObj;

	private ICFCImplementationObject _rightImplObj;

	private CFCDiff _cfcDiff;

	private LDictionary<long, long> _convertedIds = new LDictionary<long, long>();

	private IContainer components;

	private SplitContainer splitContainer1;

	private CFCViewer _leftCFCViewer;

	private CFCViewer _rightCFCViewer;

	public Control EmbeddedControl => this;

	public Control[] Panes => new Control[2] { _leftCFCViewer, _rightCFCViewer };

	public bool CanNextDiff
	{
		get
		{
			//IL_0027: Unknown result type (might be due to invalid IL or missing references)
			int nStartVirtualElement;
			int nAnchorVirtualElement;
			int nEndVirtualElement;
			for (int i = ((!GetSelectedDiffRange(bBlock: false, out nStartVirtualElement, out nAnchorVirtualElement, out nEndVirtualElement)) ? (SelectedVirtualElement + 1) : (nEndVirtualElement + 1)); i < _cfcDiff.GetVirtualItemCount(); i++)
			{
				if ((int)_cfcDiff.GetDiffState(i) != 0)
				{
					return true;
				}
			}
			return false;
		}
	}

	private int SelectedVirtualElement
	{
		get
		{
			if (_leftCFCViewer.ContainsFocus)
			{
				return _leftCFCViewer.SelectedElement;
			}
			if (_rightCFCViewer.ContainsFocus)
			{
				return _rightCFCViewer.SelectedElement;
			}
			return -1;
		}
		set
		{
			_leftCFCViewer.SelectedElement = value;
			_rightCFCViewer.SelectedElement = value;
		}
	}

	public bool CanPreviousDiff
	{
		get
		{
			//IL_0027: Unknown result type (might be due to invalid IL or missing references)
			int nStartVirtualElement;
			int nAnchorVirtualElement;
			int nEndVirtualElement;
			for (int num = ((!GetSelectedDiffRange(bBlock: false, out nStartVirtualElement, out nAnchorVirtualElement, out nEndVirtualElement)) ? (SelectedVirtualElement - 1) : (nStartVirtualElement - 1)); num >= 0; num--)
			{
				if ((int)_cfcDiff.GetDiffState(num) != 0)
				{
					return true;
				}
			}
			return false;
		}
	}

	public bool CanAcceptBlock => false;

	public bool CanAcceptSingle => (int)SelectedDiffState > 0;

	public bool CanAcceptProperties => false;

	public bool CanOpposeChanges => true;

	public string LeftLabel => _stLeftLabel;

	public string RightLabel => _stRightLabel;

	public bool CanHandleIgnoreWhitespace => true;

	public bool CanHandleIgnoreComments => true;

	public bool CanHandleIgnoreProperties => false;

	public int AdditionsCount
	{
		get
		{
			if (_cfcDiff == null)
			{
				return 0;
			}
			return _cfcDiff.AdditionsCount;
		}
	}

	public int DeletionsCount
	{
		get
		{
			if (_cfcDiff == null)
			{
				return 0;
			}
			return _cfcDiff.DeletionsCount;
		}
	}

	public int ChangesCount
	{
		get
		{
			if (_cfcDiff == null)
			{
				return 0;
			}
			return _cfcDiff.ChangesCount;
		}
	}

	private DiffState SelectedDiffState
	{
		get
		{
			//IL_0028: Unknown result type (might be due to invalid IL or missing references)
			int selectedVirtualElement = SelectedVirtualElement;
			if (_cfcDiff == null || selectedVirtualElement < 0 || selectedVirtualElement >= _cfcDiff.GetVirtualItemCount())
			{
				return (DiffState)0;
			}
			return _cfcDiff.GetDiffState(selectedVirtualElement);
		}
	}

	public DiffDisplayMode CurrentDisplayMode
	{
		get
		{
			if (!splitContainer1.Panel2Collapsed)
			{
				return (DiffDisplayMode)1;
			}
			return (DiffDisplayMode)2;
		}
	}

	public DiffDisplayMode SupportedDisplayModes => (DiffDisplayMode)3;

	public AcceptState? CurrentAcceptState
	{
		get
		{
			//IL_0020: Unknown result type (might be due to invalid IL or missing references)
			if (!GetSelectedDiffRange(bBlock: true, out var _, out var nAnchorVirtualElement, out var _))
			{
				return null;
			}
			return _cfcDiff.GetAcceptState(nAnchorVirtualElement);
		}
		set
		{
			//IL_000c: Unknown result type (might be due to invalid IL or missing references)
			//IL_0010: Unknown result type (might be due to invalid IL or missing references)
			//IL_0015: Unknown result type (might be due to invalid IL or missing references)
			//IL_002b: Unknown result type (might be due to invalid IL or missing references)
			//IL_002f: Unknown result type (might be due to invalid IL or missing references)
			//IL_0034: Unknown result type (might be due to invalid IL or missing references)
			//IL_006c: Unknown result type (might be due to invalid IL or missing references)
			if (!value.HasValue || (value != (AcceptState?)1 && value != (AcceptState?)0))
			{
				throw new ArgumentException("value");
			}
			if (GetSelectedDiffRange(bBlock: true, out var nStartVirtualElement, out var _, out var nEndVirtualElement))
			{
				for (int i = nStartVirtualElement; i <= nEndVirtualElement; i++)
				{
					SetAcceptState(i, value.Value);
				}
			}
		}
	}

	public DiffState? CurrentDiffState => SelectedDiffState;

	public CFCEmbeddedDiffViewer()
	{
		if (_leftCFCViewer == null)
		{
			_leftCFCViewer = new CFCViewer(bLeft: true);
		}
		if (_rightCFCViewer == null)
		{
			_rightCFCViewer = new CFCViewer(bLeft: false);
		}
		InitializeComponent();
		_leftCFCViewer.SetBuddyViewer(_rightCFCViewer);
		_rightCFCViewer.SetBuddyViewer(_leftCFCViewer);
	}

	private void OnCFCViewerEnter(object sender, EventArgs e)
	{
		OnEnter(e);
	}

	public void Initialize(int nLeftProjectHandle, Guid leftObjectGuid, int nRightProjectHandle, Guid rightObjectGuid, bool bIgnoreWhitespace, bool bIgnoreComments, bool bIgnoreProperties, string stLeftLabel, string stRightLabel, ICFCImplementationObjectProvider implObjProvider)
	{
		if (implObjProvider == null)
		{
			throw new ArgumentNullException("CFCImplementationObjectProvider");
		}
		_nLeftProjectHandle = nLeftProjectHandle;
		_leftObjectGuid = leftObjectGuid;
		_nRightProjectHandle = nRightProjectHandle;
		_rightObjectGuid = rightObjectGuid;
		_bIgnoreWhitespace = bIgnoreWhitespace;
		_bIgnoreComments = bIgnoreComments;
		_bIgnoreProperties = bIgnoreProperties;
		_stLeftLabel = stLeftLabel;
		_stRightLabel = stRightLabel;
		_implObjProvider = implObjProvider;
		_leftCFCViewer.ProjectHandle = _nLeftProjectHandle;
		_leftCFCViewer.ObjectGuid = _leftObjectGuid;
		_rightCFCViewer.ProjectHandle = _nRightProjectHandle;
		_rightCFCViewer.ObjectGuid = _rightObjectGuid;
		_leftCFCViewer.Initialize(CreateWrapper(bLeft: true, null));
		_rightCFCViewer.Initialize(CreateWrapper(bLeft: false, null));
		_rightCFCViewer.Enter += OnCFCViewerEnter;
		_leftCFCViewer.Enter += OnCFCViewerEnter;
	}

	private CFCCompareWrapper CreateWrapper(bool bLeft, ICFCImplementationObject impl)
	{
		CFCCompareWrapper cFCCompareWrapper = new CFCCompareWrapper();
		cFCCompareWrapper.OriginalImplementationObjectProvider = _implObjProvider;
		if (bLeft)
		{
			ICFCImplementationObject val = null;
			if (impl == null)
			{
				IObject @object = ((IObjectManager)APEnvironment.ObjectMgr).GetObjectToRead(_nLeftProjectHandle, _leftObjectGuid).Object;
				ICFCImplementationObject cFCImplementationObject = _implObjProvider.GetCFCImplementationObject(@object);
				object obj = ((ICloneable)cFCImplementationObject).Clone();
				val = (ICFCImplementationObject)((obj is ICFCImplementationObject) ? obj : null);
				((IEmbeddedObject)val).OwnerObject = ((IEmbeddedObject)cFCImplementationObject).OwnerObject;
				_leftImplObj = val;
			}
			cFCCompareWrapper.ImplementationObject = ((impl == null) ? val : impl);
		}
		else
		{
			ICFCImplementationObject val2 = null;
			if (impl == null)
			{
				IObject object2 = ((IObjectManager)APEnvironment.ObjectMgr).GetObjectToRead(_nRightProjectHandle, _rightObjectGuid).Object;
				ICFCImplementationObject cFCImplementationObject2 = _implObjProvider.GetCFCImplementationObject(object2);
				object obj2 = ((ICloneable)cFCImplementationObject2).Clone();
				val2 = (ICFCImplementationObject)((obj2 is ICFCImplementationObject) ? obj2 : null);
				((IEmbeddedObject)val2).OwnerObject = ((IEmbeddedObject)cFCImplementationObject2).OwnerObject;
				_rightImplObj = val2;
			}
			cFCCompareWrapper.ImplementationObject = ((impl == null) ? val2 : impl);
		}
		return cFCCompareWrapper;
	}

	public void UpdateContents(bool bOpposeChanges)
	{
		_leftCFCViewer.ProjectHandle = _nLeftProjectHandle;
		_leftCFCViewer.ObjectGuid = _leftObjectGuid;
		_rightCFCViewer.ProjectHandle = _nRightProjectHandle;
		_rightCFCViewer.ObjectGuid = _rightObjectGuid;
		_bOpposeChanges = bOpposeChanges;
		_cfcDiff = new CFCDiff(_leftImplObj, _rightImplObj, _bIgnoreWhitespace, _bIgnoreComments, bOpposeChanges);
		_leftCFCViewer.SetDiff(_cfcDiff);
		_rightCFCViewer.SetDiff(_cfcDiff);
		_cfcDiff.Calculate();
		_cfcDiff.GetVirtualLeftCFCImplementationObject();
		_cfcDiff.GetVirtualRightCFCImplementationObject();
		Redraw();
	}

	public void Finish(bool bCommit)
	{
		//IL_005d: Unknown result type (might be due to invalid IL or missing references)
		//IL_006d: Unknown result type (might be due to invalid IL or missing references)
		//IL_00a4: Unknown result type (might be due to invalid IL or missing references)
		//IL_00aa: Expected O, but got Unknown
		//IL_00be: Unknown result type (might be due to invalid IL or missing references)
		//IL_00d3: Unknown result type (might be due to invalid IL or missing references)
		if (!bCommit || !IsDirty())
		{
			return;
		}
		IMetaObject val = null;
		try
		{
			val = ((IObjectManager)APEnvironment.ObjectMgr).GetObjectToModify(_nLeftProjectHandle, _leftObjectGuid);
			Debug.Assert(val != null);
			ICFCImplementationObject cFCImplementationObject = _implObjProvider.GetCFCImplementationObject(val.Object);
			Debug.Assert(cFCImplementationObject != null);
			cFCImplementationObject.Items.Clear();
			if (cFCImplementationObject is ICFCRoutingImplementationObject)
			{
				((ICFCRoutingImplementationObject)cFCImplementationObject).RoutingPaths.ClearControlpoints();
				((ICFCRoutingImplementationObject)cFCImplementationObject).RoutingPaths.Clear();
			}
			foreach (ICFCItem item in (IEnumerable)_leftCFCViewer.Adapter.Host.ImplementationObject.Items)
			{
				ICFCItem val2 = item;
				ModificationsClearerVisitor.ClearModification((ICFCModification)(object)((val2 is ICFCModification) ? val2 : null));
				if (val2 is ICFCPage)
				{
					ICFCText name = ((ICFCPage)val2).Name;
					ModificationsClearerVisitor.ClearModification((ICFCModification)(object)((name is ICFCModification) ? name : null));
					ICFCText description = ((ICFCPage)val2).Description;
					ModificationsClearerVisitor.ClearModification((ICFCModification)(object)((description is ICFCModification) ? description : null));
				}
				val2.OwningList = null;
				cFCImplementationObject.Items.Add(val2);
			}
		}
		finally
		{
			if (val != null)
			{
				((IObjectManager)APEnvironment.ObjectMgr).SetObject(val, true, (object)this);
			}
		}
	}

	private bool GetSelectedDiffRange(bool bBlock, out int nStartVirtualElement, out int nAnchorVirtualElement, out int nEndVirtualElement)
	{
		//IL_0046: Unknown result type (might be due to invalid IL or missing references)
		//IL_0095: Unknown result type (might be due to invalid IL or missing references)
		//IL_0097: Invalid comparison between Unknown and I4
		//IL_004a: Unknown result type (might be due to invalid IL or missing references)
		//IL_0041: Unknown result type (might be due to invalid IL or missing references)
		//IL_0059: Unknown result type (might be due to invalid IL or missing references)
		//IL_0078: Unknown result type (might be due to invalid IL or missing references)
		nStartVirtualElement = (nAnchorVirtualElement = (nEndVirtualElement = SelectedVirtualElement));
		if (nAnchorVirtualElement < 0)
		{
			return false;
		}
		DiffState val = (DiffState)((_cfcDiff != null && nAnchorVirtualElement >= 0 && nAnchorVirtualElement < _cfcDiff.GetVirtualItemCount()) ? ((int)_cfcDiff.GetDiffState(nAnchorVirtualElement)) : 0);
		if (bBlock && (int)val != 0)
		{
			int num = nStartVirtualElement;
			while (num >= 0 && (int)_cfcDiff.GetDiffState(num) != 0)
			{
				nStartVirtualElement = num;
				num--;
			}
			for (int i = nEndVirtualElement; i < _cfcDiff.GetVirtualItemCount() && (int)_cfcDiff.GetDiffState(i) != 0; i++)
			{
				nEndVirtualElement = i;
			}
		}
		return (int)val > 0;
	}

	public void NextDiff()
	{
		//IL_0027: Unknown result type (might be due to invalid IL or missing references)
		int nStartVirtualElement;
		int nAnchorVirtualElement;
		int nEndVirtualElement;
		for (int i = ((!GetSelectedDiffRange(bBlock: false, out nStartVirtualElement, out nAnchorVirtualElement, out nEndVirtualElement)) ? (SelectedVirtualElement + 1) : (nEndVirtualElement + 1)); i < _cfcDiff.GetVirtualItemCount(); i++)
		{
			if ((int)_cfcDiff.GetDiffState(i) != 0)
			{
				SelectedVirtualElement = i;
				break;
			}
		}
	}

	public void PreviousDiff()
	{
		//IL_0027: Unknown result type (might be due to invalid IL or missing references)
		//IL_0037: Unknown result type (might be due to invalid IL or missing references)
		int nStartVirtualElement;
		int nAnchorVirtualElement;
		int nEndVirtualElement;
		for (int num = ((!GetSelectedDiffRange(bBlock: false, out nStartVirtualElement, out nAnchorVirtualElement, out nEndVirtualElement)) ? (SelectedVirtualElement - 1) : (nStartVirtualElement - 1)); num >= 0; num--)
		{
			if ((int)_cfcDiff.GetDiffState(num) != 0)
			{
				while (num >= 0 && (int)_cfcDiff.GetDiffState(num) != 0)
				{
					num--;
				}
				SelectedVirtualElement = num + 1;
				break;
			}
		}
	}

	public void AcceptBlock()
	{
	}

	public void AcceptSingle()
	{
		//IL_0017: Unknown result type (might be due to invalid IL or missing references)
		//IL_0022: Unknown result type (might be due to invalid IL or missing references)
		//IL_002b: Unknown result type (might be due to invalid IL or missing references)
		if (GetSelectedDiffRange(bBlock: false, out var nStartVirtualElement, out var nAnchorVirtualElement, out var nEndVirtualElement))
		{
			AcceptState acceptState = (AcceptState)((int)_cfcDiff.GetAcceptState(nAnchorVirtualElement) == 0);
			for (int i = nStartVirtualElement; i <= nEndVirtualElement; i++)
			{
				SetAcceptState(i, acceptState);
			}
		}
	}

	private void SetAcceptState(int nVirtualElement, AcceptState acceptState, bool bIncludeRedraw = true)
	{
		//IL_0013: Unknown result type (might be due to invalid IL or missing references)
		ICFCImplementationObject virtualLeftCFCImplementationObject = _cfcDiff.GetVirtualLeftCFCImplementationObject();
		_cfcDiff.SetAcceptState(nVirtualElement, acceptState, virtualLeftCFCImplementationObject);
		SetAcceptState(virtualLeftCFCImplementationObject, nVirtualElement);
		if (virtualLeftCFCImplementationObject != null)
		{
			ICFCItem virtualLeftItem = _cfcDiff.GetVirtualLeftItem(nVirtualElement);
			_leftCFCViewer.SetImplementationObject(virtualLeftCFCImplementationObject);
			_leftCFCViewer.RemoveShadowItem(virtualLeftItem);
			_cfcDiff.ReplaceImplementationObject(virtualLeftCFCImplementationObject, bLeft: true);
			(_leftCFCViewer.Editor as CFCEditor).ReloadListView();
			if (bIncludeRedraw)
			{
				Redraw();
				_leftCFCViewer.SelectedElement = -1;
				_rightCFCViewer.SelectedElement = -1;
			}
		}
	}

	private ICFCItem SetAcceptState(ICFCImplementationObject impl, int nVirtualElement)
	{
		//IL_0032: Unknown result type (might be due to invalid IL or missing references)
		IDiffItem diffItem = _cfcDiff.GetDiffItem(nVirtualElement);
		ICFCItem val = null;
		CFCDiff cfcDiff = _cfcDiff;
		object leftElement = (object)/*isinst with value type is only supported in some contexts*/;
		object rightItem = diffItem.RightItem;
		bool flag = cfcDiff.ExecutionOrderChanged((ICFCElement)leftElement, (ICFCElement)((rightItem is ICFCElement) ? rightItem : null));
		if ((int)diffItem.DiffState == 0 && !flag)
		{
			return null;
		}
		if (diffItem.RightItem != null && diffItem.LeftItem == null)
		{
			val = PerformAdd(diffItem, impl, Rectangle.Empty, -1, bOnlyExecutionOrderChanged: false);
			_cfcDiff.AddLeftDiffId(val.Id);
		}
		else if (diffItem.RightItem == null && diffItem.LeftItem != null)
		{
			object leftItem = diffItem.LeftItem;
			PerformDelete((ICFCItem)((leftItem is ICFCItem) ? leftItem : null), impl, bOnlyExecutionOrderChanged: false, out var _, out var _, out var _);
			CFCDiff cfcDiff2 = _cfcDiff;
			object leftItem2 = diffItem.LeftItem;
			cfcDiff2.RemoveLeftDiffId(((ICFCItem)((leftItem2 is ICFCItem) ? leftItem2 : null)).Id);
		}
		else if (diffItem.RightItem != null && diffItem.LeftItem != null)
		{
			if (diffItem.LeftItem.GetType() != diffItem.RightItem.GetType())
			{
				return null;
			}
			Rectangle bounds2 = Rectangle.Empty;
			int indexImplementationObject2 = -1;
			int indexDiff2 = -1;
			if (diffItem.LeftItem is ICFCElement)
			{
				PerformDelete(_cfcDiff.GetVirtualLeftItem(nVirtualElement), impl, flag, out bounds2, out indexImplementationObject2, out indexDiff2);
			}
			else if (diffItem.LeftItem is ICFCText)
			{
				object leftText = (object)/*isinst with value type is only supported in some contexts*/;
				object rightItem2 = diffItem.RightItem;
				PerformTextUpdate((ICFCText)leftText, (ICFCText)((rightItem2 is ICFCText) ? rightItem2 : null), impl);
			}
			val = PerformAdd(diffItem, impl, bounds2, indexImplementationObject2, flag);
			CFCDiff cfcDiff3 = _cfcDiff;
			object leftItem3 = diffItem.LeftItem;
			cfcDiff3.ReplaceLeftDiffId(((ICFCItem)((leftItem3 is ICFCItem) ? leftItem3 : null)).Id, val.Id, indexDiff2);
		}
		return val;
	}

	private void PerformDelete(ICFCItem leftItem, ICFCImplementationObject impl, bool bOnlyExecutionOrderChanged, out Rectangle bounds, out int indexImplementationObject, out int indexDiff)
	{
		bounds = Rectangle.Empty;
		indexDiff = -1;
		indexImplementationObject = -1;
		Rectangle rectangle = Rectangle.Empty;
		if (bOnlyExecutionOrderChanged)
		{
			return;
		}
		indexImplementationObject = impl.Items.IndexOf(leftItem);
		if (leftItem is ICFCElement)
		{
			ICFCImplementationObject leftImplObj = _leftImplObj;
			ICFCItem obj = leftItem;
			foreach (ICFCConnection con in Common.GetAssociatedConnections(leftImplObj, (ICFCElement)(object)((obj is ICFCElement) ? obj : null)))
			{
				ICFCItem val = ((IEnumerable)impl.Items).Cast<ICFCItem>().FirstOrDefault((ICFCItem p) => p.Id == ((ICFCItem)con).Id);
				if (val == null && _convertedIds.TryGetValue(((ICFCItem)con).Id, out var convertedConnectionId))
				{
					val = ((IEnumerable)impl.Items).Cast<ICFCItem>().FirstOrDefault((ICFCItem p) => p.Id == convertedConnectionId);
				}
				if (val != null)
				{
					ICFCImplementationObject obj2 = impl;
					Common.RemoveConnectionOutOfRoutingTable(((ICFCRoutingImplementationObject)((obj2 is ICFCRoutingImplementationObject) ? obj2 : null)).RoutingPaths, (ICFCConnection)(object)((val is ICFCConnection) ? val : null), bConnectionDeleted: true);
					impl.Items.Remove(val);
				}
			}
			rectangle = leftItem.Bounds;
		}
		if (leftItem is ICFCPage)
		{
			LList<ICFCConnection> lList = new LList<ICFCConnection>();
			foreach (ICFCElement item in from ICFCItem p in (IEnumerable)impl.Items
				where p is ICFCElement2 && ((ICFCElement2)p).OwningPageId == ((ICFCItem)(ICFCPage)leftItem).Id
				select (ICFCElement)(object)((p is ICFCElement) ? p : null))
			{
				foreach (ICFCConnection associatedConnection in Common.GetAssociatedConnections(impl, item))
				{
					if (!lList.Contains(associatedConnection))
					{
						lList.Add(associatedConnection);
					}
				}
			}
			lList.ForEach(delegate(ICFCConnection p)
			{
				impl.Items.Remove((ICFCItem)(object)p);
			});
			(_leftCFCViewer.Editor as CFCEditor).SelectedPageIds = new long[0];
		}
		if (indexImplementationObject == -1 && _convertedIds.TryGetValue(leftItem.Id, out var value))
		{
			indexImplementationObject = impl.Items.IndexOf(value);
			impl.Items.Remove(value);
			indexDiff = _cfcDiff.GetLeftDiffIndex(value);
		}
		else
		{
			impl.Items.Remove(leftItem);
			indexDiff = _cfcDiff.GetLeftDiffIndex(leftItem.Id);
		}
		bounds = rectangle;
	}

	private void PerformTextUpdate(ICFCText leftText, ICFCText rightText, ICFCImplementationObject impl)
	{
		ICFCItem val = (ICFCItem)(object)leftText;
		while (val != null && val.OwningList != null && val.OwningList.Owner is ICFCItem)
		{
			object owner = val.OwningList.Owner;
			val = (ICFCItem)((owner is ICFCItem) ? owner : null);
		}
		if (val != null && val is ICFCPage)
		{
			ICFCItem obj = impl.Find(val.Id);
			ICFCPage val2 = (ICFCPage)(object)((obj is ICFCPage) ? obj : null);
			if (impl != null && ((ICFCPage)((val is ICFCPage) ? val : null)).Name == leftText)
			{
				val2.Name.Text = rightText.Text;
				ICFCText name = val2.Name;
				ModificationsClearerVisitor.ClearModification((ICFCModification)(object)((name is ICFCModification) ? name : null));
				ICFCText name2 = val2.Name;
				((ICFCModification)((name2 is ICFCModification) ? name2 : null)).Accepted = true;
				(_leftCFCViewer.Editor as CFCEditor).RefreshListView();
			}
			else if (impl != null && ((ICFCPage)((val is ICFCPage) ? val : null)).Description == leftText)
			{
				val2.Description.Text = rightText.Text;
				ICFCText description = val2.Description;
				ModificationsClearerVisitor.ClearModification((ICFCModification)(object)((description is ICFCModification) ? description : null));
				ICFCText description2 = val2.Description;
				((ICFCModification)((description2 is ICFCModification) ? description2 : null)).Accepted = true;
			}
		}
	}

	private bool IsElementType(ICFCItem item, Guid guid)
	{
		if (item == null)
		{
			return false;
		}
		return TypeGuidAttribute.FromObject((object)item).Guid == guid;
	}

	private ICFCItem PerformAdd(IDiffItem diff, ICFCImplementationObject impl, Rectangle oldBounds, int oldIndex, bool bOnlyExecutionOrderChanged)
	{
		//IL_0030: Unknown result type (might be due to invalid IL or missing references)
		//IL_0036: Invalid comparison between Unknown and I4
		//IL_0664: Unknown result type (might be due to invalid IL or missing references)
		//IL_066b: Unknown result type (might be due to invalid IL or missing references)
		//IL_0675: Expected O, but got Unknown
		//IL_0275: Unknown result type (might be due to invalid IL or missing references)
		//IL_027b: Invalid comparison between Unknown and I4
		//IL_048a: Unknown result type (might be due to invalid IL or missing references)
		//IL_0490: Invalid comparison between Unknown and I4
		CFCDiff cfcDiff = _cfcDiff;
		object rightItem = diff.RightItem;
		int rightDiffIndex = cfcDiff.GetRightDiffIndex(((ICFCItem)((rightItem is ICFCItem) ? rightItem : null)).Id);
		ICFCItem virtualRightItem = _cfcDiff.GetVirtualRightItem(rightDiffIndex);
		bool num = (int)_cfcDiff.GetAcceptState(rightDiffIndex) == 0;
		ICFCImplementationObject implementationObject = _rightCFCViewer.Adapter.Host.ImplementationObject;
		ICFCElement val = null;
		val = (ICFCElement)((!num) ? ((object)((virtualRightItem is ICFCElement) ? virtualRightItem : null)) : ((object)/*isinst with value type is only supported in some contexts*/));
		if (bOnlyExecutionOrderChanged)
		{
			ICFCItem obj = impl.Find(virtualRightItem.Id);
			ICFCModification val2 = (ICFCModification)(object)((obj is ICFCModification) ? obj : null);
			if (val2 != null)
			{
				val2.Accepted = true;
			}
			return virtualRightItem;
		}
		object obj2 = ((ICloneable)virtualRightItem).Clone();
		ICFCItem val3 = (ICFCItem)((obj2 is ICFCItem) ? obj2 : null);
		if (virtualRightItem is ICFCModification && val3 is ICFCModification)
		{
			((ICFCModification)(object)((val3 is ICFCModification) ? val3 : null)).CopyFrom((ICFCModification)(object)((virtualRightItem is ICFCModification) ? virtualRightItem : null));
		}
		AssignIdsVisitor assignIdsVisitor = new AssignIdsVisitor(impl, alwaysAssignNewIds: true);
		val3.Accept((ICFCItemVisitor)(object)assignIdsVisitor);
		_convertedIds[virtualRightItem.Id] = val3.Id;
		if (val3 is ICFCElement && diff.LeftItem != null && diff.LeftItem is ICFCElement2)
		{
			_003F val4 = ((val3 is ICFCElement2) ? val3 : null);
			object leftItem = diff.LeftItem;
			((ICFCElement2)val4).OwningPage = ((ICFCElement2)((leftItem is ICFCElement2) ? leftItem : null)).OwningPage;
		}
		if (virtualRightItem is ICFCElement)
		{
			for (int i = 0; i < ((ICFCElement)((virtualRightItem is ICFCElement) ? virtualRightItem : null)).Outputs.Count; i++)
			{
				ICFCItem obj3 = ((ICFCElement)((val3 is ICFCElement) ? val3 : null)).Outputs[i];
				ICFCPin sourcePin = (ICFCPin)(object)((obj3 is ICFCPin) ? obj3 : null);
				ICFCItem obj4 = val.Outputs[i];
				foreach (ICFCConnection associatedConnection in Common.GetAssociatedConnections(implementationObject, (ICFCPin)(object)((obj4 is ICFCPin) ? obj4 : null)))
				{
					ICFCItem val5 = implementationObject.Find(associatedConnection.DestinationPinId);
					while (val5 != null && val5.OwningList != null && val5.OwningList.Owner is ICFCItem)
					{
						object owner = val5.OwningList.Owner;
						val5 = (ICFCItem)((owner is ICFCItem) ? owner : null);
					}
					int num2 = ((associatedConnection.DestinationPin != null) ? ((ICFCElement)((val5 is ICFCElement) ? val5 : null)).Inputs.IndexOf((ICFCItem)(object)associatedConnection.DestinationPin) : (-1));
					if (num2 == -1 && IsElementType(val5, APEnvironment.CFCSelectorElementTypeGuid))
					{
						num2 = ((ICFCElement)((val5 is ICFCElement) ? val5 : null)).Outputs.IndexOf((ICFCItem)(object)associatedConnection.DestinationPin);
					}
					if (val5 == null || _cfcDiff.GetDiffItem(val5) == null)
					{
						continue;
					}
					object leftItem2 = _cfcDiff.GetDiffItem(val5).LeftItem;
					ICFCItem val6 = (ICFCItem)((leftItem2 is ICFCItem) ? leftItem2 : null);
					if (val6 != null && _convertedIds.TryGetValue(val6.Id, out var value))
					{
						val6 = impl.Find(value);
					}
					if ((int)_cfcDiff.GetDiffItem(val5).DiffState == 2 && val6 == null && _convertedIds.TryGetValue(val5.Id, out value))
					{
						val6 = impl.Find(value);
					}
					if (val6 != null)
					{
						ICFCConnection val7 = APEnvironment.CreateCFCConnection();
						val7.SourcePin = sourcePin;
						if (IsElementType(val6, APEnvironment.CFCSelectorElementTypeGuid))
						{
							_003F val8 = val7;
							ICFCItem obj5 = ((ICFCElement)((val6 is ICFCElement) ? val6 : null)).Outputs[num2];
							((ICFCConnection)val8).DestinationPin = (ICFCPin)(object)((obj5 is ICFCPin) ? obj5 : null);
						}
						else
						{
							_003F val9 = val7;
							ICFCItem obj6 = ((ICFCElement)((val6 is ICFCElement) ? val6 : null)).Inputs[num2];
							((ICFCConnection)val9).DestinationPin = (ICFCPin)(object)((obj6 is ICFCPin) ? obj6 : null);
						}
						((ICFCItem)val7).Accept((ICFCItemVisitor)(object)assignIdsVisitor);
						impl.Items.Insert(0, (ICFCItem)(object)val7);
						_convertedIds[((ICFCItem)associatedConnection).Id] = ((ICFCItem)val7).Id;
					}
				}
			}
			for (int j = 0; j < ((ICFCElement)((virtualRightItem is ICFCElement) ? virtualRightItem : null)).Inputs.Count; j++)
			{
				ICFCItem obj7 = ((ICFCElement)((val3 is ICFCElement) ? val3 : null)).Inputs[j];
				ICFCPin val10 = (ICFCPin)(object)((obj7 is ICFCPin) ? obj7 : null);
				ICFCItem obj8 = val.Inputs[j];
				foreach (ICFCConnection associatedConnection2 in Common.GetAssociatedConnections(implementationObject, (ICFCPin)(object)((obj8 is ICFCPin) ? obj8 : null)))
				{
					ICFCItem val11 = implementationObject.Find(associatedConnection2.SourcePinId);
					while (val11 != null && val11.OwningList != null && val11.OwningList.Owner is ICFCItem)
					{
						object owner2 = val11.OwningList.Owner;
						val11 = (ICFCItem)((owner2 is ICFCItem) ? owner2 : null);
					}
					int num3 = ((associatedConnection2.SourcePin != null) ? ((ICFCElement)((val11 is ICFCElement) ? val11 : null)).Outputs.IndexOf((ICFCItem)(object)associatedConnection2.SourcePin) : (-1));
					if (val11 == null || _cfcDiff.GetDiffItem(val11) == null)
					{
						continue;
					}
					object leftItem3 = _cfcDiff.GetDiffItem(val11).LeftItem;
					ICFCItem val12 = (ICFCItem)((leftItem3 is ICFCItem) ? leftItem3 : null);
					if (val12 != null && _convertedIds.TryGetValue(val12.Id, out var value2))
					{
						val12 = impl.Find(value2);
					}
					if ((int)_cfcDiff.GetDiffItem(val11).DiffState == 2 && val12 == null && _convertedIds.TryGetValue(val11.Id, out value2))
					{
						val12 = impl.Find(value2);
					}
					if (val12 != null)
					{
						ICFCConnection val13 = APEnvironment.CreateCFCConnection();
						((ICFCItem)val13).Accept((ICFCItemVisitor)(object)assignIdsVisitor);
						impl.Items.Insert(0, (ICFCItem)(object)val13);
						if (IsElementType(val12, APEnvironment.CFCOutputElementTypeGuid))
						{
							val13.SourcePin = val10;
							_003F val14 = val13;
							ICFCItem obj9 = ((ICFCElement)((val12 is ICFCElement) ? val12 : null)).Inputs[num3];
							((ICFCConnection)val14).DestinationPin = (ICFCPin)(object)((obj9 is ICFCPin) ? obj9 : null);
						}
						else
						{
							val13.DestinationPin = val10;
							_003F val15 = val13;
							ICFCItem obj10 = ((ICFCElement)((val12 is ICFCElement) ? val12 : null)).Outputs[num3];
							((ICFCConnection)val15).SourcePin = (ICFCPin)(object)((obj10 is ICFCPin) ? obj10 : null);
						}
						_convertedIds[((ICFCItem)associatedConnection2).Id] = ((ICFCItem)val13).Id;
					}
				}
			}
			if (oldBounds != Rectangle.Empty && val3.Bounds == Rectangle.Empty)
			{
				val3.Bounds = oldBounds;
			}
			if (oldIndex >= 0)
			{
				impl.Items.Insert(oldIndex, val3);
			}
			else
			{
				impl.Items.Add(val3);
			}
		}
		else if (val3 is ICFCPage)
		{
			IEnumerable<ICFCElement> pageElements = Common.GetPageElements(_rightCFCViewer.Adapter.Host.ImplementationObject, (ICFCPage)(object)((virtualRightItem is ICFCPage) ? virtualRightItem : null));
			LList<ICFCElement> lList = new LList<ICFCElement>();
			foreach (ICFCElement item in pageElements)
			{
				object obj11 = ((ICloneable)item).Clone();
				ICFCItem val16 = (ICFCItem)((obj11 is ICFCItem) ? obj11 : null);
				AssignIdsVisitor assignIdsVisitor2 = new AssignIdsVisitor(impl, alwaysAssignNewIds: true);
				val16.Accept((ICFCItemVisitor)(object)assignIdsVisitor2);
				((ICFCModification)((val16 is ICFCModification) ? val16 : null)).Accepted = true;
				if (val16 is ICFCElement2)
				{
					((ICFCElement2)val16).OwningPage = (ICFCPage)val3;
				}
				impl.Items.Add(val16);
				lList.Add((ICFCElement)(object)((val16 is ICFCElement) ? val16 : null));
				_convertedIds[((ICFCItem)item).Id] = val16.Id;
			}
			for (int k = 0; k < lList.Count; k++)
			{
				ICFCElement val17 = pageElements.ToArray()[k];
				ICFCElement val18 = lList[k];
				for (int l = 0; l < val17.Inputs.Count; l++)
				{
					ICFCItem obj12 = val18.Inputs[l];
					ICFCPin destinationPin = (ICFCPin)(object)((obj12 is ICFCPin) ? obj12 : null);
					ICFCImplementationObject implementationObject2 = _rightCFCViewer.Adapter.Host.ImplementationObject;
					ICFCItem obj13 = val17.Inputs[l];
					foreach (ICFCConnection associatedConnection3 in Common.GetAssociatedConnections(implementationObject2, (ICFCPin)(object)((obj13 is ICFCPin) ? obj13 : null)))
					{
						ICFCItem val19 = _rightCFCViewer.Adapter.Host.ImplementationObject.Find(associatedConnection3.SourcePinId);
						while (val19 != null && val19.OwningList != null && val19.OwningList.Owner is ICFCItem)
						{
							object owner3 = val19.OwningList.Owner;
							val19 = (ICFCItem)((owner3 is ICFCItem) ? owner3 : null);
						}
						int num4 = ((ICFCElement)((val19 is ICFCElement) ? val19 : null)).Outputs.IndexOf((ICFCItem)(object)associatedConnection3.SourcePin);
						int index = pageElements.ToList().IndexOf((ICFCElement)(object)((val19 is ICFCElement) ? val19 : null));
						if (val19 != null)
						{
							ICFCConnection val20 = APEnvironment.CreateCFCConnection();
							((ICFCItem)val20).Accept((ICFCItemVisitor)(object)assignIdsVisitor);
							val20.DestinationPin = destinationPin;
							_003F val21 = val20;
							ICFCItem obj14 = lList[index].Outputs[num4];
							((ICFCConnection)val21).SourcePin = (ICFCPin)(object)((obj14 is ICFCPin) ? obj14 : null);
							impl.Items.Add((ICFCItem)(object)val20);
							_convertedIds[((ICFCItem)associatedConnection3).Id] = ((ICFCItem)val20).Id;
						}
					}
				}
			}
		}
		return val3;
	}

	public void AcceptProperties()
	{
	}

	public bool IsDirty()
	{
		//IL_0013: Unknown result type (might be due to invalid IL or missing references)
		//IL_0019: Invalid comparison between Unknown and I4
		if (_cfcDiff != null)
		{
			for (int i = 0; i < _cfcDiff.GetVirtualItemCount(); i++)
			{
				if ((int)_cfcDiff.GetAcceptState(i) == 1)
				{
					return true;
				}
			}
		}
		return false;
	}

	private void OnLoad(object sender, EventArgs e)
	{
	}

	protected override void OnHandleCreated(EventArgs e)
	{
		base.OnHandleCreated(e);
		_leftCFCViewer.VertScroll += OnScroll;
		_rightCFCViewer.VertScroll += OnScroll;
		_leftCFCViewer.SelectedPageIdChanged += OnSelectedPageIdChanged;
		_rightCFCViewer.SelectedPageIdChanged += OnSelectedPageIdChanged;
	}

	protected override void OnHandleDestroyed(EventArgs e)
	{
		base.OnHandleDestroyed(e);
		_leftCFCViewer.VertScroll -= OnScroll;
		_rightCFCViewer.VertScroll -= OnScroll;
		_leftCFCViewer.SelectedPageIdChanged -= OnSelectedPageIdChanged;
		_rightCFCViewer.SelectedPageIdChanged -= OnSelectedPageIdChanged;
	}

	private void OnSelectedPageIdChanged(object sender, SelectedPageChangedEventArgs e)
	{
		if (sender == _leftCFCViewer && _rightCFCViewer.Editor is CFCEditor && !(_rightCFCViewer.Editor as CFCEditor).SelectedPageIndices.SequenceEqual(e.SelectedPageIndices))
		{
			(_rightCFCViewer.Editor as CFCEditor).SelectedPageIndices = e.SelectedPageIndices;
		}
		else if (sender == _rightCFCViewer && _leftCFCViewer.Editor is CFCEditor && !(_leftCFCViewer.Editor as CFCEditor).SelectedPageIndices.SequenceEqual(e.SelectedPageIndices))
		{
			(_leftCFCViewer.Editor as CFCEditor).SelectedPageIndices = e.SelectedPageIndices;
		}
	}

	private void OnScroll(object sender, ScrollEventArgs e)
	{
		Point point = _leftCFCViewer.ScrollPosition;
		Point point2 = _rightCFCViewer.ScrollPosition;
		if (e.ScrollOrientation == ScrollOrientation.VerticalScroll)
		{
			if (sender == _leftCFCViewer)
			{
				_rightCFCViewer.ScrollPosition = new Point(Math.Abs(point2.X), e.NewValue);
			}
			else if (sender == _rightCFCViewer)
			{
				_leftCFCViewer.ScrollPosition = new Point(Math.Abs(point.X), e.NewValue);
			}
		}
		else if (e.ScrollOrientation == ScrollOrientation.HorizontalScroll)
		{
			if (sender == _leftCFCViewer)
			{
				_rightCFCViewer.ScrollPosition = new Point(e.NewValue, Math.Abs(point2.Y));
			}
			else if (sender == _rightCFCViewer)
			{
				_leftCFCViewer.ScrollPosition = new Point(e.NewValue, Math.Abs(point.Y));
			}
		}
	}

	private void Redraw()
	{
		_leftCFCViewer.UpdateContent(IsDirty());
		_rightCFCViewer.UpdateContent(IsDirty());
		_leftCFCViewer.DrawShadowElements();
		_rightCFCViewer.DrawShadowElements();
	}

	private bool IsAnythingChanged(DiffState diffState)
	{
		//IL_0000: Unknown result type (might be due to invalid IL or missing references)
		//IL_0003: Unknown result type (might be due to invalid IL or missing references)
		//IL_0005: Invalid comparison between Unknown and I4
		return (diffState & 0x7F) > 0;
	}

	public void SetAllAcceptStates(AcceptState acceptState)
	{
		//IL_001f: Unknown result type (might be due to invalid IL or missing references)
		//IL_002d: Unknown result type (might be due to invalid IL or missing references)
		bool flag = true;
		int virtualItemCount = _cfcDiff.GetVirtualItemCount();
		for (int i = 0; i < virtualItemCount; i++)
		{
			if (IsAnythingChanged(_cfcDiff.GetDiffItem(i).DiffState))
			{
				SetAcceptState(i, acceptState, !flag);
			}
		}
		if (flag)
		{
			Redraw();
			_leftCFCViewer.SelectedElement = -1;
			_rightCFCViewer.SelectedElement = -1;
		}
	}

	public void SetSingleAcceptState(AcceptState state)
	{
		//IL_0000: Unknown result type (might be due to invalid IL or missing references)
		//IL_0002: Invalid comparison between Unknown and I4
		//IL_0004: Unknown result type (might be due to invalid IL or missing references)
		//IL_0028: Unknown result type (might be due to invalid IL or missing references)
		if ((int)state != 1 && (int)state != 0)
		{
			throw new ArgumentException("value");
		}
		if (GetSelectedDiffRange(bBlock: false, out var nStartVirtualElement, out var _, out var nEndVirtualElement))
		{
			for (int i = nStartVirtualElement; i <= nEndVirtualElement; i++)
			{
				SetAcceptState(i, state);
			}
		}
	}

	public void SetBlockAcceptState(AcceptState state)
	{
	}

	public void SetDisplayMode(DiffDisplayMode mode)
	{
		//IL_0006: Unknown result type (might be due to invalid IL or missing references)
		splitContainer1.Panel2Collapsed = ((Enum)mode).HasFlag((Enum)(object)(DiffDisplayMode)2);
	}

	public bool IsEverythingAccepted()
	{
		//IL_0013: Unknown result type (might be due to invalid IL or missing references)
		//IL_0021: Unknown result type (might be due to invalid IL or missing references)
		if (_cfcDiff != null)
		{
			for (int i = 0; i < _cfcDiff.GetVirtualItemCount(); i++)
			{
				if ((int)_cfcDiff.GetDiffState(i) != 0 && (int)_cfcDiff.GetAcceptState(i) == 0)
				{
					return false;
				}
			}
		}
		return true;
	}

	public int? GetAcceptionCount(DiffState state)
	{
		//IL_0015: Unknown result type (might be due to invalid IL or missing references)
		//IL_001a: Unknown result type (might be due to invalid IL or missing references)
		//IL_001b: Unknown result type (might be due to invalid IL or missing references)
		//IL_0025: Unknown result type (might be due to invalid IL or missing references)
		int num = 0;
		if (_cfcDiff != null)
		{
			for (int i = 0; i < _cfcDiff.GetVirtualItemCount(); i++)
			{
				if ((_cfcDiff.GetDiffState(i) & state) != 0 && (int)_cfcDiff.GetAcceptState(i) != 0)
				{
					num++;
				}
			}
		}
		return num;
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
		System.ComponentModel.ComponentResourceManager componentResourceManager = new System.ComponentModel.ComponentResourceManager(typeof(_3S.CoDeSys.CFCEditor.CFCEmbeddedDiffViewer));
		this.splitContainer1 = new System.Windows.Forms.SplitContainer();
		((System.ComponentModel.ISupportInitialize)this.splitContainer1).BeginInit();
		this.splitContainer1.Panel1.SuspendLayout();
		this.splitContainer1.Panel2.SuspendLayout();
		this.splitContainer1.SuspendLayout();
		base.SuspendLayout();
		componentResourceManager.ApplyResources(this.splitContainer1, "splitContainer1");
		this.splitContainer1.Name = "splitContainer1";
		this.splitContainer1.Panel1.Controls.Add(this._leftCFCViewer);
		this.splitContainer1.Panel2.Controls.Add(this._rightCFCViewer);
		componentResourceManager.ApplyResources(this._leftCFCViewer, "_leftCFCViewer");
		this._leftCFCViewer.Name = "_leftCFCViewer";
		this._leftCFCViewer.ObjectGuid = new System.Guid("00000000-0000-0000-0000-000000000000");
		this._leftCFCViewer.ProjectHandle = 0;
		this._leftCFCViewer.ScrollPosition = new System.Drawing.Point(0, 0);
		componentResourceManager.ApplyResources(this._rightCFCViewer, "_rightCFCViewer");
		this._rightCFCViewer.Name = "_rightCFCViewer";
		this._rightCFCViewer.ObjectGuid = new System.Guid("00000000-0000-0000-0000-000000000000");
		this._rightCFCViewer.ProjectHandle = 0;
		this._rightCFCViewer.ScrollPosition = new System.Drawing.Point(0, 0);
		componentResourceManager.ApplyResources(this, "$this");
		base.AutoScaleMode = System.Windows.Forms.AutoScaleMode.Font;
		base.Controls.Add(this.splitContainer1);
		base.Name = "CFCEmbeddedDiffViewer";
		base.Load += new System.EventHandler(OnLoad);
		this.splitContainer1.Panel1.ResumeLayout(false);
		this.splitContainer1.Panel2.ResumeLayout(false);
		((System.ComponentModel.ISupportInitialize)this.splitContainer1).EndInit();
		this.splitContainer1.ResumeLayout(false);
		base.ResumeLayout(false);
	}
}
