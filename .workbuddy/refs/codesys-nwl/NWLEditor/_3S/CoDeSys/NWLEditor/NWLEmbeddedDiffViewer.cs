#define DEBUG
using System;
using System.ComponentModel;
using System.Diagnostics;
using System.Drawing;
using System.Windows.Forms;
using _3S.CoDeSys.Core;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.Core.Objects;
using _3S.CoDeSys.NWLObject;
using _3S.CoDeSys.ProjectCompare;

namespace _3S.CoDeSys.NWLEditor;

[TypeGuid("{3F622F30-A2D9-4440-A523-8B3FC1EABDF6}")]
public class NWLEmbeddedDiffViewer : UserControl, INWLEmbeddedDiffViewer, IEmbeddedDiffViewer, IEmbeddedDiffViewer2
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

	private INWLImplementationObjectProvider _implObjProvider;

	private NWLDiff _nwlDiff;

	private bool _bRejectCompare;

	private IContainer components;

	private SplitContainer _splitContainer;

	private NWLViewer _leftNWLViewer;

	private NWLViewer _rightNWLViewer;

	public Control EmbeddedControl => this;

	public Control[] Panes => new Control[2] { _leftNWLViewer, _rightNWLViewer };

	public bool CanNextDiff
	{
		get
		{
			//IL_0031: Unknown result type (might be due to invalid IL or missing references)
			if (_bRejectCompare)
			{
				return false;
			}
			int nStartVirtualNetwork;
			int nAnchorVirtualNetwork;
			int nEndVirtualNetwork;
			for (int i = ((!GetSelectedDiffRange(bBlock: true, out nStartVirtualNetwork, out nAnchorVirtualNetwork, out nEndVirtualNetwork)) ? (SelectedVirtualNetwork + 1) : (nEndVirtualNetwork + 1)); i < _nwlDiff.GetVirtualNetworkCount(); i++)
			{
				if ((int)_nwlDiff.GetDiffState(i) != 0)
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
			//IL_0031: Unknown result type (might be due to invalid IL or missing references)
			if (_bRejectCompare)
			{
				return false;
			}
			int nStartVirtualNetwork;
			int nAnchorVirtualNetwork;
			int nEndVirtualNetwork;
			for (int num = ((!GetSelectedDiffRange(bBlock: true, out nStartVirtualNetwork, out nAnchorVirtualNetwork, out nEndVirtualNetwork)) ? (SelectedVirtualNetwork - 1) : (nStartVirtualNetwork - 1)); num >= 0; num--)
			{
				if ((int)_nwlDiff.GetDiffState(num) != 0)
				{
					return true;
				}
			}
			return false;
		}
	}

	public bool CanAcceptBlock
	{
		get
		{
			//IL_000b: Unknown result type (might be due to invalid IL or missing references)
			//IL_0011: Invalid comparison between Unknown and I4
			if (_bRejectCompare)
			{
				return false;
			}
			return (int)SelectedDiffState > 0;
		}
	}

	public bool CanAcceptSingle
	{
		get
		{
			//IL_000b: Unknown result type (might be due to invalid IL or missing references)
			//IL_0011: Invalid comparison between Unknown and I4
			if (_bRejectCompare)
			{
				return false;
			}
			return (int)SelectedDiffState > 0;
		}
	}

	public bool CanAcceptProperties => false;

	public bool CanOpposeChanges
	{
		get
		{
			if (_bRejectCompare)
			{
				return false;
			}
			return true;
		}
	}

	public string LeftLabel => _stLeftLabel;

	public string RightLabel => _stRightLabel;

	public bool CanHandleIgnoreWhitespace => true;

	public bool CanHandleIgnoreComments => true;

	public bool CanHandleIgnoreProperties => false;

	public int AdditionsCount
	{
		get
		{
			if (_nwlDiff == null)
			{
				return 0;
			}
			return _nwlDiff.AdditionsCount;
		}
	}

	public int DeletionsCount
	{
		get
		{
			if (_nwlDiff == null)
			{
				return 0;
			}
			return _nwlDiff.DeletionsCount;
		}
	}

	public int ChangesCount
	{
		get
		{
			if (_bRejectCompare)
			{
				return 1;
			}
			if (_nwlDiff == null)
			{
				return 0;
			}
			return _nwlDiff.ChangesCount;
		}
	}

	private int SelectedVirtualNetwork
	{
		get
		{
			if (_leftNWLViewer.ContainsFocus)
			{
				return _leftNWLViewer.SelectedNetwork;
			}
			if (_rightNWLViewer.ContainsFocus)
			{
				return _rightNWLViewer.SelectedNetwork;
			}
			return -1;
		}
		set
		{
			_leftNWLViewer.SelectedNetwork = value;
			_rightNWLViewer.SelectedNetwork = value;
		}
	}

	private DiffState SelectedDiffState
	{
		get
		{
			//IL_0028: Unknown result type (might be due to invalid IL or missing references)
			int selectedVirtualNetwork = SelectedVirtualNetwork;
			if (_nwlDiff == null || selectedVirtualNetwork < 0 || selectedVirtualNetwork >= _nwlDiff.GetVirtualNetworkCount())
			{
				return (DiffState)0;
			}
			return _nwlDiff.GetDiffState(selectedVirtualNetwork);
		}
	}

	public AcceptState? CurrentAcceptState
	{
		get
		{
			//IL_003a: Unknown result type (might be due to invalid IL or missing references)
			if (_bRejectCompare)
			{
				return null;
			}
			int selectedVirtualNetwork = SelectedVirtualNetwork;
			if (_nwlDiff != null && selectedVirtualNetwork >= 0 && selectedVirtualNetwork < _nwlDiff.GetVirtualNetworkCount())
			{
				return _nwlDiff.GetAcceptState(selectedVirtualNetwork);
			}
			return null;
		}
		set
		{
			//IL_003c: Unknown result type (might be due to invalid IL or missing references)
			if (!_bRejectCompare && value.HasValue)
			{
				int selectedVirtualNetwork = SelectedVirtualNetwork;
				if (_nwlDiff != null && selectedVirtualNetwork >= 0 && selectedVirtualNetwork < _nwlDiff.GetVirtualNetworkCount())
				{
					_nwlDiff.SetAcceptState(selectedVirtualNetwork, value.Value);
				}
			}
		}
	}

	public DiffState? CurrentDiffState
	{
		get
		{
			//IL_003a: Unknown result type (might be due to invalid IL or missing references)
			if (_bRejectCompare)
			{
				return null;
			}
			int selectedVirtualNetwork = SelectedVirtualNetwork;
			if (_nwlDiff != null && selectedVirtualNetwork >= 0 && selectedVirtualNetwork < _nwlDiff.GetVirtualNetworkCount())
			{
				return _nwlDiff.GetDiffState(selectedVirtualNetwork);
			}
			return null;
		}
	}

	public DiffDisplayMode CurrentDisplayMode
	{
		get
		{
			if (!_splitContainer.Panel2Collapsed)
			{
				return (DiffDisplayMode)1;
			}
			return (DiffDisplayMode)2;
		}
	}

	public DiffDisplayMode SupportedDisplayModes => (DiffDisplayMode)3;

	public NWLEmbeddedDiffViewer()
	{
		InitializeComponent();
	}

	protected override void OnHandleCreated(EventArgs e)
	{
		base.OnHandleCreated(e);
		_leftNWLViewer.VertScroll += OnScroll;
		_rightNWLViewer.VertScroll += OnScroll;
		_leftNWLViewer.SelectedNetworkChanged += OnSelectedNetworkChanged;
		_rightNWLViewer.SelectedNetworkChanged += OnSelectedNetworkChanged;
		_leftNWLViewer.ContentChanged += OnNetworkContentChanged;
	}

	protected override void OnHandleDestroyed(EventArgs e)
	{
		base.OnHandleDestroyed(e);
		_leftNWLViewer.VertScroll -= OnScroll;
		_rightNWLViewer.VertScroll -= OnScroll;
		_leftNWLViewer.SelectedNetworkChanged -= OnSelectedNetworkChanged;
		_rightNWLViewer.SelectedNetworkChanged -= OnSelectedNetworkChanged;
		_leftNWLViewer.ContentChanged -= OnNetworkContentChanged;
	}

	public void Initialize(int nLeftProjectHandle, Guid leftObjectGuid, int nRightProjectHandle, Guid rightObjectGuid, bool bIgnoreWhitespace, bool bIgnoreComments, bool bIgnoreProperties, string stLeftLabel, string stRightLabel, INWLImplementationObjectProvider implObjProvider)
	{
		if (implObjProvider == null)
		{
			throw new ArgumentNullException("NWLImplementationObjectProvider");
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

	public void Finish(bool bCommit)
	{
		if (!bCommit || !IsDirty())
		{
			return;
		}
		IMetaObject val = null;
		try
		{
			val = ((IObjectManager)APEnvironment.ObjectMgr).GetObjectToModify(_nLeftProjectHandle, _leftObjectGuid);
			Debug.Assert(val != null);
			INWLImplementationObject nWLImplementationObject = _implObjProvider.GetNWLImplementationObject(val.Object);
			Debug.Assert(nWLImplementationObject != null);
			int num = nWLImplementationObject.NetworkList.Length;
			for (int i = 0; i < num; i++)
			{
				nWLImplementationObject.RemoveNetwork(0);
			}
			for (int j = 0; j < _nwlDiff.GetVirtualNetworkCount(); j++)
			{
				INetwork virtualLeftNetwork = _nwlDiff.GetVirtualLeftNetwork(j);
				if (virtualLeftNetwork != null)
				{
					new ModificationsClearer(virtualLeftNetwork);
					nWLImplementationObject.AppendNetwork(virtualLeftNetwork);
				}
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

	public void NextDiff()
	{
		//IL_0027: Unknown result type (might be due to invalid IL or missing references)
		int nStartVirtualNetwork;
		int nAnchorVirtualNetwork;
		int nEndVirtualNetwork;
		for (int i = ((!GetSelectedDiffRange(bBlock: true, out nStartVirtualNetwork, out nAnchorVirtualNetwork, out nEndVirtualNetwork)) ? (SelectedVirtualNetwork + 1) : (nEndVirtualNetwork + 1)); i < _nwlDiff.GetVirtualNetworkCount(); i++)
		{
			if ((int)_nwlDiff.GetDiffState(i) != 0)
			{
				SelectedVirtualNetwork = i;
				break;
			}
		}
	}

	public void PreviousDiff()
	{
		//IL_0027: Unknown result type (might be due to invalid IL or missing references)
		//IL_0037: Unknown result type (might be due to invalid IL or missing references)
		int nStartVirtualNetwork;
		int nAnchorVirtualNetwork;
		int nEndVirtualNetwork;
		for (int num = ((!GetSelectedDiffRange(bBlock: true, out nStartVirtualNetwork, out nAnchorVirtualNetwork, out nEndVirtualNetwork)) ? (SelectedVirtualNetwork - 1) : (nStartVirtualNetwork - 1)); num >= 0; num--)
		{
			if ((int)_nwlDiff.GetDiffState(num) != 0)
			{
				while (num >= 0 && (int)_nwlDiff.GetDiffState(num) != 0)
				{
					num--;
				}
				SelectedVirtualNetwork = num + 1;
				break;
			}
		}
	}

	public void AcceptBlock()
	{
		//IL_0017: Unknown result type (might be due to invalid IL or missing references)
		//IL_0022: Unknown result type (might be due to invalid IL or missing references)
		//IL_002b: Unknown result type (might be due to invalid IL or missing references)
		if (GetSelectedDiffRange(bBlock: true, out var nStartVirtualNetwork, out var nAnchorVirtualNetwork, out var nEndVirtualNetwork))
		{
			AcceptState acceptState = (AcceptState)((int)_nwlDiff.GetAcceptState(nAnchorVirtualNetwork) == 0);
			for (int i = nStartVirtualNetwork; i <= nEndVirtualNetwork; i++)
			{
				SetAcceptState(i, acceptState);
			}
		}
	}

	public void AcceptSingle()
	{
		//IL_0017: Unknown result type (might be due to invalid IL or missing references)
		//IL_0022: Unknown result type (might be due to invalid IL or missing references)
		//IL_002b: Unknown result type (might be due to invalid IL or missing references)
		if (GetSelectedDiffRange(bBlock: false, out var nStartVirtualNetwork, out var nAnchorVirtualNetwork, out var nEndVirtualNetwork))
		{
			AcceptState acceptState = (AcceptState)((int)_nwlDiff.GetAcceptState(nAnchorVirtualNetwork) == 0);
			for (int i = nStartVirtualNetwork; i <= nEndVirtualNetwork; i++)
			{
				SetAcceptState(i, acceptState);
			}
		}
	}

	public void AcceptProperties()
	{
	}

	public bool IsDirty()
	{
		//IL_001d: Unknown result type (might be due to invalid IL or missing references)
		//IL_0023: Invalid comparison between Unknown and I4
		if (_bRejectCompare)
		{
			return false;
		}
		if (_nwlDiff != null)
		{
			for (int i = 0; i < _nwlDiff.GetVirtualNetworkCount(); i++)
			{
				if ((int)_nwlDiff.GetAcceptState(i) == 1)
				{
					return true;
				}
			}
		}
		return false;
	}

	private void SyncPosition(bool bLeft)
	{
		Point point = _leftNWLViewer.ScrollPosition;
		Point point2 = _rightNWLViewer.ScrollPosition;
		if (bLeft)
		{
			_rightNWLViewer.ScrollPosition = new Point(point2.X, -point.Y);
			_rightNWLViewer.SelectedNetwork = _leftNWLViewer.SelectedNetwork;
		}
		else
		{
			_leftNWLViewer.ScrollPosition = new Point(point.X, -point2.Y);
			_leftNWLViewer.SelectedNetwork = _rightNWLViewer.SelectedNetwork;
		}
	}

	private bool GetSelectedDiffRange(bool bBlock, out int nStartVirtualNetwork, out int nAnchorVirtualNetwork, out int nEndVirtualNetwork)
	{
		//IL_0046: Unknown result type (might be due to invalid IL or missing references)
		//IL_0095: Unknown result type (might be due to invalid IL or missing references)
		//IL_0097: Invalid comparison between Unknown and I4
		//IL_004a: Unknown result type (might be due to invalid IL or missing references)
		//IL_0041: Unknown result type (might be due to invalid IL or missing references)
		//IL_0059: Unknown result type (might be due to invalid IL or missing references)
		//IL_0078: Unknown result type (might be due to invalid IL or missing references)
		nStartVirtualNetwork = (nAnchorVirtualNetwork = (nEndVirtualNetwork = SelectedVirtualNetwork));
		if (nAnchorVirtualNetwork < 0)
		{
			return false;
		}
		DiffState val = (DiffState)((_nwlDiff != null && nAnchorVirtualNetwork >= 0 && nAnchorVirtualNetwork < _nwlDiff.GetVirtualNetworkCount()) ? ((int)_nwlDiff.GetDiffState(nAnchorVirtualNetwork)) : 0);
		if (bBlock && (int)val != 0)
		{
			int num = nStartVirtualNetwork;
			while (num >= 0 && (int)_nwlDiff.GetDiffState(num) != 0)
			{
				nStartVirtualNetwork = num;
				num--;
			}
			for (int i = nEndVirtualNetwork; i < _nwlDiff.GetVirtualNetworkCount() && (int)_nwlDiff.GetDiffState(i) != 0; i++)
			{
				nEndVirtualNetwork = i;
			}
		}
		return (int)val > 0;
	}

	private void OnSelectedNetworkChanged(object sender, EventArgs e)
	{
		if (sender == _leftNWLViewer)
		{
			SyncPosition(bLeft: true);
		}
		else if (sender == _rightNWLViewer)
		{
			SyncPosition(bLeft: false);
		}
	}

	private void OnScroll(object sender, ScrollEventArgs e)
	{
		Point point = _leftNWLViewer.ScrollPosition;
		Point point2 = _rightNWLViewer.ScrollPosition;
		if (e.ScrollOrientation == ScrollOrientation.VerticalScroll)
		{
			if (sender == _leftNWLViewer)
			{
				_rightNWLViewer.ScrollPosition = new Point(Math.Abs(point2.X), e.NewValue);
			}
			else if (sender == _rightNWLViewer)
			{
				_leftNWLViewer.ScrollPosition = new Point(Math.Abs(point.X), e.NewValue);
			}
		}
		else if (e.ScrollOrientation == ScrollOrientation.HorizontalScroll)
		{
			if (sender == _leftNWLViewer)
			{
				_rightNWLViewer.ScrollPosition = new Point(e.NewValue, Math.Abs(point2.Y));
			}
			else if (sender == _rightNWLViewer)
			{
				_leftNWLViewer.ScrollPosition = new Point(e.NewValue, Math.Abs(point.Y));
			}
		}
	}

	private void OnNetworkContentChanged(object sender, EventArgs e)
	{
		SyncNetworkHeights();
	}

	internal void SyncNetworkHeights()
	{
		int[] networkHeights = _leftNWLViewer.GetNetworkHeights();
		int[] networkHeights2 = _rightNWLViewer.GetNetworkHeights();
		_leftNWLViewer.SyncNetworksHeight(networkHeights);
		_rightNWLViewer.SyncNetworksHeight(networkHeights2);
	}

	public void UpdateContents(bool bOpposeChanges)
	{
		IObject @object = ((IObjectManager)APEnvironment.ObjectMgr).GetObjectToRead(_nLeftProjectHandle, _leftObjectGuid).Object;
		IObject object2 = ((IObjectManager)APEnvironment.ObjectMgr).GetObjectToRead(_nRightProjectHandle, _rightObjectGuid).Object;
		INWLImplementationObject nWLImplementationObject = _implObjProvider.GetNWLImplementationObject(@object);
		INWLImplementationObject nWLImplementationObject2 = _implObjProvider.GetNWLImplementationObject(object2);
		_leftNWLViewer.ProjectHandle = _nLeftProjectHandle;
		_leftNWLViewer.ObjectGuid = _leftObjectGuid;
		_rightNWLViewer.ProjectHandle = _nRightProjectHandle;
		_rightNWLViewer.ObjectGuid = _rightObjectGuid;
		object obj = ((ICloneable)nWLImplementationObject).Clone();
		INWLImplementationObject val = (INWLImplementationObject)((obj is INWLImplementationObject) ? obj : null);
		((IEmbeddedObject)val).OwnerObject = ((IEmbeddedObject)nWLImplementationObject).OwnerObject;
		_nwlDiff = new NWLDiff(val, nWLImplementationObject2, _bIgnoreWhitespace, _bIgnoreComments, bOpposeChanges);
		if (nWLImplementationObject.DefaultViewMode != nWLImplementationObject2.DefaultViewMode)
		{
			_leftNWLViewer.SetImplementationObject(nWLImplementationObject, nWLImplementationObject.DefaultViewMode);
			_rightNWLViewer.SetImplementationObject(nWLImplementationObject2, nWLImplementationObject2.DefaultViewMode);
			_leftNWLViewer.UpdateContent();
			_rightNWLViewer.UpdateContent();
			SyncNetworkHeights();
			_bRejectCompare = true;
			_nwlDiff.RejectCompare();
			string text = nWLImplementationObject2.DefaultViewMode switch
			{
				"Fbd" => Strings.FBDFactoryName, 
				"Ld" => Strings.LDFactoryName, 
				"Il" => Strings.ILFactoryName, 
				_ => nWLImplementationObject2.DefaultViewMode, 
			};
			string text2 = nWLImplementationObject.DefaultViewMode switch
			{
				"Fbd" => Strings.FBDFactoryName, 
				"Ld" => Strings.LDFactoryName, 
				"Il" => Strings.ILFactoryName, 
				_ => nWLImplementationObject.DefaultViewMode, 
			};
			string text3 = string.Format(Strings.NWLErrCouldCompare, _stRightLabel, text, _stLeftLabel, text2);
			((IEngine)APEnvironment.Engine).MessageService.Information(text3);
		}
		else
		{
			_leftNWLViewer.SetImplementationObject(_nwlDiff.GetVirtualLeftNWLImplementationObject(), nWLImplementationObject.DefaultViewMode);
			_rightNWLViewer.SetImplementationObject(_nwlDiff.GetVirtualRightNWLImplementationObject(), nWLImplementationObject.DefaultViewMode);
			_leftNWLViewer.UpdateContent();
			_rightNWLViewer.UpdateContent();
			int[] networkHeights = _leftNWLViewer.GetNetworkHeights();
			int[] networkHeights2 = _rightNWLViewer.GetNetworkHeights();
			_leftNWLViewer.SyncNetworksHeight(networkHeights2);
			_rightNWLViewer.SyncNetworksHeight(networkHeights);
		}
	}

	private void SetAcceptState(int nVirtualNetwork, AcceptState acceptState)
	{
		//IL_0007: Unknown result type (might be due to invalid IL or missing references)
		_nwlDiff.SetAcceptState(nVirtualNetwork, acceptState);
		_nwlDiff.GetVirtualLeftNetwork(nVirtualNetwork);
		INWLImplementationObject virtualLeftNWLImplementationObject = _nwlDiff.GetVirtualLeftNWLImplementationObject();
		if (virtualLeftNWLImplementationObject != null)
		{
			IObject @object = ((IObjectManager)APEnvironment.ObjectMgr).GetObjectToRead(_nLeftProjectHandle, _leftObjectGuid).Object;
			INWLImplementationObject nWLImplementationObject = _implObjProvider.GetNWLImplementationObject(@object);
			_leftNWLViewer.SetImplementationObject(virtualLeftNWLImplementationObject, nWLImplementationObject.DefaultViewMode);
			_nwlDiff.GetVirtualLeftNetwork(nVirtualNetwork);
			_nwlDiff.GetVirtualRightNetwork(nVirtualNetwork);
			_leftNWLViewer.UpdateContent();
			_rightNWLViewer.UpdateContent();
			int[] networkHeights = _leftNWLViewer.GetNetworkHeights();
			int[] networkHeights2 = _rightNWLViewer.GetNetworkHeights();
			_leftNWLViewer.SyncNetworksHeight(networkHeights2);
			_rightNWLViewer.SyncNetworksHeight(networkHeights);
			_leftNWLViewer.SelectedNetwork = nVirtualNetwork;
			_rightNWLViewer.SelectedNetwork = nVirtualNetwork;
		}
	}

	public void SetAllAcceptStates(AcceptState acceptState)
	{
		//IL_001c: Unknown result type (might be due to invalid IL or missing references)
		//IL_0025: Unknown result type (might be due to invalid IL or missing references)
		if (_bRejectCompare || _nwlDiff == null)
		{
			return;
		}
		for (int i = 0; i < _nwlDiff.GetVirtualNetworkCount(); i++)
		{
			if ((int)_nwlDiff.GetDiffState(i) != 0)
			{
				SetAcceptState(i, acceptState);
			}
		}
	}

	public bool IsEverythingAccepted()
	{
		//IL_001d: Unknown result type (might be due to invalid IL or missing references)
		//IL_002b: Unknown result type (might be due to invalid IL or missing references)
		//IL_0035: Invalid comparison between Unknown and I4
		//IL_003e: Unknown result type (might be due to invalid IL or missing references)
		if (_bRejectCompare)
		{
			return false;
		}
		if (_nwlDiff != null)
		{
			for (int i = 0; i < _nwlDiff.GetVirtualNetworkCount(); i++)
			{
				if ((int)_nwlDiff.GetDiffState(i) != 0 && (int)_nwlDiff.GetDiffState(i) != 128 && (int)_nwlDiff.GetAcceptState(i) == 0)
				{
					return false;
				}
			}
		}
		return true;
	}

	public void SetBlockAcceptState(AcceptState state)
	{
		//IL_0016: Unknown result type (might be due to invalid IL or missing references)
		if (GetSelectedDiffRange(bBlock: true, out var nStartVirtualNetwork, out var _, out var nEndVirtualNetwork))
		{
			for (int i = nStartVirtualNetwork; i <= nEndVirtualNetwork; i++)
			{
				SetAcceptState(i, state);
			}
		}
	}

	public void SetSingleAcceptState(AcceptState state)
	{
		//IL_0016: Unknown result type (might be due to invalid IL or missing references)
		if (GetSelectedDiffRange(bBlock: false, out var nStartVirtualNetwork, out var _, out var nEndVirtualNetwork))
		{
			for (int i = nStartVirtualNetwork; i <= nEndVirtualNetwork; i++)
			{
				SetAcceptState(i, state);
			}
		}
	}

	public void SetDisplayMode(DiffDisplayMode mode)
	{
		//IL_0006: Unknown result type (might be due to invalid IL or missing references)
		_splitContainer.Panel2Collapsed = ((Enum)mode).HasFlag((Enum)(object)(DiffDisplayMode)2);
	}

	public int? GetAcceptionCount(DiffState state)
	{
		//IL_0024: Unknown result type (might be due to invalid IL or missing references)
		//IL_0029: Unknown result type (might be due to invalid IL or missing references)
		//IL_002a: Unknown result type (might be due to invalid IL or missing references)
		//IL_0034: Unknown result type (might be due to invalid IL or missing references)
		if (_bRejectCompare)
		{
			return 0;
		}
		int num = 0;
		if (_nwlDiff != null)
		{
			for (int i = 0; i < _nwlDiff.GetVirtualNetworkCount(); i++)
			{
				if ((_nwlDiff.GetDiffState(i) & state) != 0 && (int)_nwlDiff.GetAcceptState(i) != 0)
				{
					return num += 1;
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
		System.ComponentModel.ComponentResourceManager componentResourceManager = new System.ComponentModel.ComponentResourceManager(typeof(_3S.CoDeSys.NWLEditor.NWLEmbeddedDiffViewer));
		this._splitContainer = new System.Windows.Forms.SplitContainer();
		this._leftNWLViewer = new _3S.CoDeSys.NWLEditor.NWLViewer();
		this._rightNWLViewer = new _3S.CoDeSys.NWLEditor.NWLViewer();
		((System.ComponentModel.ISupportInitialize)this._splitContainer).BeginInit();
		this._splitContainer.Panel1.SuspendLayout();
		this._splitContainer.Panel2.SuspendLayout();
		this._splitContainer.SuspendLayout();
		base.SuspendLayout();
		componentResourceManager.ApplyResources(this._splitContainer, "_splitContainer");
		this._splitContainer.Name = "_splitContainer";
		this._splitContainer.Panel1.Controls.Add(this._leftNWLViewer);
		this._splitContainer.Panel2.Controls.Add(this._rightNWLViewer);
		componentResourceManager.ApplyResources(this._leftNWLViewer, "_leftNWLViewer");
		this._leftNWLViewer.Name = "_leftNWLViewer";
		this._leftNWLViewer.ObjectGuid = new System.Guid("00000000-0000-0000-0000-000000000000");
		this._leftNWLViewer.ProjectHandle = 0;
		this._leftNWLViewer.ScrollPosition = new System.Drawing.Point(0, 0);
		componentResourceManager.ApplyResources(this._rightNWLViewer, "_rightNWLViewer");
		this._rightNWLViewer.Name = "_rightNWLViewer";
		this._rightNWLViewer.ObjectGuid = new System.Guid("00000000-0000-0000-0000-000000000000");
		this._rightNWLViewer.ProjectHandle = 0;
		this._rightNWLViewer.ScrollPosition = new System.Drawing.Point(0, 0);
		componentResourceManager.ApplyResources(this, "$this");
		base.AutoScaleMode = System.Windows.Forms.AutoScaleMode.Font;
		base.Controls.Add(this._splitContainer);
		base.Name = "NWLEmbeddedDiffViewer";
		this._splitContainer.Panel1.ResumeLayout(false);
		this._splitContainer.Panel2.ResumeLayout(false);
		((System.ComponentModel.ISupportInitialize)this._splitContainer).EndInit();
		this._splitContainer.ResumeLayout(false);
		base.ResumeLayout(false);
	}
}
