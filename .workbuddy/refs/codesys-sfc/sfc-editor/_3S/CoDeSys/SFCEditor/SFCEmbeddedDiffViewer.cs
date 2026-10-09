#define DEBUG
using System;
using System.ComponentModel;
using System.Diagnostics;
using System.Drawing;
using System.Windows.Forms;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.Core.Objects;
using _3S.CoDeSys.ProjectCompare;
using _3S.CoDeSys.SFCObject;
using _3S.CoDeSys.Utilities;

namespace _3S.CoDeSys.SFCEditor;

[TypeGuid("{D5CEA364-1748-4adb-A309-CC9322B01459}")]
public class SFCEmbeddedDiffViewer : UserControl, ISFCEmbeddedDiffViewer, IEmbeddedDiffViewer2, IEmbeddedDiffViewer
{
	private int _nLeftProjectHandle;

	private Guid _leftObjectGuid;

	private int _nRightProjectHandle;

	private Guid _rightObjectGuid;

	private bool _bIgnoreWhitespace;

	private bool _bIgnoreComments;

	private bool _bIgnoreProperties;

	private string _stLeftLabel;

	private string _stRightLabel;

	private ISFCImplementationObjectProvider _implObjProvider;

	private SFCDiff _sfcDiff;

	private IContainer components;

	private SplitContainer _splitContainerEditors;

	private SFCViewer _leftSFCViewer;

	private SFCViewer _rightSFCViewer;

	public Control EmbeddedControl => this;

	public Control[] Panes => new Control[2] { _leftSFCViewer, _rightSFCViewer };

	public bool CanNextDiff
	{
		get
		{
			//IL_0027: Unknown result type (might be due to invalid IL or missing references)
			int nStartVirtualElement;
			int nAnchorVirtualElement;
			int nEndVirtualElement;
			for (int i = ((!GetSelectedDiffRange(bBlock: false, out nStartVirtualElement, out nAnchorVirtualElement, out nEndVirtualElement)) ? (SelectedVirtualElement + 1) : (nEndVirtualElement + 1)); i < _sfcDiff.GetVirtualElementsCount(); i++)
			{
				if ((int)_sfcDiff.GetDiffState(i) != 0 && !IgnoreItem(i))
				{
					return true;
				}
			}
			return false;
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
				if ((int)_sfcDiff.GetDiffState(num) != 0 && !IgnoreItem(num))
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

	public bool CanHandleIgnoreWhitespace => false;

	public bool CanHandleIgnoreComments => false;

	public bool CanHandleIgnoreProperties => false;

	public int AdditionsCount
	{
		get
		{
			if (_sfcDiff == null)
			{
				return 0;
			}
			return _sfcDiff.AdditionsCount;
		}
	}

	public int DeletionsCount
	{
		get
		{
			if (_sfcDiff == null)
			{
				return 0;
			}
			return _sfcDiff.DeletionsCount;
		}
	}

	public int ChangesCount
	{
		get
		{
			if (_sfcDiff == null)
			{
				return 0;
			}
			return _sfcDiff.ChangesCount;
		}
	}

	private int SelectedVirtualElement
	{
		get
		{
			if (_leftSFCViewer.ContainsFocus)
			{
				return _leftSFCViewer.SelectedElement;
			}
			if (_rightSFCViewer.ContainsFocus)
			{
				return _rightSFCViewer.SelectedElement;
			}
			return -1;
		}
		set
		{
			_leftSFCViewer.SelectedElement = value;
			_rightSFCViewer.SelectedElement = value;
		}
	}

	private DiffState SelectedDiffState
	{
		get
		{
			//IL_0028: Unknown result type (might be due to invalid IL or missing references)
			int selectedVirtualElement = SelectedVirtualElement;
			if (_sfcDiff == null || selectedVirtualElement < 0 || selectedVirtualElement >= _sfcDiff.GetVirtualElementsCount())
			{
				return (DiffState)0;
			}
			return _sfcDiff.GetDiffState(selectedVirtualElement);
		}
	}

	public DiffDisplayMode CurrentDisplayMode
	{
		get
		{
			if (!_splitContainerEditors.Panel2Collapsed)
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
			//IL_0028: Unknown result type (might be due to invalid IL or missing references)
			int selectedVirtualElement = SelectedVirtualElement;
			if (_sfcDiff != null && selectedVirtualElement >= 0 && selectedVirtualElement < _sfcDiff.GetVirtualElementsCount())
			{
				return _sfcDiff.GetAcceptState(selectedVirtualElement);
			}
			return null;
		}
		set
		{
			//IL_0033: Unknown result type (might be due to invalid IL or missing references)
			if (value.HasValue)
			{
				int selectedVirtualElement = SelectedVirtualElement;
				if (_sfcDiff != null && selectedVirtualElement >= 0 && selectedVirtualElement < _sfcDiff.GetVirtualElementsCount())
				{
					_sfcDiff.SetAcceptState(selectedVirtualElement, value.Value);
				}
			}
		}
	}

	public DiffState? CurrentDiffState
	{
		get
		{
			//IL_0028: Unknown result type (might be due to invalid IL or missing references)
			int selectedVirtualElement = SelectedVirtualElement;
			if (_sfcDiff != null && selectedVirtualElement >= 0 && selectedVirtualElement < _sfcDiff.GetVirtualElementsCount())
			{
				return _sfcDiff.GetDiffState(selectedVirtualElement);
			}
			return null;
		}
	}

	public SFCEmbeddedDiffViewer()
	{
		InitializeComponent();
		_leftSFCViewer.SetParentViewer(this);
		_rightSFCViewer.SetParentViewer(this);
	}

	protected override void OnHandleCreated(EventArgs e)
	{
		base.OnHandleCreated(e);
		_leftSFCViewer.MacroNavigation += OnMacroNavigation;
		_rightSFCViewer.MacroNavigation += OnMacroNavigation;
		_leftSFCViewer.VertScroll += OnScroll;
		_rightSFCViewer.VertScroll += OnScroll;
	}

	protected override void OnHandleDestroyed(EventArgs e)
	{
		base.OnHandleDestroyed(e);
		_leftSFCViewer.MacroNavigation -= OnMacroNavigation;
		_rightSFCViewer.MacroNavigation -= OnMacroNavigation;
	}

	public void Initialize(int nLeftProjectHandle, Guid leftObjectGuid, int nRightProjectHandle, Guid rightObjectGuid, bool bIgnoreWhitespace, bool bIgnoreComments, bool bIgnoreProperties, string stLeftLabel, string stRightLabel, ISFCImplementationObjectProvider implObjProvider)
	{
		if (implObjProvider == null)
		{
			throw new ArgumentNullException("SFCImplementationObjectProvider");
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
	}

	private void Redraw()
	{
		_leftSFCViewer.UpdateContent(_sfcDiff);
		_rightSFCViewer.UpdateContent(_sfcDiff);
		LDictionary<int, HeightInfo> heights = _leftSFCViewer.Heights;
		LDictionary<int, HeightInfo> heights2 = _rightSFCViewer.Heights;
		LDictionary<int, HeightInfo> lDictionary = new LDictionary<int, HeightInfo>();
		Debug.Assert(heights.Count == heights2.Count);
		for (int i = 0; i < _sfcDiff.GetVirtualElementsCount(); i++)
		{
			if (heights.TryGetValue(i, out var value) && heights2.TryGetValue(i, out var value2))
			{
				Point p = new Point(value.Point.X, Math.Max(value.Point.Y, value2.Point.Y));
				Rectangle rect = new Rectangle(value.Rectangle.Location, new Size(value.Rectangle.Width, Math.Max(value.Rectangle.Height, value2.Rectangle.Height)));
				lDictionary.Add(i, new HeightInfo(rect, p));
			}
		}
		_leftSFCViewer.LayoutCells(lDictionary);
		_rightSFCViewer.LayoutCells(lDictionary);
	}

	public void UpdateContents(bool bOpposeChanges)
	{
		IObject @object = APEnvironment.ObjectMgr.GetObjectToRead(_nLeftProjectHandle, _leftObjectGuid).Object;
		IObject object2 = APEnvironment.ObjectMgr.GetObjectToRead(_nRightProjectHandle, _rightObjectGuid).Object;
		ISFCImplementationObject sFCImplementationObject = _implObjProvider.GetSFCImplementationObject(@object);
		ISFCImplementationObject sFCImplementationObject2 = _implObjProvider.GetSFCImplementationObject(object2);
		_sfcDiff = new SFCDiff(sFCImplementationObject, sFCImplementationObject2, _bIgnoreWhitespace, _bIgnoreComments, bOpposeChanges: true);
		_sfcDiff.Calculate();
		_leftSFCViewer.SetObject(_nLeftProjectHandle, _leftObjectGuid, _sfcDiff.CreateVirtualSFCImplObj(bLeft: true));
		_rightSFCViewer.SetObject(_nRightProjectHandle, _rightObjectGuid, _sfcDiff.CreateVirtualSFCImplObj(bLeft: false));
		Redraw();
	}

	public void Finish(bool bCommit)
	{
		if (!bCommit || !IsDirty())
		{
			return;
		}
		IMetaObject val = null;
		try
		{
			val = APEnvironment.ObjectMgr.GetObjectToModify(_nLeftProjectHandle, _leftObjectGuid);
			Debug.Assert(val != null);
			ISFCImplementationObject sFCImplementationObject = _implObjProvider.GetSFCImplementationObject(val.Object);
			Debug.Assert(sFCImplementationObject != null);
			_sfcDiff.ResultingObject(sFCImplementationObject);
		}
		finally
		{
			if (val != null)
			{
				APEnvironment.ObjectMgr.SetObject(val, true, (object)this);
			}
		}
	}

	public void NextDiff()
	{
		//IL_0027: Unknown result type (might be due to invalid IL or missing references)
		int nStartVirtualElement;
		int nAnchorVirtualElement;
		int nEndVirtualElement;
		for (int i = ((!GetSelectedDiffRange(bBlock: false, out nStartVirtualElement, out nAnchorVirtualElement, out nEndVirtualElement)) ? (SelectedVirtualElement + 1) : (nEndVirtualElement + 1)); i < _sfcDiff.GetVirtualElementsCount(); i++)
		{
			if ((int)_sfcDiff.GetDiffState(i) != 0 && !IgnoreItem(i))
			{
				SelectedVirtualElement = i;
				break;
			}
		}
	}

	public void PreviousDiff()
	{
		//IL_0027: Unknown result type (might be due to invalid IL or missing references)
		//IL_0040: Unknown result type (might be due to invalid IL or missing references)
		int nStartVirtualElement;
		int nAnchorVirtualElement;
		int nEndVirtualElement;
		for (int num = ((!GetSelectedDiffRange(bBlock: false, out nStartVirtualElement, out nAnchorVirtualElement, out nEndVirtualElement)) ? (SelectedVirtualElement - 1) : (nStartVirtualElement - 1)); num >= 0; num--)
		{
			if ((int)_sfcDiff.GetDiffState(num) != 0 && !IgnoreItem(num))
			{
				while (num >= 0 && (int)_sfcDiff.GetDiffState(num) != 0)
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
			AcceptState acceptState = (AcceptState)((int)_sfcDiff.GetAcceptState(nAnchorVirtualElement) == 0);
			for (int i = nStartVirtualElement; i <= nEndVirtualElement; i++)
			{
				SetAcceptState(i, acceptState, bRecursive: false);
			}
			_leftSFCViewer.SetObject(_nLeftProjectHandle, _leftObjectGuid, _sfcDiff.CreateVirtualSFCImplObj(bLeft: true));
			_rightSFCViewer.SetObject(_nRightProjectHandle, _rightObjectGuid, _sfcDiff.CreateVirtualSFCImplObj(bLeft: false));
			Redraw();
			_leftSFCViewer.SelectedElement = nStartVirtualElement;
			_rightSFCViewer.SelectedElement = nStartVirtualElement;
		}
	}

	public void AcceptProperties()
	{
	}

	public bool IsDirty()
	{
		//IL_0013: Unknown result type (might be due to invalid IL or missing references)
		//IL_0019: Invalid comparison between Unknown and I4
		if (_sfcDiff != null)
		{
			for (int i = 0; i < _sfcDiff.GetVirtualElementsCount(); i++)
			{
				if ((int)_sfcDiff.GetAcceptState(i) == 1)
				{
					return true;
				}
			}
		}
		return false;
	}

	private void OnMacroNavigation(object sender, MacroNavigationEventArgs e)
	{
		if (sender == _leftSFCViewer)
		{
			_rightSFCViewer.ZoomMacro(e.Id, e.Out);
		}
		else if (sender == _rightSFCViewer)
		{
			_leftSFCViewer.ZoomMacro(e.Id, e.Out);
		}
		Redraw();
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
		DiffState val = (DiffState)((_sfcDiff != null && nAnchorVirtualElement >= 0 && nAnchorVirtualElement < _sfcDiff.GetVirtualElementsCount()) ? ((int)_sfcDiff.GetDiffState(nAnchorVirtualElement)) : 0);
		if (bBlock && (int)val != 0)
		{
			int num = nStartVirtualElement;
			while (num >= 0 && (int)_sfcDiff.GetDiffState(num) != 0)
			{
				nStartVirtualElement = num;
				num--;
			}
			for (int i = nEndVirtualElement; i < _sfcDiff.GetVirtualElementsCount() && (int)_sfcDiff.GetDiffState(i) != 0; i++)
			{
				nEndVirtualElement = i;
			}
		}
		return (int)val > 0;
	}

	private void SetAcceptState(int nVirtualElement, AcceptState acceptState)
	{
		//IL_0007: Unknown result type (might be due to invalid IL or missing references)
		_sfcDiff.SetAcceptState(nVirtualElement, acceptState);
	}

	private void SetAcceptState(int nVirtualElement, AcceptState acceptState, bool bRecursive)
	{
		//IL_0013: Unknown result type (might be due to invalid IL or missing references)
		//IL_0073: Unknown result type (might be due to invalid IL or missing references)
		//IL_0078: Unknown result type (might be due to invalid IL or missing references)
		//IL_007a: Unknown result type (might be due to invalid IL or missing references)
		//IL_007d: Invalid comparison between Unknown and I4
		//IL_013f: Unknown result type (might be due to invalid IL or missing references)
		//IL_0142: Invalid comparison between Unknown and I4
		//IL_0082: Unknown result type (might be due to invalid IL or missing references)
		//IL_0084: Invalid comparison between Unknown and I4
		//IL_0144: Unknown result type (might be due to invalid IL or missing references)
		//IL_0146: Invalid comparison between Unknown and I4
		//IL_012c: Unknown result type (might be due to invalid IL or missing references)
		//IL_0132: Invalid comparison between Unknown and I4
		//IL_009e: Unknown result type (might be due to invalid IL or missing references)
		//IL_015d: Unknown result type (might be due to invalid IL or missing references)
		ISFCImplementationObject sFCImplementationObject = _rightSFCViewer.SFCImplementationObject;
		_sfcDiff.SetAcceptState(nVirtualElement, acceptState);
		IDiffItem diffItem = _sfcDiff.GetDiffItem(nVirtualElement);
		if (diffItem == null)
		{
			return;
		}
		object leftItem = diffItem.LeftItem;
		ISFCElement val = (ISFCElement)((leftItem is ISFCElement) ? leftItem : null);
		object rightItem = diffItem.RightItem;
		ISFCElement val2 = (ISFCElement)((rightItem is ISFCElement) ? rightItem : null);
		if (val is SFCTag)
		{
			Debug.Assert(val2 is SFCTag);
			val = (val as SFCTag).Element;
			val2 = (val2 as SFCTag).Element;
		}
		DiffState diffState = diffItem.DiffState;
		if ((int)diffState == 2 && (int)acceptState == 1)
		{
			if (!bRecursive && (val2 is ISFCBranch || val2 is ISFCMacro))
			{
				ApplyAcceptForSubelements(val2, diffState);
			}
			ISFCElement val3 = sFCImplementationObject.GetElement(((ISFCItem)val2).IdParent);
			if (val3 is ISFCSegment)
			{
				if (((ISFCItem)((val3 is ISFCSegment) ? val3 : null)).IdParent == sFCImplementationObject.IDVOID)
				{
					return;
				}
				ISFCElement element = sFCImplementationObject.GetElement(((ISFCItem)((val3 is ISFCSegment) ? val3 : null)).IdParent);
				if (element is ISFCMacro)
				{
					val3 = element;
				}
			}
			Debug.Assert(val3 != null);
			int rightDiffIndex = _sfcDiff.GetRightDiffIndex(((ISFCItem)val3).Id, bChangesAllowed: true);
			Debug.Assert(rightDiffIndex != -1);
			if ((int)_sfcDiff.GetDiffItem(rightDiffIndex).DiffState == 2)
			{
				SetAcceptState(rightDiffIndex, (AcceptState)1, bRecursive: true);
			}
		}
		else if ((int)diffState == 1 && (int)acceptState == 1 && !bRecursive && (val is ISFCBranch || val is ISFCMacro))
		{
			ApplyAcceptForSubelements(val, diffState);
		}
	}

	private int ApplyAcceptForSubelements(ISFCElement sfcElement, DiffState diffState)
	{
		//IL_0018: Unknown result type (might be due to invalid IL or missing references)
		//IL_001a: Invalid comparison between Unknown and I4
		//IL_008d: Unknown result type (might be due to invalid IL or missing references)
		//IL_008f: Invalid comparison between Unknown and I4
		//IL_0104: Unknown result type (might be due to invalid IL or missing references)
		//IL_0106: Invalid comparison between Unknown and I4
		//IL_01b4: Unknown result type (might be due to invalid IL or missing references)
		//IL_01b6: Invalid comparison between Unknown and I4
		//IL_00d7: Unknown result type (might be due to invalid IL or missing references)
		//IL_0064: Unknown result type (might be due to invalid IL or missing references)
		//IL_019a: Unknown result type (might be due to invalid IL or missing references)
		//IL_0155: Unknown result type (might be due to invalid IL or missing references)
		if (sfcElement == null)
		{
			return 0;
		}
		int num = -1;
		int num2 = 0;
		if (sfcElement is ISFCStep)
		{
			ISFCStep val = (ISFCStep)(object)((sfcElement is ISFCStep) ? sfcElement : null);
			num = (((int)diffState != 1) ? _sfcDiff.GetRightDiffIndex(((ISFCItem)val).Id, bChangesAllowed: true) : _sfcDiff.GetLeftDiffIndex(((ISFCItem)val).Id, bChangesAllowed: true));
			Debug.Assert(num != -1);
			SetAcceptState(num, (AcceptState)1);
			for (int i = 0; i < val.ActionCount; i++)
			{
				num2 = ApplyAcceptForSubelements((ISFCElement)(object)val.GetActionAssociation(i), diffState);
			}
		}
		else if (sfcElement is ISFCMacro)
		{
			ISFCMacro val2 = (ISFCMacro)(object)((sfcElement is ISFCMacro) ? sfcElement : null);
			num = (((int)diffState != 1) ? _sfcDiff.GetRightDiffIndex(((ISFCItem)val2).Id, bChangesAllowed: true) : _sfcDiff.GetLeftDiffIndex(((ISFCItem)val2).Id, bChangesAllowed: true));
			Debug.Assert(num != -1);
			SetAcceptState(num, (AcceptState)1);
			num2 = ApplyAcceptForSubelements((ISFCElement)(object)val2.GetSegment(), diffState);
			if (num2 == 0)
			{
				num2 = num;
			}
			SetAcceptState(++num2, (AcceptState)1);
		}
		else if (sfcElement is ISFCBranch)
		{
			ISFCBranch val3 = (ISFCBranch)(object)((sfcElement is ISFCBranch) ? sfcElement : null);
			num = (((int)diffState != 1) ? _sfcDiff.GetRightDiffIndex(((ISFCItem)val3).Id, bChangesAllowed: true) : _sfcDiff.GetLeftDiffIndex(((ISFCItem)val3).Id, bChangesAllowed: true));
			Debug.Assert(num != -1);
			SetAcceptState(num, (AcceptState)1);
			for (int j = 0; j < ((ISFCContainer)val3).Count; j++)
			{
				num2 = ApplyAcceptForSubelements((ISFCElement)(object)val3.GetSegment(j), diffState);
			}
			SetAcceptState(++num2, (AcceptState)1);
		}
		else if (sfcElement is ISFCSegment)
		{
			ISFCSegment val4 = (ISFCSegment)(object)((sfcElement is ISFCSegment) ? sfcElement : null);
			for (int k = 0; k < val4.ElementCount; k++)
			{
				num2 = ApplyAcceptForSubelements((ISFCElement)(object)val4.GetElement(k), diffState);
			}
		}
		else
		{
			num = (((int)diffState != 1) ? _sfcDiff.GetRightDiffIndex(((ISFCItem)sfcElement).Id, bChangesAllowed: true) : _sfcDiff.GetLeftDiffIndex(((ISFCItem)sfcElement).Id, bChangesAllowed: true));
			Debug.Assert(num != -1);
			SetAcceptState(num, (AcceptState)1);
			num2 = num;
		}
		return num2;
	}

	internal void OpenPropertiesCompareView(ISFCElement sfcElement, bool bLeft)
	{
		//IL_0001: Unknown result type (might be due to invalid IL or missing references)
		AcceptState acceptState = (AcceptState)0;
		int nIndex = -1;
		IDiffItem diffItem = _sfcDiff.GetDiffItem(sfcElement, bLeft, out acceptState, out nIndex);
		SFCDiff sfcDiff = _sfcDiff;
		object sfcElementLeft = (object)/*isinst with value type is only supported in some contexts*/;
		object rightItem = diffItem.RightItem;
		IDiffItem[] array = sfcDiff.CompareAttributes((ISFCElement)sfcElementLeft, (ISFCElement)((rightItem is ISFCElement) ? rightItem : null));
		if (array != null && array.Length != 0)
		{
			PropertiesComparisonView propertiesComparisonView = new PropertiesComparisonView();
			propertiesComparisonView.Initialize(array, _leftSFCViewer.SFCImplementationObject, _rightSFCViewer.SFCImplementationObject, _stLeftLabel, _stRightLabel);
			propertiesComparisonView.ShowDialog();
		}
	}

	private void OnScroll(object sender, ScrollEventArgs e)
	{
		if (e.ScrollOrientation == ScrollOrientation.VerticalScroll)
		{
			Point point = _leftSFCViewer.ScrollPosition;
			Point point2 = _rightSFCViewer.ScrollPosition;
			if (sender == _leftSFCViewer)
			{
				_rightSFCViewer.ScrollPosition = new Point(point2.X, e.NewValue);
			}
			else if (sender == _rightSFCViewer)
			{
				_leftSFCViewer.ScrollPosition = new Point(point.X, e.NewValue);
			}
		}
	}

	public void SetAllAcceptStates(AcceptState state)
	{
		//IL_0013: Unknown result type (might be due to invalid IL or missing references)
		//IL_001c: Unknown result type (might be due to invalid IL or missing references)
		if (_sfcDiff != null)
		{
			for (int i = 0; i < _sfcDiff.GetVirtualElementsCount(); i++)
			{
				if ((int)_sfcDiff.GetDiffState(i) != 0)
				{
					SetAcceptState(i, state);
				}
			}
		}
		_leftSFCViewer.SetObject(_nLeftProjectHandle, _leftObjectGuid, _sfcDiff.CreateVirtualSFCImplObj(bLeft: true));
		_rightSFCViewer.SetObject(_nRightProjectHandle, _rightObjectGuid, _sfcDiff.CreateVirtualSFCImplObj(bLeft: false));
		Redraw();
	}

	public void SetBlockAcceptState(AcceptState state)
	{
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

	public void SetDisplayMode(DiffDisplayMode mode)
	{
		//IL_0006: Unknown result type (might be due to invalid IL or missing references)
		_splitContainerEditors.Panel2Collapsed = ((Enum)mode).HasFlag((Enum)(object)(DiffDisplayMode)2);
	}

	public int? GetAcceptionCount(DiffState state = 127)
	{
		//IL_0015: Unknown result type (might be due to invalid IL or missing references)
		//IL_001a: Unknown result type (might be due to invalid IL or missing references)
		//IL_001b: Unknown result type (might be due to invalid IL or missing references)
		//IL_0025: Unknown result type (might be due to invalid IL or missing references)
		int num = 0;
		if (_sfcDiff != null)
		{
			for (int i = 0; i < _sfcDiff.GetVirtualElementsCount(); i++)
			{
				if ((_sfcDiff.GetDiffState(i) & state) != 0 && (int)_sfcDiff.GetAcceptState(i) != 0)
				{
					num++;
				}
			}
		}
		return num;
	}

	public bool IsEverythingAccepted()
	{
		//IL_0013: Unknown result type (might be due to invalid IL or missing references)
		//IL_0021: Unknown result type (might be due to invalid IL or missing references)
		if (_sfcDiff != null)
		{
			for (int i = 0; i < _sfcDiff.GetVirtualElementsCount(); i++)
			{
				if ((int)_sfcDiff.GetDiffState(i) != 0 && (int)_sfcDiff.GetAcceptState(i) == 0)
				{
					return false;
				}
			}
		}
		return true;
	}

	private bool IgnoreItem(int i)
	{
		//IL_0023: Unknown result type (might be due to invalid IL or missing references)
		//IL_0028: Unknown result type (might be due to invalid IL or missing references)
		//IL_0029: Unknown result type (might be due to invalid IL or missing references)
		//IL_003a: Unknown result type (might be due to invalid IL or missing references)
		//IL_003c: Invalid comparison between Unknown and I4
		if (_sfcDiff != null && i < _sfcDiff.GetVirtualElementsCount())
		{
			DiffState diffState = _sfcDiff.GetDiffState(i);
			if ((int)diffState != 0)
			{
				IDiffItem val = _sfcDiff.DiffItems[i];
				if ((int)diffState == 4 && val.LeftItem is SFCTag && (((SFCTag)val.LeftItem).TagType == SFCTagType.BranchStart || ((SFCTag)val.LeftItem).TagType == SFCTagType.BranchEnd) && val.RightItem is SFCTag && (((SFCTag)val.RightItem).TagType == SFCTagType.BranchStart || ((SFCTag)val.RightItem).TagType == SFCTagType.BranchEnd))
				{
					return true;
				}
			}
		}
		return false;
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
		System.ComponentModel.ComponentResourceManager componentResourceManager = new System.ComponentModel.ComponentResourceManager(typeof(_3S.CoDeSys.SFCEditor.SFCEmbeddedDiffViewer));
		this._splitContainerEditors = new System.Windows.Forms.SplitContainer();
		this._leftSFCViewer = new _3S.CoDeSys.SFCEditor.SFCViewer();
		this._rightSFCViewer = new _3S.CoDeSys.SFCEditor.SFCViewer();
		((System.ComponentModel.ISupportInitialize)this._splitContainerEditors).BeginInit();
		this._splitContainerEditors.Panel1.SuspendLayout();
		this._splitContainerEditors.Panel2.SuspendLayout();
		this._splitContainerEditors.SuspendLayout();
		base.SuspendLayout();
		componentResourceManager.ApplyResources(this._splitContainerEditors, "_splitContainerEditors");
		this._splitContainerEditors.Name = "_splitContainerEditors";
		this._splitContainerEditors.Panel1.Controls.Add(this._leftSFCViewer);
		this._splitContainerEditors.Panel2.Controls.Add(this._rightSFCViewer);
		componentResourceManager.ApplyResources(this._leftSFCViewer, "_leftSFCViewer");
		this._leftSFCViewer.LeftViewer = true;
		this._leftSFCViewer.Name = "_leftSFCViewer";
		componentResourceManager.ApplyResources(this._rightSFCViewer, "_rightSFCViewer");
		this._rightSFCViewer.LeftViewer = false;
		this._rightSFCViewer.Name = "_rightSFCViewer";
		componentResourceManager.ApplyResources(this, "$this");
		base.AutoScaleMode = System.Windows.Forms.AutoScaleMode.Font;
		base.Controls.Add(this._splitContainerEditors);
		base.Name = "SFCEmbeddedDiffViewer";
		this._splitContainerEditors.Panel1.ResumeLayout(false);
		this._splitContainerEditors.Panel2.ResumeLayout(false);
		((System.ComponentModel.ISupportInitialize)this._splitContainerEditors).EndInit();
		this._splitContainerEditors.ResumeLayout(false);
		base.ResumeLayout(false);
	}
}
