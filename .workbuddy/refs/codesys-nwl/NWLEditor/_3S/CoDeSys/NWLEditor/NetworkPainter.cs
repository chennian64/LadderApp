#define DEBUG
using System;
using System.Collections;
using System.Diagnostics;
using System.Drawing;
using System.Linq;
using System.Windows.Forms;
using _3S.CoDeSys.Controls.Controls;
using _3S.CoDeSys.NWLObject;
using _3S.CoDeSys.OnlineUI;
using _3S.CoDeSys.Utilities;

namespace _3S.CoDeSys.NWLEditor;

internal class NetworkPainter
{
	private class TmpTextBreak
	{
		internal int X { get; private set; }

		internal NWLTextCell Cell { get; private set; }

		internal bool LeftToRight { get; private set; }

		internal TmpTextBreak(int nX, NWLTextCell cell, bool bLeftToRight)
		{
			X = nX;
			Cell = cell;
			LeftToRight = bLeftToRight;
		}
	}

	private class NavigationsCellCreator : IBoxTreeVisitor4, IBoxTreeVisitor3, IBoxTreeVisitor2, IBoxTreeVisitor
	{
		private Hashtable _table;

		private NetworkPainter _painter;

		private int _iHeight;

		private int _nConnectorWidth;

		private int _nConnectorHeight;

		private Size _szStandardConnector;

		private Size _szNarrowConnector;

		private bool _bFirstParallelBranchIn;

		private bool _bFirstParallelBranchOut;

		private bool _bAllowBranchEnd;

		private LDictionary<long, BoxPinGroups> _pinGroupsOfObject;

		public bool AllowBranchEnd
		{
			get
			{
				return _bAllowBranchEnd;
			}
			set
			{
				_bAllowBranchEnd = value;
			}
		}

		public NavigationsCellCreator(Hashtable table, NetworkPainter painter)
		{
			_table = table;
			_painter = painter;
			_pinGroupsOfObject = painter.PinGroupsOfObject;
			_iHeight = _painter._iHeight;
			_nConnectorWidth = _iHeight * 4;
			_nConnectorHeight = _iHeight + (_iHeight - 1) % 2 - 4;
			_szStandardConnector = new Size(_nConnectorWidth, _nConnectorHeight);
			_szNarrowConnector = new Size(_nConnectorWidth / 2, _nConnectorHeight);
		}

		public void Visit(IBoxTreeTerminator ibtt)
		{
			AbstractNWLCell cell = GetCell((INWLItem)(object)ibtt);
			if (cell == null)
			{
				return;
			}
			INeighborCells neighborCells = cell as INeighborCells;
			Debug.Assert(neighborCells != null);
			if (neighborCells.RightCell is NWLBoxConnectorCell && (neighborCells.RightCell as NWLBoxConnectorCell).Input)
			{
				NWLBoxConnectorCell nWLBoxConnectorCell = neighborCells.RightCell as NWLBoxConnectorCell;
				if (nWLBoxConnectorCell.Left - cell.Right > 0)
				{
					Rectangle absoluteBounds = nWLBoxConnectorCell.AbsoluteBounds;
					int val = nWLBoxConnectorCell.Left - cell.Right;
					val = Math.Max(val, nWLBoxConnectorCell.Width);
					nWLBoxConnectorCell.Location = new Point(nWLBoxConnectorCell.Right - val, nWLBoxConnectorCell.Top);
					nWLBoxConnectorCell.Size = new Size(val, nWLBoxConnectorCell.Height);
					Rectangle absoluteBounds2 = nWLBoxConnectorCell.AbsoluteBounds;
					nWLBoxConnectorCell.ModifierRectangle = new Rectangle(new Point(absoluteBounds.X - absoluteBounds2.X), absoluteBounds.Size);
				}
			}
		}

		public void VisitDemux(IBoxTreeDemux ibtdm)
		{
			if (ibtdm.Input != null)
			{
				ibtdm.Input.Visit((IBoxTreeVisitor)(object)this);
			}
		}

		public void VisitMux(IBoxTreeMux ibtm)
		{
			GetCell((INWLItem)(object)ibtm);
		}

		public void VisitOperand(IBoxTreeOperand ibto)
		{
			AbstractNWLCell cell = GetCell((INWLItem)(object)ibto);
			if (cell == null || !(cell is NWLContactCell))
			{
				return;
			}
			NWLContactCell nWLContactCell = cell as NWLContactCell;
			if (nWLContactCell.RightCell is NWLContactCell)
			{
				NWLContactCell nWLContactCell2 = nWLContactCell.RightCell as NWLContactCell;
				NWLNavigationConnectorCell nWLNavigationConnectorCell = new NWLNavigationConnectorCell(nWLContactCell2);
				nWLNavigationConnectorCell.Location = new Point((nWLContactCell.Right + nWLContactCell.Left) / 2 + _nConnectorHeight, (nWLContactCell2.Top + nWLContactCell2.Bottom) / 2 - _nConnectorHeight / 2);
				nWLNavigationConnectorCell.Size = new Size((nWLContactCell2.Right + nWLContactCell2.Left) / 2 - _nConnectorHeight - nWLNavigationConnectorCell.Left, _nConnectorHeight);
				nWLNavigationConnectorCell.AcceptsBranchEnd = _bAllowBranchEnd;
				BoxTreePainter.SetMutualHorizontalNeighborLinks(nWLContactCell, nWLNavigationConnectorCell);
				BoxTreePainter.SetMutualHorizontalNeighborLinks(nWLNavigationConnectorCell, nWLContactCell2);
				_painter._networkCell.Cells.Add(nWLNavigationConnectorCell);
			}
			else if (nWLContactCell.RightCell is NWLBoxConnectorCell && (nWLContactCell.RightCell as NWLBoxConnectorCell).Input)
			{
				NWLBoxConnectorCell nWLBoxConnectorCell = nWLContactCell.RightCell as NWLBoxConnectorCell;
				Rectangle absoluteBounds = nWLBoxConnectorCell.AbsoluteBounds;
				nWLBoxConnectorCell.Location = new Point((nWLContactCell.Left + nWLContactCell.Right) / 2 + _nConnectorHeight, nWLBoxConnectorCell.Top);
				nWLBoxConnectorCell.Size = new Size(absoluteBounds.Right - nWLBoxConnectorCell.Left, _nConnectorHeight);
				Rectangle absoluteBounds2 = nWLBoxConnectorCell.AbsoluteBounds;
				nWLBoxConnectorCell.ModifierRectangle = new Rectangle(new Point(absoluteBounds.X - absoluteBounds2.X, 0), absoluteBounds.Size);
			}
			else if (nWLContactCell.RightCell is NWLBraceConnectorCell && !(nWLContactCell.RightCell as NWLBraceConnectorCell).Input)
			{
				NWLBraceConnectorCell nWLBraceConnectorCell = nWLContactCell.RightCell as NWLBraceConnectorCell;
				NWLNavigationConnectorCell nWLNavigationConnectorCell2 = new NWLNavigationConnectorCell(nWLContactCell);
				nWLNavigationConnectorCell2.Position = Pos.Right;
				nWLNavigationConnectorCell2.Location = new Point((nWLContactCell.Left + nWLContactCell.Right) / 2 + _nConnectorHeight, (nWLContactCell.Top + nWLContactCell.Bottom) / 2 - _nConnectorHeight / 2);
				nWLNavigationConnectorCell2.Size = new Size((nWLBraceConnectorCell.Right + nWLBraceConnectorCell.Left) / 2 - nWLNavigationConnectorCell2.Left, _nConnectorHeight);
				nWLNavigationConnectorCell2.AcceptsBranchEnd = _bAllowBranchEnd;
				BoxTreePainter.SetMutualHorizontalNeighborLinks(nWLContactCell, nWLNavigationConnectorCell2);
				if (_bFirstParallelBranchOut)
				{
					nWLBraceConnectorCell.LeftCell = nWLNavigationConnectorCell2;
					_bFirstParallelBranchOut = false;
				}
				nWLNavigationConnectorCell2.RightCell = nWLBraceConnectorCell;
				_painter._networkCell.Cells.Add(nWLNavigationConnectorCell2);
			}
			else if (nWLContactCell.RightCell is NWLBraceConnectorCell && (nWLContactCell.RightCell as NWLBraceConnectorCell).Input)
			{
				NWLBraceConnectorCell nWLBraceConnectorCell2 = nWLContactCell.RightCell as NWLBraceConnectorCell;
				NWLNavigationConnectorCell nWLNavigationConnectorCell3 = new NWLNavigationConnectorCell(nWLContactCell);
				nWLNavigationConnectorCell3.Position = Pos.Right;
				nWLNavigationConnectorCell3.Location = new Point((nWLContactCell.Left + nWLContactCell.Right) / 2 + _nConnectorHeight, (nWLContactCell.Top + nWLContactCell.Bottom) / 2 - _nConnectorHeight / 2);
				nWLNavigationConnectorCell3.Size = new Size((nWLBraceConnectorCell2.Right + nWLBraceConnectorCell2.Left) / 2 - nWLNavigationConnectorCell3.Left, _nConnectorHeight);
				nWLNavigationConnectorCell3.AcceptsBranchEnd = _bAllowBranchEnd;
				BoxTreePainter.SetMutualHorizontalNeighborLinks(nWLContactCell, nWLNavigationConnectorCell3);
				BoxTreePainter.SetMutualHorizontalNeighborLinks(nWLNavigationConnectorCell3, nWLBraceConnectorCell2);
				_painter._networkCell.Cells.Add(nWLNavigationConnectorCell3);
			}
			else if (nWLContactCell.RightCell is NWLBranchConnectorCell)
			{
				NWLBranchConnectorCell nWLBranchConnectorCell = nWLContactCell.RightCell as NWLBranchConnectorCell;
				NWLNavigationConnectorCell nWLNavigationConnectorCell4 = new NWLNavigationConnectorCell(nWLContactCell);
				nWLNavigationConnectorCell4.Position = Pos.Right;
				nWLNavigationConnectorCell4.Location = new Point((nWLContactCell.Left + nWLContactCell.Right) / 2 + _nConnectorHeight, (nWLContactCell.Top + nWLContactCell.Bottom) / 2 - _nConnectorHeight / 2);
				nWLNavigationConnectorCell4.Size = new Size(nWLBranchConnectorCell.Left - nWLNavigationConnectorCell4.Left, _nConnectorHeight);
				nWLNavigationConnectorCell4.AcceptsBranchEnd = _bAllowBranchEnd;
				BoxTreePainter.SetMutualHorizontalNeighborLinks(nWLContactCell, nWLNavigationConnectorCell4);
				BoxTreePainter.SetMutualHorizontalNeighborLinks(nWLNavigationConnectorCell4, nWLBranchConnectorCell);
				_painter._networkCell.Cells.Add(nWLNavigationConnectorCell4);
			}
			if (nWLContactCell.LeftCell is NWLBoxConnectorCell && !(nWLContactCell.LeftCell as NWLBoxConnectorCell).Input)
			{
				NWLBoxConnectorCell nWLBoxConnectorCell2 = nWLContactCell.LeftCell as NWLBoxConnectorCell;
				nWLBoxConnectorCell2.ModifierRectangle = new Rectangle(Point.Empty, nWLBoxConnectorCell2.Size);
				nWLBoxConnectorCell2.Size = new Size((nWLContactCell.Right + nWLContactCell.Left) / 2 - _nConnectorHeight - nWLBoxConnectorCell2.Left, nWLBoxConnectorCell2.Height);
			}
			else if (nWLContactCell.LeftCell is NWLBraceConnectorCell && (nWLContactCell.LeftCell as NWLBraceConnectorCell).Input)
			{
				NWLBraceConnectorCell nWLBraceConnectorCell3 = nWLContactCell.LeftCell as NWLBraceConnectorCell;
				NWLNavigationConnectorCell nWLNavigationConnectorCell5 = new NWLNavigationConnectorCell(nWLContactCell);
				nWLNavigationConnectorCell5.Location = new Point(nWLContactCell.LeftCell.Location.X + nWLContactCell.LeftCell.Width / 2, (nWLContactCell.Top + nWLContactCell.Bottom) / 2 - _nConnectorHeight / 2);
				nWLNavigationConnectorCell5.Size = new Size(nWLContactCell.Width / 2 - _nConnectorHeight, _nConnectorHeight);
				nWLNavigationConnectorCell5.AcceptsBranchEnd = _bAllowBranchEnd;
				nWLNavigationConnectorCell5.LeftCell = nWLBraceConnectorCell3;
				if (_bFirstParallelBranchIn)
				{
					nWLBraceConnectorCell3.RightCell = nWLNavigationConnectorCell5;
					_bFirstParallelBranchIn = false;
				}
				BoxTreePainter.SetMutualHorizontalNeighborLinks(nWLNavigationConnectorCell5, nWLContactCell);
				_painter._networkCell.Cells.Add(nWLNavigationConnectorCell5);
			}
			else if (nWLContactCell.LeftCell is NWLBraceConnectorCell && !(nWLContactCell.LeftCell as NWLBraceConnectorCell).Input)
			{
				NWLBraceConnectorCell leftNeighbor = nWLContactCell.LeftCell as NWLBraceConnectorCell;
				NWLNavigationConnectorCell nWLNavigationConnectorCell6 = new NWLNavigationConnectorCell(nWLContactCell)
				{
					Location = new Point(nWLContactCell.Left, (nWLContactCell.Top + nWLContactCell.Bottom) / 2 - _nConnectorHeight / 2),
					Size = new Size(nWLContactCell.Width / 2 - _nConnectorHeight, _nConnectorHeight),
					AcceptsBranchEnd = _bAllowBranchEnd
				};
				BoxTreePainter.SetMutualHorizontalNeighborLinks(leftNeighbor, nWLNavigationConnectorCell6);
				BoxTreePainter.SetMutualHorizontalNeighborLinks(nWLNavigationConnectorCell6, nWLContactCell);
				_painter._networkCell.Cells.Add(nWLNavigationConnectorCell6);
			}
			else if (nWLContactCell.LeftCell == null)
			{
				NWLNavigationConnectorCell nWLNavigationConnectorCell7 = new NWLNavigationConnectorCell(nWLContactCell);
				nWLNavigationConnectorCell7.Location = new Point(nWLContactCell.Left, (nWLContactCell.Top + nWLContactCell.Bottom) / 2 - _nConnectorHeight / 2);
				nWLNavigationConnectorCell7.Size = new Size((nWLContactCell.Right - nWLContactCell.Left) / 2 - _nConnectorHeight, _nConnectorHeight);
				nWLNavigationConnectorCell7.AcceptsBranchEnd = _bAllowBranchEnd;
				BoxTreePainter.SetMutualHorizontalNeighborLinks(nWLNavigationConnectorCell7, nWLContactCell);
				_painter._networkCell.Cells.Add(nWLNavigationConnectorCell7);
			}
		}

		public void VisitBox(IBoxTreeBox ibtb)
		{
			NWLBoxCell nWLBoxCell = GetCell((INWLItem)(object)ibtb) as NWLBoxCell;
			BoxPinGroups boxPinGroups = null;
			if (_pinGroupsOfObject != null)
			{
				boxPinGroups = _pinGroupsOfObject[((INWLItem)ibtb).Id];
				PrimaryPinGroup primaryPinGroup = boxPinGroups.PrimaryPinGroup;
			}
			else
			{
				PrimaryPinGroup primaryPinGroup = Common.CreateMainPinGroup(ibtb);
				boxPinGroups = new BoxPinGroups(primaryPinGroup);
				if (nWLBoxCell != null)
				{
					NWLBoxConnectorCell[] inputConnectors = nWLBoxCell.InputConnectors;
					NWLBoxConnectorCell[] outputConnectors = nWLBoxCell.OutputConnectors;
					for (int i = 0; i < ibtb.InputItemList.Length; i++)
					{
						primaryPinGroup.InputPins[i].ConnectorCell = inputConnectors[i];
					}
					for (int j = 0; j < outputConnectors.Length; j++)
					{
						primaryPinGroup.OutputPins[j].ConnectorCell = outputConnectors[j];
					}
				}
			}
			if (boxPinGroups != null && nWLBoxCell != null)
			{
				foreach (IPinGroup allPinGroup in boxPinGroups.AllPinGroups)
				{
					if (allPinGroup.State != GroupState.Expanded)
					{
						continue;
					}
					InputPin[] inputPins = allPinGroup.InputPins;
					foreach (InputPin obj in inputPins)
					{
						NWLBoxConnectorCell connectorCell = obj.ConnectorCell;
						IBoxTree inputTree = obj.InputTree;
						if (inputTree is IBoxTreeBox)
						{
							if (GetCell((INWLItem)(object)inputTree) is NWLBoxCell && connectorCell.LeftCell != null && connectorCell.LeftCell is NWLBoxConnectorCell)
							{
								NWLBoxConnectorCell nWLBoxConnectorCell = connectorCell.LeftCell as NWLBoxConnectorCell;
								int num = (connectorCell.Right - nWLBoxConnectorCell.Left) / 2;
								nWLBoxConnectorCell.ModifierRectangle = new Rectangle(Point.Empty, nWLBoxConnectorCell.Size);
								nWLBoxConnectorCell.Width = num;
								Rectangle absoluteBounds = connectorCell.AbsoluteBounds;
								connectorCell.Location = new Point(connectorCell.Right - num, connectorCell.Top);
								connectorCell.Width = num;
								Rectangle absoluteBounds2 = connectorCell.AbsoluteBounds;
								connectorCell.ModifierRectangle = new Rectangle(new Point(absoluteBounds.X - absoluteBounds2.X, 0), absoluteBounds.Size);
							}
						}
						else if (inputTree is IBoxTreeDemux)
						{
							NWLBranchConnectorCell nWLBranchConnectorCell = connectorCell.LeftCell as NWLBranchConnectorCell;
							Rectangle absoluteBounds3 = connectorCell.AbsoluteBounds;
							connectorCell.Size = new Size(connectorCell.Right - nWLBranchConnectorCell.Right, connectorCell.Height);
							connectorCell.Location = new Point(nWLBranchConnectorCell.Right, connectorCell.Top);
							Rectangle absoluteBounds4 = connectorCell.AbsoluteBounds;
							connectorCell.ModifierRectangle = new Rectangle(new Point(absoluteBounds3.X - absoluteBounds4.X), absoluteBounds3.Size);
						}
					}
					OutputPin[] outputPins = allPinGroup.OutputPins;
					for (int k = 0; k < outputPins.Length; k++)
					{
						NWLBoxConnectorCell connectorCell2 = outputPins[k].ConnectorCell;
						if (connectorCell2.RightCell is NWLBranchConnectorCell)
						{
							NWLBranchConnectorCell nWLBranchConnectorCell2 = connectorCell2.RightCell as NWLBranchConnectorCell;
							connectorCell2.ModifierRectangle = new Rectangle(Point.Empty, nWLBranchConnectorCell2.Size);
							connectorCell2.Size = new Size(nWLBranchConnectorCell2.Left - connectorCell2.Left, _nConnectorHeight);
						}
						else if (connectorCell2.RightCell is NWLBraceConnectorCell)
						{
							NWLBraceConnectorCell nWLBraceConnectorCell = connectorCell2.RightCell as NWLBraceConnectorCell;
							connectorCell2.ModifierRectangle = new Rectangle(Point.Empty, connectorCell2.Size);
							connectorCell2.Size = new Size(Math.Max(nWLBraceConnectorCell.Left - connectorCell2.Left, connectorCell2.Width), _nConnectorHeight);
						}
					}
				}
			}
			bool flag = true;
			foreach (IPinGroup allPinGroup2 in boxPinGroups.AllPinGroups)
			{
				if (allPinGroup2.State != GroupState.Expanded)
				{
					continue;
				}
				InputPin[] inputPins = allPinGroup2.InputPins;
				for (int k = 0; k < inputPins.Length; k++)
				{
					IBoxTree inputTree2 = inputPins[k].InputTree;
					if (ibtb.BoxType.ToUpperInvariant().Trim() == "OR" && flag)
					{
						_bFirstParallelBranchIn = (_bFirstParallelBranchOut = true);
					}
					inputTree2.Visit((IBoxTreeVisitor)(object)this);
					flag = false;
				}
			}
		}

		public void VisitAssign(IBoxTreeAssign ibta)
		{
			NWLMainConnectorCell nWLMainConnectorCell = GetCell((INWLItem)(object)ibta) as NWLMainConnectorCell;
			Debug.Assert(nWLMainConnectorCell != null);
			GfxCell leftCell = nWLMainConnectorCell.LeftCell;
			if (leftCell != null)
			{
				if (leftCell is NWLBoxConnectorCell && !(leftCell as NWLBoxConnectorCell).Input)
				{
					NWLBoxConnectorCell nWLBoxConnectorCell = leftCell as NWLBoxConnectorCell;
					nWLBoxConnectorCell.ModifierRectangle = new Rectangle(Point.Empty, nWLBoxConnectorCell.Size);
					int val = nWLMainConnectorCell.Left - nWLBoxConnectorCell.Left;
					nWLBoxConnectorCell.Size = new Size(Math.Min(_szNarrowConnector.Width, val), _szNarrowConnector.Height);
				}
				if (nWLMainConnectorCell.Right - leftCell.Right - _nConnectorHeight / 2 > nWLMainConnectorCell.Width)
				{
					Size size = nWLMainConnectorCell.Size;
					nWLMainConnectorCell.Width = nWLMainConnectorCell.Right - leftCell.Right - _nConnectorHeight / 2;
					nWLMainConnectorCell.Location = new Point(leftCell.Right + _nConnectorHeight / 2, nWLMainConnectorCell.Location.Y);
					nWLMainConnectorCell.ModifierRectangle = new Rectangle(new Point(nWLMainConnectorCell.Width / 2, 0), size);
				}
			}
			ibta.RValue.Visit((IBoxTreeVisitor)(object)this);
		}

		private AbstractNWLCell GetCell(INWLItem item)
		{
			if (_table.ContainsKey(item.Id))
			{
				return _table[item.Id] as AbstractNWLCell;
			}
			return null;
		}

		public void Visit(IBoxTreeParallel ibtp)
		{
			if (ibtp.Input != null)
			{
				ibtp.Input.Visit((IBoxTreeVisitor)(object)this);
			}
			_bFirstParallelBranchIn = (_bFirstParallelBranchOut = true);
			IBoxTree[] trees = ibtp.Trees;
			for (int i = 0; i < trees.Length; i++)
			{
				trees[i].Visit((IBoxTreeVisitor)(object)this);
				_bFirstParallelBranchIn = (_bFirstParallelBranchOut = false);
			}
		}
	}

	private IAdapter _adapter;

	private OnlineState _onlineState;

	private bool _bInOnlineMode;

	private MetricsHelper _metrics;

	private EventsHandlerHelper _ehHelper;

	private TextContextFactory _contexts;

	private MonitoringHelper _monitor;

	private NWLNetworkCell _networkCell;

	private INetwork _inw;

	private NWLDisplayMode _dmGlobalMode;

	private Point _p;

	private INWLOnlineValue _onlinePowerRail;

	private int _nProjectHandle;

	private Guid _guidObject;

	private bool _bFlowControlEnabled;

	private int _xWindowWidth;

	private int _iHeight;

	private string _stActionName;

	private bool _bPrint;

	private bool _bReadOnly;

	private bool _bLineBreaksEnabled;

	private int _iVariableOperandHeight;

	private int _iOtherOperandHeight;

	private int _yTreeTop;

	private LDictionary<int, BranchInformation> _branches;

	private SubNetworkInfo[] _snis;

	private bool[] _subnetworkLayouted;

	private int _xOffset;

	private int _yOffset;

	private int _iConnectorHeight;

	private int _iConnectorWidth;

	private int _yTop = int.MaxValue;

	private int _nPageBreakIndex;

	private GfxCell _cellLastSubnetwork;

	private OnlineValuesTable _ovTable;

	private Hashtable _table;

	private NWLCurrentSelection _startPoint;

	private bool _bStartPointMarked;

	private LDictionary<long, BoxPinGroups> _pinGroupsOfObject;

	private Rectangle _networkHeaderBounds = Rectangle.Empty;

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
		}
	}

	public bool InOnlineView
	{
		get
		{
			return _bInOnlineMode;
		}
		set
		{
			_bInOnlineMode = value;
		}
	}

	public MetricsHelper Metrics
	{
		get
		{
			return _metrics;
		}
		set
		{
			_metrics = value;
		}
	}

	public NWLCurrentSelection StartPoint => _startPoint;

	public int PageBreakIndex
	{
		get
		{
			return _nPageBreakIndex;
		}
		set
		{
			_nPageBreakIndex = value;
		}
	}

	public bool MarkStartPointSuccessful => _bStartPointMarked;

	public LDictionary<long, BoxPinGroups> PinGroupsOfObject => _pinGroupsOfObject;

	private void DrawILNetwork(IAdapter adapter)
	{
		//IL_001e: Unknown result type (might be due to invalid IL or missing references)
		NWLNetworkCell networkCell = _networkCell;
		INetwork inw = _inw;
		new BoxTreePainter(networkCell, (INetworkWithIL)(object)((inw is INetworkWithIL) ? inw : null), _metrics, _ehHelper, OnlineState, _bFlowControlEnabled, _monitor, _ovTable, _contexts, _stActionName, _bPrint, _bReadOnly, _inw.OutCommented, adapter).DrawILNetwork(_p, _xWindowWidth);
	}

	public NetworkPainter(IAdapter adapter, NWLNetworkCell boxNetwork, int nProjectHandle, Guid guidObject, INetwork inw, NWLDisplayMode dmGlobalMode, NWLCurrentSelection startPoint, MetricsHelper metrics, EventsHandlerHelper ehHelper, TextContextFactory context, MonitoringHelper monitor, OnlineValuesTable ovTable, bool bFlowControlEnabled, int xWindowWidth, bool bPrint, bool bReadOnly, bool bLineBreaksEnabled, string stActionName, int nPageBreakIndex, LDictionary<long, BoxPinGroups> pinGroupsOfObject)
	{
		//IL_0042: Unknown result type (might be due to invalid IL or missing references)
		//IL_0044: Unknown result type (might be due to invalid IL or missing references)
		_adapter = adapter;
		_networkCell = boxNetwork;
		_nProjectHandle = nProjectHandle;
		_guidObject = guidObject;
		_inw = inw;
		_dmGlobalMode = dmGlobalMode;
		_metrics = metrics;
		_ehHelper = ehHelper;
		_contexts = context;
		_monitor = monitor;
		_ovTable = ovTable;
		_xWindowWidth = xWindowWidth;
		_bFlowControlEnabled = bFlowControlEnabled;
		_bPrint = bPrint;
		_bReadOnly = bReadOnly;
		_bLineBreaksEnabled = bLineBreaksEnabled;
		_iHeight = metrics.StandardHeight;
		_stActionName = stActionName;
		_iHeight = metrics.StandardHeight;
		int num = _iHeight / 2;
		_iConnectorHeight = _iHeight + (_iHeight - 1) % 2 - 4;
		_iConnectorWidth = num + (num - 1) % 2;
		_nPageBreakIndex = nPageBreakIndex;
		boxNetwork.LeftCell = (boxNetwork.RightCell = null);
		boxNetwork.NavigationFirstCell = (boxNetwork.NavigationLastCell = null);
		_table = new Hashtable();
		_startPoint = startPoint;
		_bStartPointMarked = false;
		_pinGroupsOfObject = pinGroupsOfObject;
	}

	private void PageBreaks()
	{
		GfxCellCollection cells = _networkCell.Cells;
		LList<NWLBoxCell> lList = new LList<NWLBoxCell>();
		LList<AbstractNWLConnectorCell> lList2 = new LList<AbstractNWLConnectorCell>();
		LList<NWLConnectionCell> lList3 = new LList<NWLConnectionCell>();
		string text = "         ";
		using (Font font = new Font(Options.Singleton.Font, Options.Singleton.FontSize))
		{
			_ = _metrics.Graphics.MeasureString(text, font).Width;
			_ = text.Length;
		}
		LList<Tuple<TmpTextBreak, TmpTextBreak>> lList4 = new LList<Tuple<TmpTextBreak, TmpTextBreak>>();
		LDictionary<object, int> lDictionary = new LDictionary<object, int>();
		int num = _xWindowWidth;
		while (true)
		{
			int num2 = 0;
			bool flag = false;
			int num3 = 0;
			string text2 = text;
			for (int i = 0; i < cells.Count; i++)
			{
				GfxCell gfxCell = cells[i];
				if (gfxCell is NWLTextCell)
				{
					continue;
				}
				if (gfxCell.Width >= _xWindowWidth - 5 * _iHeight)
				{
					if (gfxCell is NWLBoxCell)
					{
						if (gfxCell.Left < num && num - gfxCell.Left < _xWindowWidth)
						{
							lList.Add(gfxCell as NWLBoxCell);
						}
					}
					else if (gfxCell is GfxContainerCell && gfxCell.Cells.Count > 0 && gfxCell.Cells[gfxCell.Cells.Count - 1] is NWLTextCell { AbsoluteBounds: var absoluteBounds } nWLTextCell && absoluteBounds.Left < num && nWLTextCell.AbsoluteBounds.Right > num)
					{
						flag = true;
					}
				}
				else if (gfxCell.Right > num)
				{
					flag = true;
					if (!(gfxCell is NWLConnectionCell) && num - gfxCell.Left > num3)
					{
						num3 = num - gfxCell.Left;
					}
				}
			}
			if (!flag)
			{
				break;
			}
			bool[] array = new bool[cells.Count];
			for (int j = 0; j < cells.Count; j++)
			{
				array[j] = false;
			}
			for (int k = 0; k < cells.Count; k++)
			{
				GfxCell gfxCell2 = cells[k];
				int num4 = 0;
				if (gfxCell2 is NWLTextCell || !(gfxCell2 is GfxContainerCell) || gfxCell2.Cells.Count <= 0 || !(gfxCell2.Cells[gfxCell2.Cells.Count - 1] is NWLTextCell { AbsoluteBounds: var absoluteBounds2 } nWLTextCell2) || absoluteBounds2.Left >= num || nWLTextCell2.AbsoluteBounds.Right <= num)
				{
					continue;
				}
				flag = true;
				int num5 = 0;
				nWLTextCell2.TextChanged -= _ehHelper.TextChangedHandler;
				int nCharIndex = GetPageBreakCharIndex(num, nWLTextCell2);
				int num6 = nWLTextCell2.Text.LastIndexOfAny(Common.TokenDelimiters, nCharIndex, nCharIndex);
				if (num6 > 0 && num6 < nCharIndex)
				{
					text2 = CreateStringBreakTextByDelimiter(nWLTextCell2, num, num6, " ", nCharIndex);
					num5 = num6 + 1;
					if (num5 < 0 || num5 >= nWLTextCell2.Text.Length)
					{
						continue;
					}
					nWLTextCell2.Text = nWLTextCell2.Text.Insert(num6 + 1, text2);
					num4 = nWLTextCell2.GetPreferredSize(_metrics.Graphics).Width - nWLTextCell2.AbsoluteBounds.Width;
					if (Options.Singleton.PrintMarkConnections)
					{
						using Font font2 = new Font(Options.Singleton.Font, Options.Singleton.FontSize);
						SizeF sizeF = _metrics.Graphics.MeasureString(nWLTextCell2.Text.Substring(0, num6), font2);
						TmpTextBreak item = new TmpTextBreak(nWLTextCell2.AbsoluteBounds.Left + (int)sizeF.Width + 76, nWLTextCell2, bLeftToRight: true);
						TmpTextBreak item2 = new TmpTextBreak(num - 15, nWLTextCell2, bLeftToRight: false);
						lList4.Add(new Tuple<TmpTextBreak, TmpTextBreak>(item, item2));
					}
				}
				else
				{
					text2 = CreateStringBreakTextByPage(nWLTextCell2, num, text, out nCharIndex);
					if (lDictionary.TryGetValue(nWLTextCell2.Tag, out var value))
					{
						num5 = nCharIndex - value - text2.Length / 2;
						if (num5 < 0 || num5 >= nWLTextCell2.Text.Length)
						{
							continue;
						}
						value++;
						nWLTextCell2.Text = nWLTextCell2.Text.Insert(num5, text2);
						lDictionary[nWLTextCell2.Tag] = value;
					}
					else
					{
						num5 = nCharIndex - 1 - text2.Length / 2;
						if (num5 < 0 || num5 >= nWLTextCell2.Text.Length)
						{
							continue;
						}
						nWLTextCell2.Text = nWLTextCell2.Text.Insert(num5, text);
						lDictionary[nWLTextCell2.Tag] = 1;
					}
					num4 = nWLTextCell2.GetPreferredSize(_metrics.Graphics).Width - nWLTextCell2.AbsoluteBounds.Width;
					if (Options.Singleton.PrintMarkConnections)
					{
						TmpTextBreak item3 = new TmpTextBreak(num, nWLTextCell2, bLeftToRight: true);
						TmpTextBreak item4 = new TmpTextBreak(num, nWLTextCell2, bLeftToRight: false);
						lList4.Add(new Tuple<TmpTextBreak, TmpTextBreak>(item3, item4));
					}
				}
				if (num4 > 0)
				{
					num2 = Math.Max(num4, num2);
					nWLTextCell2.Width += num4;
					gfxCell2.Width += num4;
					_networkCell.Width += num4;
					_networkCell.Control.Width += num4;
					array[k] = true;
				}
			}
			num3 = ((num2 <= 0 || num2 <= (int)(4.5f * (float)_iHeight)) ? (num3 + (int)(4.5f * (float)_iHeight)) : (num3 + num2));
			LList<NWLConnectionCell> lList5 = new LList<NWLConnectionCell>();
			for (int l = 0; l < cells.Count; l++)
			{
				if (!(cells[l] is AbstractNWLConnectorCell abstractNWLConnectorCell))
				{
					continue;
				}
				int num7 = (abstractNWLConnectorCell.Top + abstractNWLConnectorCell.Bottom) / 2;
				bool flag2 = true;
				NWLBoxCell nWLBoxCell = null;
				for (int m = 0; m < lList.Count; m++)
				{
					nWLBoxCell = lList[m];
					if (nWLBoxCell.Top >= num7 || nWLBoxCell.Bottom <= num7 || Math.Abs(abstractNWLConnectorCell.Left - nWLBoxCell.Right) > 2)
					{
						continue;
					}
					flag2 = false;
					if (abstractNWLConnectorCell.NonMovable)
					{
						continue;
					}
					abstractNWLConnectorCell.NonMovable = true;
					NWLConnectionCell item5 = null;
					for (int n = 0; n < cells.Count; n++)
					{
						GfxCell gfxCell3 = cells[n];
						if (gfxCell3 is NWLConnectionCell && (gfxCell3.Top == num7 || gfxCell3.Bottom == num7) && Math.Abs(gfxCell3.Left - abstractNWLConnectorCell.Right) <= 2)
						{
							item5 = (NWLConnectionCell)gfxCell3;
							break;
						}
					}
					lList2.Add(abstractNWLConnectorCell);
					lList3.Add(item5);
				}
				if (!flag2)
				{
					continue;
				}
				if (abstractNWLConnectorCell.Right > num)
				{
					if (abstractNWLConnectorCell.Left < num)
					{
						NWLConnectionCell nWLConnectionCell = new NWLConnectionCell();
						nWLConnectionCell.Height = 0;
						nWLConnectionCell.Width = num3;
						nWLConnectionCell.Location = new Point(abstractNWLConnectorCell.Left, num7);
						nWLConnectionCell.Attributes = abstractNWLConnectorCell.Attributes;
						lList5.Add(nWLConnectionCell);
					}
					abstractNWLConnectorCell.Location = new Point(abstractNWLConnectorCell.Left + num3, abstractNWLConnectorCell.Top);
					continue;
				}
				GfxCell gfxCell4 = null;
				for (int num8 = 0; num8 < cells.Count; num8++)
				{
					GfxCell gfxCell5 = cells[num8];
					if ((gfxCell5 is NWLBoxCell || gfxCell5 is GfxContainerCell) && gfxCell5.Top < num7 && gfxCell5.Bottom > num7 && Math.Abs(abstractNWLConnectorCell.Right - gfxCell5.Left) <= 2)
					{
						gfxCell4 = gfxCell5;
						break;
					}
				}
				if (gfxCell4 != null && gfxCell4.Left < num && gfxCell4.Right > num && gfxCell4.Width < _xWindowWidth - 5 * _iHeight)
				{
					NWLConnectionCell nWLConnectionCell = new NWLConnectionCell();
					nWLConnectionCell.Height = 0;
					nWLConnectionCell.Width = num3;
					nWLConnectionCell.Location = new Point(abstractNWLConnectorCell.Left, num7);
					nWLConnectionCell.Attributes = abstractNWLConnectorCell.Attributes;
					lList5.Add(nWLConnectionCell);
					abstractNWLConnectorCell.Location = new Point(abstractNWLConnectorCell.Left + num3, abstractNWLConnectorCell.Top);
				}
			}
			for (int num9 = 0; num9 < cells.Count; num9++)
			{
				GfxCell gfxCell6 = cells[num9];
				if ((gfxCell6 is NWLBoxCell && gfxCell6.Left < num && gfxCell6.Width >= _xWindowWidth - 5 * _iHeight) || gfxCell6 is AbstractNWLConnectorCell || gfxCell6 is NWLTextCell || gfxCell6.Right <= num)
				{
					continue;
				}
				if (gfxCell6 is NWLContactCell && gfxCell6.Left < num)
				{
					NWLConnectionCell nWLConnectionCell = new NWLConnectionCell();
					nWLConnectionCell.Height = 0;
					nWLConnectionCell.Width = num3;
					nWLConnectionCell.Location = new Point(gfxCell6.Left, (gfxCell6.Top + gfxCell6.Bottom) / 2);
					nWLConnectionCell.Attributes = Attrs.Label;
					lList5.Add(nWLConnectionCell);
					for (int num10 = 0; num10 < cells.Count; num10++)
					{
						GfxCell gfxCell7 = cells[num10];
						if (gfxCell7 is GfxContainerCell && gfxCell7.Left >= gfxCell6.Left && gfxCell7.Right <= gfxCell6.Right && Math.Abs(gfxCell7.Bottom - gfxCell6.Top) <= 5)
						{
							gfxCell7.Location = new Point(gfxCell6.Left + num3, gfxCell7.Top);
							array[num10] = true;
							break;
						}
					}
					gfxCell6.Location = new Point(gfxCell6.Left + num3, gfxCell6.Top);
				}
				else if (gfxCell6 is NWLConnectionCell && gfxCell6.Left < num)
				{
					gfxCell6.Width += num3;
					if (gfxCell6.Left + ((NWLConnectionCell)gfxCell6).VerticalLinePos > num)
					{
						((NWLConnectionCell)gfxCell6).VerticalLinePos += num3;
					}
				}
				else if (!array[num9])
				{
					gfxCell6.Location = new Point(gfxCell6.Left + num3, gfxCell6.Top);
				}
			}
			for (int num11 = 0; num11 < lList5.Count; num11++)
			{
				cells.Add(lList5[num11]);
			}
			num += _xWindowWidth;
		}
		LList<NWLConnectionCell> lList6 = new LList<NWLConnectionCell>();
		for (int num12 = 0; num12 < lList2.Count; num12++)
		{
			AbstractNWLConnectorCell abstractNWLConnectorCell2 = lList2[num12];
			NWLConnectionCell nWLConnectionCell2 = lList3[num12];
			int y = (abstractNWLConnectorCell2.Top + abstractNWLConnectorCell2.Bottom) / 2;
			if (nWLConnectionCell2 != null)
			{
				NWLConnectionCell nWLConnectionCell3 = new NWLConnectionCell();
				nWLConnectionCell3.Height = 0;
				nWLConnectionCell3.Width = nWLConnectionCell2.Left - abstractNWLConnectorCell2.Right;
				nWLConnectionCell3.Location = new Point(abstractNWLConnectorCell2.Right, y);
				nWLConnectionCell3.Attributes = Attrs.Label;
				lList6.Add(nWLConnectionCell3);
			}
		}
		for (int num13 = 0; num13 < lList6.Count; num13++)
		{
			cells.Add(lList6[num13]);
		}
		if (!Options.Singleton.PrintMarkConnections)
		{
			return;
		}
		GfxCellCollection cells2 = _networkCell.Cells;
		for (int num14 = 0; num14 < cells2.Count; num14++)
		{
			GfxCell gfxCell8 = cells2[num14];
			if (!(gfxCell8 is NWLConnectionCell))
			{
				continue;
			}
			for (int num15 = _xWindowWidth - 2 * _iHeight; num15 < gfxCell8.Right; num15 += _xWindowWidth)
			{
				int num16 = num15 + 2 * _iHeight;
				if (gfxCell8.Left >= num15 || gfxCell8.Right <= num15 || !(gfxCell8 is NWLConnectionCell))
				{
					continue;
				}
				if (lList4.Count > 0)
				{
					int count = lList4.Count;
					while (count-- > 0)
					{
						Tuple<TmpTextBreak, TmpTextBreak> tuple = lList4[count];
						if (tuple.Item1.X <= num16)
						{
							tuple.Item1.Cell.AddPageBreakLabel(new PageBreakLabel(_nPageBreakIndex.ToString("D3"), tuple.Item1.X, tuple.Item1.LeftToRight));
							tuple.Item2.Cell.AddPageBreakLabel(new PageBreakLabel(_nPageBreakIndex.ToString("D3"), tuple.Item2.X, tuple.Item2.LeftToRight));
							lList4.Remove(tuple);
							_nPageBreakIndex++;
						}
					}
				}
				((NWLConnectionCell)gfxCell8).AddPageBreakLabel(new PageBreakLabel(_nPageBreakIndex.ToString("D3"), num15 + 2 * _iHeight));
				_nPageBreakIndex++;
			}
		}
		if (lList4.Count <= 0)
		{
			return;
		}
		foreach (Tuple<TmpTextBreak, TmpTextBreak> item6 in lList4.OrderBy((Tuple<TmpTextBreak, TmpTextBreak> p) => p.Item1.X))
		{
			item6.Item1.Cell.AddPageBreakLabel(new PageBreakLabel(_nPageBreakIndex.ToString("D3"), item6.Item1.X, item6.Item1.LeftToRight));
			item6.Item2.Cell.AddPageBreakLabel(new PageBreakLabel(_nPageBreakIndex.ToString("D3"), item6.Item2.X, item6.Item2.LeftToRight));
			_nPageBreakIndex++;
		}
		lList4.Clear();
	}

	private void BringOperatorsToFront()
	{
		GfxCellCollection cells = _networkCell.Cells;
		LList<GfxCell> lList = cells.Where((GfxCell p) => p is NWLConnectionCell).ToLList();
		lList.AddRange(cells.Where((GfxCell p) => p is AbstractNWLConnectorCell));
		lList.AddRange(cells.Where((GfxCell p) => p is GfxContainerCell || p is NWLTextCell));
		for (int i = 0; i < lList.Count; i++)
		{
			int num = cells.IndexOf(lList[i]);
			if (num > -1)
			{
				cells.RemoveAt(num);
				cells.Add(lList[i]);
			}
		}
	}

	private void DrawNetworkHeader()
	{
		_iVariableOperandHeight = _metrics.StandardHeight;
		_iOtherOperandHeight = _metrics.StandardHeight;
		_networkHeaderBounds = Rectangle.Empty;
		int num = _metrics.NetworkLabelWidth + NWLNetworkCell.DECORATION_SIZE + _iHeight / 2;
		int num2 = _xWindowWidth - num - _iHeight;
		if (num2 == 0)
		{
			num2 = 1;
		}
		int num3 = 1;
		GfxCell gfxCell = null;
		if (Options.Singleton.ShowNetworkTitle)
		{
			NWLTextCell nWLTextCell = new NWLTextCell();
			TextCellContext textCellContext = null;
			if (_contexts != null)
			{
				textCellContext = _contexts.Create(ContextType.Empty);
				nWLTextCell.SetContext(textCellContext);
			}
			if (_inw.Title != null)
			{
				nWLTextCell.Text = _inw.Title;
			}
			else
			{
				nWLTextCell.Text = "";
			}
			nWLTextCell.Tag = NWLElementPosition.Combine(((INWLItem)_inw).Id, 17592186044416L);
			nWLTextCell.Attributes = Attrs.Title;
			nWLTextCell.Editable = !_bInOnlineMode && !_bReadOnly;
			nWLTextCell.TextChanged += _ehHelper.TextChangedHandler;
			nWLTextCell.Alignment = StringAlignment.Near;
			nWLTextCell.MultiLine = true;
			nWLTextCell.Location = new Point(num, num3);
			_networkCell.Cells.Add(nWLTextCell);
			nWLTextCell.LeftCell = _networkCell;
			nWLTextCell.RightCell = nWLTextCell;
			if (gfxCell == null)
			{
				_networkCell.RightCell = nWLTextCell;
			}
			gfxCell = nWLTextCell;
			string[] array = nWLTextCell.Text.Split(new string[1] { "\r\n" }, StringSplitOptions.None);
			Rectangle rectangle = new Rectangle(num, 0, num2, 0);
			string[] array2 = array;
			foreach (string stText in array2)
			{
				rectangle.Offset(0, rectangle.Height);
				int num4 = _metrics.GetSize(stText, Attrs.Title).Width / num2 + 1;
				rectangle.Height = num4 * (_iHeight - 1);
			}
			if (rectangle.Height == 0)
			{
				rectangle.Height += _iHeight;
			}
			nWLTextCell.Size = new Size(num2, rectangle.Bottom);
			num3 += rectangle.Bottom + 1;
			_networkHeaderBounds = (_networkHeaderBounds.IsEmpty ? nWLTextCell.Bounds : Rectangle.Union(_networkHeaderBounds, nWLTextCell.Bounds));
		}
		if (Options.Singleton.ShowNetworkComment)
		{
			NWLTextCell nWLTextCell2 = new NWLTextCell();
			TextCellContext textCellContext2 = null;
			if (_contexts != null)
			{
				textCellContext2 = _contexts.Create(ContextType.Empty);
				nWLTextCell2.SetContext(textCellContext2);
			}
			if (_inw.Comment != null)
			{
				nWLTextCell2.Text = _inw.Comment.Trim();
			}
			else
			{
				nWLTextCell2.Text = "";
			}
			nWLTextCell2.Tag = NWLElementPosition.Combine(((INWLItem)_inw).Id, 123145302310912L);
			nWLTextCell2.Attributes = Attrs.Comment;
			nWLTextCell2.Editable = !_bInOnlineMode && !_bReadOnly;
			nWLTextCell2.TextChanged += _ehHelper.TextChangedHandler;
			nWLTextCell2.Alignment = StringAlignment.Near;
			nWLTextCell2.MultiLine = true;
			nWLTextCell2.Location = new Point(num, num3);
			_networkCell.Cells.Add(nWLTextCell2);
			nWLTextCell2.LeftCell = _networkCell;
			nWLTextCell2.RightCell = nWLTextCell2;
			if (gfxCell == null)
			{
				_networkCell.RightCell = nWLTextCell2;
			}
			BoxTreePainter.SetMutualVerticalNeighborLinks(nWLTextCell2, gfxCell as INeighborCells);
			gfxCell = nWLTextCell2;
			string[] array3 = nWLTextCell2.Text.Split(new string[1] { "\r\n" }, StringSplitOptions.None);
			Rectangle rectangle2 = new Rectangle(num, 0, num2, 0);
			string[] array2 = array3;
			foreach (string stText2 in array2)
			{
				rectangle2.Offset(0, rectangle2.Height);
				int num5 = _metrics.GetSize(stText2, Attrs.Comment).Width / num2 + 1;
				rectangle2.Height = num5 * (_iHeight - 1);
			}
			if (rectangle2.Height == 0)
			{
				rectangle2.Height += _iHeight;
			}
			nWLTextCell2.Size = new Size(num2, rectangle2.Bottom);
			num3 += rectangle2.Bottom;
			_networkHeaderBounds = (_networkHeaderBounds.IsEmpty ? nWLTextCell2.Bounds : Rectangle.Union(_networkHeaderBounds, nWLTextCell2.Bounds));
		}
		int num6 = 1;
		if (!string.IsNullOrEmpty(_inw.Label))
		{
			num3 += _iConnectorWidth;
			NWLTextCell nWLTextCell3 = new NWLTextCell();
			LabelTextCellContext labelTextCellContext = null;
			if (_contexts != null)
			{
				labelTextCellContext = _contexts.Create(ContextType.Label) as LabelTextCellContext;
				labelTextCellContext._bNoHelpButton = true;
				nWLTextCell3.SetContext(labelTextCellContext);
			}
			if (_inw.Label.Trim().EndsWith("}"))
			{
				nWLTextCell3.Text = _inw.Label;
			}
			else
			{
				nWLTextCell3.Text = _inw.Label + ":";
			}
			nWLTextCell3.Tag = NWLElementPosition.Combine(((INWLItem)_inw).Id, 35184372088832L);
			nWLTextCell3.Attributes = Attrs.Label;
			nWLTextCell3.Editable = !_bInOnlineMode && !_bReadOnly;
			nWLTextCell3.TextChanged += _ehHelper.TextChangedHandler;
			nWLTextCell3.Alignment = StringAlignment.Near;
			nWLTextCell3.Location = new Point(num, num3);
			_networkCell.Cells.Add(nWLTextCell3);
			nWLTextCell3.LeftCell = _networkCell;
			nWLTextCell3.RightCell = nWLTextCell3;
			if (gfxCell == null)
			{
				_networkCell.RightCell = nWLTextCell3;
			}
			BoxTreePainter.SetMutualVerticalNeighborLinks(nWLTextCell3, gfxCell as INeighborCells);
			gfxCell = nWLTextCell3;
			nWLTextCell3.Size = _metrics.GetSize(nWLTextCell3);
			num6++;
			_networkHeaderBounds = (_networkHeaderBounds.IsEmpty ? nWLTextCell3.Bounds : Rectangle.Union(_networkHeaderBounds, nWLTextCell3.Bounds));
		}
		_p = new Point(_metrics.NetworkLabelWidth + NWLNetworkCell.DECORATION_SIZE, num3 + num6 * _iHeight);
	}

	private void SetOperandHeight()
	{
		//IL_019c: Unknown result type (might be due to invalid IL or missing references)
		//IL_01a2: Invalid comparison between Unknown and I4
		if (Options.Singleton.ShowOperandComment)
		{
			if (Options.Singleton.FixedSizeOperand)
			{
				new NWLTextCell();
				string[] array = new string[Options.Singleton.OperandCommentHeight];
				for (int i = 0; i < Options.Singleton.OperandCommentHeight; i++)
				{
					array[i] = " ";
				}
				Size size = _metrics.GetSize(string.Join("\r\n", array), Attrs.Comment);
				_iVariableOperandHeight += size.Height;
				_iOtherOperandHeight += size.Height;
			}
			else
			{
				_iVariableOperandHeight += _iHeight;
				_iOtherOperandHeight += _iHeight;
			}
		}
		if (Options.Singleton.ShowSymbolComment)
		{
			if (Options.Singleton.FixedSizeOperand)
			{
				new NWLTextCell();
				string[] array2 = new string[Options.Singleton.SymbolCommentHeight];
				for (int j = 0; j < Options.Singleton.SymbolCommentHeight; j++)
				{
					array2[j] = " ";
				}
				_iVariableOperandHeight += _metrics.GetSize(string.Join("\r\n", array2), Attrs.Comment).Height;
			}
			else
			{
				_iVariableOperandHeight += _iHeight;
			}
		}
		if (Options.Singleton.ShowSymbolAddress)
		{
			_iVariableOperandHeight += _iHeight;
		}
		_p.Y += _iVariableOperandHeight;
		_yTreeTop = _p.Y;
		if ((int)_dmGlobalMode == 1)
		{
			_p.Offset(_iHeight, 0);
		}
	}

	private void DrawBoxedNetwork(BranchExplorer branchExplorer)
	{
		//IL_00f9: Unknown result type (might be due to invalid IL or missing references)
		//IL_0333: Unknown result type (might be due to invalid IL or missing references)
		//IL_0339: Unknown result type (might be due to invalid IL or missing references)
		_branches = branchExplorer.Branches;
		int num = 0;
		if (_branches != null)
		{
			num = branchExplorer.InitialSubnetwork;
		}
		if (branchExplorer.FloatingSubnetworks != null && _inw.NetworkItemCount > 1)
		{
			_networkCell.ReadOnly = true;
		}
		int networkItemCount = _inw.NetworkItemCount;
		_snis = new SubNetworkInfo[networkItemCount];
		bool flag = false;
		bool flag2 = false;
		if (_branches != null)
		{
			int[] floatingSubnetworks = branchExplorer.FloatingSubnetworks;
			if (floatingSubnetworks != null)
			{
				int[] array = floatingSubnetworks;
				for (int i = 0; i < array.Length; i++)
				{
					for (int j = array[i] + 1; j < networkItemCount; j++)
					{
						if (Common.GetInputBranchBySource(_branches, j) != null || Common.GetOutputBranchBySource(_branches, j) != null)
						{
							flag2 = true;
						}
					}
				}
			}
		}
		LList<LegacyBranchCellsInfo> lList = new LList<LegacyBranchCellsInfo>();
		for (int k = 0; k < _inw.NetworkItemCount; k++)
		{
			IOperand splitPoint = _inw.GetSplitPoint(k);
			if (splitPoint != null)
			{
				LegacyBranchCellsInfo legacyBranchCellsInfo = new LegacyBranchCellsInfo();
				legacyBranchCellsInfo._stName = splitPoint.OperandExpr;
				if (_bInOnlineMode && (int)_dmGlobalMode == 0)
				{
					legacyBranchCellsInfo.Online = new NWLConstantOnlineValue(0u);
				}
				else
				{
					legacyBranchCellsInfo.Online = null;
				}
				lList.Add(legacyBranchCellsInfo);
			}
		}
		LegacyBranchExplorer legacyBranchExplorer = new LegacyBranchExplorer(_inw);
		if (legacyBranchExplorer.BranchInfo != null && _branches == null)
		{
			_branches = new LDictionary<int, BranchInformation>();
			LegacyBranchInfo[] branchInfo = legacyBranchExplorer.BranchInfo;
			foreach (LegacyBranchInfo legacyBranchInfo in branchInfo)
			{
				BranchInformation branchInformation = new BranchInformation();
				LegacyBranchCellsInfo legacyBranchCellsInfo2 = new LegacyBranchCellsInfo();
				branchInformation.Source = legacyBranchInfo._iSourceSubnetwork;
				int[] array = legacyBranchInfo.Destinations;
				foreach (int nNetwork in array)
				{
					branchInformation.AddDestinationNoCheck(nNetwork);
				}
				_branches.Add(legacyBranchInfo._index, branchInformation);
				legacyBranchCellsInfo2._stName = legacyBranchInfo._stName;
			}
		}
		for (int m = 0; m < networkItemCount; m++)
		{
			IBoxTree tree = _inw.GetTree(m);
			if (tree != null)
			{
				SubNetworkInfo subNetworkInfo = new SubNetworkInfo();
				subNetworkInfo.SubnetworkIndex = m;
				if (tree is IBoxTreeAssign)
				{
					_networkCell.HiddenInsertion = Pos.End;
				}
				else
				{
					_networkCell.HiddenInsertion = Pos.None;
				}
				_metrics.VariableOperandHeight = _iVariableOperandHeight;
				_metrics.OtherOperandHeight = _iOtherOperandHeight;
				INWLImplementationObject implObj = null;
				if (_inw is INetwork2)
				{
					INetwork inw = _inw;
					implObj = ((INetwork2)((inw is INetwork2) ? inw : null)).ImplObj;
				}
				subNetworkInfo._iStart = _networkCell.Cells.Count;
				BranchInformation inputBranchBySource = Common.GetInputBranchBySource(_branches, m);
				if (inputBranchBySource != null)
				{
					int source = inputBranchBySource.Source;
					subNetworkInfo.InputIsBoolean = _snis[source].OutputIsBoolean;
				}
				bool bAllowBranchEnd = _startPoint != null && ((INWLItem)_startPoint.CurrentNetwork).Id == ((INWLItem)_inw).Id && _startPoint.IndexNetworkItem == m;
				BoxTreePainter boxTreePainter = new BoxTreePainter(_adapter, _networkCell, _nProjectHandle, _guidObject, implObj, tree, _metrics, _ehHelper, lList, _dmGlobalMode, OnlineState, _bInOnlineMode, _bFlowControlEnabled, _monitor, _ovTable, _contexts, _stActionName, _onlinePowerRail, _branches, subNetworkInfo, _table, _startPoint, bAllowBranchEnd, m == num, _bPrint, _bReadOnly, _inw.OutCommented, _pinGroupsOfObject);
				tree.Visit((IBoxTreeVisitor)(object)boxTreePainter);
				subNetworkInfo._iEnd = _networkCell.Cells.Count;
				subNetworkInfo._iOut = Common.GetOutputBranch(_branches, m);
				subNetworkInfo._iIn = Common.GetInputBranch(_branches, m);
				subNetworkInfo.Formation = boxTreePainter.Formation;
				_snis[m] = subNetworkInfo;
				if (boxTreePainter.HasClosedBranch)
				{
					_bLineBreaksEnabled = false;
				}
			}
			if (branchExplorer.RootPaths == null)
			{
				continue;
			}
			LList<int> lList2 = branchExplorer.RootPaths[m];
			if (lList2.Count == 0)
			{
				bool flag3 = false;
				int[] floatingSubnetworks2 = branchExplorer.FloatingSubnetworks;
				if (floatingSubnetworks2 != null)
				{
					int[] array = floatingSubnetworks2;
					for (int i = 0; i < array.Length; i++)
					{
						if (array[i] == m)
						{
							flag3 = true;
							break;
						}
					}
				}
				if (!flag3)
				{
					flag = true;
				}
			}
			else if ((lList2.Count != 1 || lList2[0] != -1) && lList2.Count > 0 && lList2[0] != num)
			{
				flag = true;
			}
		}
		if (networkItemCount > 1)
		{
			_networkCell.HiddenInsertion = Pos.End;
		}
		if (lList.Count > 0)
		{
			if (!_bInOnlineMode)
			{
				NWLInformationCell nWLInformationCell = new NWLInformationCell();
				nWLInformationCell.Icon = Icons.InfoWarning;
				nWLInformationCell.Text = string.Format(Strings.NWLWarnCorruptedNetwork, Strings.NWLWarnLegacyBranchesUsage) + "\r\n\r\n" + Strings.NWLNetworkReadOnly;
				nWLInformationCell.OfferAutoRepair = false;
				_networkCell.ReadOnly = true;
				nWLInformationCell.Location = new Point(_metrics.NetworkLabelWidth - 24, 18);
				nWLInformationCell.Size = new Size(16, 16);
				_networkCell.Cells.Add(nWLInformationCell);
			}
		}
		else if (flag2)
		{
			if (!_bInOnlineMode)
			{
				NWLInformationCell nWLInformationCell2 = new NWLInformationCell();
				nWLInformationCell2.Icon = Icons.InfoWarning;
				nWLInformationCell2.Text = string.Format(Strings.NWLWarnCorruptedNetwork, Strings.NWLWarnStandaloneTreeInBranch) + "\r\n\r\n" + Strings.NWLNetworkReadOnly;
				nWLInformationCell2.OfferAutoRepair = false;
				_networkCell.ReadOnly = true;
				nWLInformationCell2.Location = new Point(_metrics.NetworkLabelWidth - 24, 18);
				nWLInformationCell2.Size = new Size(16, 16);
				_networkCell.Cells.Add(nWLInformationCell2);
			}
		}
		else if (flag && !_bInOnlineMode)
		{
			NWLInformationCell nWLInformationCell3 = new NWLInformationCell();
			nWLInformationCell3.Icon = Icons.InfoWarning;
			nWLInformationCell3.Text = string.Format(Strings.NWLWarnCorruptedNetwork, Strings.NWLWarnFragmentedBranch) + "\r\n\r\n" + Strings.NWLNetworkReadOnly;
			nWLInformationCell3.OfferAutoRepair = false;
			_networkCell.ReadOnly = true;
			nWLInformationCell3.Location = new Point(_metrics.NetworkLabelWidth - 24, 18);
			nWLInformationCell3.Size = new Size(16, 16);
			_networkCell.Cells.Add(nWLInformationCell3);
		}
	}

	public void Paint()
	{
		//IL_0013: Unknown result type (might be due to invalid IL or missing references)
		//IL_001b: Unknown result type (might be due to invalid IL or missing references)
		//IL_0021: Invalid comparison between Unknown and I4
		//IL_014f: Unknown result type (might be due to invalid IL or missing references)
		//IL_028e: Unknown result type (might be due to invalid IL or missing references)
		DrawNetworkHeader();
		INetwork inw = _inw;
		INetworkWithIL val = (INetworkWithIL)(object)((inw is INetworkWithIL) ? inw : null);
		if (((int)_dmGlobalMode == 0 || (int)_dmGlobalMode == 1) && (val == null || !val.ILActive) && _bInOnlineMode && !_bPrint)
		{
			NWLConstantOnlineValue onlinePowerRail = null;
			if (!_inw.OutCommented)
			{
				onlinePowerRail = new NWLPowerRailOnlineValue();
			}
			_onlinePowerRail = onlinePowerRail;
		}
		if (val != null && val.ILActive)
		{
			_networkCell.HiddenInsertion = Pos.Begin | Pos.End;
			DrawILNetwork(_adapter);
		}
		else if (_inw.NetworkItemCount == 0)
		{
			_networkCell.HiddenInsertion = Pos.None;
		}
		else
		{
			SetOperandHeight();
			BranchExplorer branchExplorer = new BranchExplorer(_inw);
			DrawBoxedNetwork(branchExplorer);
			LayoutAllSubnetworks(branchExplorer);
		}
		GfxCellCollection cells = _networkCell.Cells;
		int num = 0;
		for (int i = 0; i < cells.Count; i++)
		{
			int bottom = cells[i].Bottom;
			if (bottom > num)
			{
				num = bottom;
			}
		}
		num = Math.Max(num, _iHeight);
		_networkCell.Height = num + 2;
		if (val == null || !val.ILActive || Options.Singleton.ShowNetworkTitle || Options.Singleton.ShowNetworkComment)
		{
			_networkCell.Height += _iHeight;
		}
		if ((int)_dmGlobalMode == 0 && (val == null || !val.ILActive))
		{
			NWLConnectionCell nWLConnectionCell = new NWLConnectionCell();
			nWLConnectionCell.Tag = "P0";
			nWLConnectionCell.Location = new Point(_metrics.NetworkLabelWidth + NWLNetworkCell.DECORATION_SIZE + _iHeight / 2 - 3, 0);
			nWLConnectionCell.Height = _networkCell.Height;
			nWLConnectionCell.Width = 0;
			nWLConnectionCell.Attributes = Attrs.Label;
			nWLConnectionCell.Online = _onlinePowerRail;
			_networkCell.Cells.Insert(0, nWLConnectionCell);
		}
		if (_inw.OutCommented)
		{
			SetCellAttributs(_networkCell, Attrs.Comment);
			_networkCell.OutCommented = true;
		}
		_networkCell.Attributes = Attrs.Network;
		_networkCell.BreakPointList.RemoveAllBreakpointRect();
		if (_networkCell.RightCell == null)
		{
			_networkCell.RightCell = _networkCell.NavigationFirstCell;
		}
		if (_bPrint && Options.Singleton.PrintFitMethod == 0 && Options.Singleton.PrintAvoidElementsCut && (val == null || !val.ILActive))
		{
			PageBreaks();
		}
		BringOperatorsToFront();
		if ((int)_dmGlobalMode == 0 && (val == null || !val.ILActive))
		{
			if (!_bLineBreaksEnabled)
			{
				CreateNavigationCells();
			}
			AbstractNWLConnectorCell abstractNWLConnectorCell = DrawStartPoint();
			if (abstractNWLConnectorCell != null)
			{
				FindPossibleEndPoints(abstractNWLConnectorCell);
			}
		}
	}

	private int GetPageBreakCharIndex(int xPageBreak, NWLTextCell textCell)
	{
		using Font font = new Font(Options.Singleton.Font, Options.Singleton.FontSize);
		TextBox textBox = new TextBox();
		textBox.Font = font;
		textBox.Text = textCell.Text;
		textBox.Bounds = textCell.AbsoluteBounds;
		SizeF sizeF = _metrics.Graphics.MeasureString(textBox.Text, font);
		SizeF sizeF2 = _networkCell.Control.CreateGraphics().MeasureString(textBox.Text, font);
		int num = xPageBreak - textBox.Bounds.Left;
		double num2 = Math.Round(sizeF.Width / sizeF2.Width + _metrics.Graphics.PageScale, 2);
		Point pt = new Point((int)((double)num / num2), textBox.Bounds.Height / 2);
		return textBox.GetCharIndexFromPosition(pt);
	}

	private string CreateStringBreakTextByPage(NWLTextCell textCell, int xPageBreak, string stPageBreakString, out int nCharIndex)
	{
		nCharIndex = GetPageBreakCharIndex(xPageBreak, textCell);
		return stPageBreakString;
	}

	private string CreateStringBreakTextByDelimiter(NWLTextCell textCell, int xPageBreak, int nLastIndexOfToken, string stPageBreakString, int nPageBreakCharIndex)
	{
		string text = stPageBreakString;
		if (nLastIndexOfToken < nPageBreakCharIndex)
		{
			textCell.TextChanged -= _ehHelper.TextChangedHandler;
			for (int i = 1; i < nPageBreakCharIndex - nLastIndexOfToken; i++)
			{
				text += stPageBreakString;
			}
		}
		return text + "   ";
	}

	private AbstractNWLConnectorCell DrawStartPoint()
	{
		AbstractNWLCell abstractNWLCell = null;
		AbstractNWLConnectorCell abstractNWLConnectorCell = null;
		if (_startPoint != null && _startPoint.WorkObject != null)
		{
			if (_startPoint.WorkObject is IBoxTreeOperand)
			{
				object workObject = _startPoint.WorkObject;
				IBoxTreeOperand val = (IBoxTreeOperand)((workObject is IBoxTreeOperand) ? workObject : null);
				if (_table.ContainsKey(((INWLItem)val).Id))
				{
					abstractNWLCell = _table[((INWLItem)val).Id] as AbstractNWLCell;
					if (_startPoint.Parent is IBoxTreeAssign || _startPoint.Parent == null)
					{
						if (abstractNWLCell is NWLContactCell)
						{
							abstractNWLConnectorCell = ((_startPoint.PositionOfFocusedElement != Pos.Left) ? ((abstractNWLCell as INeighborCells).RightCell as AbstractNWLConnectorCell) : ((abstractNWLCell as INeighborCells).LeftCell as NWLNavigationConnectorCell));
						}
					}
					else if ((_startPoint.Parent is IBoxTreeBox && _startPoint.IndexInParent == 0 && _startPoint.TypeOfFocusedElement == 17592186044416L) || _startPoint.PositionOfFocusedElement == Pos.Right)
					{
						if (abstractNWLCell is NWLContactCell)
						{
							abstractNWLConnectorCell = (abstractNWLCell as INeighborCells).RightCell as AbstractNWLConnectorCell;
						}
					}
					else if (abstractNWLCell is NWLContactCell)
					{
						abstractNWLConnectorCell = (abstractNWLCell as INeighborCells).LeftCell as NWLNavigationConnectorCell;
					}
				}
			}
			else if (_startPoint.WorkObject is IBoxTreeBox)
			{
				if (_startPoint.TypeOfFocusedElement == 17592186044416L)
				{
					if (_startPoint.Parent is IBoxTreeBox)
					{
						if (_table.ContainsKey(((INWLItem)_startPoint.Parent).Id))
						{
							abstractNWLCell = _table[((INWLItem)_startPoint.Parent).Id] as AbstractNWLCell;
							if (abstractNWLCell is NWLBoxCell)
							{
								abstractNWLConnectorCell = (abstractNWLCell as INeighborCells).LeftCell as NWLBoxConnectorCell;
							}
						}
					}
					else
					{
						object workObject2 = _startPoint.WorkObject;
						IBoxTreeBox val2 = (IBoxTreeBox)((workObject2 is IBoxTreeBox) ? workObject2 : null);
						if (_table.ContainsKey(((INWLItem)val2).Id))
						{
							abstractNWLCell = _table[((INWLItem)val2).Id] as AbstractNWLCell;
							if (abstractNWLCell is NWLBoxCell)
							{
								abstractNWLConnectorCell = (abstractNWLCell as INeighborCells).LeftCell as NWLBoxConnectorCell;
							}
						}
					}
				}
				else if (_startPoint.TypeOfFocusedElement == 35184372088832L)
				{
					object workObject3 = _startPoint.WorkObject;
					IBoxTreeBox val3 = (IBoxTreeBox)((workObject3 is IBoxTreeBox) ? workObject3 : null);
					if (_table.ContainsKey(((INWLItem)val3).Id))
					{
						abstractNWLCell = _table[((INWLItem)val3).Id] as AbstractNWLCell;
						if (abstractNWLCell is NWLBoxCell)
						{
							abstractNWLConnectorCell = (abstractNWLCell as INeighborCells).RightCell as NWLBoxConnectorCell;
						}
					}
				}
				else if (_startPoint.TypeOfFocusedElement == 87960930222080L)
				{
					IBoxTree parent = _startPoint.Parent;
					IBoxTreeAssign val4 = (IBoxTreeAssign)(object)((parent is IBoxTreeAssign) ? parent : null);
					if (val4 != null && _table.ContainsKey(((INWLItem)val4).Id))
					{
						abstractNWLConnectorCell = _table[((INWLItem)val4).Id] as NWLMainConnectorCell;
					}
				}
				else if (_startPoint.TypeOfFocusedElement == 193514046488576L)
				{
					object workObject4 = _startPoint.WorkObject;
					IBoxTree val5 = (IBoxTree)((workObject4 is IBoxTree) ? workObject4 : null);
					if (val5 is IBoxTreeBox)
					{
						IBoxTreeBox val6 = (IBoxTreeBox)(object)((val5 is IBoxTreeBox) ? val5 : null);
						if (val6.InputItemList.Length != 0)
						{
							IBoxTree val7 = val6.InputItemList[val6.InputItemList.Length - 1];
							if (val7.IsOperand() && _table.ContainsKey(((INWLItem)val7).Id))
							{
								abstractNWLCell = _table[((INWLItem)val7).Id] as AbstractNWLCell;
								if (abstractNWLCell is NWLContactCell)
								{
									abstractNWLConnectorCell = (abstractNWLCell as INeighborCells).RightCell as NWLDropTargetConnectorCell;
								}
							}
						}
					}
				}
			}
			else if (_startPoint.WorkObject is IBoxTreeTerminator)
			{
				object workObject5 = _startPoint.WorkObject;
				IBoxTreeTerminator val8 = (IBoxTreeTerminator)((workObject5 is IBoxTreeTerminator) ? workObject5 : null);
				if (_startPoint.TypeOfFocusedElement == 17592186044416L)
				{
					if (_startPoint.Parent is IBoxTreeBox && _table.ContainsKey(((INWLItem)_startPoint.Parent).Id))
					{
						abstractNWLCell = _table[((INWLItem)_startPoint.Parent).Id] as AbstractNWLCell;
						if (abstractNWLCell is NWLBoxCell)
						{
							abstractNWLConnectorCell = (abstractNWLCell as INeighborCells).LeftCell as NWLBoxConnectorCell;
						}
					}
				}
				else if (_startPoint.TypeOfFocusedElement == 0L && _table.ContainsKey(((INWLItem)val8).Id))
				{
					abstractNWLConnectorCell = _table[((INWLItem)val8).Id] as NWLTerminatorConnectorCell;
				}
			}
			else if (_startPoint.WorkObject is IBoxTreeParallel && _startPoint.TypeOfFocusedElement == 87960930222080L)
			{
				IBoxTree parent2 = _startPoint.Parent;
				IBoxTreeAssign val9 = (IBoxTreeAssign)(object)((parent2 is IBoxTreeAssign) ? parent2 : null);
				if (val9 != null && _table.ContainsKey(((INWLItem)val9).Id))
				{
					abstractNWLConnectorCell = _table[((INWLItem)val9).Id] as NWLMainConnectorCell;
				}
			}
		}
		if (abstractNWLConnectorCell != null)
		{
			abstractNWLConnectorCell.StartPoint = true;
			_bStartPointMarked = true;
		}
		return abstractNWLConnectorCell;
	}

	private void CreateNavigationCells()
	{
		int networkItemCount = _inw.NetworkItemCount;
		if (_bInOnlineMode)
		{
			return;
		}
		NavigationsCellCreator navigationsCellCreator = new NavigationsCellCreator(_table, this);
		for (int i = 0; i < networkItemCount; i++)
		{
			navigationsCellCreator.AllowBranchEnd = false;
			if (_startPoint != null && ((INWLItem)_startPoint.CurrentNetwork).Id == ((INWLItem)_inw).Id && _startPoint.IndexNetworkItem == i)
			{
				navigationsCellCreator.AllowBranchEnd = true;
			}
			IBoxTree tree = _inw.GetTree(i);
			if (tree != null)
			{
				tree.Visit((IBoxTreeVisitor)(object)navigationsCellCreator);
			}
		}
	}

	private void FindPossibleEndPoints(AbstractNWLConnectorCell startCell)
	{
		INeighborCells neighborCells = startCell;
		if (neighborCells != null && neighborCells.LeftCell is AbstractNWLConnectorCell && !(neighborCells.LeftCell is NWLBraceConnectorCell))
		{
			neighborCells = neighborCells.LeftCell as INeighborCells;
		}
		while (neighborCells != null && (!(neighborCells.LeftCell is NWLBoxCell) || (neighborCells.LeftCell as NWLBoxCell).AllowParallelBranch))
		{
			neighborCells = neighborCells.LeftCell as INeighborCells;
			if (neighborCells == null || !(neighborCells is AbstractNWLConnectorCell abstractNWLConnectorCell))
			{
				continue;
			}
			if (abstractNWLConnectorCell is NWLBraceConnectorCell && !abstractNWLConnectorCell.Input)
			{
				long getItemId = abstractNWLConnectorCell.GetItemId;
				INeighborCells neighborCells2;
				for (neighborCells2 = abstractNWLConnectorCell.LeftCell as INeighborCells; neighborCells2 is AbstractNWLCell abstractNWLCell; neighborCells2 = neighborCells2.LeftCell as INeighborCells)
				{
					AbstractNWLConnectorCell abstractNWLConnectorCell2 = abstractNWLCell as AbstractNWLConnectorCell;
					if (abstractNWLConnectorCell2 is NWLBraceConnectorCell && abstractNWLConnectorCell2.Input && abstractNWLConnectorCell2.GetItemId == getItemId)
					{
						break;
					}
				}
				neighborCells = neighborCells2;
			}
			else
			{
				if (abstractNWLConnectorCell is NWLBraceConnectorCell && abstractNWLConnectorCell.Input)
				{
					break;
				}
				abstractNWLConnectorCell.PossibleEndPoint = true;
			}
		}
		neighborCells = startCell;
		if (neighborCells != null && neighborCells.RightCell is AbstractNWLConnectorCell && !(neighborCells.RightCell is NWLBraceConnectorCell))
		{
			neighborCells = neighborCells.RightCell as INeighborCells;
		}
		while (neighborCells != null && (!(neighborCells.RightCell is NWLBoxCell) || (neighborCells.RightCell as NWLBoxCell).AllowParallelBranch))
		{
			neighborCells = neighborCells.RightCell as INeighborCells;
			if (neighborCells == null || !(neighborCells is AbstractNWLConnectorCell abstractNWLConnectorCell3))
			{
				continue;
			}
			if (abstractNWLConnectorCell3 is NWLBraceConnectorCell && abstractNWLConnectorCell3.Input)
			{
				long getItemId2 = abstractNWLConnectorCell3.GetItemId;
				INeighborCells neighborCells3;
				for (neighborCells3 = abstractNWLConnectorCell3.RightCell as INeighborCells; neighborCells3 is AbstractNWLCell abstractNWLCell2; neighborCells3 = neighborCells3.RightCell as INeighborCells)
				{
					AbstractNWLConnectorCell abstractNWLConnectorCell4 = abstractNWLCell2 as AbstractNWLConnectorCell;
					if (abstractNWLConnectorCell4 is NWLBraceConnectorCell && !abstractNWLConnectorCell4.Input && abstractNWLConnectorCell4.GetItemId == getItemId2)
					{
						break;
					}
				}
				neighborCells = neighborCells3;
			}
			else
			{
				if (abstractNWLConnectorCell3 is NWLBraceConnectorCell && !abstractNWLConnectorCell3.Input)
				{
					break;
				}
				abstractNWLConnectorCell3.PossibleEndPoint = true;
			}
		}
	}

	private void LayoutDestinations(BranchInformation branchInformation)
	{
		int[] destinations = branchInformation.Destinations;
		int xOffset = _xOffset;
		int yOffset = _yOffset;
		int num = 0;
		int num2 = 0;
		bool flag = true;
		int num3 = 0;
		AbstractNWLConnectorCell upperNeighbor = null;
		int num4 = 0;
		for (int i = 0; i < destinations.Length; i++)
		{
			int num5 = destinations[i];
			SubNetworkInfo subNetworkInfo = _snis[num5];
			Rectangle boundingBoxOfSubnetwork = GetBoundingBoxOfSubnetwork(subNetworkInfo, bRecursive: true);
			bool flag2 = false;
			if (_inw.GetTree(num5) is IBoxTreeDemux)
			{
				IBoxTree tree = _inw.GetTree(num5);
				flag2 = ((IBoxTreeDemux)((tree is IBoxTreeDemux) ? tree : null)).VarId == subNetworkInfo._iIn;
			}
			NWLBranchConnectorCell nWLBranchConnectorCell = new NWLBranchConnectorCell(-1L, bInput: false, i);
			if (flag)
			{
				num = yOffset - subNetworkInfo._yInLevel;
				BoxTreePainter.SetMutualHorizontalNeighborLinks(_cellLastSubnetwork as INeighborCells, nWLBranchConnectorCell);
				flag = false;
			}
			else
			{
				num = num2 - boundingBoxOfSubnetwork.Y + _iHeight;
			}
			int xStart = xOffset;
			int yStart = num;
			int yOffset2 = 0;
			boundingBoxOfSubnetwork = LayoutSubnetwork(subNetworkInfo, xStart, yStart, out yOffset2);
			if (i == 0)
			{
				num4 = yOffset2;
			}
			num3 = num + subNetworkInfo._yInLevel;
			NWLConnectionCell nWLConnectionCell = new NWLConnectionCell();
			nWLConnectionCell.Size = new Size(_iConnectorWidth, 0);
			nWLConnectionCell.Location = new Point(xOffset - _iConnectorWidth, num3 + yOffset2);
			nWLConnectionCell.Online = branchInformation.Online;
			_networkCell.Cells.Add(nWLConnectionCell);
			nWLBranchConnectorCell.Width = _iConnectorWidth;
			nWLBranchConnectorCell.Location = new Point(xOffset - _iConnectorWidth, num3 - _iConnectorHeight / 2 + yOffset2);
			nWLBranchConnectorCell.Height = _iConnectorHeight;
			BoxTreePainter.SetMutualHorizontalNeighborLinks(nWLBranchConnectorCell, subNetworkInfo.CellConnectedToInBranch as INeighborCells);
			BoxTreePainter.SetMutualVerticalNeighborLinks(nWLBranchConnectorCell, upperNeighbor);
			INWLItem itemById = _inw.GetItemById(subNetworkInfo._lInId);
			if (itemById != null)
			{
				if (((IModification)((itemById is IModification) ? itemById : null)).Changed)
				{
					nWLBranchConnectorCell.Changed = true;
				}
				else if (((IModification)((itemById is IModification) ? itemById : null)).Added)
				{
					nWLBranchConnectorCell.Added = true;
				}
				else if (((IModification)((itemById is IModification) ? itemById : null)).Deleted)
				{
					nWLBranchConnectorCell.Deleted = true;
				}
			}
			nWLBranchConnectorCell.Tag = NWLElementPosition.Combine(subNetworkInfo._lInId, 123145302310912L);
			nWLBranchConnectorCell.Attributes = Attrs.Connector;
			nWLBranchConnectorCell.Online = branchInformation.Online;
			nWLBranchConnectorCell.Accepts = Accepts.Contact | Accepts.Box | Accepts.Assign;
			if (flag2)
			{
				nWLBranchConnectorCell.Accepts |= Accepts.Jump | Accepts.Return | Accepts.Coil;
				nWLBranchConnectorCell.CanDelete = true;
			}
			else
			{
				nWLBranchConnectorCell.CanDelete = false;
			}
			_networkCell.Cells.Add(nWLBranchConnectorCell);
			if (subNetworkInfo._iOut != -1)
			{
				int outputBranch = Common.GetOutputBranch(_branches, num5);
				Debug.Assert(outputBranch != -1);
				BranchInformation branchInformation2 = _branches[outputBranch];
				_xOffset = boundingBoxOfSubnetwork.Right + 2 * _iConnectorWidth;
				_yOffset = num + subNetworkInfo._yOutLevel;
				NWLConnectionCell nWLConnectionCell2 = new NWLConnectionCell();
				nWLConnectionCell2.Size = new Size(_iConnectorWidth, 0);
				nWLConnectionCell2.Location = new Point(boundingBoxOfSubnetwork.Right, _yOffset);
				nWLConnectionCell2.Online = branchInformation2.Online;
				nWLConnectionCell2.Tag = NWLElementPosition.Combine(subNetworkInfo._lOutId, 17592186044416L);
				_networkCell.Cells.Add(nWLConnectionCell2);
				_cellLastSubnetwork = subNetworkInfo.CellConnectedToOutBranch;
				LayoutDestinations(branchInformation2);
				num2 = Math.Max(_yOffset - _iHeight, boundingBoxOfSubnetwork.Bottom);
			}
			else
			{
				num2 = boundingBoxOfSubnetwork.Bottom;
			}
			upperNeighbor = nWLBranchConnectorCell;
			if (_networkCell != null && _networkCell.NavigationLastCell == null)
			{
				_networkCell.NavigationLastCell = nWLBranchConnectorCell;
			}
		}
		NWLConnectionCell nWLConnectionCell3 = new NWLConnectionCell();
		nWLConnectionCell3.Location = new Point(xOffset - _iConnectorWidth, yOffset);
		nWLConnectionCell3.Size = new Size(0, num3 - yOffset);
		nWLConnectionCell3.Online = branchInformation.Online;
		nWLConnectionCell3.Peg = new Point(-1, -1 + num4);
		_networkCell.Cells.Add(nWLConnectionCell3);
		_yOffset = num2 + _iHeight;
	}

	private void LayoutAllSubnetworks(BranchExplorer branchExplorer)
	{
		_subnetworkLayouted = new bool[_snis.Length];
		SubNetworkInfo subNetworkInfo = _snis[Math.Max(branchExplorer.InitialSubnetwork, 0)];
		_xOffset = _p.X + _iHeight / 2 - 4;
		_yOffset = _p.Y;
		int yOffset = 0;
		if (_branches == null)
		{
			if (_snis.Length > 1)
			{
				for (int i = 0; i < _snis.Length; i++)
				{
					Rectangle rectangle = LayoutSubnetwork(_snis[i], _xOffset, _yOffset, out yOffset);
					_xOffset = _xOffset;
					_yOffset += rectangle.Height + _iHeight;
				}
			}
			else
			{
				Rectangle rectangle2 = LayoutSubnetwork(subNetworkInfo, _xOffset, _yOffset, out yOffset);
				_xOffset = rectangle2.Right;
				_yOffset = rectangle2.Bottom;
			}
		}
		else
		{
			int iOut = subNetworkInfo._iOut;
			BranchInformation branchInformation = _branches[iOut];
			int source = branchInformation.Source;
			NetworkBounds(branchInformation, subNetworkInfo._yOutLevel);
			_yOffset -= _yTop;
			if (source != -1)
			{
				SubNetworkInfo subNetworkInfo2 = _snis[source];
				Rectangle rectangle3 = LayoutSubnetwork(subNetworkInfo2, _xOffset, _yOffset, out yOffset);
				_xOffset = rectangle3.Right + 2 * _iConnectorWidth;
				_yOffset += subNetworkInfo2._yOutLevel;
				NWLConnectionCell nWLConnectionCell = new NWLConnectionCell();
				nWLConnectionCell.Size = new Size(_iConnectorWidth, 0);
				nWLConnectionCell.Location = new Point(rectangle3.Right, _yOffset);
				nWLConnectionCell.Online = branchInformation.Online;
				nWLConnectionCell.Tag = NWLElementPosition.Combine(subNetworkInfo2._lOutId, 17592186044416L);
				_networkCell.Cells.Add(nWLConnectionCell);
				_cellLastSubnetwork = subNetworkInfo2.CellConnectedToOutBranch;
				LayoutDestinations(branchInformation);
			}
			_xOffset = _p.X + _iHeight / 2 - 4;
			_yOffset += _iHeight;
			for (int j = 0; j < _subnetworkLayouted.Length; j++)
			{
				if (!_subnetworkLayouted[j])
				{
					int yOffset2 = 0;
					_yOffset += LayoutSubnetwork(_snis[j], _xOffset, _yOffset, out yOffset2).Height + _iHeight;
				}
			}
		}
		int num = 0;
		SubNetworkInfo[] snis = _snis;
		foreach (SubNetworkInfo subNetworkInfo3 in snis)
		{
			if (subNetworkInfo3 == null)
			{
				continue;
			}
			Rectangle boundingBoxOfSubnetwork = GetBoundingBoxOfSubnetwork(subNetworkInfo3, bRecursive: false);
			if (boundingBoxOfSubnetwork.Y < 0)
			{
				int num2 = Math.Abs(boundingBoxOfSubnetwork.Y);
				if (num2 > num)
				{
					num = num2;
				}
			}
		}
		if (num > 0)
		{
			num += 4;
			Common.MoveCells(((INWLItem)_inw).Id, _networkCell, 0, num);
		}
		int num3 = 0;
		snis = _snis;
		foreach (SubNetworkInfo subNetworkInfo4 in snis)
		{
			if (subNetworkInfo4 != null)
			{
				Rectangle boundingBoxOfSubnetwork2 = GetBoundingBoxOfSubnetwork(subNetworkInfo4, bRecursive: false);
				if (boundingBoxOfSubnetwork2.IntersectsWith(_networkHeaderBounds) && Rectangle.Intersect(boundingBoxOfSubnetwork2, _networkHeaderBounds).Height > num3)
				{
					num3 = Rectangle.Intersect(boundingBoxOfSubnetwork2, _networkHeaderBounds).Height;
				}
			}
		}
		if (num3 > 0)
		{
			num3 += 8;
			Common.MoveCells(((INWLItem)_inw).Id, _networkCell, 0, num3);
		}
	}

	private Rectangle LayoutSubnetwork(SubNetworkInfo sni, int xStart, int yStart, out int yOffset)
	{
		yOffset = 0;
		Rectangle rectangle = Rectangle.Empty;
		if (sni != null)
		{
			rectangle = GetBoundingBoxOfSubnetwork(sni, bRecursive: false);
			if (sni._iInBranchConnectionCell > 0)
			{
				if (_networkCell.Cells[sni._iInBranchConnectionCell] is NWLConnectionCell { Location: var location } nWLConnectionCell)
				{
					int num = location.X - rectangle.X;
					nWLConnectionCell.Width += num;
					nWLConnectionCell.Location = new Point(rectangle.X, nWLConnectionCell.Location.Y);
					if (nWLConnectionCell.VerticalLinePos > 0)
					{
						nWLConnectionCell.VerticalLinePos += num;
					}
				}
			}
			else if (sni.CellConnectedToInBranch != null && sni.CellConnectedToInBranch is NWLMainConnectorCell { Location: var location2 } nWLMainConnectorCell)
			{
				int num2 = location2.X - rectangle.X;
				nWLMainConnectorCell.Width += num2;
				nWLMainConnectorCell.Location = new Point(rectangle.X, nWLMainConnectorCell.Location.Y);
			}
			for (int num3 = sni.Alignments.Left.Count - 1; num3 >= 0; num3--)
			{
				CellSet cellSet = sni.Alignments.Left[num3];
				cellSet.r.Offset(rectangle.Width, 0);
				int left = cellSet.r.Left;
				if (left > 0)
				{
					Common.MoveCells(_networkCell, cellSet.iStartIndex, cellSet.iEndIndex, -left, 0);
					NWLConnectionCell connectionCell = cellSet.ConnectionCell;
					if (connectionCell != null)
					{
						connectionCell.Width += left;
						connectionCell.Location = new Point(connectionCell.Location.X - left, connectionCell.Location.Y);
					}
					for (int num4 = num3 - 1; num4 >= 0; num4--)
					{
						CellSet cellSet2 = sni.Alignments.Left[num4];
						if (cellSet.iStartIndex <= cellSet2.iStartIndex && cellSet.iEndIndex >= cellSet2.iEndIndex)
						{
							cellSet2.r.Offset(-left, 0);
						}
					}
				}
			}
			int num5 = 0;
			for (int i = 0; i < sni.Alignments.Right.Count; i++)
			{
				CellSet cellSet3 = sni.Alignments.Right[i];
				int num6 = _xWindowWidth - rectangle.Width - xStart;
				if (num6 > 0)
				{
					Common.MoveCells(_networkCell, cellSet3.iStartIndex, cellSet3.iEndIndex, num6, 0);
					num5 = Math.Max(num5, num6);
					NWLConnectionCell connectionCell2 = cellSet3.ConnectionCell;
					if (connectionCell2 != null)
					{
						connectionCell2.Width += num6;
						connectionCell2.Location = new Point(cellSet3.r.Left, connectionCell2.Location.Y);
					}
				}
			}
			rectangle.Width += num5;
			xStart += -rectangle.Left;
			if (sni.Formation.Input.Y > 0 && sni._yInLevel > sni.Formation.Input.Y)
			{
				yOffset = Math.Abs(rectangle.Y) + sni._yInLevel;
				yStart += yOffset;
			}
			Common.MoveCells(_networkCell, sni._iStart, sni._iEnd, xStart, yStart);
			rectangle.Offset(xStart, yStart);
			if (!_bLineBreaksEnabled)
			{
				RefineNetwork(sni);
			}
			if (_bLineBreaksEnabled && _branches == null)
			{
				InvalidateAllBoundingBoxes(sni.Formation);
				ProcessCluster(sni.Formation, rectangle);
			}
			_subnetworkLayouted[sni.SubnetworkIndex] = true;
		}
		return rectangle;
	}

	private void InvalidateAllBoundingBoxes(IFormation formation)
	{
		if (formation is AbstractFormation)
		{
			(formation as AbstractFormation).InvalidateBounds();
		}
	}

	private void ProcessCluster(IFormation formation, Rectangle subNetworkBoundingBox)
	{
		//IL_0895: Unknown result type (might be due to invalid IL or missing references)
		//IL_089b: Invalid comparison between Unknown and I4
		//IL_0904: Unknown result type (might be due to invalid IL or missing references)
		//IL_090a: Invalid comparison between Unknown and I4
		//IL_0ab8: Unknown result type (might be due to invalid IL or missing references)
		//IL_0abe: Invalid comparison between Unknown and I4
		Rectangle boundingBox = formation.BoundingBox;
		Point location = boundingBox.Location;
		int num = _xWindowWidth - _iHeight * 8;
		if (boundingBox.Right <= num)
		{
			return;
		}
		if (formation is FormationAND)
		{
			int num2 = 0;
			int num3 = 0;
			int num4 = 0;
			Point point = Point.Empty;
			INWLOnlineValue online = null;
			for (int i = 0; i < formation.Elements.Length; i++)
			{
				IFormation formation2 = formation.Elements[i];
				Rectangle boundingBox2 = formation2.BoundingBox;
				if (boundingBox2.Right < num)
				{
					num4 = Math.Max(num4, boundingBox2.Bottom);
					point = (formation2 as AbstractFormation).OutputAbsolute;
					online = (formation2 as AbstractFormation).Online;
					continue;
				}
				int num7;
				if (boundingBox2.Width < num && i > 0)
				{
					num2 = -(boundingBox2.Left - formation.BoundingBox.Left - 20);
					Point location2 = point;
					int num5 = num4 - location2.Y + _iHeight;
					int xWidth = -num2;
					location2.Offset(num2 + 1, 0);
					int num6 = num5 + formation2.Input.Y + _iHeight;
					num3 = num6;
					NWLBendedConnectionCell nWLBendedConnectionCell = new NWLBendedConnectionCell();
					nWLBendedConnectionCell.Size = new Size(Point.Empty);
					nWLBendedConnectionCell.Location = location2;
					nWLBendedConnectionCell.SetSize(xWidth, 0, 0, num6, num5);
					nWLBendedConnectionCell.Arrow = true;
					nWLBendedConnectionCell.Online = online;
					_networkCell.Cells.Add(nWLBendedConnectionCell);
					num7 = i;
				}
				else
				{
					Point outputAbsolute = (formation2 as AbstractFormation).OutputAbsolute;
					ProcessCluster(formation2, subNetworkBoundingBox);
					Point point2 = Point.Subtract((formation2 as AbstractFormation).OutputAbsolute, new Size(outputAbsolute));
					num2 = point2.X;
					num3 = point2.Y;
					num7 = i + 1;
				}
				while (num7 < formation.Elements.Length)
				{
					formation.Elements[num7++].Move(num2, num3);
				}
				online = (formation2 as AbstractFormation).Online;
				num4 = Math.Max(num4, formation2.BoundingBox.Bottom);
				point = (formation2 as AbstractFormation).OutputAbsolute;
			}
			(formation as AbstractFormation).InvalidateBounds();
			IFormation formation3 = formation.Elements[0];
			Point input = Point.Subtract(formation3.BoundingBox.Location, new Size(location));
			input.Offset(formation3.Input);
			formation.Input = input;
			IFormation formation4 = formation.Elements[formation.Elements.Length - 1];
			Point output = Point.Subtract(formation4.BoundingBox.Location, new Size(formation.BoundingBox.Location));
			output.Offset(formation4.Output);
			formation.Output = output;
		}
		else if (formation is FormationOR)
		{
			Rectangle boundingBox3 = formation.BoundingBox;
			int x = 0;
			int num8 = 0;
			int num9 = 0;
			for (int j = 0; j < formation.Elements.Length; j++)
			{
				IFormation formation5 = formation.Elements[j];
				ProcessCluster(formation5, subNetworkBoundingBox);
				Rectangle boundingBox4 = formation5.BoundingBox;
				num8 = boundingBox4.Height - 32;
				num9 = Math.Max(num9, boundingBox4.Width);
				for (int k = j + 1; k < formation.Elements.Length; k++)
				{
					formation.Elements[k].Move(x, num8);
				}
			}
			IFormation[] elements = (formation as FormationOR).Strings.Elements;
			Debug.Assert(elements.Length == formation.Elements.Length, "Unbalanced strings");
			for (int l = 0; l < formation.Elements.Length; l++)
			{
				IFormation formation6 = formation.Elements[l];
				Point output2 = formation6.Output;
				Point location3 = output2;
				location3.Offset(formation6.BoundingBox.Location);
				NWLConnectionCell nWLConnectionCell;
				if (elements[l] is Particle particle && particle.Cell is NWLConnectionCell)
				{
					nWLConnectionCell = particle.Cell as NWLConnectionCell;
				}
				else
				{
					nWLConnectionCell = new NWLConnectionCell();
					nWLConnectionCell.Attributes = Attrs.Connector;
					nWLConnectionCell.Online = (formation6 as AbstractFormation).Online;
					_networkCell.Cells.Add(nWLConnectionCell);
					Particle formation7 = new Particle(nWLConnectionCell);
					(formation as FormationOR).Strings.RemoveElement(l);
					(formation as FormationOR).Strings.InsertElement(formation7, l);
				}
				nWLConnectionCell.Location = location3;
				nWLConnectionCell.Size = new Size(num9 - output2.X + 17, 0);
			}
			(formation as AbstractFormation).InvalidateBounds();
			IFormation formation8 = formation.Elements[0];
			Point input2 = Point.Subtract(formation8.BoundingBox.Location, new Size(location));
			input2.Offset(formation8.Input);
			formation.Input = input2;
			IFormation formation9 = formation.Elements[formation.Elements.Length - 1];
			Point point3 = Point.Subtract(formation8.BoundingBox.Location, new Size(location));
			point3.Offset(formation8.Output);
			formation.Output = new Point(formation.BoundingBox.Width, point3.Y);
			int height = formation9.BoundingBox.Location.Y - formation8.BoundingBox.Location.Y;
			int height2 = formation9.BoundingBox.Y + formation9.Output.Y - (formation8.BoundingBox.Y + formation8.Output.Y);
			if (formation.Auxiliary != null && formation.Auxiliary.Elements.Length >= 2)
			{
				boundingBox3 = formation.BoundingBox;
				Particle particle2 = formation.Auxiliary.Elements[0] as Particle;
				Particle obj = formation.Auxiliary.Elements[1] as Particle;
				NWLBraceConnectorCell nWLBraceConnectorCell = particle2.Cell as NWLBraceConnectorCell;
				NWLBraceConnectorCell nWLBraceConnectorCell2 = obj.Cell as NWLBraceConnectorCell;
				if (nWLBraceConnectorCell != null)
				{
					nWLBraceConnectorCell.Height = height;
				}
				if (nWLBraceConnectorCell2 != null)
				{
					nWLBraceConnectorCell2.Location = new Point(boundingBox3.Right, boundingBox3.Location.Y + point3.Y);
					nWLBraceConnectorCell2.Height = height2;
				}
				if (formation.Auxiliary.Elements.Length > 2 && (formation.Auxiliary.Elements[2] as Particle).Cell is NWLDropTargetConnectorCell nWLDropTargetConnectorCell)
				{
					nWLDropTargetConnectorCell.Location = new Point(num9 + location.X + 25, nWLBraceConnectorCell2.Location.Y - 4);
				}
			}
		}
		else if (formation is Cluster)
		{
			Cluster cluster = formation as Cluster;
			Rectangle boundingBox5 = cluster.BoundingBox;
			Rectangle boundingBox6 = cluster.Main.BoundingBox;
			Rectangle inputsBoundingBox = cluster.InputsBoundingBox;
			if (cluster.Elements.Length > 3 || inputsBoundingBox.Width < 150)
			{
				return;
			}
			int num10 = (cluster.Elements.Length - 1) * 18;
			IFormation[] elements2 = cluster.Elements;
			int num11 = 0;
			if (inputsBoundingBox.Right < num)
			{
				bool flag = true;
				for (int m = 0; m < cluster.Elements.Length; m++)
				{
					IFormation formation10 = elements2[m];
					Rectangle boundingBox7 = formation10.BoundingBox;
					if (!formation10.CanBeSkipped)
					{
						int x2;
						int y;
						if (flag)
						{
							x2 = 0;
							y = 0;
							flag = false;
						}
						else
						{
							y = num11 + 18 - boundingBox7.Top;
							x2 = boundingBox5.Left - boundingBox7.Left;
						}
						formation10.Move(x2, y);
						num11 = formation10.BoundingBox.Bottom;
					}
				}
				inputsBoundingBox = cluster.InputsBoundingBox;
			}
			else
			{
				for (int n = 0; n < cluster.Elements.Length; n++)
				{
					IFormation formation11 = elements2[n];
					if (formation11.CanBeSkipped)
					{
						continue;
					}
					ProcessCluster(formation11, subNetworkBoundingBox);
					num11 = Math.Max(num11, formation11.BoundingBox.Bottom);
					for (int num12 = n + 1; num12 < formation.Elements.Length; num12++)
					{
						if (!cluster.Elements[num12].CanBeSkipped)
						{
							int y = num11 + 18 - cluster.Elements[num12].BoundingBox.Top;
							int x2 = boundingBox5.Left - cluster.Elements[num12].BoundingBox.Left;
							cluster.Elements[num12].Move(x2, y);
						}
					}
				}
				if ((int)_dmGlobalMode != 1)
				{
					num11 = cluster.Elements[formation.Elements.Length - 1].BoundingBox.Bottom;
				}
			}
			cluster.InvalidateBounds();
			int num13 = boundingBox5.Left - boundingBox6.Left + num10 + 36;
			int y2 = num11 + num10 - cluster.Main.BoundingBox.Top + 18 + 18;
			bool flag2 = false;
			if ((int)_dmGlobalMode == 1 && cluster.ParentsBoundingBox.Right + cluster.Main.BoundingBox.Width + 36 < num)
			{
				num13 = num13 + cluster.ParentsBoundingBox.Right - 36 - num10;
				y2 = cluster.ParentsBoundingBox.Top - 1;
				flag2 = true;
			}
			cluster.Main.Move(num13, y2);
			cluster.InvalidateBounds();
			Point pt = Point.Subtract(cluster.Main.BoundingBox.Location, new Size(cluster.BoundingBox.Location));
			cluster.Output = Point.Add(pt, new Size(cluster.Main.Output));
			num11 += 18;
			int num14 = 0;
			int num15 = boundingBox5.Left + 18;
			int num16 = 0;
			bool flag3 = cluster.Elements.Any((IFormation p) => p.CanBeSkipped);
			for (int num17 = cluster.Elements.Length - 1; num17 >= 0; num17--)
			{
				IFormation formation12 = elements2[num17];
				Rectangle boundingBox8 = formation12.BoundingBox;
				if (!formation12.CanBeSkipped)
				{
					Point outputAbsolute2 = (formation12 as AbstractFormation).OutputAbsolute;
					num14 = ((!(formation12 is Cluster)) ? Math.Max(num14, outputAbsolute2.X) : Math.Max(num14, (formation12 as Cluster).Main.BoundingBox.Right + 9));
					Point location4 = new Point(num15, outputAbsolute2.Y);
					location4.Offset(1, 0);
					bool arrow = true;
					int yLevel;
					int yHeight;
					int xHead;
					int num19;
					int num18;
					if (flag2 && (int)_dmGlobalMode == 1)
					{
						location4 = (formation12 as AbstractFormation).OutputAbsolute;
						yLevel = 0;
						num18 = 0;
						yHeight = cluster.Main.BoundingBox.Y + cluster.Inputs[num17].Y - location4.Y;
						xHead = location4.X + num18 - outputAbsolute2.X;
						num19 = cluster.Main.BoundingBox.Left - location4.X;
						arrow = false;
					}
					else
					{
						yLevel = num11 + num16 - location4.Y;
						num18 = boundingBox8.Left + formation12.Output.X - num15;
						num18 = Math.Max(num18, num14 - num15);
						yHeight = cluster.Main.BoundingBox.Y + cluster.Inputs[num17].Y - location4.Y;
						xHead = location4.X + num18 - outputAbsolute2.X;
						num19 = boundingBox5.Left + num10 + 36 - location4.X;
					}
					if (flag3)
					{
						num19 += cluster.Elements.Where((IFormation p) => !(p is Cluster)).Max((IFormation q) => q.BoundingBox.Width);
					}
					NWLBendedConnectionCell nWLBendedConnectionCell2 = new NWLBendedConnectionCell();
					nWLBendedConnectionCell2.Size = new Size(Point.Empty);
					nWLBendedConnectionCell2.Location = location4;
					nWLBendedConnectionCell2.SetSize(num18, xHead, num19, yHeight, yLevel);
					nWLBendedConnectionCell2.Arrow = arrow;
					nWLBendedConnectionCell2.Online = (formation12 as AbstractFormation).Online;
					_networkCell.Cells.Add(nWLBendedConnectionCell2);
					IFormation strings = cluster.Strings;
					(strings.Elements[num17] as Particle).Cell.Width = 0;
					(strings.Elements[num17] as Particle).Cell.Height = 0;
					((strings.Elements[num17] as Particle).Cell as NWLConnectionCell).VerticalLinePos = 0;
					num14 = Math.Max(num14, boundingBox8.Right);
					num16 += 18;
					num14 += 18;
					num15 += 18;
				}
			}
			cluster.SpaceRight = Math.Max(0, num14 - cluster.BoundingBox.Right - 18);
		}
		else if (formation is Network)
		{
			Network obj2 = formation as Network;
			IFormation source = obj2.Source;
			IFormation destination = obj2.Destination;
			Rectangle boundingBox9 = source.BoundingBox;
			Rectangle boundingBox10 = destination.BoundingBox;
			if (boundingBox9.Right > _xWindowWidth - boundingBox10.Width + 1)
			{
				ProcessCluster(source, subNetworkBoundingBox);
				boundingBox9 = source.BoundingBox;
				Point outputAbsolute3 = (source as AbstractFormation).OutputAbsolute;
				Point inputAbsolute = (destination as AbstractFormation).InputAbsolute;
				int num20 = outputAbsolute3.Y - inputAbsolute.Y;
				Point location5 = new Point(boundingBox9.Right + 18, outputAbsolute3.Y);
				location5.Offset(0, -num20);
				int num21 = boundingBox10.Right - _xWindowWidth;
				int num22 = Math.Max(0, boundingBox9.Right + 18 - (boundingBox10.Left - num21));
				num21 -= num22;
				destination.Move(-num21, 0);
				int num23 = Math.Max(0, location5.X - outputAbsolute3.X);
				int num24 = destination.BoundingBox.Left - source.BoundingBox.Right - 36;
				NWLBendedConnectionCell nWLBendedConnectionCell3 = new NWLBendedConnectionCell();
				nWLBendedConnectionCell3.Size = new Size(Point.Empty);
				nWLBendedConnectionCell3.Location = location5;
				nWLBendedConnectionCell3.SetSize(18, -num24, -num23, num20, 0);
				nWLBendedConnectionCell3.Arrow = false;
				nWLBendedConnectionCell3.Online = (source as AbstractFormation).Online;
				_networkCell.Cells.Add(nWLBendedConnectionCell3);
			}
		}
		else if (!(formation is Atom))
		{
			_ = formation is Particle;
		}
	}

	private Rectangle GetBoundingBoxOfSubnetwork(SubNetworkInfo sni, bool bRecursive)
	{
		Rectangle rectangle = Rectangle.Empty;
		bool flag = true;
		for (int i = sni._iStart; i < sni._iEnd; i++)
		{
			GfxCell gfxCell = _networkCell.Cells[i];
			if (!(gfxCell is NWLBraceConnectorCell) && !(gfxCell is NWLDropTargetConnectorCell))
			{
				if (flag)
				{
					rectangle = gfxCell.Bounds;
					flag = false;
				}
				else
				{
					rectangle = ((gfxCell.Height >= 0) ? Rectangle.Union(rectangle, gfxCell.Bounds) : Rectangle.Union(b: new Rectangle(gfxCell.Left, gfxCell.Bottom, gfxCell.Width, -gfxCell.Height), a: rectangle));
				}
			}
		}
		if (!sni._margins.IsEmpty)
		{
			rectangle.X -= sni._margins.Left;
			rectangle.Width += sni._margins.Left;
			rectangle.Width += sni._margins.Width;
		}
		if (bRecursive && sni._iOut != -1)
		{
			int outputBranch = Common.GetOutputBranch(_branches, sni.SubnetworkIndex);
			Debug.Assert(outputBranch != -1);
			BranchInformation branchInformation = _branches[outputBranch];
			Rectangle rectangle2 = Rectangle.Empty;
			int[] destinations = branchInformation.Destinations;
			foreach (int num in destinations)
			{
				SubNetworkInfo sni2 = _snis[num];
				Rectangle boundingBoxOfSubnetwork = GetBoundingBoxOfSubnetwork(sni2, bRecursive: true);
				rectangle2 = Rectangle.Union(rectangle2, boundingBoxOfSubnetwork);
			}
			rectangle = Rectangle.Union(rectangle, rectangle2);
		}
		return rectangle;
	}

	private void SetCellAttributs(GfxCell cell, GfxCellAttributes attrs)
	{
		cell.Attributes = attrs;
		foreach (GfxCell cell2 in cell.Cells)
		{
			SetCellAttributs(cell2, attrs);
		}
	}

	private void NetworkBounds(BranchInformation branchInformation, int yStartLevel)
	{
		if (branchInformation == null)
		{
			return;
		}
		int source = branchInformation.Source;
		if (source == -1)
		{
			return;
		}
		SubNetworkInfo subNetworkInfo = _snis[source];
		int val = yStartLevel - subNetworkInfo._yOutLevel;
		_yTop = Math.Min(_yTop, val);
		int num = yStartLevel;
		int[] destinations = branchInformation.Destinations;
		bool flag = true;
		int[] array = destinations;
		foreach (int num2 in array)
		{
			SubNetworkInfo subNetworkInfo2 = _snis[num2];
			int num3;
			if (flag)
			{
				num3 = num - subNetworkInfo2._yInLevel;
				flag = false;
			}
			else
			{
				num3 = num + subNetworkInfo2._yInLevel;
			}
			_yTop = Math.Min(_yTop, num3);
			num = num3 + subNetworkInfo2._yOutLevel;
			if (subNetworkInfo2._iOut != -1)
			{
				int outputBranch = Common.GetOutputBranch(_branches, num2);
				Debug.Assert(outputBranch != -1);
				BranchInformation branchInformation2 = _branches[outputBranch];
				NetworkBounds(branchInformation2, num);
			}
		}
	}

	internal void RefineNetwork(SubNetworkInfo sni)
	{
		GfxCellCollection cells = _networkCell.Cells;
		LList<NWLBraceConnectorCell> lList = new LList<NWLBraceConnectorCell>();
		LList<NWLBraceConnectorCell> lList2 = new LList<NWLBraceConnectorCell>();
		foreach (GfxCell item in cells)
		{
			if (item is NWLBraceConnectorCell nWLBraceConnectorCell)
			{
				if (nWLBraceConnectorCell.Input)
				{
					lList.Add(nWLBraceConnectorCell);
				}
				else
				{
					lList2.Add(nWLBraceConnectorCell);
				}
			}
		}
		foreach (NWLBraceConnectorCell item2 in lList)
		{
			int num = 0;
			NWLBraceConnectorCell nWLBraceConnectorCell2 = null;
			foreach (NWLBraceConnectorCell item3 in lList2)
			{
				if (Rectangle.Union(item2.Bounds, item3.Bounds).Equals(item2.Bounds))
				{
					num++;
					nWLBraceConnectorCell2 = item3;
				}
			}
			if (num == 1 && item2.Doubled == nWLBraceConnectorCell2.Doubled)
			{
				nWLBraceConnectorCell2.Location = item2.Location;
				nWLBraceConnectorCell2.Height = item2.Height;
				item2.Size = Size.Empty;
			}
		}
	}
}
