#define DEBUG
using System;
using System.Collections;
using System.Diagnostics;
using System.Drawing;
using System.Linq;
using _3S.CoDeSys.Controls.Controls;
using _3S.CoDeSys.Core;
using _3S.CoDeSys.Core.LanguageModel;
using _3S.CoDeSys.Core.Objects;
using _3S.CoDeSys.Core.Online;
using _3S.CoDeSys.NWLObject;
using _3S.CoDeSys.OnlineUI;
using _3S.CoDeSys.Utilities;

namespace _3S.CoDeSys.NWLEditor;

internal class BoxTreePainter : IBoxTreeVisitor4, IBoxTreeVisitor3, IBoxTreeVisitor2, IBoxTreeVisitor
{
	private INetworkWithIL _inwil;

	private IAdapter _adapter;

	private Point _CurrentLocation;

	private GfxCell _containerCell;

	private IBoxTree _ibt;

	private INWLImplementationObject _implObj;

	private MetricsHelper _metrics;

	private int _iHeight;

	private int _iVariableOperandHeight;

	private int _iOtherOperandHeight;

	private int _iHeight2;

	private int _iNetworkLabelWidth;

	private Rectangle _rect;

	private bool _bTopLevel;

	private Font _font;

	private EventsHandlerHelper _ehHelper;

	private int _iMainBoxOutputConnectionOffset;

	private bool _bStraightConnections;

	private LList<LegacyBranchCellsInfo> _legacyBranchCellsInfo;

	private string[] _stLegacyBranches;

	private NWLDisplayMode _dm;

	private OnlineState _onlineState;

	private bool _bInOnlineView;

	private bool _bFlowControlEnabled;

	private MonitoringHelper _monitor;

	private int _iFixedOperandWidth;

	private bool _bInLadder;

	private bool _bNoBoxDrop;

	private bool _bFirstAnd;

	private TextContextFactory _contexts;

	private string _stActionName;

	private INWLOnlineValue _onlinePowerRail;

	private INWLOnlineValue _onlinePredecessor;

	private string _stMonitoringComponent;

	private int _iConnectorHeight;

	private int _iConnectorWidth;

	private bool _bLeftAlignSetPacked;

	private LDictionary<int, BranchInformation> _branches;

	private SubNetworkInfo _sni;

	private bool _bCreateLocalPowerRail;

	private bool _bConnectedToSourceDemux;

	private bool _bInitialSubnetwork;

	private bool _bOutCommented;

	private bool _bInsideOrBrace;

	private bool _bAllowOperandSplitting;

	private bool _bPrint;

	private bool _bReadOnly;

	private IFormation _formationLast;

	private AbstractNWLConnectorCell _lastConnectorCell;

	private INeighborCells _inLeftSideCell;

	private INeighborCells _inRightSideCell;

	private INeighborCells _inCellLeftOrBrace;

	private bool _bFirstParallelBranch;

	private OnlineValuesTable _ovTable;

	private bool _bBoolean;

	private bool _bNewSemantics;

	private Hashtable _table;

	private bool _bInParallelBranch;

	private bool _bPreventContact;

	private bool _bMayBeConnectedToParallelBranch;

	private bool _bThereIsClosedBranch;

	private INWLTypeProvider _typeProvider;

	private NWLCurrentSelection _startPoint;

	private bool _bAllowBranchEnd;

	private Guid _guidObject;

	private int _nProjectHandle = -1;

	private LDictionary<long, BoxPinGroups> _pinGroupsOfObject;

	private static readonly Guid GUID_POUIMAGEPROPERTY = new Guid("{BB741845-1EC5-4be9-BB0D-2CF7058AF574}");

	private readonly int DEFAULT_COMMENT_WIDTH = 150;

	private readonly int DEFAULT_LEGACY_COMMENT_WIDTH = 75;

	private bool _bSafeFeedback = true;

	private bool _bSafe;

	private bool _bAdjustYCoordinate;

	private bool _bBelowWiredOr;

	private bool _bSingleAssignment;

	private bool _bAlwaysSingleBranchLine;

	public Rectangle Bounds => _rect;

	public IFormation Formation => _formationLast;

	public bool HasClosedBranch => _bThereIsClosedBranch;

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

	public BoxTreePainter(GfxCell gfxBox, INetworkWithIL inwil, MetricsHelper metrics, EventsHandlerHelper ehHelper, OnlineState onlineState, bool bFlowControlEnabled, MonitoringHelper monitor, OnlineValuesTable ovTable, TextContextFactory contexts, string stActionName, bool bPrint, bool bReadOnly, bool bOutCommented, IAdapter adapter)
	{
		//IL_00ff: Unknown result type (might be due to invalid IL or missing references)
		//IL_0101: Unknown result type (might be due to invalid IL or missing references)
		_containerCell = gfxBox;
		_inwil = inwil;
		_adapter = adapter;
		_metrics = metrics;
		_iHeight = metrics.StandardHeight;
		_iVariableOperandHeight = metrics.VariableOperandHeight;
		_iOtherOperandHeight = metrics.OtherOperandHeight;
		_iHeight2 = metrics.StandardHeight / 2;
		_iConnectorHeight = _iHeight + (_iHeight - 1) % 2 - 4;
		_iConnectorWidth = _iHeight2 + (_iHeight2 - 1) % 2;
		_iNetworkLabelWidth = 4 * _iHeight;
		_rect.X = 0;
		_rect.Y = 0;
		_rect.Width = 0;
		_rect.Height = 0;
		_bTopLevel = true;
		_font = Attrs.FontNetwork;
		_ehHelper = ehHelper;
		_onlineState = onlineState;
		_bFlowControlEnabled = bFlowControlEnabled;
		_bInOnlineView = _onlineState.OnlineApplication != Guid.Empty;
		_monitor = monitor;
		_ovTable = ovTable;
		_contexts = contexts;
		_iFixedOperandWidth = -1;
		if (Options.Singleton.FixedSizeOperand)
		{
			_iFixedOperandWidth = Options.Singleton.OperandWidth * _iHeight / 2;
		}
		_bInLadder = false;
		_bNoBoxDrop = false;
		_bFirstAnd = true;
		_stActionName = stActionName;
		_bPrint = bPrint;
		_bReadOnly = bReadOnly;
		_bOutCommented = bOutCommented;
	}

	public void DrawILNetwork(Point p, int xWindowWidth)
	{
		//IL_070b: Unknown result type (might be due to invalid IL or missing references)
		p.X += 6;
		int x = p.X;
		p.Y -= _iVariableOperandHeight + _iHeight;
		p.Y = Math.Max(p.Y, 2);
		int num = _iHeight - 2;
		int num2 = 0;
		int num3 = 0;
		for (int i = 0; i < _inwil.ILLineCount; i++)
		{
			IILStatement iLLine = _inwil.GetILLine(i);
			num2 = Math.Max(num2, (iLLine.Operand.OperandExpr + iLLine.PostFix).Length);
			if (iLLine.Operator != null)
			{
				num3 = Math.Max(num3, iLLine.Operator.Length);
			}
		}
		num2 += 3;
		num3 += 3;
		Size size = _metrics.GetSize(new string('0', num2), Attrs.Operand);
		Size size2 = _metrics.GetSize(new string('0', num3), Attrs.Operator);
		int width = Math.Max(120, size.Width + 4);
		int width2 = Math.Max(120, size2.Width + 4);
		Debug.Assert(_inwil != null);
		for (int j = 0; j < _inwil.ILLineCount; j++)
		{
			IILStatement iLLine2 = _inwil.GetILLine(j);
			p.X = x;
			if (_bInOnlineView && !_bOutCommented && _bFlowControlEnabled)
			{
				int iLineNum = j;
				int num4 = -1;
				for (int k = j + 1; k < _inwil.ILLineCount; k++)
				{
					if (!string.IsNullOrWhiteSpace(_inwil.GetILLine(k).Operator))
					{
						num4 = k;
						break;
					}
				}
				if (num4 > -1 && num4 - 1 >= 0)
				{
					iLineNum = num4 - 1;
				}
				string iLLineSnippet = GetILLineSnippet(iLineNum);
				long lPosition = -1L;
				if (iLLineSnippet.StartsWith("{p "))
				{
					int num5 = iLLineSnippet.IndexOf("}");
					if (num5 > 3)
					{
						lPosition = long.Parse(iLLineSnippet.Substring(3, num5 - 3));
					}
				}
				NWLMonitoringTextCell monitoringTextCell = GetMonitoringTextCell(iLLineSnippet, StringAlignment.Center, bNegation: false, bContactOrCoil: false, bPreparable: true, lPosition);
				if (monitoringTextCell != null)
				{
					monitoringTextCell.Attributes = Attrs.FlowControlBox;
					monitoringTextCell.Editable = false;
					_containerCell.Cells.Add(monitoringTextCell);
					monitoringTextCell.Size = new Size(100, num - 2);
					monitoringTextCell.Location = new Point(p.X, p.Y);
					monitoringTextCell.Text = "?????";
					monitoringTextCell.ILAccu = true;
					monitoringTextCell.Register(_monitor);
				}
				p.X += 102;
			}
			NWLILTextCell nWLILTextCell = new NWLILTextCell();
			TextCellContext textCellContext = null;
			if (_contexts != null)
			{
				textCellContext = _contexts.Create(ContextType.ILOperator) as ILOperatorTextCellContext;
				nWLILTextCell.SetContext(textCellContext);
			}
			nWLILTextCell.Text = iLLine2.Operator + iLLine2.PreFix;
			nWLILTextCell.Tag = NWLElementPosition.Combine(((INWLItem)iLLine2).Id, 0L);
			nWLILTextCell.IsILLine = true;
			nWLILTextCell.LineNum = j;
			if (iLLine2.PreFix == ":=" || iLLine2.PreFix == "=>")
			{
				nWLILTextCell.Alignment = StringAlignment.Far;
				nWLILTextCell.Attributes = (_bInOnlineView ? Attrs.OnlineILOperand : Attrs.Operand);
			}
			else
			{
				nWLILTextCell.Attributes = (_bInOnlineView ? Attrs.OnlineILOperator : Attrs.Operator);
				nWLILTextCell.Alignment = StringAlignment.Near;
			}
			if (((INWLItem)iLLine2).Id == -1)
			{
				nWLILTextCell.Attributes = Attrs.Error;
			}
			nWLILTextCell.Editable = !_bInOnlineView && !_bReadOnly;
			nWLILTextCell.TextChanged += _ehHelper.TextChangedHandler;
			nWLILTextCell.Location = p;
			if (((IModification)((iLLine2 is IModification) ? iLLine2 : null)).Added)
			{
				nWLILTextCell.Added = true;
			}
			else if (((IModification)((iLLine2 is IModification) ? iLLine2 : null)).Deleted)
			{
				nWLILTextCell.Deleted = true;
			}
			else if (((IModification)((iLLine2 is IModification) ? iLLine2 : null)).Changed)
			{
				nWLILTextCell.Changed = true;
			}
			else if (((IModification)((iLLine2 is IModification) ? iLLine2 : null)).Accepted)
			{
				nWLILTextCell.Accepted = true;
			}
			_containerCell.Cells.Add(nWLILTextCell);
			nWLILTextCell.Size = new Size(width2, num);
			p.X += nWLILTextCell.Width + 2;
			NWLILTextCell nWLILTextCell2 = new NWLILTextCell();
			TextCellContext textCellContext2 = null;
			if (_contexts != null)
			{
				textCellContext2 = _contexts.Create(ContextType.ILOperand) as ILOperandTextCellContext;
				nWLILTextCell2.SetContext(textCellContext2);
			}
			nWLILTextCell2.Text = iLLine2.Operand.OperandExpr + iLLine2.PostFix;
			nWLILTextCell2.Tag = NWLElementPosition.Combine(((INWLItem)iLLine2.Operand).Id, 0L);
			nWLILTextCell2.IsILLine = true;
			nWLILTextCell2.LineNum = j;
			if (((INWLItem)iLLine2.Operand).Id == -1)
			{
				nWLILTextCell2.Attributes = Attrs.Error;
			}
			else
			{
				nWLILTextCell2.Attributes = (_bInOnlineView ? Attrs.OnlineILOperand : Attrs.ILOperand);
			}
			nWLILTextCell2.Editable = !_bInOnlineView && !_bReadOnly;
			nWLILTextCell2.TextChanged += _ehHelper.TextChangedHandler;
			nWLILTextCell2.Alignment = StringAlignment.Near;
			nWLILTextCell2.Location = p;
			_containerCell.Cells.Add(nWLILTextCell2);
			IOperand operand = iLLine2.Operand;
			if (((IModification)((operand is IModification) ? operand : null)).Added)
			{
				nWLILTextCell2.Added = true;
			}
			else
			{
				IOperand operand2 = iLLine2.Operand;
				if (((IModification)((operand2 is IModification) ? operand2 : null)).Deleted)
				{
					nWLILTextCell2.Deleted = true;
				}
				else
				{
					IOperand operand3 = iLLine2.Operand;
					if (((IModification)((operand3 is IModification) ? operand3 : null)).Changed)
					{
						nWLILTextCell2.Changed = true;
					}
					else
					{
						IOperand operand4 = iLLine2.Operand;
						if (((IModification)((operand4 is IModification) ? operand4 : null)).Accepted)
						{
							nWLILTextCell2.Accepted = true;
						}
					}
				}
			}
			nWLILTextCell2.Size = new Size(width, num);
			p.X += nWLILTextCell2.Width + 2;
			if (_bInOnlineView && !_bOutCommented)
			{
				NWLMonitoringTextCell monitoringTextCell2 = GetMonitoringTextCell(_adapter.GetNeutralString(iLLine2.Operand, iLLine2.Operand.OperandExpr), StringAlignment.Center, bNegation: false, bContactOrCoil: false, bPreparable: true, ((INWLItem)iLLine2.Operand).Id);
				if (monitoringTextCell2 != null)
				{
					monitoringTextCell2.Attributes = (_bFlowControlEnabled ? Attrs.FlowControlBox : Attrs.MonitoringBox);
					monitoringTextCell2.Editable = false;
					_containerCell.Cells.Add(monitoringTextCell2);
					monitoringTextCell2.Size = new Size(100, num - 2);
					monitoringTextCell2.Location = new Point(p.X, p.Y);
					monitoringTextCell2.Text = "?????";
					monitoringTextCell2.Register(_monitor);
				}
				p.X += 102;
			}
			if (Options.Singleton.ShowSymbolAddress)
			{
				NWLTextCell nWLTextCell = new NWLILTextCell();
				nWLTextCell.Text = ((iLLine2.Operand is IOperand5) ? ((IOperand5)iLLine2.Operand).TheAddress : iLLine2.Operand.Address);
				nWLTextCell.Tag = NWLElementPosition.Combine(((INWLItem)iLLine2.Operand).Id, 158329674399744L);
				nWLTextCell.IsILLine = true;
				nWLTextCell.Attributes = Attrs.ILComment;
				nWLTextCell.Editable = false;
				nWLTextCell.Alignment = StringAlignment.Near;
				nWLTextCell.Location = p;
				_containerCell.Cells.Add(nWLTextCell);
				nWLTextCell.Size = new Size(60, num);
				p.X += nWLTextCell.Width + 2;
			}
			int num6 = xWindowWidth - p.X;
			if (Options.Singleton.ShowSymbolComment && Options.Singleton.ShowOperandComment)
			{
				num6 = (num6 - 2) / 2;
			}
			if (Options.Singleton.ShowSymbolComment)
			{
				NWLTextCell nWLTextCell2 = new NWLILTextCell();
				nWLTextCell2.Text = ((iLLine2.Operand is IOperand5) ? ((IOperand5)/*isinst with value type is only supported in some contexts*/).TheSymbolComment : iLLine2.Operand.SymbolComment);
				nWLTextCell2.Tag = NWLElementPosition.Combine(((INWLItem)iLLine2.Operand).Id, 140737488355328L);
				nWLTextCell2.IsILLine = true;
				nWLTextCell2.Attributes = Attrs.ILComment;
				nWLTextCell2.Editable = false;
				nWLTextCell2.Alignment = StringAlignment.Near;
				nWLTextCell2.Location = p;
				_containerCell.Cells.Add(nWLTextCell2);
				nWLTextCell2.Size = new Size(num6, num);
				p.X += nWLTextCell2.Width + 2;
			}
			if (Options.Singleton.ShowOperandComment)
			{
				NWLTextCell nWLTextCell3 = new NWLILTextCell();
				TextCellContext textCellContext3 = null;
				if (_contexts != null)
				{
					textCellContext3 = _contexts.Create(ContextType.Empty);
					nWLTextCell3.SetContext(textCellContext3);
				}
				nWLTextCell3.Text = iLLine2.Operand.Comment;
				nWLTextCell3.Tag = NWLElementPosition.Combine(((INWLItem)iLLine2.Operand).Id, 123145302310912L);
				nWLTextCell3.IsILLine = true;
				nWLTextCell3.Attributes = Attrs.ILComment;
				nWLTextCell3.Editable = !_bInOnlineView && !_bReadOnly;
				nWLTextCell3.TextChanged += _ehHelper.TextChangedHandler;
				nWLTextCell3.Alignment = StringAlignment.Near;
				nWLTextCell3.Location = p;
				_containerCell.Cells.Add(nWLTextCell3);
				nWLTextCell3.Size = new Size(num6, num);
				p.X += nWLTextCell3.Width + 2;
			}
			p.Y += num + 2;
		}
	}

	private string GetILLineSnippet(int iLineNum)
	{
		string result = string.Empty;
		try
		{
			ISnippet6 obj = APEnvironment.CreateSnippetHelper();
			Debug.Assert(obj != null);
			result = ((ISnippet5)obj).GetSnippetIL(_inwil, iLineNum, false, true, false);
		}
		catch
		{
		}
		return result;
	}

	public BoxTreePainter(IAdapter adapter, GfxCell gfxBox, int nProjectHandle, Guid guidObject, INWLImplementationObject implObj, IBoxTree ibt, MetricsHelper metrics, EventsHandlerHelper ehHelper, LList<LegacyBranchCellsInfo> legacyBranchCellsInfo, NWLDisplayMode dm, OnlineState onlineState, bool bInOnlineView, bool bFlowControlEnabled, MonitoringHelper monitor, OnlineValuesTable ovTable, TextContextFactory contexts, string stActionName, INWLOnlineValue onlinePowerRail, LDictionary<int, BranchInformation> branches, SubNetworkInfo sni, Hashtable table, NWLCurrentSelection startPoint, bool bAllowBranchEnd, bool bInitialSubnetwork, bool bPrint, bool bReadOnly, bool bOutCommented, LDictionary<long, BoxPinGroups> pinGroupsOfObject)
	{
		//IL_014b: Unknown result type (might be due to invalid IL or missing references)
		//IL_014e: Invalid comparison between Unknown and I4
		//IL_01aa: Unknown result type (might be due to invalid IL or missing references)
		//IL_01ac: Unknown result type (might be due to invalid IL or missing references)
		//IL_01b2: Unknown result type (might be due to invalid IL or missing references)
		//IL_01b4: Unknown result type (might be due to invalid IL or missing references)
		_adapter = adapter;
		_containerCell = gfxBox;
		_ibt = ibt;
		_implObj = implObj;
		_guidObject = guidObject;
		_nProjectHandle = nProjectHandle;
		_metrics = metrics;
		_iHeight = metrics.StandardHeight;
		_iVariableOperandHeight = metrics.VariableOperandHeight;
		_iOtherOperandHeight = metrics.OtherOperandHeight;
		_iHeight2 = metrics.StandardHeight / 2;
		_iConnectorHeight = _iHeight + (_iHeight - 1) % 2 - 4;
		_iConnectorWidth = _iHeight2 + (_iHeight2 - 1) % 2;
		_iNetworkLabelWidth = 4 * _iHeight;
		DEFAULT_LEGACY_COMMENT_WIDTH = _iNetworkLabelWidth;
		DEFAULT_COMMENT_WIDTH = (int)((double)DEFAULT_LEGACY_COMMENT_WIDTH * 2.08);
		_rect.X = 0;
		_rect.Y = 0;
		_rect.Width = 0;
		_rect.Height = 0;
		_bTopLevel = true;
		_font = Attrs.FontNetwork;
		_ehHelper = ehHelper;
		_bStraightConnections = Options.Singleton.DisplayStraightConnections || (int)dm == 0;
		_legacyBranchCellsInfo = legacyBranchCellsInfo;
		if (legacyBranchCellsInfo != null)
		{
			_stLegacyBranches = new string[_legacyBranchCellsInfo.Count];
			for (int i = 0; i < _legacyBranchCellsInfo.Count; i++)
			{
				_stLegacyBranches[i] = _legacyBranchCellsInfo[i]._stName;
			}
		}
		_dm = dm;
		_onlineState = onlineState;
		_bInOnlineView = bInOnlineView;
		_bFlowControlEnabled = bFlowControlEnabled;
		_monitor = monitor;
		_ovTable = ovTable;
		_contexts = contexts;
		_iFixedOperandWidth = -1;
		if (Options.Singleton.FixedSizeOperand)
		{
			_iFixedOperandWidth = Options.Singleton.OperandWidth * _iHeight / 2;
		}
		_bInLadder = false;
		_bNoBoxDrop = false;
		_bFirstAnd = true;
		_stActionName = stActionName;
		_onlinePowerRail = onlinePowerRail;
		_onlinePredecessor = onlinePowerRail;
		_branches = branches;
		_sni = sni;
		_table = table;
		_startPoint = startPoint;
		_bAllowBranchEnd = bAllowBranchEnd;
		_bInitialSubnetwork = bInitialSubnetwork;
		_bPrint = bPrint;
		_bReadOnly = bReadOnly;
		_bOutCommented = bOutCommented;
		if (Common.NewSemantics)
		{
			_bNewSemantics = true;
		}
		_typeProvider = APEnvironment.CreateTypeProvider();
		_typeProvider.Initialize(nProjectHandle, guidObject);
		_pinGroupsOfObject = pinGroupsOfObject;
		if (APEnvironment.Engine.OEMCustomization.HasValue("NWL", "AlwaysSingleBranchLines"))
		{
			_bAlwaysSingleBranchLine = APEnvironment.Engine.OEMCustomization.GetBoolValue("NWL", "AlwaysSingleBranchLines");
		}
	}

	private int GetMaxNumberOfChars(ICompiledType ctype, IOnlineVarRef onlineVarRef, IVarRef varRef, Guid onlineApplication)
	{
		//IL_0003: Unknown result type (might be due to invalid IL or missing references)
		//IL_0008: Unknown result type (might be due to invalid IL or missing references)
		//IL_0009: Unknown result type (might be due to invalid IL or missing references)
		//IL_000c: Invalid comparison between Unknown and I4
		//IL_001b: Unknown result type (might be due to invalid IL or missing references)
		//IL_0014: Unknown result type (might be due to invalid IL or missing references)
		//IL_0019: Unknown result type (might be due to invalid IL or missing references)
		//IL_0042: Unknown result type (might be due to invalid IL or missing references)
		//IL_0047: Unknown result type (might be due to invalid IL or missing references)
		//IL_0048: Unknown result type (might be due to invalid IL or missing references)
		//IL_00e6: Expected I4, but got Unknown
		//IL_0032: Unknown result type (might be due to invalid IL or missing references)
		//IL_0037: Unknown result type (might be due to invalid IL or missing references)
		//IL_00fb: Unknown result type (might be due to invalid IL or missing references)
		//IL_010d: Expected I4, but got Unknown
		//IL_037b: Unknown result type (might be due to invalid IL or missing references)
		//IL_038d: Expected I4, but got Unknown
		//IL_015f: Unknown result type (might be due to invalid IL or missing references)
		//IL_0171: Expected I4, but got Unknown
		//IL_01f7: Unknown result type (might be due to invalid IL or missing references)
		//IL_0209: Expected I4, but got Unknown
		//IL_02ab: Unknown result type (might be due to invalid IL or missing references)
		//IL_02bd: Expected I4, but got Unknown
		//IL_01b3: Unknown result type (might be due to invalid IL or missing references)
		//IL_01c5: Expected I4, but got Unknown
		//IL_033a: Unknown result type (might be due to invalid IL or missing references)
		//IL_034c: Expected I4, but got Unknown
		//IL_03b6: Unknown result type (might be due to invalid IL or missing references)
		//IL_03c8: Expected I4, but got Unknown
		int num = 0;
		TypeClass @class = ((IType)ctype).Class;
		if ((int)@class == 24)
		{
			@class = ((IType)ctype.DeRefType).Class;
		}
		DisplayMode val = (DisplayMode)1;
		val = ((onlineVarRef != null || !(onlineApplication == Guid.Empty)) ? ConverterTable.Singleton.GetDisplayMode(onlineVarRef, onlineApplication) : ConverterTable.Singleton.GetGlobalDisplayMode());
		switch ((int)@class)
		{
		case 0:
		case 1:
			num = "FALSE ".Length;
			break;
		case 2:
		case 10:
			num = (int)val switch
			{
				0 => "2#11111111".Length, 
				2 => "16#FF".Length, 
				_ => "255".Length, 
			};
			break;
		case 19:
			num = "D#2004-08-13".Length;
			break;
		case 20:
			num = "DT#2004-08-13-10:34:57.999".Length;
			break;
		case 4:
		case 8:
			num = (int)val switch
			{
				0 => "2#11111111111111111111111111111111".Length, 
				2 => "16#FFFFFFFF".Length, 
				_ => "-2147483647".Length, 
			};
			break;
		case 25:
			num = Options.Singleton.MonitoringStringLength;
			break;
		case 7:
			num = (int)val switch
			{
				0 => "2#1111111111111111".Length, 
				2 => "16#FFFF".Length, 
				_ => "-32767".Length, 
			};
			break;
		case 5:
		case 9:
			num = (int)val switch
			{
				0 => "2#1111111111111111111111111111111111111111111111111111111111111111".Length, 
				2 => "16#FFFFFFFFFFFFFFFF".Length, 
				_ => "-18446744073709551615".Length, 
			};
			break;
		case 14:
		case 15:
			num = Options.Singleton.MonitoringFloatPrecision + "-.E-308 ".Length;
			break;
		case 22:
		case 23:
			num = ((!(varRef.ApplicationGuid != Guid.Empty)) ? "16#FFFFFFFFFFFFFFFF".Length : ("16#".Length + ((ILanguageModelManager25)APEnvironment.LanguageModelMgr).CalculatePointerSize(varRef.ApplicationGuid) * 2));
			break;
		case 28:
			num = "16#FFFFFFFF".Length;
			break;
		case 6:
			num = (int)val switch
			{
				0 => "2#11111111".Length, 
				2 => "16#FF".Length, 
				_ => "-127".Length, 
			};
			break;
		case 16:
		case 17:
			num = Options.Singleton.MonitoringStringLength + "'' ".Length;
			break;
		case 18:
			num = "T#4h60m60s999ms".Length;
			break;
		case 37:
			num = "LTIME#1000d15h23m12s34ms2us44ns".Length;
			break;
		case 21:
			num = "TOD#23:59:59.999".Length;
			break;
		case 12:
			num = (int)val switch
			{
				0 => "2#11111111111111111111111111111111".Length, 
				2 => "16#FFFFFFFF".Length, 
				_ => "4294967295".Length, 
			};
			break;
		case 3:
		case 11:
			num = (int)val switch
			{
				0 => "2#1111111111111111".Length, 
				2 => "16#FFFF".Length, 
				_ => "65535".Length, 
			};
			break;
		case 13:
			num = (int)val switch
			{
				0 => "2#1111111111111111111111111111111111111111111111111111111111111111".Length, 
				2 => "16#FFFFFFFFFFFFFFFF".Length, 
				_ => "18446744073709551615".Length, 
			};
			break;
		}
		if ((onlineVarRef != null && onlineVarRef.Forced) || (varRef != null && varRef.GetFlag((VarRefFlag)1)))
		{
			num += 2;
		}
		return num;
	}

	private NWLComplexMonitoringTextCell GetComplexMonitoringTextCell(string stOperand, long lPosition, int nNumberOfRemainingChars)
	{
		//IL_001a: Unknown result type (might be due to invalid IL or missing references)
		//IL_0054: Unknown result type (might be due to invalid IL or missing references)
		//IL_005b: Invalid comparison between Unknown and I4
		NWLComplexMonitoringTextCell nWLComplexMonitoringTextCell = null;
		if (_bInOnlineView && !_bFlowControlEnabled)
		{
			IVarRef varRef = GetVarRef(_onlineState, stOperand, lPosition);
			if (varRef != null)
			{
				if (varRef.AddressInfo == null || varRef.GetFlag((VarRefFlag)4))
				{
					return null;
				}
				if (varRef.GetFlag((VarRefFlag)2) && (int)((IType)varRef.WatchExpression.Type).Class != 22 && (!_bFlowControlEnabled || !varRef.GetFlag((VarRefFlag)256)))
				{
					return null;
				}
				if (varRef.GetFlag((VarRefFlag)8) && !varRef.GetFlag((VarRefFlag)16) && !varRef.GetFlag((VarRefFlag)32))
				{
					return null;
				}
				IOnlineVarRef onlineVarRef = GetOnlineVarRef(varRef);
				if (onlineVarRef != null)
				{
					INWLOnlineValue iNWLOnlineValue = new NWLVarRefOnlineValue(varRef, onlineVarRef);
					nWLComplexMonitoringTextCell = new NWLComplexMonitoringTextCell(iNWLOnlineValue);
					nWLComplexMonitoringTextCell.Attributes = Attrs.MonitoringBox;
					nWLComplexMonitoringTextCell.Editable = false;
					int num = 1;
					num = nNumberOfRemainingChars + GetMaxNumberOfChars(onlineVarRef.Expression.Type, onlineVarRef, varRef, _onlineState.OnlineApplication) + 4;
					if (varRef.GetFlag((VarRefFlag)1))
					{
						nWLComplexMonitoringTextCell.Constant = true;
					}
					nWLComplexMonitoringTextCell.Text = new string('0', num);
					nWLComplexMonitoringTextCell.SizeOriginal = _metrics.GetSize(nWLComplexMonitoringTextCell.Text, Attrs.Operand);
					nWLComplexMonitoringTextCell.Size = nWLComplexMonitoringTextCell.SizeOriginal;
					nWLComplexMonitoringTextCell.Online = iNWLOnlineValue;
				}
			}
		}
		return nWLComplexMonitoringTextCell;
	}

	private LegacyBranchCellsInfo FindByName(string st)
	{
		for (int i = 0; i < _legacyBranchCellsInfo.Count; i++)
		{
			if (_legacyBranchCellsInfo[i]._stName == st)
			{
				return _legacyBranchCellsInfo[i];
			}
		}
		return null;
	}

	private string GetBoxComponent(IBoxTreeBox ibtb, string parameter)
	{
		//IL_0003: Unknown result type (might be due to invalid IL or missing references)
		//IL_000a: Invalid comparison between Unknown and I4
		//IL_002d: Unknown result type (might be due to invalid IL or missing references)
		//IL_0034: Invalid comparison between Unknown and I4
		//IL_0037: Unknown result type (might be due to invalid IL or missing references)
		//IL_003e: Invalid comparison between Unknown and I4
		string result = null;
		if ((int)ibtb.CallType == 93)
		{
			result = _adapter.GetNeutralString(ibtb, ibtb.BoxType) + "." + parameter;
		}
		else if ((int)ibtb.CallType == 88 || (int)ibtb.CallType == 60)
		{
			result = ((ibtb.Instance.OperandExpr != null && ibtb.Instance.OperandExpr.Trim().Length != 0) ? (_adapter.GetNeutralString(ibtb.Instance, ibtb.Instance.OperandExpr) + "." + parameter) : ("THIS." + parameter));
		}
		return result;
	}

	private void AddCell(GfxCell cell, GfxCell container, IFormation parentFormation, INWLItem nwlItem = null)
	{
		container.Cells.Add(cell);
		parentFormation?.AddElement(new Particle(cell));
		if (nwlItem != null && cell is AbstractNWLCell)
		{
			Debug.Assert(!_table.ContainsKey(nwlItem.Id));
			_table.Add(nwlItem.Id, cell as AbstractNWLCell);
		}
	}

	internal void GetOnlineVarRef(string stOperand, long lPosition, out IVarRef varRef, out IOnlineVarRef onlineVarRef)
	{
		//IL_0007: Unknown result type (might be due to invalid IL or missing references)
		//IL_0042: Unknown result type (might be due to invalid IL or missing references)
		//IL_0049: Invalid comparison between Unknown and I4
		onlineVarRef = null;
		varRef = GetVarRef(_onlineState, stOperand, lPosition);
		if (varRef != null && varRef.AddressInfo != null && !varRef.GetFlag((VarRefFlag)4) && (!varRef.GetFlag((VarRefFlag)2) || (int)((IType)varRef.WatchExpression.Type).Class == 22) && (!varRef.GetFlag((VarRefFlag)8) || varRef.GetFlag((VarRefFlag)16) || varRef.GetFlag((VarRefFlag)32)))
		{
			onlineVarRef = GetOnlineVarRef(varRef);
		}
	}

	internal IOnlineVarRef GetOnlineVarRef(IVarRef varRef)
	{
		IOnlineVarRef result = null;
		try
		{
			result = APEnvironment.OnlineMgr.CreateWatch(varRef);
		}
		catch
		{
		}
		return result;
	}

	internal IVarRef GetVarRef(OnlineState onlineState, string stExpression, long lPosition)
	{
		//IL_000a: Unknown result type (might be due to invalid IL or missing references)
		//IL_0016: Unknown result type (might be due to invalid IL or missing references)
		//IL_002d: Unknown result type (might be due to invalid IL or missing references)
		//IL_00a0: Unknown result type (might be due to invalid IL or missing references)
		//IL_0063: Unknown result type (might be due to invalid IL or missing references)
		//IL_0069: Unknown result type (might be due to invalid IL or missing references)
		//IL_004f: Unknown result type (might be due to invalid IL or missing references)
		if (string.IsNullOrEmpty(stExpression))
		{
			return null;
		}
		if (onlineState.InstancePath == null)
		{
			return null;
		}
		IVarRef val = null;
		_ = onlineState.InstancePath + "." + stExpression;
		try
		{
			IOnlineApplication application = APEnvironment.OnlineMgr.GetApplication(onlineState.OnlineApplication);
			IOnlineApplication12 val2 = (IOnlineApplication12)(object)((application is IOnlineApplication12) ? application : null);
			val = (IVarRef)((val2 == null || !val2.FlowControlEnabled) ? ((object)((ILanguageModelManager22)APEnvironment.LanguageModelMgr).GetVarReference(onlineState.OnlineApplication, onlineState.InstancePath, stExpression, _nProjectHandle, _guidObject)) : ((object)((ILanguageModelManager21)APEnvironment.LanguageModelMgr).GetFlowVarReference(stExpression, onlineState.InstancePath, lPosition)));
			if (val != null && val.GetFlag((VarRefFlag)4))
			{
				val = null;
			}
		}
		catch
		{
		}
		if (val != null)
		{
			return val;
		}
		try
		{
			val = ((ILanguageModelManager21)APEnvironment.LanguageModelMgr).GetVarReference(onlineState.OnlineApplication, stExpression);
			if (val != null && val.GetFlag((VarRefFlag)4))
			{
				val = null;
			}
		}
		catch
		{
		}
		return val;
	}

	private NWLMonitoringTextCell GetMonitoringTextCell(string stOperand, StringAlignment align, bool bNegation, bool bContactOrCoil, bool bPreparable, long lPosition)
	{
		//IL_0065: Unknown result type (might be due to invalid IL or missing references)
		//IL_00a6: Unknown result type (might be due to invalid IL or missing references)
		//IL_00ad: Invalid comparison between Unknown and I4
		NWLMonitoringTextCell nWLMonitoringTextCell = null;
		if (_bInOnlineView && !_bOutCommented && !_bPrint)
		{
			bool flag = stOperand.Trim().ToUpperInvariant() == "TRUE";
			bool flag2 = stOperand.Trim().ToUpperInvariant() == "FALSE";
			bool flag3 = bContactOrCoil && (flag || flag2);
			bool reachedOnly = false;
			IVarRef val = null;
			if (!flag3)
			{
				val = GetVarRef(_onlineState, stOperand, lPosition);
			}
			if (val != null)
			{
				if (val.AddressInfo == null || val.GetFlag((VarRefFlag)4))
				{
					return null;
				}
				if (val.GetFlag((VarRefFlag)2) && (int)((IType)val.WatchExpression.Type).Class != 22 && (!_bFlowControlEnabled || !val.GetFlag((VarRefFlag)256)))
				{
					return null;
				}
				if (_bFlowControlEnabled && val.GetFlag((VarRefFlag)256))
				{
					reachedOnly = true;
				}
				if (val.GetFlag((VarRefFlag)8) && !val.GetFlag((VarRefFlag)16) && !val.GetFlag((VarRefFlag)32))
				{
					return null;
				}
				IOnlineVarRef val2 = null;
				val2 = GetOnlineVarRef(val);
				if (val2 != null)
				{
					INWLOnlineValue iNWLOnlineValue = new NWLVarRefOnlineValue(val, val2);
					if (bNegation)
					{
						iNWLOnlineValue = new NWLNegatedOnlineValue(iNWLOnlineValue);
					}
					nWLMonitoringTextCell = new NWLMonitoringTextCell(iNWLOnlineValue);
					if (val is IFlowVarRef)
					{
						nWLMonitoringTextCell.Attributes = Attrs.FlowControlBox;
					}
					else
					{
						nWLMonitoringTextCell.Attributes = Attrs.MonitoringBox;
					}
					nWLMonitoringTextCell.Editable = false;
					int num = 1;
					num = GetMaxNumberOfChars(val2.Expression.Type, val2, val, _onlineState.OnlineApplication);
					if (val.GetFlag((VarRefFlag)1))
					{
						nWLMonitoringTextCell.Constant = true;
					}
					nWLMonitoringTextCell.Text = new string('0', num);
					nWLMonitoringTextCell.SizeOriginal = _metrics.GetSize(nWLMonitoringTextCell);
					nWLMonitoringTextCell.Size = nWLMonitoringTextCell.SizeOriginal;
					if (bContactOrCoil)
					{
						NWLAuxMonitoringTextCell nWLAuxMonitoringTextCell = new NWLAuxMonitoringTextCell(nWLMonitoringTextCell);
						nWLAuxMonitoringTextCell.Attributes = Attrs.MonitoringBox;
						nWLAuxMonitoringTextCell.Text = "<?????>";
						nWLAuxMonitoringTextCell.Size = _metrics.GetSize(nWLAuxMonitoringTextCell);
						nWLAuxMonitoringTextCell.SizeOriginal = nWLAuxMonitoringTextCell.Size;
						nWLMonitoringTextCell.AuxMonitoringCell = nWLAuxMonitoringTextCell;
					}
					nWLMonitoringTextCell.Online = iNWLOnlineValue;
					nWLMonitoringTextCell.ReachedOnly = reachedOnly;
				}
			}
			else if (flag3)
			{
				INWLOnlineValue iNWLOnlineValue2 = new NWLConstantOnlineValue(flag ? 1u : 0u);
				if (bNegation)
				{
					iNWLOnlineValue2 = new NWLNegatedOnlineValue(iNWLOnlineValue2);
				}
				nWLMonitoringTextCell = new NWLMonitoringTextCell(iNWLOnlineValue2);
				if (stOperand.Trim().ToUpperInvariant() == "TRUE")
				{
					if (bNegation)
					{
						nWLMonitoringTextCell.Attributes = Attrs.White;
					}
					else
					{
						nWLMonitoringTextCell.Attributes = Attrs.True;
					}
				}
				else if (bNegation)
				{
					nWLMonitoringTextCell.Attributes = Attrs.True;
				}
				else
				{
					nWLMonitoringTextCell.Attributes = Attrs.White;
				}
				nWLMonitoringTextCell.Text = " ";
				nWLMonitoringTextCell.SizeOriginal = _metrics.GetSize(nWLMonitoringTextCell);
				nWLMonitoringTextCell.Size = nWLMonitoringTextCell.SizeOriginal;
			}
		}
		return nWLMonitoringTextCell;
	}

	internal static void SetVerticalNeighborLinksForBoxConnectors(BoxPinGroups boxPinGroups)
	{
		NWLBoxConnectorCell upperNeighbor = null;
		NWLBoxConnectorCell upperNeighbor2 = null;
		foreach (IPinGroup allPinGroup in boxPinGroups.AllPinGroups)
		{
			if (allPinGroup.State == GroupState.Expanded)
			{
				InputPin[] inputPins = allPinGroup.InputPins;
				OutputPin[] outputPins = allPinGroup.OutputPins;
				InputPin[] array = inputPins;
				foreach (InputPin obj in array)
				{
					SetMutualVerticalNeighborLinks(obj.ConnectorCell, upperNeighbor);
					upperNeighbor = obj.ConnectorCell;
				}
				OutputPin[] array2 = outputPins;
				foreach (OutputPin obj2 in array2)
				{
					SetMutualVerticalNeighborLinks(obj2.ConnectorCell, upperNeighbor2);
					upperNeighbor2 = obj2.ConnectorCell;
				}
			}
		}
	}

	internal static void SetMutualVerticalNeighborLinks(INeighborCells lowerNeighbor, INeighborCells upperNeighbor)
	{
		if (lowerNeighbor != null && upperNeighbor != null)
		{
			lowerNeighbor.UpperCell = upperNeighbor as GfxCell;
			upperNeighbor.LowerCell = lowerNeighbor as GfxCell;
		}
	}

	internal static void SetMutualHorizontalNeighborLinks(INeighborCells leftNeighbor, INeighborCells rightNeighbor)
	{
		if (leftNeighbor != null && rightNeighbor != null)
		{
			leftNeighbor.RightCell = rightNeighbor as GfxCell;
			rightNeighbor.LeftCell = leftNeighbor as GfxCell;
		}
	}

	internal void SetLeftLinksForEmbeddedCells(GfxCellCollection cells, GfxCell targetCell)
	{
		foreach (GfxCell cell in cells)
		{
			if (cell is INeighborCells)
			{
				(cell as INeighborCells).LeftCell = targetCell;
			}
		}
	}

	private GfxCell DryCreateOperandCell(IOperand operand, StringAlignment align, out int nDeltaAutoSizeHeight)
	{
		nDeltaAutoSizeHeight = 0;
		if (operand == null)
		{
			return null;
		}
		IOperand5 val = (IOperand5)(object)((operand is IOperand5) ? operand : null);
		bool flag = string.IsNullOrEmpty(operand.OperandExpr.Trim());
		GfxCell gfxCell = new GfxContainerCell();
		int width = (gfxCell.Height = 0);
		gfxCell.Width = width;
		gfxCell.Attributes = Attrs.OperandContainer;
		gfxCell.Tag = NWLElementPosition.Combine(((INWLItem)operand).Id, 211106232532992L);
		int num2 = 0;
		int num3 = 0;
		INeighborCells neighborCells = null;
		NWLTextCell nWLTextCell = null;
		NWLTextCell nWLTextCell2 = null;
		NWLTextCell nWLTextCell3 = null;
		NWLTextCell nWLTextCell4 = null;
		int num4 = 0;
		int num5 = 0;
		int num6 = 0;
		int num7 = 0;
		int num8 = 0;
		Size size = _metrics.GetSize(operand.OperandExpr, Attrs.Operand);
		num8 = ((_iFixedOperandWidth != -1) ? _iFixedOperandWidth : ((size.Width >= DEFAULT_COMMENT_WIDTH) ? size.Width : DEFAULT_COMMENT_WIDTH));
		num5 = num4;
		if (Options.Singleton.ShowOperandComment)
		{
			int width2 = _metrics.GetSize(operand.Comment, Attrs.Comment).Width;
			string text = _adapter.BuildCommentString(operand.Comment, _iFixedOperandWidth, Options.Singleton.OperandCommentHeight);
			nWLTextCell = new NWLTextCell();
			AddCell(nWLTextCell, gfxCell, null);
			nWLTextCell.Location = new Point(0, num4);
			nWLTextCell.Text = text;
			nWLTextCell.Attributes = Attrs.Comment;
			nWLTextCell.Tag = NWLElementPosition.Combine(((INWLItem)operand).Id, 123145302310912L);
			nWLTextCell.Editable = !_bInOnlineView && !_bReadOnly;
			nWLTextCell.TextChanged += _ehHelper.TextChangedHandler;
			if (width2 < num8)
			{
				nWLTextCell.Size = _metrics.GetSize(nWLTextCell);
			}
			else
			{
				nWLTextCell.Size = _metrics.GetSize(nWLTextCell, num8);
			}
			if (nWLTextCell.Height == 0)
			{
				nWLTextCell.Height = _iHeight;
			}
			nWLTextCell.Width = num8;
			nWLTextCell.Alignment = align;
			num5 += nWLTextCell.Size.Height;
			if (nWLTextCell.Size.Height > _iHeight)
			{
				nDeltaAutoSizeHeight += nWLTextCell.Size.Height - _iHeight;
			}
			num2 = Math.Max(num2, nWLTextCell.Width);
			neighborCells = nWLTextCell;
		}
		num6 = num5;
		if (Options.Singleton.ShowSymbolComment && !operand.Flags.Return && !operand.Flags.Jump)
		{
			string text2 = ((val != null) ? val.TheSymbolComment : operand.SymbolComment);
			int width3 = _metrics.GetSize(text2, Attrs.SymbolComment).Width;
			text2 = _adapter.BuildCommentString(text2, _iFixedOperandWidth, Options.Singleton.SymbolCommentHeight);
			nWLTextCell2 = new NWLTextCell();
			AddCell(nWLTextCell2, gfxCell, null);
			nWLTextCell2.Location = new Point(0, num5);
			nWLTextCell2.Text = text2;
			nWLTextCell2.Tag = NWLElementPosition.Combine(((INWLItem)operand).Id, 140737488355328L);
			nWLTextCell2.Attributes = Attrs.SymbolComment;
			nWLTextCell2.Editable = false;
			if (_iFixedOperandWidth == -1)
			{
				if (width3 < num8)
				{
					nWLTextCell2.Size = _metrics.GetSize(nWLTextCell2);
				}
				else
				{
					nWLTextCell2.Size = _metrics.GetSize(nWLTextCell2, num8);
				}
			}
			else
			{
				nWLTextCell2.Size = _metrics.GetSize(nWLTextCell2);
			}
			if (nWLTextCell2.Height == 0)
			{
				nWLTextCell2.Height = _iHeight;
			}
			nWLTextCell2.Width = num8;
			nWLTextCell2.Alignment = align;
			num6 += nWLTextCell2.Size.Height;
			if (nWLTextCell2.Size.Height > _iHeight)
			{
				nDeltaAutoSizeHeight += nWLTextCell2.Size.Height - _iHeight;
			}
			if (num2 < nWLTextCell2.Width)
			{
				num2 = nWLTextCell2.Width;
			}
			SetMutualVerticalNeighborLinks(nWLTextCell2, neighborCells);
			neighborCells = nWLTextCell2;
		}
		num7 = num6;
		if (Options.Singleton.ShowSymbolAddress && !operand.Flags.Return && !operand.Flags.Jump)
		{
			if ((val != null && val.TheAddress != null && val.TheAddress.Length > 0) || (operand.Address != null && operand.Address.Length > 0))
			{
				nWLTextCell3 = new NWLTextCell();
				AddCell(nWLTextCell3, gfxCell, null);
				nWLTextCell3.Location = new Point(0, num6);
				nWLTextCell3.Text = ((val != null) ? val.TheAddress : operand.Address);
				nWLTextCell3.Tag = NWLElementPosition.Combine(((INWLItem)operand).Id, 158329674399744L);
				nWLTextCell3.Attributes = Attrs.Address;
				nWLTextCell3.Editable = false;
				nWLTextCell3.Size = _metrics.GetSize(nWLTextCell3);
				if (nWLTextCell3.Width < 4 * _iHeight)
				{
					nWLTextCell3.Width = 4 * _iHeight;
				}
				if (_iFixedOperandWidth != -1)
				{
					nWLTextCell3.Width = _iFixedOperandWidth;
					nWLTextCell3.Alignment = align;
				}
				if (num2 < nWLTextCell3.Width)
				{
					num2 = nWLTextCell3.Width;
				}
				SetMutualVerticalNeighborLinks(nWLTextCell3, neighborCells);
				neighborCells = nWLTextCell3;
			}
			num7 += _iHeight;
		}
		if (operand.Flags.Return || operand.Flags.Jump)
		{
			num3 = num7;
		}
		else
		{
			nWLTextCell4 = new NWLTextCell();
			if (!string.IsNullOrEmpty(operand.OperandExpr) || !_bInOnlineView)
			{
				AddCell(nWLTextCell4, gfxCell, null);
				nWLTextCell4.Editable = !_bInOnlineView && !_bReadOnly;
			}
			nWLTextCell4.Location = new Point(0, num7);
			string neutralString = _adapter.GetNeutralString(operand, operand.OperandExpr);
			_metrics.GetSize(operand.OperandExpr, Attrs.Operand);
			nWLTextCell4.Text = ((APEnvironment.LocalizationManagerOrNull != null) ? APEnvironment.LocalizationManagerOrNull.GetLocalizedExpression(neutralString) : neutralString);
			long positionType = 0L;
			nWLTextCell4.Tag = NWLElementPosition.Combine(((INWLItem)operand).Id, positionType);
			nWLTextCell4.Attributes = Attrs.Operand;
			string text3 = operand.OperandExpr.ToUpperInvariant().Trim();
			if (text3 == "FALSE" || text3 == "TRUE")
			{
				if (Ad.IsSafetyEditor)
				{
					nWLTextCell4.Attributes = Attrs.SafeBooleanLiteral;
				}
				else
				{
					nWLTextCell4.Attributes = Attrs.BooleanLiteral;
				}
			}
			if (flag && !_bInOnlineView && !_bPrint)
			{
				nWLTextCell4.Highlight = true;
			}
			nWLTextCell4.Size = _metrics.GetSize(nWLTextCell4);
			bool num9 = align == StringAlignment.Far && _iFixedOperandWidth != -1 && nWLTextCell4.Width < _iFixedOperandWidth;
			if (_iFixedOperandWidth != -1)
			{
				nWLTextCell4.Width = _iFixedOperandWidth;
				nWLTextCell4.Alignment = align;
				if (nWLTextCell4.Text == "")
				{
					nWLTextCell4.Height = _iHeight - 3;
				}
			}
			if (nWLTextCell4.Width < _iHeight)
			{
				if (!_bInOnlineView)
				{
					nWLTextCell4.Size = new Size(_iHeight, _iHeight - 3);
				}
				else
				{
					nWLTextCell4.Size = new Size(nWLTextCell4.Size.Width, _iHeight - 3);
				}
			}
			SetMutualVerticalNeighborLinks(nWLTextCell4, neighborCells);
			neighborCells = nWLTextCell4;
			int num10 = nWLTextCell4.Width;
			if (nWLTextCell4.Highlight)
			{
				num10 += 3;
			}
			num2 = Math.Max(num2, num10);
			if (nWLTextCell != null && nWLTextCell.Width < 5)
			{
				nWLTextCell.Width = num2;
				nWLTextCell.Height = nWLTextCell4.Height;
			}
			if (num9)
			{
				nWLTextCell4.Width -= 3;
			}
			switch (align)
			{
			case StringAlignment.Far:
				if (nWLTextCell != null)
				{
					nWLTextCell.Location = new Point(num2 - nWLTextCell.Width, nWLTextCell.Top);
				}
				if (nWLTextCell2 != null)
				{
					nWLTextCell2.Location = new Point(num2 - nWLTextCell2.Width, nWLTextCell2.Top);
				}
				if (nWLTextCell3 != null)
				{
					nWLTextCell3.Location = new Point(num2 - nWLTextCell3.Width, nWLTextCell3.Top);
				}
				nWLTextCell4.Location = new Point(num2 - nWLTextCell4.Width, nWLTextCell4.Top);
				break;
			case StringAlignment.Center:
				if (nWLTextCell != null)
				{
					nWLTextCell.Location = new Point((num2 - nWLTextCell.Width) / 2, nWLTextCell.Top);
				}
				if (nWLTextCell2 != null)
				{
					nWLTextCell2.Location = new Point((num2 - nWLTextCell2.Width) / 2, nWLTextCell2.Top);
				}
				if (nWLTextCell3 != null)
				{
					nWLTextCell3.Location = new Point((num2 - nWLTextCell3.Width) / 2, nWLTextCell3.Top);
				}
				nWLTextCell4.Location = new Point((num2 - nWLTextCell4.Width) / 2, nWLTextCell4.Top);
				break;
			}
			num3 = nWLTextCell4.Bottom;
		}
		gfxCell.Height = num3;
		gfxCell.Width = num2;
		_inLeftSideCell = (_inRightSideCell = neighborCells);
		return gfxCell;
	}

	private void GetCommentStrings(IOperand operand, out string stOperandComment, out string stSymbolComment)
	{
		//IL_006e: Unknown result type (might be due to invalid IL or missing references)
		stOperandComment = (stSymbolComment = string.Empty);
		if (operand != null)
		{
			if (Options.Singleton.ShowOperandComment)
			{
				stOperandComment = _adapter.BuildCommentString(operand.Comment, _iFixedOperandWidth, Options.Singleton.OperandCommentHeight);
			}
			if (Options.Singleton.ShowSymbolComment && !operand.Flags.Return && !operand.Flags.Jump && operand is IOperand5)
			{
				string theSymbolComment = ((IOperand5)operand).TheSymbolComment;
				stSymbolComment = _adapter.BuildCommentString(theSymbolComment, _iFixedOperandWidth, Options.Singleton.SymbolCommentHeight);
			}
		}
	}

	private GfxCell CreateOperandCell(IOperand operand, StringAlignment align, bool bNegation, NWLContactCell contact, string stMonitoringComponent, bool bInOut, TextCellContext context, IFormation parentFormation, bool bSourceIsSafe, out NWLMonitoringTextCell monitoringTextCell, out int nDeltaAutoSizeHeight, long? correctedPosition = null)
	{
		//IL_09a9: Unknown result type (might be due to invalid IL or missing references)
		monitoringTextCell = null;
		nDeltaAutoSizeHeight = 0;
		if (operand == null)
		{
			return null;
		}
		IOperand5 val = (IOperand5)(object)((operand is IOperand5) ? operand : null);
		bool flag = string.IsNullOrEmpty(operand.OperandExpr.Trim());
		GfxCell gfxCell = new GfxContainerCell();
		int width = (gfxCell.Height = 0);
		gfxCell.Width = width;
		gfxCell.Attributes = Attrs.OperandContainer;
		gfxCell.Tag = NWLElementPosition.Combine(((INWLItem)operand).Id, 211106232532992L);
		AddCell(gfxCell, _containerCell, parentFormation);
		int num2 = 0;
		int num3 = 0;
		INeighborCells neighborCells = null;
		NWLTextCell nWLTextCell = null;
		NWLTextCell nWLTextCell2 = null;
		NWLTextCell nWLTextCell3 = null;
		NWLTextCell nWLTextCell4 = null;
		int num4 = 0;
		int num5 = 0;
		int num6 = 0;
		int num7 = 0;
		GetCommentStrings(operand, out var stOperandComment, out var stSymbolComment);
		int num8 = 0;
		Size size = _metrics.GetSize(operand.OperandExpr, Attrs.Operand);
		num8 = ((_iFixedOperandWidth != -1) ? _iFixedOperandWidth : ((size.Width >= DEFAULT_COMMENT_WIDTH) ? size.Width : ((!string.IsNullOrEmpty(stOperandComment) || !string.IsNullOrEmpty(stSymbolComment)) ? DEFAULT_COMMENT_WIDTH : DEFAULT_LEGACY_COMMENT_WIDTH)));
		num5 = num4;
		if (Options.Singleton.ShowOperandComment)
		{
			int width2 = _metrics.GetSize(operand.Comment, Attrs.Comment).Width;
			nWLTextCell = new NWLTextCell();
			AddCell(nWLTextCell, gfxCell, null);
			nWLTextCell.Location = new Point(0, num4);
			nWLTextCell.Text = stOperandComment;
			nWLTextCell.Attributes = Attrs.Comment;
			nWLTextCell.Tag = NWLElementPosition.Combine(((INWLItem)operand).Id, 123145302310912L);
			nWLTextCell.Editable = !_bInOnlineView && !_bReadOnly;
			nWLTextCell.TextChanged += _ehHelper.TextChangedHandler;
			if (_iFixedOperandWidth == -1)
			{
				if (width2 < num8)
				{
					nWLTextCell.Size = _metrics.GetSize(nWLTextCell);
				}
				else
				{
					nWLTextCell.Size = _metrics.GetSize(nWLTextCell, num8);
				}
			}
			else
			{
				nWLTextCell.Size = _metrics.GetSize(nWLTextCell);
			}
			if (nWLTextCell.Height == 0)
			{
				nWLTextCell.Height = _iHeight;
			}
			nWLTextCell.Width = num8;
			nWLTextCell.Alignment = align;
			num5 += nWLTextCell.Size.Height;
			if (nWLTextCell.Size.Height > _iHeight)
			{
				nDeltaAutoSizeHeight += nWLTextCell.Size.Height - _iHeight;
			}
			num2 = Math.Max(num2, nWLTextCell.Width);
			neighborCells = nWLTextCell;
		}
		num6 = num5;
		if (Options.Singleton.ShowSymbolComment && !operand.Flags.Return && !operand.Flags.Jump)
		{
			int width3 = _metrics.GetSize(stSymbolComment, Attrs.SymbolComment).Width;
			nWLTextCell2 = new NWLTextCell();
			AddCell(nWLTextCell2, gfxCell, null);
			nWLTextCell2.Location = new Point(0, num5);
			nWLTextCell2.Text = stSymbolComment;
			nWLTextCell2.Tag = NWLElementPosition.Combine(((INWLItem)operand).Id, 140737488355328L);
			nWLTextCell2.Attributes = Attrs.SymbolComment;
			nWLTextCell2.Editable = false;
			if (_iFixedOperandWidth == -1)
			{
				if (width3 < num8)
				{
					nWLTextCell2.Size = _metrics.GetSize(nWLTextCell2);
				}
				else
				{
					nWLTextCell2.Size = _metrics.GetSize(nWLTextCell2, num8);
				}
			}
			else
			{
				nWLTextCell2.Size = _metrics.GetSize(nWLTextCell2);
			}
			if (nWLTextCell2.Height == 0)
			{
				nWLTextCell2.Height = _iHeight;
			}
			nWLTextCell2.Width = num8;
			nWLTextCell2.Alignment = align;
			num6 += nWLTextCell2.Size.Height;
			if (nWLTextCell2.Size.Height > _iHeight)
			{
				nDeltaAutoSizeHeight += nWLTextCell2.Size.Height - _iHeight;
			}
			if (num2 < nWLTextCell2.Width)
			{
				num2 = nWLTextCell2.Width;
			}
			SetMutualVerticalNeighborLinks(nWLTextCell2, neighborCells);
			neighborCells = nWLTextCell2;
		}
		num7 = num6;
		if (Options.Singleton.ShowSymbolAddress && !operand.Flags.Return && !operand.Flags.Jump)
		{
			if ((val != null && val.TheAddress != null && val.TheAddress.Length > 0) || (operand.Address != null && operand.Address.Length > 0))
			{
				nWLTextCell3 = new NWLTextCell();
				AddCell(nWLTextCell3, gfxCell, null);
				nWLTextCell3.Location = new Point(0, num6);
				nWLTextCell3.Text = ((val != null) ? val.TheAddress : operand.Address);
				nWLTextCell3.Tag = NWLElementPosition.Combine(((INWLItem)operand).Id, 158329674399744L);
				nWLTextCell3.Attributes = Attrs.Address;
				nWLTextCell3.Editable = false;
				nWLTextCell3.Size = _metrics.GetSize(nWLTextCell3);
				if (nWLTextCell3.Width < 4 * _iHeight)
				{
					nWLTextCell3.Width = 4 * _iHeight;
				}
				if (_iFixedOperandWidth != -1)
				{
					nWLTextCell3.Width = _iFixedOperandWidth;
					nWLTextCell3.Alignment = align;
				}
				if (num2 < nWLTextCell3.Width)
				{
					num2 = nWLTextCell3.Width;
				}
				SetMutualVerticalNeighborLinks(nWLTextCell3, neighborCells);
				neighborCells = nWLTextCell3;
			}
			num7 += _iHeight;
		}
		if (operand.Flags.Return || operand.Flags.Jump)
		{
			num3 = num7;
		}
		else
		{
			nWLTextCell4 = new NWLTextCell();
			NWLComplexMonitoringTextCell nWLComplexMonitoringTextCell = null;
			if (!string.IsNullOrEmpty(operand.OperandExpr) || !_bInOnlineView)
			{
				nWLTextCell4.SetContext(context);
				AddCell(nWLTextCell4, gfxCell, null);
				nWLTextCell4.Editable = !_bInOnlineView && !_bReadOnly;
			}
			nWLTextCell4.Location = new Point(0, num7);
			string text = _adapter.GetNeutralString(operand, operand.OperandExpr);
			if (_bInOnlineView && !_bPrint && text.Contains("[") && text.Contains("]"))
			{
				int num9 = text.IndexOf("[");
				int num10 = text.IndexOf("]");
				if (num9 + 1 < num10)
				{
					string text2 = text.Substring(num9 + 1, num10 - num9 - 1);
					if (!MetricsHelper.IsNumber(text2))
					{
						nWLComplexMonitoringTextCell = GetComplexMonitoringTextCell(text2, ((INWLItem)operand).Id, text.Length - num9);
						if (nWLComplexMonitoringTextCell != null)
						{
							nWLComplexMonitoringTextCell.LeftPart = "[" + text2;
							nWLComplexMonitoringTextCell.RightPart = "]";
							if (text.Length > num10 + 1)
							{
								nWLComplexMonitoringTextCell.RightPart += text.Substring(num10 + 1);
							}
							text = text.Substring(0, num9);
						}
					}
				}
			}
			_metrics.GetSize(operand.OperandExpr, Attrs.Operand);
			nWLTextCell4.Text = ((APEnvironment.LocalizationManagerOrNull != null) ? APEnvironment.LocalizationManagerOrNull.GetLocalizedExpression(text) : text);
			long positionType = 0L;
			nWLTextCell4.Tag = NWLElementPosition.Combine(((INWLItem)operand).Id, positionType);
			IModification2 val2 = (IModification2)(object)((operand is IModification2) ? operand : null);
			if (((IModification)val2).Added)
			{
				nWLTextCell4.Added = true;
			}
			else if (((IModification)val2).Deleted)
			{
				nWLTextCell4.Deleted = true;
			}
			else if (((IModification)val2).Changed)
			{
				nWLTextCell4.Changed = true;
			}
			else if (((IModification)val2).Accepted)
			{
				nWLTextCell4.Accepted = true;
			}
			else if (val2.Inserted)
			{
				nWLTextCell4.Inserted = true;
			}
			if (_adapter.GetItemSafe((INWLItem)(object)operand))
			{
				nWLTextCell4.Attributes = (bSourceIsSafe ? Attrs.SafeOperand : Attrs.SafeOperandIncorrect);
			}
			else
			{
				nWLTextCell4.Attributes = Attrs.Operand;
			}
			string text3 = operand.OperandExpr.ToUpperInvariant().Trim();
			if (text3 == "FALSE" || text3 == "TRUE")
			{
				if (Ad.IsSafetyEditor)
				{
					nWLTextCell4.Attributes = Attrs.SafeBooleanLiteral;
				}
				else
				{
					nWLTextCell4.Attributes = Attrs.BooleanLiteral;
				}
			}
			if (flag && !_bInOnlineView && !_bPrint)
			{
				nWLTextCell4.Highlight = true;
			}
			nWLTextCell4.TextChanged += _ehHelper.TextChangedHandler;
			nWLTextCell4.Size = _metrics.GetSize(nWLTextCell4);
			bool num11 = align == StringAlignment.Far && _iFixedOperandWidth != -1 && nWLTextCell4.Width < _iFixedOperandWidth;
			if (_iFixedOperandWidth != -1)
			{
				nWLTextCell4.Width = _iFixedOperandWidth;
				nWLTextCell4.Alignment = align;
				if (nWLTextCell4.Text == "")
				{
					nWLTextCell4.Height = _iHeight - 3;
				}
			}
			if (nWLTextCell4.Width < _iHeight)
			{
				if (!_bInOnlineView)
				{
					nWLTextCell4.Size = new Size(_iHeight, _iHeight - 3);
				}
				else
				{
					nWLTextCell4.Size = new Size(nWLTextCell4.Size.Width, _iHeight - 3);
				}
			}
			SetMutualVerticalNeighborLinks(nWLTextCell4, neighborCells);
			neighborCells = nWLTextCell4;
			bool flag2 = contact != null;
			int num12 = nWLTextCell4.Width;
			if (flag2 && nWLComplexMonitoringTextCell != null)
			{
				num12 += nWLComplexMonitoringTextCell.Width;
			}
			if (nWLTextCell4.Highlight)
			{
				num12 += 3;
			}
			if (context is BoxInstanceTextCellContext)
			{
				if (_bFlowControlEnabled && ((operand.OperandExpr != null && operand.OperandExpr.Trim().Length > 0) || stMonitoringComponent == null))
				{
					IVarRef varRef = GetVarRef(_onlineState, _adapter.GetNeutralString(operand, operand.OperandExpr), correctedPosition.HasValue ? correctedPosition.Value : ((INWLItem)operand).Id);
					if (varRef != null && _containerCell is NWLNetworkCell && varRef.GetFlag((VarRefFlag)256))
					{
						((NWLNetworkCell)_containerCell).FlowReached = true;
					}
				}
			}
			else if ((operand.OperandExpr != null && operand.OperandExpr.Trim().Length > 0) || stMonitoringComponent == null)
			{
				monitoringTextCell = GetMonitoringTextCell(_adapter.GetNeutralString(operand, operand.OperandExpr), align, bNegation, flag2, bPreparable: true, correctedPosition.HasValue ? correctedPosition.Value : ((INWLItem)operand).Id);
			}
			else
			{
				if (bNegation)
				{
					stMonitoringComponent = "NOT(" + stMonitoringComponent + ")";
				}
				monitoringTextCell = GetMonitoringTextCell(stMonitoringComponent, align, bNegation: false, flag2, bPreparable: true, -1L);
			}
			if (contact != null)
			{
				nWLTextCell4.MainRelatedCell = contact;
			}
			if (nWLComplexMonitoringTextCell != null)
			{
				AddCell(nWLComplexMonitoringTextCell, gfxCell, null);
				nWLComplexMonitoringTextCell.Register(_monitor);
			}
			if (monitoringTextCell != null)
			{
				AddCell(monitoringTextCell, gfxCell, null);
				monitoringTextCell.RelatedContact = contact;
				if (contact != null)
				{
					contact.MonitoringCell = monitoringTextCell;
					nWLTextCell4.MonitoringCell = monitoringTextCell;
					IFlags flags = operand.Flags;
					IFlags2 val3 = (IFlags2)(object)((flags is IFlags2) ? flags : null);
					if (val3.Reset)
					{
						monitoringTextCell.ContactModifier = 'R';
					}
					else if (val3.Set2)
					{
						monitoringTextCell.ContactModifier = 'S';
					}
					else if (((IFlags)val3).Rtrig)
					{
						monitoringTextCell.ContactModifier = 'P';
					}
					else if (((IFlags)val3).Ftrig)
					{
						monitoringTextCell.ContactModifier = 'N';
					}
					else if (val3.Negation2)
					{
						monitoringTextCell.ContactModifier = '/';
					}
				}
				monitoringTextCell.Location = new Point(nWLTextCell4.Right + 2, nWLTextCell4.Bottom - monitoringTextCell.Height - 1);
				if (monitoringTextCell.AuxMonitoringCell != null)
				{
					AddCell(monitoringTextCell.AuxMonitoringCell, gfxCell, null);
				}
				monitoringTextCell.Register(_monitor);
				if (!flag2)
				{
					num12 += monitoringTextCell.Width + _iHeight2;
					if (nWLComplexMonitoringTextCell != null)
					{
						num12 += nWLComplexMonitoringTextCell.Width + _iHeight2;
					}
				}
			}
			else if (nWLComplexMonitoringTextCell == null)
			{
				nWLTextCell4.TextChanged -= _ehHelper.TextChangedHandler;
				int width4 = nWLTextCell4.Width;
				nWLTextCell4.Text = operand.OperandExpr;
				nWLTextCell4.TextChanged += _ehHelper.TextChangedHandler;
				if (!nWLTextCell4.Highlight && !flag && !Options.Singleton.FixedSizeOperand)
				{
					nWLTextCell4.Size = _metrics.GetSize(nWLTextCell4);
				}
				num12 += nWLTextCell4.Width - width4;
				if (!flag2 && nWLComplexMonitoringTextCell != null)
				{
					num12 += nWLComplexMonitoringTextCell.Width + _iHeight2;
				}
			}
			else
			{
				num12 += nWLComplexMonitoringTextCell.Width;
			}
			num2 = Math.Max(num2, num12);
			if (nWLTextCell != null && nWLTextCell.Width < 5)
			{
				nWLTextCell.Width = num2;
				nWLTextCell.Height = nWLTextCell4.Height;
			}
			if (num11)
			{
				nWLTextCell4.Width -= 3;
			}
			switch (align)
			{
			case StringAlignment.Far:
				if (nWLTextCell != null)
				{
					nWLTextCell.Location = new Point(num2 - nWLTextCell.Width, nWLTextCell.Top);
				}
				if (nWLTextCell2 != null)
				{
					nWLTextCell2.Location = new Point(num2 - nWLTextCell2.Width, nWLTextCell2.Top);
				}
				if (nWLTextCell3 != null)
				{
					nWLTextCell3.Location = new Point(num2 - nWLTextCell3.Width, nWLTextCell3.Top);
				}
				if (monitoringTextCell != null)
				{
					int x = (flag ? _iHeight2 : (num2 - monitoringTextCell.Width));
					monitoringTextCell.Location = new Point(x, monitoringTextCell.Top);
					nWLTextCell4.Location = new Point(monitoringTextCell.Left - nWLTextCell4.Width, nWLTextCell4.Top);
				}
				else if (nWLComplexMonitoringTextCell != null)
				{
					int x2 = (flag ? _iHeight2 : (num2 - nWLComplexMonitoringTextCell.Width));
					nWLComplexMonitoringTextCell.Location = new Point(x2, nWLComplexMonitoringTextCell.Top);
					nWLTextCell4.Location = new Point(nWLComplexMonitoringTextCell.Left - nWLTextCell4.Width, nWLTextCell4.Top);
				}
				else
				{
					nWLTextCell4.Location = new Point(num2 - nWLTextCell4.Width, nWLTextCell4.Top);
				}
				break;
			case StringAlignment.Center:
				if (nWLTextCell != null)
				{
					nWLTextCell.Location = new Point((num2 - nWLTextCell.Width) / 2, nWLTextCell.Top);
				}
				if (nWLTextCell2 != null)
				{
					nWLTextCell2.Location = new Point((num2 - nWLTextCell2.Width) / 2, nWLTextCell2.Top);
				}
				if (nWLTextCell3 != null)
				{
					nWLTextCell3.Location = new Point((num2 - nWLTextCell3.Width) / 2, nWLTextCell3.Top);
				}
				if (monitoringTextCell != null)
				{
					if (flag2)
					{
						nWLTextCell4.Location = new Point((num2 - (nWLTextCell4.Width + (nWLComplexMonitoringTextCell?.Width ?? 0))) / 2, nWLTextCell4.Top);
						monitoringTextCell.Width = _iConnectorWidth + 1;
						monitoringTextCell.Height += 3;
						Point location = new Point(num2 / 2 - _iHeight / 4 - 1, nWLTextCell4.Bottom + _iHeight - monitoringTextCell.Height + 1);
						monitoringTextCell.Location = location;
						monitoringTextCell.SizeOriginal = monitoringTextCell.Size;
						if (monitoringTextCell.AuxMonitoringCell != null)
						{
							monitoringTextCell.AuxMonitoringCell.Location = new Point(location.X + _iHeight - 1, location.Y - _iHeight2);
						}
					}
					else
					{
						nWLTextCell4.Location = new Point((num2 - nWLTextCell4.Width - monitoringTextCell.Width) / 2, nWLTextCell4.Top);
						monitoringTextCell.Location = new Point(nWLTextCell4.Bounds.Right, monitoringTextCell.Top);
					}
				}
				else
				{
					nWLTextCell4.Location = new Point((num2 - nWLTextCell4.Width) / 2, nWLTextCell4.Top);
				}
				break;
			}
			if (flag2 && monitoringTextCell != null)
			{
				monitoringTextCell.Width = _iHeight / 2 - 1;
				monitoringTextCell.Location = new Point(num2 / 2 - _iHeight / 4, nWLTextCell4.Bottom + _iHeight - monitoringTextCell.Height);
			}
			if (nWLComplexMonitoringTextCell != null && monitoringTextCell != null)
			{
				if (flag2)
				{
					nWLComplexMonitoringTextCell.Location = new Point(nWLTextCell4.Right - 4, nWLTextCell4.Top + 1);
				}
				else if (align == StringAlignment.Far)
				{
					nWLComplexMonitoringTextCell.Location = new Point(monitoringTextCell.Location.X - nWLComplexMonitoringTextCell.Width - 2, monitoringTextCell.Location.Y);
					nWLTextCell4.Location = new Point(nWLTextCell4.Location.X - nWLComplexMonitoringTextCell.Width + 2, nWLTextCell4.Location.Y);
				}
				else
				{
					nWLComplexMonitoringTextCell.Location = new Point(nWLTextCell4.Location.X + nWLTextCell4.Width - 2, monitoringTextCell.Location.Y);
					monitoringTextCell.Location = new Point(nWLComplexMonitoringTextCell.Location.X + nWLComplexMonitoringTextCell.Width, monitoringTextCell.Location.Y);
				}
			}
			else if (nWLComplexMonitoringTextCell != null)
			{
				if (flag2)
				{
					nWLComplexMonitoringTextCell.Location = new Point(nWLTextCell4.Right - 4, nWLTextCell4.Top + 1);
				}
				else
				{
					nWLComplexMonitoringTextCell.Location = new Point(nWLTextCell4.Bounds.Right, nWLTextCell4.Location.Y);
				}
			}
			num3 = nWLTextCell4.Bottom;
		}
		gfxCell.Height = num3;
		gfxCell.Width = num2;
		_inLeftSideCell = (_inRightSideCell = neighborCells);
		return gfxCell;
	}

	public void VisitOperand(IBoxTreeOperand ibto)
	{
		//IL_00d3: Unknown result type (might be due to invalid IL or missing references)
		//IL_090d: Unknown result type (might be due to invalid IL or missing references)
		//IL_0914: Invalid comparison between Unknown and I4
		_bSafeFeedback = true;
		_bSafe = ibto.Operand.Type == "SAFEBOOL";
		bool itemSafe = _adapter.GetItemSafe((INWLItem)(object)ibto);
		LegacyBranchCellsInfo legacyBranchCellsInfo = FindByName(ibto.Operand.OperandExpr);
		StringAlignment align = StringAlignment.Far;
		string text = ibto.Operand.OperandExpr.ToUpperInvariant().Trim();
		bool flag = string.IsNullOrEmpty(ibto.Operand.OperandExpr);
		bool flag2 = (_bBoolean = ibto.Operand.Type == "BOOL" || ibto.Operand.Type == "SAFEBOOL");
		IFlags flags = ((IBoxTree)ibto).Flags;
		IFlags2 val = (IFlags2)(object)((flags is IFlags2) ? flags : null);
		Debug.Assert(val != null);
		bool bNegation = false;
		if (_bNewSemantics)
		{
			bNegation = val.Negation2;
		}
		bool flag3 = false;
		if ((int)_dm == 0 && _bStraightConnections)
		{
			if (flag && flag2)
			{
				if (_bInLadder || _bInsideOrBrace || (_ibt is IBoxTreeOperand && ((INWLItem)_ibt).Id == ((INWLItem)ibto).Id) || (_ibt is IBoxTreeAssign && ((IBoxTreeAssign)/*isinst with value type is only supported in some contexts*/).RValue is IBoxTreeOperand && ((INWLItem)/*isinst with value type is only supported in some contexts*/).Id == ((INWLItem)ibto).Id))
				{
					flag3 = true;
				}
			}
			else if (flag2 && legacyBranchCellsInfo == null)
			{
				flag3 = true;
			}
		}
		if (_bPreventContact)
		{
			flag3 = false;
		}
		_bConnectedToSourceDemux = false;
		GfxCell gfxCell = null;
		_bLeftAlignSetPacked = false;
		Atom atom = new Atom();
		NWLContactCell nWLContactCell = null;
		AbstractNWLConnectorCell abstractNWLConnectorCell = null;
		if (flag3)
		{
			align = StringAlignment.Center;
			if (!_bNewSemantics)
			{
				bNegation = val.Negation2;
			}
			CellSet cellSet = null;
			if (!_bInLadder)
			{
				cellSet = new CellSet();
				cellSet.iStartIndex = _containerCell.Cells.Count;
				cellSet.yConnect = _CurrentLocation.Y + _iHeight2 - 2;
			}
			if (_bCreateLocalPowerRail)
			{
				_onlinePredecessor = _onlinePowerRail;
			}
			nWLContactCell = new NWLContactCell(((INWLItem)ibto).Id);
			AddCell(nWLContactCell, _containerCell, atom, (INWLItem)(object)ibto);
			VariableTextCellContext variableTextCellContext = null;
			if (_contexts != null)
			{
				bool isLValue = false;
				IOperand operand = ibto.Operand;
				IOperand2 val2 = (IOperand2)(object)((operand is IOperand2) ? operand : null);
				if (val2 != null)
				{
					isLValue = val2.IsLValue;
				}
				variableTextCellContext = _contexts.Create(ContextType.Variable) as VariableTextCellContext;
				variableTextCellContext.IsLValue = isLValue;
			}
			int nDeltaAutoSizeHeight = 0;
			gfxCell = CreateOperandCell(ibto.Operand, align, bNegation, nWLContactCell, null, bInOut: true, variableTextCellContext, atom, itemSafe, out var monitoringTextCell, out nDeltaAutoSizeHeight);
			int num = Math.Max(gfxCell.Width + _iHeight, 6 * _iHeight);
			if (!Options.Singleton.FixedSizeOperand && _bAdjustYCoordinate)
			{
				_CurrentLocation.Y += _rect.Bottom + gfxCell.Height - _CurrentLocation.Y + _iHeight;
			}
			nWLContactCell.Location = new Point(_CurrentLocation.X - num, _CurrentLocation.Y - 2 + _iMainBoxOutputConnectionOffset);
			nWLContactCell.Width = num;
			nWLContactCell.Height = _iHeight;
			nWLContactCell.AllowSplit = !_bInsideOrBrace && (_bAllowOperandSplitting || _bInitialSubnetwork) && !_bInParallelBranch;
			if (_inCellLeftOrBrace != null)
			{
				nWLContactCell.LeftCell = _inCellLeftOrBrace as GfxCell;
				SetLeftLinksForEmbeddedCells(gfxCell.Cells, _inCellLeftOrBrace as GfxCell);
				if (_bFirstParallelBranch)
				{
					_inCellLeftOrBrace.RightCell = nWLContactCell;
					_bFirstParallelBranch = false;
				}
				_inCellLeftOrBrace = null;
			}
			if (gfxCell.Cells.Count > 0)
			{
				SetMutualVerticalNeighborLinks(nWLContactCell, gfxCell.Cells[gfxCell.Cells.Count - 1] as INeighborCells);
			}
			if (_bInitialSubnetwork && _containerCell is NWLNetworkCell && (_containerCell as NWLNetworkCell).NavigationFirstCell == null)
			{
				(_containerCell as NWLNetworkCell).NavigationFirstCell = nWLContactCell;
			}
			if (monitoringTextCell != null)
			{
				INWLOnlineValue iNWLOnlineValue = null;
				IVarRef varRef = null;
				IOnlineVarRef onlineVarRef = null;
				string text2 = null;
				if (((IFlags)val).Ftrig)
				{
					text2 = "_FT";
				}
				else if (((IFlags)val).Rtrig)
				{
					text2 = "_RT";
				}
				if (!string.IsNullOrEmpty(text2))
				{
					string text3;
					if (APEnvironment.CompilerVersionMgr.CompilerVersionGreaterEq((ushort)3, (ushort)5, (ushort)1, (ushort)0))
					{
						text3 = ((!string.IsNullOrEmpty(_stActionName)) ? ("__" + _stActionName + "_" + text2 + ((INWLItem)ibto).Id) : ("_" + text2 + ((INWLItem)ibto).Id));
					}
					else
					{
						string text4 = (string.IsNullOrEmpty(_stActionName) ? string.Empty : ("_" + _stActionName));
						if (APEnvironment.CompilerVersionMgr.CompilerVersionGreaterEq((ushort)3, (ushort)4, (ushort)4, (ushort)0))
						{
							text2 = "_" + text2;
						}
						text3 = text2 + ((INWLItem)ibto).Id + text4;
					}
					GetOnlineVarRef(text3 + ".Q", ((INWLItem)ibto).Id, out varRef, out onlineVarRef);
					iNWLOnlineValue = new NWLVarRefOnlineValue(varRef, onlineVarRef);
				}
				else
				{
					iNWLOnlineValue = monitoringTextCell.Online;
				}
				NWLCalculatedOnlineValue nWLCalculatedOnlineValue = new NWLCalculatedOnlineValue(2, "AND", ((INWLItem)ibto).Id, _ovTable, _bFlowControlEnabled);
				nWLCalculatedOnlineValue.SetInput(0, _onlinePredecessor);
				nWLCalculatedOnlineValue.SetInput(1, iNWLOnlineValue);
				nWLContactCell.Online = nWLCalculatedOnlineValue;
				atom.Online = nWLCalculatedOnlineValue;
				_onlinePredecessor = nWLCalculatedOnlineValue;
			}
			else if (_bInOnlineView && !_bOutCommented && (text == "FALSE" || text == "FALSE"))
			{
				NWLCalculatedOnlineValue nWLCalculatedOnlineValue2 = new NWLCalculatedOnlineValue(2, "AND", ((INWLItem)ibto).Id, _ovTable, bFlowControlModeActive: false);
				nWLCalculatedOnlineValue2.SetInput(0, _onlinePredecessor);
				NWLConstantOnlineValue nWLConstantOnlineValue = new NWLConstantOnlineValue((!(text == "FALSE")) ? 1u : 0u);
				nWLConstantOnlineValue.Valid = true;
				nWLConstantOnlineValue.Type = NWLOnlineValueType.typeBool;
				nWLCalculatedOnlineValue2.SetInput(1, nWLConstantOnlineValue);
				nWLContactCell.Online = nWLCalculatedOnlineValue2;
				atom.Online = nWLCalculatedOnlineValue2;
				_onlinePredecessor = nWLCalculatedOnlineValue2;
			}
			else
			{
				_onlinePredecessor = null;
			}
			if (_bSafe)
			{
				nWLContactCell.Attributes = Attrs.SafeConnector;
			}
			else
			{
				nWLContactCell.Attributes = Attrs.Box;
			}
			nWLContactCell.Tag = NWLElementPosition.Combine(((INWLItem)ibto).Id, 105553116266496L);
			nWLContactCell.NoDropBoxes = _bNoBoxDrop;
			if (val.Reset)
			{
				nWLContactCell.Modifier = 'R';
			}
			else if (val.Set2)
			{
				nWLContactCell.Modifier = 'S';
			}
			else if (((IFlags)val).Rtrig)
			{
				nWLContactCell.Modifier = 'P';
			}
			else if (((IFlags)val).Ftrig)
			{
				nWLContactCell.Modifier = 'N';
			}
			else if (val.Negation2)
			{
				nWLContactCell.Modifier = '/';
			}
			gfxCell.Location = new Point(nWLContactCell.Location.X + num / 2 - gfxCell.Width / 2, nWLContactCell.Location.Y - gfxCell.Height - 2);
			if (!Options.Singleton.FixedSizeOperand)
			{
				_rect = Rectangle.Union(nWLContactCell.Bounds, gfxCell.Bounds);
				_rect.Height += _iHeight;
			}
			else
			{
				_rect = nWLContactCell.Bounds;
				_rect.Y -= _iVariableOperandHeight;
				_rect.Height += _iVariableOperandHeight + _iHeight;
			}
			atom.Input = new Point(0, _rect.Height - _iHeight - _iHeight2 - 1);
			atom.Output = new Point(_rect.Width, _rect.Height - _iHeight - _iHeight2 - 1);
			if (_bCreateLocalPowerRail)
			{
				NWLConnectionCell nWLConnectionCell = new NWLConnectionCell();
				nWLConnectionCell.Attributes = Attrs.Connector;
				nWLConnectionCell.Tag = "P0";
				nWLConnectionCell.Location = new Point(_CurrentLocation.X - _rect.Width, _CurrentLocation.Y - 2 * _iHeight2 - 2);
				nWLConnectionCell.Size = new Size(3, _iHeight * 3);
				nWLConnectionCell.Online = _onlinePowerRail;
				AddCell(nWLConnectionCell, _containerCell, atom);
			}
			bool flag4 = false;
			if (_ibt is IBoxTreeBox && (int)((IBoxTreeBox)/*isinst with value type is only supported in some contexts*/).CallType == 127 && _bInLadder)
			{
				IBoxTree ibt = _ibt;
				IBoxTreeBox val3 = (IBoxTreeBox)(object)((ibt is IBoxTreeBox) ? ibt : null);
				IBoxTree obj = val3.InputItemList[val3.InputItemList.Length - 1];
				IBoxTreeOperand val4 = (IBoxTreeOperand)(object)((obj is IBoxTreeOperand) ? obj : null);
				flag4 = val4 != null && ((INWLItem)val4).Id == ((INWLItem)ibto).Id;
			}
			else
			{
				flag4 = _ibt is IBoxTreeOperand && ((INWLItem)_ibt).Id == ((INWLItem)ibto).Id;
			}
			if (flag4)
			{
				if (!_bInOnlineView && !_bPrint)
				{
					NWLDropTargetConnectorCell nWLDropTargetConnectorCell = new NWLDropTargetConnectorCell(((INWLItem)ibto).Id);
					nWLDropTargetConnectorCell.Location = new Point(_CurrentLocation.X + 5, _CurrentLocation.Y + 3 + _iMainBoxOutputConnectionOffset);
					nWLDropTargetConnectorCell.Size = new Size(_metrics.StandardHeight, _metrics.StandardHeight / 2);
					nWLDropTargetConnectorCell.Tag = NWLElementPosition.Combine(((INWLItem)_ibt).Id, 193514046488576L);
					nWLDropTargetConnectorCell.Accepts = Accepts.Contact | Accepts.Box | Accepts.Jump | Accepts.Return | Accepts.Branch | Accepts.Coil;
					nWLDropTargetConnectorCell.AcceptsBranchEnd = _bAllowBranchEnd;
					AddCell(nWLDropTargetConnectorCell, _containerCell, atom);
					if (_containerCell is NWLNetworkCell && (_containerCell as NWLNetworkCell).NavigationLastCell == null)
					{
						(_containerCell as NWLNetworkCell).NavigationLastCell = nWLDropTargetConnectorCell;
					}
					SetMutualHorizontalNeighborLinks(nWLContactCell, nWLDropTargetConnectorCell);
					_inLeftSideCell = nWLContactCell;
					_inRightSideCell = nWLDropTargetConnectorCell;
				}
				else
				{
					if (_containerCell is NWLNetworkCell && (_containerCell as NWLNetworkCell).NavigationLastCell == null)
					{
						(_containerCell as NWLNetworkCell).NavigationLastCell = nWLContactCell;
					}
					_inLeftSideCell = (_inRightSideCell = nWLContactCell);
				}
			}
			else
			{
				_inLeftSideCell = (_inRightSideCell = nWLContactCell);
			}
			if (cellSet != null)
			{
				cellSet.iEndIndex = _containerCell.Cells.Count;
				cellSet.r = _rect;
				_sni.Alignments.Left.Add(cellSet);
				_bLeftAlignSetPacked = true;
			}
		}
		else
		{
			_onlinePredecessor = null;
			int nDeltaAutoSizeHeight2 = 0;
			if (legacyBranchCellsInfo != null)
			{
				_bSafe = legacyBranchCellsInfo._bSafe;
				NWLConnectionCell nWLConnectionCell2 = new NWLConnectionCell();
				nWLConnectionCell2.Location = new Point(_CurrentLocation.X, _CurrentLocation.Y + _iHeight2 - 2);
				nWLConnectionCell2.Width = 1;
				nWLConnectionCell2.Height = 0;
				if (_bSafe)
				{
					nWLConnectionCell2.Attributes = Attrs.SafeConnector;
				}
				else
				{
					nWLConnectionCell2.Attributes = Attrs.Connector;
				}
				nWLConnectionCell2.Online = legacyBranchCellsInfo.Online;
				AddCell(nWLConnectionCell2, _containerCell, atom);
				legacyBranchCellsInfo._listCellsTo.Add(nWLConnectionCell2);
				_sni._iInBranchConnectionCell = _containerCell.Cells.Count - 1;
				_sni._yInLevel = _CurrentLocation.Y + _iHeight2 - 2;
				_onlinePredecessor = legacyBranchCellsInfo.Online;
			}
			else
			{
				string stMonitoringComponent = null;
				if (flag)
				{
					stMonitoringComponent = _stMonitoringComponent;
				}
				VariableTextCellContext variableTextCellContext2 = null;
				if (_contexts != null)
				{
					bool isLValue2 = false;
					IOperand operand2 = ibto.Operand;
					IOperand2 val5 = (IOperand2)(object)((operand2 is IOperand2) ? operand2 : null);
					if (val5 != null)
					{
						isLValue2 = val5.IsLValue;
					}
					variableTextCellContext2 = _contexts.Create(ContextType.Variable) as VariableTextCellContext;
					variableTextCellContext2.IsLValue = isLValue2;
				}
				gfxCell = CreateOperandCell(ibto.Operand, align, bNegation, null, stMonitoringComponent, bInOut: true, variableTextCellContext2, atom, itemSafe, out var monitoringTextCell2, out nDeltaAutoSizeHeight2);
				if (_bSingleAssignment)
				{
					gfxCell.Location = new Point(_CurrentLocation.X - gfxCell.Width - _iHeight2, _CurrentLocation.Y - _iVariableOperandHeight - ((!Options.Singleton.FixedSizeOperand) ? nDeltaAutoSizeHeight2 : 0) + _iHeight);
				}
				else
				{
					gfxCell.Location = new Point(_CurrentLocation.X - gfxCell.Width - _iHeight2, _CurrentLocation.Y - _iVariableOperandHeight + _iHeight);
				}
				if (_onlinePredecessor == null && _bInOnlineView && !_bOutCommented)
				{
					if (monitoringTextCell2 != null)
					{
						if (monitoringTextCell2.Online != null && monitoringTextCell2.Online.Type == NWLOnlineValueType.typeBool)
						{
							_onlinePredecessor = monitoringTextCell2.Online;
							atom.Online = monitoringTextCell2.Online;
						}
					}
					else if (text == "FALSE" || text == "TRUE")
					{
						NWLConstantOnlineValue nWLConstantOnlineValue2 = new NWLConstantOnlineValue((text == "TRUE") ? 1u : 0u);
						nWLConstantOnlineValue2.Valid = true;
						nWLConstantOnlineValue2.Type = NWLOnlineValueType.typeBool;
						atom.Online = nWLConstantOnlineValue2;
						_onlinePredecessor = nWLConstantOnlineValue2;
					}
				}
			}
			if (!flag)
			{
				if (Common.AreCommentsVisible && !Options.Singleton.FixedSizeOperand && gfxCell != null && _CurrentLocation.Y < _rect.Bottom + gfxCell.Height + _iHeight)
				{
					_CurrentLocation.Y += gfxCell.Height - _iVariableOperandHeight + 3 - (_bSingleAssignment ? nDeltaAutoSizeHeight2 : 0);
				}
				abstractNWLConnectorCell = new NWLOperandConnectorCell(((INWLItem)ibto).Id, bInput: false, 0);
				abstractNWLConnectorCell.Location = new Point(_CurrentLocation.X - _iHeight2, _CurrentLocation.Y);
				abstractNWLConnectorCell.Width = _iConnectorWidth;
				abstractNWLConnectorCell.Height = _iConnectorHeight;
				abstractNWLConnectorCell.Tag = NWLElementPosition.Combine(((INWLItem)ibto).Id, 70368744177664L);
				if (_bTopLevel)
				{
					abstractNWLConnectorCell.Accepts = Accepts.Box | Accepts.Assign | Accepts.Jump | Accepts.Return | Accepts.Branch;
				}
				else
				{
					abstractNWLConnectorCell.Accepts = Accepts.Branch;
				}
				abstractNWLConnectorCell.AcceptsBranch = _bInitialSubnetwork && !_bInParallelBranch;
				abstractNWLConnectorCell.CanDelete = true;
				abstractNWLConnectorCell.Online = _onlinePredecessor;
				abstractNWLConnectorCell.Boolean = Common.IsBoolean(ibto.Operand);
				if (_bNewSemantics)
				{
					ApplyFlags(abstractNWLConnectorCell, ((IBoxTree)ibto).Flags);
				}
				Point output = Point.Empty;
				if (gfxCell != null)
				{
					output = Point.Subtract(abstractNWLConnectorCell.Location, new Size(gfxCell.Location));
				}
				output.Offset(_iConnectorWidth, _iConnectorHeight / 2);
				atom.Output = output;
				if (_adapter.GetItemSafe((INWLItem)(object)ibto) && _bSafeFeedback)
				{
					abstractNWLConnectorCell.Attributes = Attrs.SafeConnector;
				}
				else
				{
					abstractNWLConnectorCell.Attributes = Attrs.Connector;
				}
				abstractNWLConnectorCell.Deleted = ((IModification)((ibto is IModification2) ? ibto : null)).Deleted;
				AddCell(abstractNWLConnectorCell, _containerCell, atom, (INWLItem)(object)ibto);
				_lastConnectorCell = abstractNWLConnectorCell;
				SetMutualHorizontalNeighborLinks(_inRightSideCell, abstractNWLConnectorCell);
				_inRightSideCell = abstractNWLConnectorCell;
				if (_bInitialSubnetwork && _containerCell is NWLNetworkCell && (_containerCell as NWLNetworkCell).NavigationFirstCell == null)
				{
					(_containerCell as NWLNetworkCell).NavigationFirstCell = abstractNWLConnectorCell;
				}
			}
			else
			{
				atom.Output = new Point(_iConnectorWidth, _iConnectorHeight / 2);
				if (_bInitialSubnetwork && _containerCell is NWLNetworkCell && (_containerCell as NWLNetworkCell).NavigationFirstCell == null)
				{
					(_containerCell as NWLNetworkCell).NavigationFirstCell = _inLeftSideCell as GfxCell;
				}
			}
			if (gfxCell != null)
			{
				_rect = gfxCell.Bounds;
				_rect.Width = _CurrentLocation.X - _rect.Left;
			}
			else
			{
				_rect = new Rectangle(_CurrentLocation.X - _iHeight, _CurrentLocation.Y, 0, _iHeight);
			}
		}
		_formationLast = atom;
		if (_sni._yOutLevel == -1)
		{
			_sni._yOutLevel = _CurrentLocation.Y + _iConnectorHeight / 2;
		}
		if (flag3)
		{
			_sni.CellConnectedToOutBranch = nWLContactCell;
		}
		else
		{
			_sni.CellConnectedToOutBranch = abstractNWLConnectorCell;
		}
	}

	public void VisitAssign(IBoxTreeAssign ibta)
	{
		//IL_006f: Unknown result type (might be due to invalid IL or missing references)
		//IL_0147: Unknown result type (might be due to invalid IL or missing references)
		//IL_01ef: Unknown result type (might be due to invalid IL or missing references)
		//IL_0f3e: Unknown result type (might be due to invalid IL or missing references)
		//IL_12cd: Unknown result type (might be due to invalid IL or missing references)
		//IL_14f4: Unknown result type (might be due to invalid IL or missing references)
		//IL_0b02: Unknown result type (might be due to invalid IL or missing references)
		//IL_1616: Unknown result type (might be due to invalid IL or missing references)
		//IL_161c: Invalid comparison between Unknown and I4
		//IL_1663: Unknown result type (might be due to invalid IL or missing references)
		//IL_1809: Unknown result type (might be due to invalid IL or missing references)
		_bSafeFeedback = true;
		IOperand[] list = ibta.Outputs.List;
		int num = list.Length;
		int num2 = 0;
		if (!_bTopLevel)
		{
			_ = _iVariableOperandHeight;
		}
		AbstractNWLConnectorCell abstractNWLConnectorCell = new NWLMainConnectorCell(((INWLItem)ibta).Id);
		GfxCell[] array = new GfxCell[num];
		AbstractNWLConnectorCell[] array2 = new AbstractNWLConnectorCell[num];
		NWLContactCell[] array3 = new NWLContactCell[num];
		NWLExecutionControlCell[] array4 = new NWLExecutionControlCell[num];
		NWLMonitoringTextCell[] array5 = new NWLMonitoringTextCell[num];
		LList<AbstractNWLConnectorCell> lList = null;
		LegacyBranchCellsInfo legacyBranchCellsInfo = null;
		LegacyBranchCellsInfo legacyBranchCellsInfo2 = null;
		int num3 = 0;
		bool flag = false;
		CellSet cellSet = null;
		int num4 = (((int)_dm == 0) ? (_iConnectorWidth * 2 + 1) : _iConnectorWidth);
		if (((IModification)((ibta is IModification) ? ibta : null)).DeletedBefore || ((IModification)/*isinst with value type is only supported in some contexts*/).DeletedAfter)
		{
			num4 = _iConnectorHeight;
		}
		int num5 = _CurrentLocation.Y;
		int num6 = _CurrentLocation.Y;
		if (!_bTopLevel)
		{
			num6 += _iHeight;
		}
		bool bSafeFeedback = _bSafeFeedback;
		bool bTopLevel = _bTopLevel;
		Network network = null;
		Atom atom = null;
		FormationAND formationAND = null;
		INeighborCells neighborCells = null;
		if (_bTopLevel)
		{
			network = new Network();
			atom = (Atom)(network.Destination = new Atom());
		}
		else
		{
			formationAND = new FormationAND();
			atom = new Atom();
		}
		for (int i = 0; i < num; i++)
		{
			IOperand val = list[i];
			legacyBranchCellsInfo = FindByName(val.OperandExpr);
			bool flag2 = (int)_dm == 0 && (val.Type == "BOOL" || val.Type == "SAFEBOOL") && (legacyBranchCellsInfo == null || num3 != i) && !val.Flags.Jump && !val.Flags.Return;
			IFlags flags = val.Flags;
			IFlags2 val2 = (IFlags2)(object)((flags is IFlags2) ? flags : null);
			Debug.Assert(val2 != null);
			flag = val2.Negation2;
			StringAlignment align = StringAlignment.Near;
			NWLContactCell nWLContactCell = null;
			_inLeftSideCell = (_inRightSideCell = null);
			if (flag2)
			{
				align = StringAlignment.Center;
				nWLContactCell = new NWLContactCell(((INWLItem)val).Id);
			}
			if ((int)_dm == 0 && i == 0 && _bTopLevel && (flag2 || val.Flags.Jump || val.Flags.Return))
			{
				cellSet = new CellSet();
				cellSet.Online = null;
				_sni.Alignments.Right.Add(cellSet);
				cellSet.iStartIndex = _containerCell.Cells.Count;
				cellSet.yConnect = _CurrentLocation.Y + _iHeight2 - 2;
			}
			if (val == null)
			{
				continue;
			}
			legacyBranchCellsInfo = FindByName(val.OperandExpr);
			if (legacyBranchCellsInfo != null)
			{
				num3 = i;
				NWLConnectionCell nWLConnectionCell = new NWLConnectionCell();
				nWLConnectionCell.Height = 0;
				if (i == 0 && _bTopLevel)
				{
					nWLConnectionCell.Location = new Point(0, num6 + _iConnectorHeight / 2);
				}
				else
				{
					nWLConnectionCell.Location = new Point(0, num6 + _iConnectorHeight);
				}
				nWLConnectionCell.Attributes = Attrs.Connector;
				num5 = (num6 = nWLConnectionCell.Bottom);
				num6 += _iConnectorHeight;
				array[i] = nWLConnectionCell;
				AddCell(nWLConnectionCell, _containerCell, null);
				legacyBranchCellsInfo._cellFrom = nWLConnectionCell;
				legacyBranchCellsInfo2 = legacyBranchCellsInfo;
				legacyBranchCellsInfo = null;
				continue;
			}
			IModification2 val3 = (IModification2)(object)((val is IModification2) ? val : null);
			if (((IModification)val3).DeletedBefore)
			{
				AbstractNWLConnectorCell abstractNWLConnectorCell2 = new NWLCommonConnectorCell();
				abstractNWLConnectorCell2.Location = new Point(_CurrentLocation.X, num6);
				abstractNWLConnectorCell2.Width = _iConnectorHeight;
				abstractNWLConnectorCell2.Height = _iConnectorHeight;
				abstractNWLConnectorCell2.Attributes = Attrs.Connector;
				abstractNWLConnectorCell2.Deleted = true;
				AddCell(abstractNWLConnectorCell2, _containerCell, null);
				num6 = abstractNWLConnectorCell2.Bottom;
				num5 = num6;
				num6 += 8;
				if (lList == null)
				{
					lList = new LList<AbstractNWLConnectorCell>();
				}
				lList.Add(abstractNWLConnectorCell2);
			}
			VariableTextCellContext variableTextCellContext = null;
			if (_contexts != null)
			{
				bool isLValue = false;
				IOperand2 val4 = (IOperand2)(object)((val is IOperand2) ? val : null);
				if (val4 != null)
				{
					isLValue = val4.IsLValue;
				}
				variableTextCellContext = _contexts.Create(ContextType.Variable) as VariableTextCellContext;
				variableTextCellContext.IsLValue = isLValue;
			}
			bool flag3 = _adapter.GetItemSafe((INWLItem)(object)ibta);
			if (!flag3 && ibta.RValue.IsOperand() && ((IBoxTreeOperand)/*isinst with value type is only supported in some contexts*/).Operand.OperandExpr == NWLOptions.EmptyOperand)
			{
				flag3 = true;
			}
			array[i] = CreateOperandCell(val, align, flag, nWLContactCell, null, bInOut: true, variableTextCellContext, atom, flag3, out array5[i], out var _);
			SetLeftLinksForEmbeddedCells(array[i].Cells, abstractNWLConnectorCell);
			if (val.Flags.Return || val.Flags.Jump)
			{
				array4[i] = new NWLExecutionControlCell(((INWLItem)val).Id, val.Flags.Return);
				array4[i].Tag = NWLElementPosition.Combine(((INWLItem)val).Id, 105553116266496L);
				if (_adapter.GetItemSafe((INWLItem)(object)val) && _adapter.GetItemSafe((INWLItem)(object)ibta.RValue))
				{
					array4[i].Attributes = Attrs.SafeConnector;
				}
				else
				{
					array4[i].Attributes = Attrs.Box;
				}
				array4[i].Negation = flag;
				array4[i].VerticalSpace = _iHeight / 4;
				array4[i].TriangleSize = new Size(_iConnectorWidth - 2, _iConnectorHeight - 1);
				if (((IModification)val3).Added)
				{
					array4[i].Added = true;
				}
				else if (val3.Inserted)
				{
					array4[i].Inserted = true;
				}
				else if (((IModification)val3).Deleted)
				{
					array4[i].Deleted = true;
				}
				else if (((IModification)val3).Changed)
				{
					array4[i].Changed = true;
				}
				else if (((IModification)val3).Accepted)
				{
					array4[i].Accepted = true;
				}
				else if (((IModification)val3).DeletedAfter)
				{
					array4[i].DeletedAfter = true;
				}
				else if (((IModification)val3).DeletedBefore)
				{
					array4[i].DeletedBefore = true;
				}
				AddCell(array4[i], _containerCell, atom, (INWLItem)(object)val);
				if (val.Flags.Return)
				{
					array4[i].Text = "RETURN";
				}
				else
				{
					NWLTextCell textCell = array4[i].GetTextCell();
					Debug.Assert(textCell != null);
					textCell.Tag = NWLElementPosition.Combine(((INWLItem)val).Id, 0L);
					textCell.Editable = !_bInOnlineView && !_bReadOnly;
					textCell.MultiLine = false;
					textCell.Attributes = Attrs.Operand;
					textCell.Alignment = StringAlignment.Near;
					SetMutualHorizontalNeighborLinks(array4[i], textCell);
					LabelTextCellContext labelTextCellContext = null;
					if (_contexts != null)
					{
						labelTextCellContext = _contexts.Create(ContextType.Label) as LabelTextCellContext;
						textCell.SetContext(labelTextCellContext);
					}
					Size size;
					if (string.IsNullOrEmpty(val.OperandExpr.Trim()))
					{
						textCell.Text = "0";
						size = _metrics.GetSize(textCell);
						textCell.Text = val.OperandExpr;
					}
					else
					{
						textCell.Text = val.OperandExpr;
						size = _metrics.GetSize(textCell);
					}
					textCell.TextChanged += _ehHelper.TextChangedHandler;
					textCell.Width = size.Width;
					textCell.Height = size.Height;
					textCell.Location = new Point(array4[i].TriangleSize.Width + 3 + (flag ? array4[i].TriangleSize.Width : 0), array4[i].VerticalSpace - 1);
				}
				Size preferredSize = array4[i].GetPreferredSize(_metrics.Graphics);
				array4[i].Width = preferredSize.Width + 2 * array4[i].TriangleSize.Width;
				array4[i].Height = preferredSize.Height;
				if (i == 0 && _bTopLevel)
				{
					array[i].Location = new Point(0, num6 + _iConnectorHeight - array[i].Height - array4[i].Height + 1);
				}
				else
				{
					array[i].Location = new Point(0, num6);
				}
				num6 = array[i].Bottom + 2;
				array4[i].Location = new Point(0, num6);
				num5 = array4[i].Bottom - (_iConnectorHeight - 1) / 2 - 4;
				num6 = array4[i].Bottom;
				num6 += 8;
				int num7 = _iConnectorWidth;
				if (val.Flags.Jump)
				{
					num7 += 2 * _iConnectorWidth;
				}
				else if (val.Flags.Return)
				{
					num7 += 3 * _iConnectorWidth;
				}
				num2 = Math.Max(num2, array[i].Width + num7);
				num2 = Math.Max(num2, array4[i].Width + num7);
				((INeighborCells)array4[i]).LeftCell = abstractNWLConnectorCell;
				if (neighborCells == null)
				{
					neighborCells = array4[i];
				}
				SetMutualVerticalNeighborLinks(array4[i], _inLeftSideCell);
				if (i == 0 && bTopLevel && _containerCell is NWLNetworkCell && (_containerCell as NWLNetworkCell).NavigationLastCell == null)
				{
					(_containerCell as NWLNetworkCell).NavigationLastCell = array4[0];
				}
			}
			else if (!flag2)
			{
				array2[i] = new NWLOperandConnectorCell(((INWLItem)val).Id, bInput: true, i);
				array2[i].Width = _iConnectorWidth;
				array2[i].Height = _iConnectorHeight;
				if (_adapter.GetItemSafe((INWLItem)(object)val) && _adapter.GetItemSafe((INWLItem)(object)ibta.RValue))
				{
					array2[i].Attributes = Attrs.SafeConnector;
				}
				else
				{
					array2[i].Attributes = Attrs.Connector;
				}
				array2[i].Tag = NWLElementPosition.Combine(((INWLItem)val).Id, 52776558133248L);
				array2[i].Negation = ((IFlags)val2).Negation;
				array2[i].Set = ((IFlags)val2).Set;
				array2[i].Accepts = Accepts.Assign | Accepts.Jump | Accepts.Return;
				array2[i].CanDelete = true;
				array2[i].DeletedBefore = ((IModification)((val is IModification2) ? val : null)).DeletedBefore;
				array2[i].DeletedAfter = ((IModification)((val is IModification2) ? val : null)).DeletedAfter;
				if (i == 0 && _bTopLevel)
				{
					array[i].Location = new Point(0, num6 + _iConnectorHeight - array[i].Height);
				}
				else
				{
					array[i].Location = new Point(0, num6);
				}
				num6 = array[i].Bottom;
				array2[i].Location = new Point(0, num6 - _iConnectorHeight);
				num5 = array2[i].Top + _iConnectorHeight / 2;
				if (legacyBranchCellsInfo != null && (int)_dm == 0)
				{
					array2[i].Online = _onlinePredecessor;
				}
				AddCell(array2[i], _containerCell, atom, (INWLItem)(object)val);
				num6 = array2[i].Bottom;
				num6 += 8;
				int num8 = _iConnectorWidth;
				if (_bTopLevel)
				{
					num8 += _iConnectorWidth;
				}
				num2 = Math.Max(num2, array[i].Width + num8);
				((INeighborCells)array2[i]).LeftCell = abstractNWLConnectorCell;
				if (neighborCells == null)
				{
					neighborCells = array2[i];
				}
				if (i == 0 && bTopLevel && _containerCell is NWLNetworkCell && (_containerCell as NWLNetworkCell).NavigationLastCell == null)
				{
					if (array[0].Cells.Count > 0)
					{
						(_containerCell as NWLNetworkCell).NavigationLastCell = array[0].Cells[array[0].Cells.Count - 1];
					}
					else if (array2[0] != null)
					{
						(_containerCell as NWLNetworkCell).NavigationLastCell = array2[0];
					}
					else
					{
						(_containerCell as NWLNetworkCell).NavigationLastCell = abstractNWLConnectorCell;
					}
				}
			}
			else
			{
				Debug.Assert(nWLContactCell != null);
				if (i == 0 && _bTopLevel)
				{
					array[i].Location = new Point(0, num6 + _iConnectorHeight / 2 - _iHeight / 2 - array[i].Height - 2);
				}
				else
				{
					array[i].Location = new Point(0, num6 - 2);
				}
				num6 = array[i].Bottom + 2;
				array3[i] = nWLContactCell;
				array3[i].Coil = true;
				array3[i].Width = Math.Max(6 * _iHeight, array[i].Width + 4);
				array3[i].Height = _iHeight;
				array3[i].Attributes = Attrs.Box;
				array3[i].Tag = NWLElementPosition.Combine(((INWLItem)val).Id, 105553116266496L);
				if (val2.Reset)
				{
					array3[i].Modifier = 'R';
				}
				else if (val2.Set2)
				{
					array3[i].Modifier = 'S';
				}
				else if (((IFlags)val2).Rtrig)
				{
					array3[i].Modifier = 'P';
				}
				else if (((IFlags)val2).Ftrig)
				{
					array3[i].Modifier = 'N';
				}
				else if (val2.Negation2)
				{
					array3[i].Modifier = '/';
				}
				AddCell(array3[i], _containerCell, atom, (INWLItem)(object)val);
				array3[i].Location = new Point(0, num6);
				num5 = array3[i].Top + array3[i].Height / 2;
				num2 = Math.Max(num2, array3[i].Width);
				num6 = array3[i].Bottom;
				num6 += 8;
				if (neighborCells == null)
				{
					neighborCells = array3[i];
				}
				((INeighborCells)array3[i]).LeftCell = abstractNWLConnectorCell;
				SetMutualVerticalNeighborLinks(array3[i], _inLeftSideCell);
				if (i == 0 && bTopLevel && _containerCell is NWLNetworkCell && (_containerCell as NWLNetworkCell).NavigationLastCell == null)
				{
					(_containerCell as NWLNetworkCell).NavigationLastCell = array3[0];
				}
			}
			if (((IModification)((val is IModification) ? val : null)).DeletedAfter)
			{
				AbstractNWLConnectorCell abstractNWLConnectorCell3 = new NWLCommonConnectorCell();
				abstractNWLConnectorCell3.Location = new Point(_CurrentLocation.X, num6 - _iConnectorHeight / 2);
				abstractNWLConnectorCell3.Width = _iConnectorHeight;
				abstractNWLConnectorCell3.Height = _iConnectorHeight;
				abstractNWLConnectorCell3.Attributes = Attrs.Connector;
				abstractNWLConnectorCell3.Deleted = true;
				AddCell(abstractNWLConnectorCell3, _containerCell, null);
				num6 = abstractNWLConnectorCell3.Top + abstractNWLConnectorCell3.Height / 2;
				num5 = num6;
				num6 += 8;
				if (lList == null)
				{
					lList = new LList<AbstractNWLConnectorCell>();
				}
				lList.Add(abstractNWLConnectorCell3);
			}
		}
		for (int j = 0; j < num; j++)
		{
			IOperand val5 = list[j];
			legacyBranchCellsInfo = null;
			if (!val5.Flags.Jump && !val5.Flags.Return)
			{
				legacyBranchCellsInfo = FindByName(val5.OperandExpr);
			}
			if ((int)_dm == 0 && (val5.Type == "BOOL" || val5.Type == "SAFEBOOL") && (legacyBranchCellsInfo == null || num3 != j) && !val5.Flags.Jump && !val5.Flags.Return)
			{
				array3[j].Width = num2;
				array3[j].Location = new Point(_CurrentLocation.X - num2, array3[j].Location.Y);
				array[j].Location = new Point(array3[j].Location.X + array3[j].Width / 2 - array[j].Width / 2, array[j].Location.Y);
				continue;
			}
			if (val5.Flags.Return || val5.Flags.Jump)
			{
				array4[j].Location = new Point(_CurrentLocation.X - num2, array4[j].Location.Y);
				if (array[j] != null)
				{
					array[j].Location = new Point(_CurrentLocation.X - num2 + 2, array[j].Location.Y);
				}
				continue;
			}
			if (legacyBranchCellsInfo != null && num3 == j)
			{
				array[j].Location = new Point(_CurrentLocation.X - num2, array[j].Location.Y);
				array[j].Width = num2;
				continue;
			}
			if (array2[j] != null)
			{
				array2[j].Location = new Point(_CurrentLocation.X - num2, array2[j].Location.Y);
			}
			if (array[j] != null)
			{
				array[j].Location = new Point(_CurrentLocation.X - num2 + _iConnectorWidth, array[j].Location.Y);
			}
		}
		Rectangle boundingBox = atom.BoundingBox;
		if (_bTopLevel)
		{
			_sni._margins.Width = Math.Max(0, num2 - boundingBox.Width);
		}
		if (lList != null)
		{
			foreach (AbstractNWLConnectorCell item in lList)
			{
				item.Location = new Point(_CurrentLocation.X - num2, item.Location.Y);
			}
		}
		abstractNWLConnectorCell.Width = num4;
		abstractNWLConnectorCell.Location = new Point(_CurrentLocation.X - num2 - num4, _CurrentLocation.Y);
		abstractNWLConnectorCell.Height = _iConnectorHeight;
		abstractNWLConnectorCell.Tag = NWLElementPosition.Combine(((INWLItem)ibta).Id, 87960930222080L);
		abstractNWLConnectorCell.Attributes = Attrs.Connector;
		IFlags flags2 = ibta.RValue.Flags;
		IFlags2 val6 = (IFlags2)(object)((flags2 is IFlags2) ? flags2 : null);
		Debug.Assert(val6 != null);
		if (_bNewSemantics)
		{
			abstractNWLConnectorCell.Negation = Common.IsNegated(((IBoxTree)ibta).Flags);
			abstractNWLConnectorCell.Rtrig = ((IBoxTree)ibta).Flags.Rtrig;
			abstractNWLConnectorCell.Ftrig = ((IBoxTree)ibta).Flags.Ftrig;
		}
		else if (!(ibta.RValue is IBoxTreeOperand) || (int)_dm != 0)
		{
			abstractNWLConnectorCell.Negation = val6.Negation2;
			abstractNWLConnectorCell.Rtrig = ibta.RValue.Flags.Rtrig;
			abstractNWLConnectorCell.Ftrig = ibta.RValue.Flags.Ftrig;
		}
		AddCell(abstractNWLConnectorCell, _containerCell, atom, (INWLItem)(object)ibta);
		SetMutualHorizontalNeighborLinks(abstractNWLConnectorCell, neighborCells);
		if (ibta.RValue is IBoxTreeDemux && ((IBoxTreeDemux)/*isinst with value type is only supported in some contexts*/).Input == null)
		{
			_sni.CellConnectedToInBranch = abstractNWLConnectorCell;
		}
		if (_bTopLevel)
		{
			abstractNWLConnectorCell.Accepts |= Accepts.Contact | Accepts.Box | Accepts.Assign | Accepts.Jump | Accepts.Return | Accepts.Branch;
		}
		else
		{
			abstractNWLConnectorCell.Accepts = Accepts.Box | Accepts.Assign;
		}
		(abstractNWLConnectorCell as NWLMainConnectorCell).AcceptsParallelContact = _bTopLevel && _bInitialSubnetwork;
		if (_startPoint != null && _startPoint.Parent is IBoxTreeAssign && ((INWLItem)_startPoint.Parent).Id == ((INWLItem)ibta).Id)
		{
			abstractNWLConnectorCell.AcceptsBranchEnd = false;
		}
		else
		{
			abstractNWLConnectorCell.AcceptsBranchEnd = _bAllowBranchEnd;
		}
		NWLConnectionCell nWLConnectionCell2 = new NWLConnectionCell();
		nWLConnectionCell2.Location = new Point(_CurrentLocation.X - num2, _CurrentLocation.Y + _iConnectorHeight / 2);
		nWLConnectionCell2.Width = 1;
		nWLConnectionCell2.Height = ((num > 0) ? (num5 - _CurrentLocation.Y - _iConnectorHeight / 2) : 0);
		nWLConnectionCell2.VerticalLinePos = 0;
		nWLConnectionCell2.Attributes = Attrs.Connector;
		nWLConnectionCell2.Tag = "C0";
		AddCell(nWLConnectionCell2, _containerCell, atom);
		NWLConnectionCell nWLConnectionCell3 = null;
		if (!_bTopLevel)
		{
			nWLConnectionCell3 = new NWLConnectionCell();
			nWLConnectionCell3.Location = new Point(_CurrentLocation.X - num2, _CurrentLocation.Y + _iConnectorHeight / 2);
			nWLConnectionCell3.Height = 0;
			nWLConnectionCell3.Width = num2;
			nWLConnectionCell3.VerticalLinePos = 0;
			nWLConnectionCell3.Attributes = Attrs.Connector;
			AddCell(nWLConnectionCell3, _containerCell, atom);
		}
		int num9 = num2 + num4;
		int num10 = num6 - _CurrentLocation.Y;
		NWLConnectionCell nWLConnectionCell4 = null;
		if ((int)_dm == 0)
		{
			nWLConnectionCell4 = new NWLConnectionCell();
			nWLConnectionCell4.Location = new Point(abstractNWLConnectorCell.Left, abstractNWLConnectorCell.Top + _iConnectorHeight / 2);
			nWLConnectionCell4.Width = 1;
			nWLConnectionCell4.Height = 0;
			nWLConnectionCell4.Attributes = Attrs.Connector;
			AddCell(nWLConnectionCell4, _containerCell, atom);
		}
		if (cellSet != null)
		{
			cellSet.ConnectionCell = nWLConnectionCell4;
			cellSet.iEndIndex = _containerCell.Cells.Count;
			cellSet.r.Location = new Point(abstractNWLConnectorCell.Left, _CurrentLocation.Y);
			cellSet.r.Width = num9;
			cellSet.r.Height = num10;
		}
		_bTopLevel = false;
		Point currentLocation = _CurrentLocation;
		_CurrentLocation.X -= num9;
		_iMainBoxOutputConnectionOffset = 0;
		_bSafe = false;
		_inLeftSideCell = (_inRightSideCell = null);
		_bSafeFeedback = _adapter.GetItemSafe((INWLItem)(object)ibta);
		_bSingleAssignment = ibta.RValue is IBoxTreeOperand && (int)_dm > 0;
		ibta.RValue.Visit((IBoxTreeVisitor)(object)this);
		_bSingleAssignment = false;
		_CurrentLocation = currentLocation;
		if (!_bNewSemantics)
		{
			bool flag4 = ibta.RValue is IBoxTreeOperand && _typeProvider.IsPureLadder(ibta.RValue, _dm, (TypeHandlingMode)1, true, _stLegacyBranches);
			if (val6.Negation2 && _onlinePredecessor != null && !flag4)
			{
				NWLNegatedOnlineValue onlinePredecessor = new NWLNegatedOnlineValue(_onlinePredecessor);
				_onlinePredecessor = onlinePredecessor;
			}
		}
		_rect.Width += num9;
		_rect.Height = Math.Max(_rect.Height, num10 + _iHeight);
		nWLConnectionCell2.Online = _onlinePredecessor;
		abstractNWLConnectorCell.Online = _onlinePredecessor;
		if (nWLConnectionCell3 != null)
		{
			nWLConnectionCell3.Online = _onlinePredecessor;
		}
		if (nWLConnectionCell4 != null)
		{
			nWLConnectionCell4.Online = _onlinePredecessor;
		}
		SetMutualHorizontalNeighborLinks(_inRightSideCell, abstractNWLConnectorCell);
		if (!bTopLevel)
		{
			_inRightSideCell = abstractNWLConnectorCell;
		}
		if (_bBoolean)
		{
			abstractNWLConnectorCell.Boolean = true;
		}
		if (_bNewSemantics && Common.IsNegated(((IBoxTree)ibta).Flags) && _onlinePredecessor != null)
		{
			_onlinePredecessor = new NWLNegatedOnlineValue(_onlinePredecessor);
		}
		for (int k = 0; k < num; k++)
		{
			if (array3[k] != null)
			{
				if (_bFlowControlEnabled && array5[k] != null)
				{
					array3[k].Online = array5[k].Online;
				}
				else
				{
					array3[k].Online = _onlinePredecessor;
				}
			}
			if (array2[k] != null)
			{
				array2[k].Online = _onlinePredecessor;
				if (_bBoolean)
				{
					array2[k].Boolean = true;
				}
			}
			if (array4[k] != null)
			{
				array4[k].Online = _onlinePredecessor;
			}
		}
		if ((int)_dm == 0)
		{
			for (int l = 0; l < num; l++)
			{
				IOperand val7 = list[l];
				legacyBranchCellsInfo = null;
				if (!val7.Flags.Jump && !val7.Flags.Return)
				{
					legacyBranchCellsInfo = FindByName(val7.OperandExpr);
				}
			}
		}
		if (cellSet != null)
		{
			cellSet.yConnect += _iMainBoxOutputConnectionOffset;
			cellSet.Online = _onlinePredecessor;
		}
		if (legacyBranchCellsInfo2 != null)
		{
			legacyBranchCellsInfo2._bSafe = _bSafe;
			if (_bSafe)
			{
				legacyBranchCellsInfo2._cellFrom.Attributes = Attrs.SafeConnector;
			}
		}
		NWLConnectionCell nWLConnectionCell5 = null;
		if (_iMainBoxOutputConnectionOffset != 0)
		{
			if (_bStraightConnections)
			{
				abstractNWLConnectorCell.Location = new Point(abstractNWLConnectorCell.Location.X, abstractNWLConnectorCell.Location.Y + _iMainBoxOutputConnectionOffset);
				nWLConnectionCell2.Location = new Point(nWLConnectionCell2.Location.X, nWLConnectionCell2.Location.Y + _iMainBoxOutputConnectionOffset);
				for (int m = 0; m < num; m++)
				{
					if (array[m] != null)
					{
						array[m].Location = new Point(array[m].Location.X, array[m].Location.Y + _iMainBoxOutputConnectionOffset);
					}
					if (array2[m] != null)
					{
						array2[m].Location = new Point(array2[m].Location.X, array2[m].Location.Y + _iMainBoxOutputConnectionOffset);
					}
					if (array3[m] != null)
					{
						array3[m].Location = new Point(array3[m].Location.X, array3[m].Location.Y + _iMainBoxOutputConnectionOffset);
					}
					if (array4[m] != null)
					{
						array4[m].Location = new Point(array4[m].Location.X, array4[m].Location.Y + _iMainBoxOutputConnectionOffset);
					}
				}
				if (nWLConnectionCell4 != null)
				{
					nWLConnectionCell4.Location = new Point(nWLConnectionCell4.Location.X, nWLConnectionCell4.Location.Y + _iMainBoxOutputConnectionOffset);
				}
				if (legacyBranchCellsInfo2 != null)
				{
					legacyBranchCellsInfo2._cellFrom.Location = new Point(legacyBranchCellsInfo2._cellFrom.Location.X, legacyBranchCellsInfo2._cellFrom.Location.Y + _iMainBoxOutputConnectionOffset);
				}
			}
			else
			{
				nWLConnectionCell5 = new NWLConnectionCell();
				nWLConnectionCell5.Location = new Point(_CurrentLocation.X - num2 - _iConnectorWidth, _CurrentLocation.Y + (_iHeight - 4) / 2 + _iMainBoxOutputConnectionOffset);
				nWLConnectionCell5.Height = -_iMainBoxOutputConnectionOffset;
				nWLConnectionCell5.Width = 0;
				nWLConnectionCell5.VerticalLinePos = 0;
				if (_adapter.GetItemSafe((INWLItem)(object)ibta))
				{
					nWLConnectionCell5.Attributes = Attrs.SafeConnector;
				}
				else
				{
					nWLConnectionCell5.Attributes = Attrs.Connector;
				}
				nWLConnectionCell5.Online = _onlinePredecessor;
				AddCell(nWLConnectionCell5, _containerCell, null);
				_iMainBoxOutputConnectionOffset = 0;
			}
		}
		if (_bLeftAlignSetPacked && !bTopLevel)
		{
			_bLeftAlignSetPacked = false;
			_sni.Alignments.Left[_sni.Alignments.Left.Count - 1].ConnectionCell = nWLConnectionCell4;
		}
		if (_adapter.GetItemSafe((INWLItem)(object)ibta))
		{
			if (!bTopLevel)
			{
				bool flag5 = false;
				foreach (IOperand val8 in list)
				{
					if (!val8.Flags.Return)
					{
						flag5 = flag5 || _adapter.GetItemSafe((INWLItem)(object)val8);
					}
				}
				if (flag5)
				{
					nWLConnectionCell2.Attributes = Attrs.SafeConnector;
				}
			}
			else
			{
				nWLConnectionCell2.Attributes = Attrs.SafeConnector;
			}
			abstractNWLConnectorCell.Attributes = Attrs.SafeConnector;
			if (nWLConnectionCell3 != null && bSafeFeedback)
			{
				nWLConnectionCell3.Attributes = Attrs.SafeConnector;
			}
		}
		IBoxTree rValue = ibta.RValue;
		if (((IModification)((rValue is IModification) ? rValue : null)).DeletedAfter)
		{
			abstractNWLConnectorCell.Deleted = true;
		}
		if (((IModification)((ibta is IModification) ? ibta : null)).DeletedBefore)
		{
			AbstractNWLConnectorCell abstractNWLConnectorCell4 = new NWLCommonConnectorCell();
			abstractNWLConnectorCell4.Location = abstractNWLConnectorCell.Location;
			abstractNWLConnectorCell4.Width = _iConnectorHeight;
			abstractNWLConnectorCell4.Height = _iConnectorHeight;
			abstractNWLConnectorCell4.Attributes = Attrs.Connector;
			abstractNWLConnectorCell4.Deleted = true;
			AddCell(abstractNWLConnectorCell4, _containerCell, atom);
		}
		if (network != null)
		{
			network.Source = _formationLast;
			network.Destination.Input = Point.Subtract(nWLConnectionCell2.Location, new Size(network.Destination.BoundingBox.Location));
			_formationLast = network;
			return;
		}
		formationAND.AddElement(_formationLast);
		formationAND.AddElement(atom);
		atom.Output = Point.Subtract(Point.Add(nWLConnectionCell3.Location, new Size(nWLConnectionCell3.Width, nWLConnectionCell3.Height)), new Size(atom.BoundingBox.Location));
		atom.Input = Point.Subtract(Point.Subtract(nWLConnectionCell3.Location, new Size(nWLConnectionCell3.Width, nWLConnectionCell3.Height)), new Size(atom.BoundingBox.Location));
		Point pt = Point.Subtract(atom.BoundingBox.Location, new Size(formationAND.BoundingBox.Location));
		formationAND.Output = Point.Add(pt, new Size(atom.Output));
		formationAND.Input = Point.Add(pt, new Size(atom.Input));
		_formationLast = formationAND;
	}

	private IOnlineVarRef SetENMonitor(IBoxTreeBox ibtb, GfxCell cell)
	{
		//IL_00a7: Unknown result type (might be due to invalid IL or missing references)
		if (_bInOnlineView && !_bOutCommented)
		{
			string text;
			if (!APEnvironment.CompilerVersionMgr.CompilerVersionGreaterEq((ushort)3, (ushort)5, (ushort)11, (ushort)0))
			{
				text = ((!APEnvironment.CompilerVersionMgr.CompilerVersionGreaterEq((ushort)3, (ushort)4, (ushort)4, (ushort)0)) ? "_ENENO" : "__ENENO");
				text = ((_stActionName == null) ? (text + ((INWLItem)ibtb).Id) : (text + ((INWLItem)ibtb).Id + "_" + _stActionName));
			}
			else
			{
				text = $"__{_stActionName}ENENO{((INWLItem)ibtb).Id.ToString()}";
			}
			IVarRef varRef = GetVarRef(_onlineState, text, -1L);
			if (varRef != null && !varRef.GetFlag((VarRefFlag)4) && varRef.AddressInfo != null)
			{
				return GetOnlineVarRef(varRef);
			}
		}
		return null;
	}

	private bool FbContainsDataFlowAttribut(IBoxTreeBox ibtb, Guid guidObject)
	{
		//IL_0016: Unknown result type (might be due to invalid IL or missing references)
		//IL_001d: Invalid comparison between Unknown and I4
		bool result = false;
		if (((IEngine)APEnvironment.Engine).Projects.PrimaryProject == null)
		{
			return false;
		}
		if ((int)ibtb.CallType == 88)
		{
			ISignature[] array = ((ILanguageModelManager21)APEnvironment.LanguageModelMgr).FindSignaturesByName(((IEngine)APEnvironment.Engine).Projects.PrimaryProject.Handle, guidObject, ibtb.BoxType);
			if (array != null && array.Length == 1)
			{
				ISignature obj = array[0];
				ISignature2 val = (ISignature2)(object)((obj is ISignature2) ? obj : null);
				if (val != null)
				{
					IVariable2[] array2 = Common.LMM4_GetAllVariables(val, bForceLoadLibraries: false);
					if (array2 != null)
					{
						IVariable2[] array3 = array2;
						foreach (IVariable2 val2 in array3)
						{
							if (val2 != null && ((IVariable)val2).HasFlag((VarFlag)4) && ((IVariable)val2).HasAttribute("dataflow"))
							{
								result = true;
								break;
							}
						}
					}
				}
			}
		}
		return result;
	}

	private void ApplyFlags(AbstractNWLConnectorCell connectorCell, IFlags flags)
	{
		//IL_000b: Unknown result type (might be due to invalid IL or missing references)
		//IL_0010: Unknown result type (might be due to invalid IL or missing references)
		//IL_0011: Unknown result type (might be due to invalid IL or missing references)
		//IL_0013: Unknown result type (might be due to invalid IL or missing references)
		//IL_0025: Expected I4, but got Unknown
		IFlags2 val = (IFlags2)(object)((flags is IFlags2) ? flags : null);
		if (val == null)
		{
			return;
		}
		FlagsModifier modifier = val.Modifier;
		switch (modifier - 1)
		{
		case 2:
			connectorCell.Set = true;
			connectorCell.Negation = true;
			return;
		case 1:
			connectorCell.Set = true;
			return;
		case 0:
			connectorCell.Negation = true;
			return;
		}
		if (flags.Rtrig)
		{
			connectorCell.Rtrig = true;
		}
		else if (flags.Ftrig)
		{
			connectorCell.Ftrig = true;
		}
	}

	public void VisitDemux(IBoxTreeDemux ibtdm)
	{
		if (ibtdm.Input != null)
		{
			_bTopLevel = false;
			_sni._lOutId = ((INWLItem)ibtdm).Id;
			ibtdm.Input.Visit((IBoxTreeVisitor)(object)this);
			if (_sni._yOutLevel == -1)
			{
				_sni._yOutLevel = _CurrentLocation.Y + _iConnectorHeight / 2;
			}
			Debug.Assert(_branches != null);
			BranchInformation branchInformation = _branches[ibtdm.VarId];
			Debug.Assert(branchInformation != null);
			branchInformation.Online = _onlinePredecessor;
			_sni.OutputIsBoolean = _bBoolean;
			return;
		}
		_bConnectedToSourceDemux = true;
		_sni._yInLevel = _CurrentLocation.Y + _iConnectorHeight / 2;
		_sni._lInId = ((INWLItem)ibtdm).Id;
		_bBoolean = _sni.InputIsBoolean;
		Neutrino formationLast = new Neutrino();
		_formationLast = formationLast;
		if (_branches != null)
		{
			if (_branches.ContainsKey(ibtdm.VarId))
			{
				_onlinePredecessor = GetBranchOnlineValue(ibtdm);
				if (_bInsideOrBrace)
				{
					_rect.Height += _iVariableOperandHeight + 2 * _iHeight;
				}
			}
		}
		else if (!_bInOnlineView)
		{
			NWLInformationCell nWLInformationCell = new NWLInformationCell();
			nWLInformationCell.Icon = Icons.InfoWarning;
			nWLInformationCell.Text = string.Format(Strings.NWLWarnCorruptedNetwork, Strings.NWLWarnStandaloneBranchConnector) + "\r\n\r\n" + Strings.NWLNetworkReadOnly;
			nWLInformationCell.OfferAutoRepair = false;
			(_containerCell as NWLNetworkCell).ReadOnly = true;
			nWLInformationCell.Location = new Point(_CurrentLocation.X, _CurrentLocation.Y - _iHeight2 - 1);
			nWLInformationCell.Size = new Size(16, 16);
			(_containerCell as NWLNetworkCell).Cells.Add(nWLInformationCell);
		}
	}

	public void VisitMux(IBoxTreeMux ibtm)
	{
	}

	public void Visit(IBoxTreeTerminator ibtt)
	{
		//IL_0001: Unknown result type (might be due to invalid IL or missing references)
		if ((int)_dm == 0)
		{
			CellSet cellSet = null;
			cellSet = new CellSet();
			cellSet.iStartIndex = _containerCell.Cells.Count;
			cellSet.yConnect = _CurrentLocation.Y + _iHeight2 - 2;
			Atom atom = new Atom();
			NWLTerminatorConnectorCell nWLTerminatorConnectorCell = new NWLTerminatorConnectorCell(((INWLItem)ibtt).Id);
			nWLTerminatorConnectorCell.Attributes = Attrs.Connector;
			nWLTerminatorConnectorCell.Width = _iConnectorWidth;
			nWLTerminatorConnectorCell.Height = _iConnectorHeight;
			nWLTerminatorConnectorCell.Accepts = Accepts.Contact | Accepts.Box;
			nWLTerminatorConnectorCell.AcceptsBranch = _bInitialSubnetwork && !_bInParallelBranch;
			nWLTerminatorConnectorCell.Location = new Point(_CurrentLocation.X - _iConnectorWidth, _CurrentLocation.Y);
			nWLTerminatorConnectorCell.Boolean = true;
			nWLTerminatorConnectorCell.Online = _onlinePredecessor;
			if (!_bInParallelBranch)
			{
				nWLTerminatorConnectorCell.CanDelete = true;
			}
			AddCell(nWLTerminatorConnectorCell, _containerCell, atom, (INWLItem)(object)ibtt);
			Rectangle rectangle = new Rectangle(nWLTerminatorConnectorCell.Location, new Size(nWLTerminatorConnectorCell.Width, nWLTerminatorConnectorCell.Height * 3));
			if (_bCreateLocalPowerRail)
			{
				NWLConnectionCell nWLConnectionCell = new NWLConnectionCell();
				nWLConnectionCell.Attributes = Attrs.Connector;
				nWLConnectionCell.Tag = "P0";
				nWLConnectionCell.Location = new Point(_CurrentLocation.X - _iConnectorWidth, _CurrentLocation.Y - 2 * _iHeight2 - 2);
				nWLConnectionCell.Size = new Size(3, _iHeight * 3);
				nWLConnectionCell.Online = _onlinePowerRail;
				AddCell(nWLConnectionCell, _containerCell, atom);
			}
			_inLeftSideCell = (_inRightSideCell = nWLTerminatorConnectorCell);
			if (_bInitialSubnetwork && _containerCell is NWLNetworkCell && (_containerCell as NWLNetworkCell).NavigationFirstCell == null)
			{
				(_containerCell as NWLNetworkCell).NavigationFirstCell = nWLTerminatorConnectorCell;
			}
			_rect = rectangle;
			if (cellSet != null)
			{
				cellSet.iEndIndex = _containerCell.Cells.Count;
				cellSet.r = rectangle;
				_sni.Alignments.Left.Add(cellSet);
				_bLeftAlignSetPacked = true;
			}
			atom.Input = new Point(0, _iConnectorHeight / 2);
			_formationLast = atom;
			return;
		}
		IBoxTreeOperand val = APEnvironment.CreateBoxTreeOperand();
		((INWLItem)val).Id = ((INWLItem)ibtt).Id;
		((INWLItem)val.Operand).Id = ((INWLItem)ibtt).Id;
		val.Operand.OperandExpr = "TRUE";
		bool bReadOnly = _bReadOnly;
		_bReadOnly = true;
		VisitOperand(val);
		_bReadOnly = bReadOnly;
		if (_lastConnectorCell != null)
		{
			_lastConnectorCell.CanDelete = false;
			_lastConnectorCell.AcceptsBranch = !_bInParallelBranch;
			if (_bInitialSubnetwork && _containerCell is NWLNetworkCell && (_containerCell as NWLNetworkCell).NavigationFirstCell == null)
			{
				(_containerCell as NWLNetworkCell).NavigationFirstCell = _lastConnectorCell;
			}
		}
	}

	private bool UseParallelLines(IBoxTreeParallel ibtp)
	{
		//IL_000b: Unknown result type (might be due to invalid IL or missing references)
		if (_bAlwaysSingleBranchLine)
		{
			return false;
		}
		if ((int)ibtp.Mode == 0)
		{
			return false;
		}
		return true;
	}

	public void Visit(IBoxTreeParallel ibtp)
	{
		Point currentLocation = _CurrentLocation;
		bool bCreateLocalPowerRail = _bCreateLocalPowerRail;
		_bCreateLocalPowerRail = false;
		INWLOnlineValue onlinePredecessor = _onlinePredecessor;
		NWLBraceConnectorCell nWLBraceConnectorCell = null;
		int num = (Common.AreCommentsVisible ? 5 : 0);
		bool bInLadder = _bInLadder;
		_bThereIsClosedBranch = true;
		FormationAND formationAND = new FormationAND();
		FormationOR formationOR = new FormationOR();
		Formation parentFormation = (Formation)(formationOR.Auxiliary = new Formation());
		formationAND.AddElement(formationOR);
		Formation parentFormation2 = (Formation)(formationOR.Strings = new Formation());
		nWLBraceConnectorCell = new NWLBraceConnectorCell(((INWLItem)ibtp).Id, bInput: false);
		nWLBraceConnectorCell.Doubled = UseParallelLines(ibtp);
		nWLBraceConnectorCell.Tag = NWLElementPosition.Combine(((INWLItem)ibtp).Id, 158329674399744L);
		nWLBraceConnectorCell.Width = 2;
		nWLBraceConnectorCell.Attributes = Attrs.Connector;
		nWLBraceConnectorCell.Location = new Point(_CurrentLocation.X - nWLBraceConnectorCell.Width / 2, currentLocation.Y + _iConnectorHeight / 2);
		nWLBraceConnectorCell.AllowParallelConversion = true;
		AddCell(nWLBraceConnectorCell, _containerCell, parentFormation);
		NWLBraceConnectorCell nWLBraceConnectorCell2 = new NWLBraceConnectorCell(((INWLItem)ibtp).Id, bInput: true);
		nWLBraceConnectorCell2.Doubled = UseParallelLines(ibtp);
		nWLBraceConnectorCell2.Tag = NWLElementPosition.Combine(((INWLItem)ibtp).Id, 140737488355328L);
		nWLBraceConnectorCell2.Width = 2;
		nWLBraceConnectorCell2.Attributes = Attrs.Connector;
		nWLBraceConnectorCell2.AllowParallelConversion = true;
		int num2 = 0;
		int num3 = currentLocation.Y;
		bool flag = true;
		bool bInParallelBranch = _bInParallelBranch;
		_bInParallelBranch = true;
		int count = _sni.Alignments.Left.Count;
		IVarRef varRef = null;
		IOnlineVarRef onlineVarRef = null;
		INWLOnlineValue iNWLOnlineValue = null;
		GetOnlineVarRef("__" + _stActionName + "P_IN" + ((INWLItem)ibtp).Id, ((INWLItem)ibtp).Id, out varRef, out onlineVarRef);
		if (onlineVarRef != null)
		{
			iNWLOnlineValue = new NWLVarRefOnlineValue(varRef, onlineVarRef);
		}
		if (ibtp.Input == null && iNWLOnlineValue == null)
		{
			iNWLOnlineValue = _onlinePowerRail;
		}
		NWLLazyOnlineValue nWLLazyOnlineValue = null;
		if (ibtp.Input != null && iNWLOnlineValue == null && _onlinePowerRail != null)
		{
			nWLLazyOnlineValue = new NWLLazyOnlineValue();
			iNWLOnlineValue = nWLLazyOnlineValue;
		}
		int yOutLevel = _CurrentLocation.Y;
		int num4 = 0;
		Rectangle rect = _rect;
		IBoxTree[] trees = ibtp.Trees;
		foreach (IBoxTree obj in trees)
		{
			_CurrentLocation.X = currentLocation.X - ((num4 == 0) ? num : 0);
			_CurrentLocation.Y = num3;
			_bInLadder = false;
			_onlinePredecessor = iNWLOnlineValue;
			_bMayBeConnectedToParallelBranch = true;
			_bAdjustYCoordinate = num4 > 0;
			obj.Visit((IBoxTreeVisitor)(object)this);
			_bAdjustYCoordinate = false;
			Rectangle boundingBox = _formationLast.BoundingBox;
			formationOR.AddElement(_formationLast);
			if (flag)
			{
				flag = false;
				SetMutualHorizontalNeighborLinks(_inRightSideCell, nWLBraceConnectorCell);
				SetMutualHorizontalNeighborLinks(nWLBraceConnectorCell2, _inLeftSideCell);
				yOutLevel = _sni._yOutLevel;
			}
			else
			{
				_inRightSideCell.RightCell = nWLBraceConnectorCell;
				_inLeftSideCell.LeftCell = nWLBraceConnectorCell2;
			}
			int num5 = 0;
			if (num4 > 0 && Common.AreCommentsVisible)
			{
				num5 = formationOR.Elements[num4 - 1].BoundingBox.Bottom - _formationLast.BoundingBox.Top;
				num5 += _iHeight;
				_formationLast.Move(0, num5);
			}
			else
			{
				num3 += _rect.Height;
			}
			NWLConnectionCell nWLConnectionCell = new NWLConnectionCell();
			nWLConnectionCell.Height = 0;
			nWLConnectionCell.Width = nWLBraceConnectorCell.Left - boundingBox.Right;
			nWLConnectionCell.Attributes = Attrs.Connector;
			nWLConnectionCell.Online = _onlinePredecessor;
			Point outputAbsolute = (_formationLast as AbstractFormation).OutputAbsolute;
			nWLConnectionCell.Location = new Point(outputAbsolute.X, outputAbsolute.Y + 1);
			AddCell(nWLConnectionCell, _containerCell, parentFormation2);
			if (_bLeftAlignSetPacked)
			{
				_bLeftAlignSetPacked = false;
				_sni.Alignments.Left[_sni.Alignments.Left.Count - 1].ConnectionCell = nWLConnectionCell;
			}
			num2 = Math.Max(num2, _rect.Width);
			num4++;
		}
		_bInParallelBranch = bInParallelBranch;
		_bMayBeConnectedToParallelBranch = false;
		int count2 = _sni.Alignments.Left.Count;
		nWLBraceConnectorCell2.Height = (_formationLast as AbstractFormation).InputAbsolute.Y - _iConnectorHeight / 2 - currentLocation.Y;
		nWLBraceConnectorCell.Height = (_formationLast as AbstractFormation).OutputAbsolute.Y - _iConnectorHeight / 2 - currentLocation.Y;
		int x = nWLBraceConnectorCell.Location.X - num2 - nWLBraceConnectorCell2.Width / 2;
		nWLBraceConnectorCell2.Location = new Point(x, currentLocation.Y + _iConnectorHeight / 2);
		AddCell(nWLBraceConnectorCell2, _containerCell, parentFormation);
		for (int num6 = count2 - 1; num6 >= count; num6--)
		{
			CellSet cellSet = _sni.Alignments.Left[num6];
			Point location = cellSet.r.Location;
			int num7 = (nWLBraceConnectorCell2.Left + nWLBraceConnectorCell2.Right) / 2 - location.X - ((ibtp.Input != null) ? 1 : 2);
			Common.MoveCells(_containerCell, cellSet.iStartIndex, cellSet.iEndIndex, num7, 0);
			NWLConnectionCell connectionCell = cellSet.ConnectionCell;
			if (connectionCell != null)
			{
				connectionCell.Location = new Point(connectionCell.Location.X + num7, connectionCell.Location.Y);
				connectionCell.Width += -num7;
			}
			_sni.Alignments.Left.RemoveAt(num6);
			for (int num8 = num6 - 1; num8 >= 0; num8--)
			{
				CellSet cellSet2 = _sni.Alignments.Left[num8];
				if (cellSet.iStartIndex <= cellSet2.iStartIndex && cellSet.iEndIndex >= cellSet2.iEndIndex)
				{
					cellSet2.r.Offset(num7, 0);
				}
			}
		}
		_rect = rect;
		_CurrentLocation = currentLocation;
		_CurrentLocation.X = (nWLBraceConnectorCell2.Right + nWLBraceConnectorCell2.Left - (Common.AreCommentsVisible ? 3 : 0)) / 2 - 1;
		_inRightSideCell = nWLBraceConnectorCell2;
		if (num > 0)
		{
			NWLConnectionCell nWLConnectionCell2 = new NWLConnectionCell();
			nWLConnectionCell2.Height = 0;
			nWLConnectionCell2.Width = num + 1;
			nWLConnectionCell2.Attributes = Attrs.Connector;
			nWLConnectionCell2.Online = onlinePredecessor;
			nWLConnectionCell2.Location = new Point(nWLBraceConnectorCell2.Location.X - num, nWLBraceConnectorCell2.Location.Y);
			AddCell(nWLConnectionCell2, _containerCell, formationAND);
		}
		Rectangle b = new Rectangle(_CurrentLocation, new Size(nWLBraceConnectorCell.Location.X - nWLBraceConnectorCell2.Location.X, num3 - currentLocation.Y));
		_bCreateLocalPowerRail = bCreateLocalPowerRail;
		INWLOnlineValue iNWLOnlineValue2;
		if (ibtp.Input != null)
		{
			_bInLadder = false;
			_onlinePredecessor = onlinePredecessor;
			Formation formation3 = new Formation();
			formationAND.InsertElement(formation3, 0);
			ibtp.Input.Visit((IBoxTreeVisitor)(object)this);
			formation3.AddElement(_formationLast);
			formation3.Input = _formationLast.Input;
			Point input = Point.Subtract(formation3.BoundingBox.Location, new Size(formationAND.BoundingBox.Location));
			input.Offset(formation3.Input);
			formationAND.Input = input;
			if (_bLeftAlignSetPacked)
			{
				_bLeftAlignSetPacked = false;
				NWLConnectionCell nWLConnectionCell3 = new NWLConnectionCell();
				nWLConnectionCell3.Height = 0;
				nWLConnectionCell3.Width = 0;
				nWLConnectionCell3.Attributes = Attrs.Connector;
				nWLConnectionCell3.Online = _onlinePredecessor;
				nWLConnectionCell3.Location = nWLBraceConnectorCell2.Location;
				AddCell(nWLConnectionCell3, _containerCell, null);
				_sni.Alignments.Left[_sni.Alignments.Left.Count - 1].ConnectionCell = nWLConnectionCell3;
			}
			SetMutualHorizontalNeighborLinks(_inRightSideCell, nWLBraceConnectorCell2);
			iNWLOnlineValue2 = _onlinePredecessor;
		}
		else
		{
			formationAND.Input = formationOR.Elements[0].Input;
			iNWLOnlineValue2 = _onlinePowerRail;
		}
		nWLLazyOnlineValue?.RaiseLazyResolved(new LazyResolvedEventArgs(iNWLOnlineValue2));
		Rectangle rect2 = _rect;
		_rect = Rectangle.Union(rect2, b);
		_CurrentLocation.X += b.Width;
		_inRightSideCell = nWLBraceConnectorCell;
		_bInLadder = bInLadder;
		_sni._yOutLevel = yOutLevel;
		if (_bInOnlineView && !_bOutCommented)
		{
			nWLBraceConnectorCell2.Online = iNWLOnlineValue2;
			IVarRef varRef2 = null;
			IOnlineVarRef onlineVarRef2 = null;
			INWLOnlineValue iNWLOnlineValue3 = null;
			GetOnlineVarRef("__" + _stActionName + "P_OUT" + ((INWLItem)ibtp).Id, ((INWLItem)ibtp).Id, out varRef2, out onlineVarRef2);
			if (onlineVarRef2 != null)
			{
				iNWLOnlineValue3 = new NWLVarRefOnlineValue(varRef2, onlineVarRef2);
			}
			try
			{
				if (iNWLOnlineValue3 == null)
				{
					LStringBuilder lStringBuilder = new LStringBuilder();
					bool flag2 = false;
					for (int j = 0; j < ibtp.Trees.Length; j++)
					{
						IBoxTree obj2 = ibtp.Trees[j];
						IBoxTreeBox val = (IBoxTreeBox)(object)((obj2 is IBoxTreeBox) ? obj2 : null);
						IBoxTree obj3 = ibtp.Trees[j];
						IBoxTreeOperand val2 = (IBoxTreeOperand)(object)((obj3 is IBoxTreeOperand) ? obj3 : null);
						if (val != null)
						{
							string text = GetBoxSnippet(val);
							int num9 = text.LastIndexOf(';');
							if (num9 >= 0)
							{
								text = text.Remove(num9);
							}
							lStringBuilder.Append($"({text})");
						}
						else
						{
							if (val2 == null)
							{
								flag2 = true;
								break;
							}
							lStringBuilder.Append($"({val2.Operand.OperandExpr})");
						}
						if (j < ibtp.Trees.Length - 1)
						{
							lStringBuilder.Append(" OR ");
						}
					}
					if (!flag2)
					{
						GetOnlineVarRef(lStringBuilder.ToString(), ((INWLItem)ibtp).Id, out varRef2, out onlineVarRef2);
						if (onlineVarRef2 != null)
						{
							iNWLOnlineValue3 = new NWLVarRefOnlineValue(varRef2, onlineVarRef2);
						}
					}
				}
			}
			catch (Exception)
			{
				iNWLOnlineValue3 = null;
			}
			nWLBraceConnectorCell.Online = iNWLOnlineValue3;
			_onlinePredecessor = iNWLOnlineValue3;
		}
		formationOR.Output = formationOR.Elements[0].Output;
		formationOR.Input = formationOR.Elements[0].Input;
		formationAND.InvalidateBounds();
		Point output = Point.Subtract(formationOR.BoundingBox.Location, new Size(formationAND.BoundingBox.Location));
		output.Offset(formationOR.Output);
		formationAND.Output = output;
		_formationLast = formationAND;
		_sni.CellConnectedToOutBranch = nWLBraceConnectorCell;
	}

	private INWLOnlineValue GetBranchOnlineValue(IBoxTreeDemux ibtdm)
	{
		INWLOnlineValue result = null;
		if (ibtdm != null && ibtdm.Input == null)
		{
			Debug.Assert(_branches != null);
			if (_branches.TryGetValue(ibtdm.VarId, out var value))
			{
				Debug.Assert(value != null);
				result = value.Online;
			}
		}
		return result;
	}

	private bool CanInsertInput(IBoxTreeBox ibtb, int nInputIndex)
	{
		bool enByPropertyOrParam = Common.GetEnByPropertyOrParam(ibtb);
		if (enByPropertyOrParam && nInputIndex == 0)
		{
			return false;
		}
		switch (ibtb.BoxType.ToUpperInvariant().Trim())
		{
		case "AND":
		case "OR":
		case "XOR":
		case "AND_THEN":
		case "OR_ELSE":
		case "ADD":
		case "MUL":
		case "MIN":
		case "MAX":
			return true;
		case "MUX":
			if (nInputIndex > (enByPropertyOrParam ? 1 : 0))
			{
				return true;
			}
			break;
		}
		return false;
	}

	private string GetBoxSnippet(IBoxTreeBox ibtb)
	{
		if (ibtb.InputItemList.Length != 0)
		{
			IBoxTree obj = ibtb.InputItemList[0];
			IBoxTreeBox val = (IBoxTreeBox)(object)((obj is IBoxTreeBox) ? obj : null);
			if (val != null && Common.GetEnoByPropertyOrParam(val))
			{
				string text = "__ENENO";
				text = ((_stActionName == null) ? (text + ((INWLItem)val).Id) : (text + ((INWLItem)val).Id + "_" + _stActionName));
				if (Common.IsNegated(((IBoxTree)val).Flags))
				{
					return "NOT(" + text + ")";
				}
				return text;
			}
		}
		bool flag = false;
		IBoxTree[] inputItemList = ibtb.InputItemList;
		for (int i = 0; i < inputItemList.Length; i++)
		{
			if (inputItemList[i] is IBoxTreeAssign)
			{
				flag = true;
				break;
			}
		}
		string text2 = string.Empty;
		try
		{
			ISnippet6 obj2 = APEnvironment.CreateSnippetHelper();
			Debug.Assert(obj2 != null);
			obj2.SetImplObject(_implObj);
			text2 = ((ISnippet2)obj2).GetSnippet((IBoxTree)(object)ibtb, false, false, flag, true, true);
			if (flag)
			{
				IScanner val2 = ((ILanguageModelManager21)APEnvironment.LanguageModelMgr).CreateScanner(text2.Trim(), false, false, false, false);
				val2.AllowMultipleUnderlines = true;
				Debug.Assert(val2 != null);
				IParser obj3 = ((ILanguageModelManager21)APEnvironment.LanguageModelMgr).CreateParser(val2);
				Debug.Assert(obj3 != null);
				ISequenceStatement val3 = obj3.ParseStatement();
				if (val3 != null && val3.Statements.Length == 1)
				{
					IStatement val4 = val3.Statements[0];
					if (val4 is IExpressionStatement)
					{
						IExpression expr = ((IExpressionStatement)((val4 is IExpressionStatement) ? val4 : null)).Expr;
						if (expr is IAssignmentExpression)
						{
							text2 = ((IExprement)((IAssignmentExpression)((expr is IAssignmentExpression) ? expr : null)).RValue).ToString();
						}
					}
				}
			}
		}
		catch
		{
		}
		return text2;
	}

	private NWLVarRefOnlineValue SetBoxOutputMonitor(IBoxTreeBox ibtb, GfxCell cell)
	{
		//IL_002e: Unknown result type (might be due to invalid IL or missing references)
		NWLVarRefOnlineValue result = null;
		if (!(cell is IHasOnlineValue))
		{
			return null;
		}
		if (_bInOnlineView && !_bOutCommented)
		{
			string boxSnippet = GetBoxSnippet(ibtb);
			if (!string.IsNullOrEmpty(boxSnippet))
			{
				IVarRef varRef = GetVarRef(_onlineState, boxSnippet, ((INWLItem)ibtb).Id);
				IOnlineVarRef val = null;
				if (varRef != null)
				{
					val = GetOnlineVarRef(varRef);
				}
				if (val != null)
				{
					result = (NWLVarRefOnlineValue)((cell as IHasOnlineValue).Online = new NWLVarRefOnlineValue(varRef, val));
					_monitor.AddMonitorVariable(val, cell);
				}
			}
		}
		return result;
	}

	public void VisitBox(IBoxTreeBox ibtb)
	{
		//IL_004f: Unknown result type (might be due to invalid IL or missing references)
		//IL_0055: Invalid comparison between Unknown and I4
		//IL_002c: Unknown result type (might be due to invalid IL or missing references)
		//IL_07ba: Unknown result type (might be due to invalid IL or missing references)
		//IL_07c1: Invalid comparison between Unknown and I4
		//IL_0824: Unknown result type (might be due to invalid IL or missing references)
		//IL_082e: Invalid comparison between Unknown and I4
		//IL_01f6: Unknown result type (might be due to invalid IL or missing references)
		//IL_0985: Unknown result type (might be due to invalid IL or missing references)
		//IL_0362: Unknown result type (might be due to invalid IL or missing references)
		//IL_17ff: Unknown result type (might be due to invalid IL or missing references)
		//IL_1723: Unknown result type (might be due to invalid IL or missing references)
		//IL_172a: Invalid comparison between Unknown and I4
		//IL_1716: Unknown result type (might be due to invalid IL or missing references)
		//IL_1720: Invalid comparison between Unknown and I4
		//IL_1847: Unknown result type (might be due to invalid IL or missing references)
		//IL_1875: Unknown result type (might be due to invalid IL or missing references)
		//IL_1854: Unknown result type (might be due to invalid IL or missing references)
		//IL_18a9: Unknown result type (might be due to invalid IL or missing references)
		//IL_1cc6: Unknown result type (might be due to invalid IL or missing references)
		//IL_1ccd: Invalid comparison between Unknown and I4
		//IL_1cd1: Unknown result type (might be due to invalid IL or missing references)
		_bSafeFeedback = true;
		IBoxTree[] inputItemList = ibtb.InputItemList;
		_ = ibtb.Outputs.List;
		bool flag = false;
		if (_typeProvider != null)
		{
			flag = _typeProvider.Wired(ibtb, _dm, (TypeHandlingMode)2, true, _stLegacyBranches);
		}
		IOnlineVarRef val = null;
		bool bTopLevel = _bTopLevel;
		bool flag2 = (int)Common.GetOperator(ibtb.BoxType) > 0;
		_bLeftAlignSetPacked = false;
		int num = -1;
		for (int i = 0; i < inputItemList.Length; i++)
		{
			if (inputItemList[i] is IBoxTreeDemux && ((IBoxTreeDemux)/*isinst with value type is only supported in some contexts*/).Input == null)
			{
				num = i;
				break;
			}
		}
		INWLOnlineValue iNWLOnlineValue;
		if (num > -1 && _bInOnlineView && !_bOutCommented)
		{
			IBoxTree obj = inputItemList[num];
			IBoxTreeDemux ibtdm = (IBoxTreeDemux)(object)((obj is IBoxTreeDemux) ? obj : null);
			INWLOnlineValue branchOnlineValue = GetBranchOnlineValue(ibtdm);
			iNWLOnlineValue = (_onlinePredecessor = branchOnlineValue);
		}
		else
		{
			iNWLOnlineValue = _onlinePredecessor;
		}
		bool bInLadder = _bInLadder;
		bool bInsideOrBrace = _bInsideOrBrace;
		bool bFirstAnd = _bFirstAnd;
		bool bMayBeConnectedToParallelBranch = _bMayBeConnectedToParallelBranch;
		if (flag && num > -1 && ibtb.BoxType.ToUpperInvariant().Trim() == "OR")
		{
			flag = false;
		}
		if (flag)
		{
			if (ibtb.BoxType.ToUpperInvariant().Trim() == "AND")
			{
				int num2 = 0;
				if (_CurrentLocation.Y > 0)
				{
					for (int j = 0; j < inputItemList.Length; j++)
					{
						IBoxTree obj2 = ibtb.InputItemList[j];
						IBoxTreeOperand val2 = (IBoxTreeOperand)(object)((obj2 is IBoxTreeOperand) ? obj2 : null);
						if (val2 != null)
						{
							int nDeltaAutoSizeHeight = 0;
							DryCreateOperandCell(val2.Operand, StringAlignment.Center, out nDeltaAutoSizeHeight);
							num2 = Math.Max(num2, nDeltaAutoSizeHeight);
							continue;
						}
						num2 = 0;
						break;
					}
				}
				_CurrentLocation.Y += ((num2 > 0) ? (num2 + 3) : 0);
				Rectangle rectangle = Rectangle.Empty;
				Point currentLocation = _CurrentLocation;
				CellSet cellSet = null;
				int count = _containerCell.Cells.Count;
				int num3 = -1;
				if (!_bInLadder && _typeProvider.IsPureLadder(inputItemList[0], _dm, (TypeHandlingMode)2, false, _stLegacyBranches))
				{
					cellSet = new CellSet();
					_sni.Alignments.Left.Add(cellSet);
					cellSet.iStartIndex = _containerCell.Cells.Count;
					cellSet.yConnect = _CurrentLocation.Y + _iHeight2 - 2;
				}
				num3 = _sni.Alignments.Left.Count;
				FormationAND formationAND = new FormationAND();
				_ = _inLeftSideCell;
				_ = _inRightSideCell;
				INeighborCells leftNeighbor = null;
				INeighborCells inLeftSideCell = null;
				for (int k = 0; k < inputItemList.Length; k++)
				{
					int count2 = _containerCell.Cells.Count;
					_bFirstAnd = k == 0 && (!_bInLadder || _bFirstAnd);
					_bInLadder = true;
					_bTopLevel = false;
					if (k == inputItemList.Length - 1)
					{
						_sni._yOutLevel = -1;
					}
					_bAllowOperandSplitting = Common.BranchHelper.Value.ConnectedToSourceDemuxMayBeIndirect(((INWLItem)ibtb).Id) && inputItemList[k].IsOperand();
					_bCreateLocalPowerRail = k != num && !_bInitialSubnetwork && _bFirstAnd && !_bInsideOrBrace && !_bInParallelBranch;
					_bMayBeConnectedToParallelBranch = bMayBeConnectedToParallelBranch && k == 0;
					_bAdjustYCoordinate = (inputItemList[k] is IBoxTreeBox && ((IBoxTreeBox)inputItemList[k]).BoxType == "OR") || (k == 0 && _bAdjustYCoordinate && num2 == 0);
					inputItemList[k].Visit((IBoxTreeVisitor)(object)this);
					if (_bAdjustYCoordinate)
					{
						currentLocation.Y = _CurrentLocation.Y;
					}
					_bAdjustYCoordinate = false;
					Common.BranchHelper.Value.SetConnectedToSourceDemuxMayBeIndirect(((INWLItem)ibtb).Id, _bConnectedToSourceDemux);
					formationAND.AddElement(_formationLast);
					if (k == 0)
					{
						inLeftSideCell = _inLeftSideCell;
					}
					if (k > 0)
					{
						SetMutualHorizontalNeighborLinks(leftNeighbor, _inLeftSideCell);
					}
					_ = _inLeftSideCell;
					leftNeighbor = _inRightSideCell;
					if (k == inputItemList.Length - 1)
					{
						for (int l = count; l < count2; l++)
						{
							GfxCell gfxCell = _containerCell.Cells[l];
							gfxCell.Location = new Point(gfxCell.Location.X - _rect.Width, gfxCell.Location.Y);
						}
						for (int m = num3; m < _sni.Alignments.Left.Count; m++)
						{
							_sni.Alignments.Left[m].r.Offset(-_rect.Width, 0);
						}
					}
					else if (k != 0)
					{
						for (int n = count; n < count2; n++)
						{
							GfxCell gfxCell2 = _containerCell.Cells[n];
							gfxCell2.Location = new Point(gfxCell2.Location.X - _rect.Width, gfxCell2.Location.Y);
						}
						for (int num4 = num3; num4 < _sni.Alignments.Left.Count; num4++)
						{
							_sni.Alignments.Left[num4].r.Offset(-_rect.Width, 0);
						}
					}
					if (k == num)
					{
						continue;
					}
					if (rectangle.IsEmpty)
					{
						rectangle = _rect;
						continue;
					}
					rectangle.Width += _rect.Width;
					rectangle.X -= _rect.Width;
					if (_rect.Height > rectangle.Height)
					{
						rectangle.Height = _rect.Height;
					}
				}
				_bConnectedToSourceDemux = Common.BranchHelper.Value.ConnectedToSourceDemuxMayBeIndirect(((INWLItem)ibtb).Id);
				_bAllowOperandSplitting = false;
				if (cellSet != null)
				{
					cellSet.iEndIndex = _containerCell.Cells.Count;
					cellSet.r = rectangle;
					_bLeftAlignSetPacked = true;
				}
				_inLeftSideCell = inLeftSideCell;
				formationAND.Input = formationAND.Elements[0].Input;
				Point output = formationAND.Elements[formationAND.Elements.Length - 1].Output;
				formationAND.InvalidateBounds();
				Point output2 = Point.Subtract(formationAND.Elements[formationAND.Elements.Length - 1].BoundingBox.Location, new Size(formationAND.BoundingBox.Location));
				output2.Offset(output);
				formationAND.Output = output2;
				formationAND.Online = (formationAND.Elements[formationAND.Elements.Length - 1] as AbstractFormation).Online;
				_formationLast = formationAND;
				_CurrentLocation = currentLocation;
				_rect = rectangle;
			}
			else if (ibtb.BoxType.ToUpperInvariant().Trim() == "OR")
			{
				Rectangle rectangle2 = Rectangle.Empty;
				Point currentLocation2 = _CurrentLocation;
				NWLConnectionCell[] array = new NWLConnectionCell[inputItemList.Length];
				int[] array2 = new int[inputItemList.Length];
				int[] array3 = new int[inputItemList.Length];
				int[] array4 = new int[inputItemList.Length];
				CellSet cellSet2 = null;
				NWLBraceConnectorCell nWLBraceConnectorCell = new NWLBraceConnectorCell(((INWLItem)ibtb).Id, bInput: true);
				NWLBraceConnectorCell nWLBraceConnectorCell2 = new NWLBraceConnectorCell(((INWLItem)ibtb).Id, bInput: false);
				bool flag3 = false;
				if (_ibt is IBoxTreeBox && (int)((IBoxTreeBox)/*isinst with value type is only supported in some contexts*/).CallType == 127 && _bInLadder)
				{
					IBoxTree ibt = _ibt;
					IBoxTreeBox val3 = (IBoxTreeBox)(object)((ibt is IBoxTreeBox) ? ibt : null);
					IBoxTree obj3 = val3.InputItemList[val3.InputItemList.Length - 1];
					IBoxTreeBox val4 = (IBoxTreeBox)(object)((obj3 is IBoxTreeBox) ? obj3 : null);
					flag3 = val4 != null && ((INWLItem)val4).Id == ((INWLItem)ibtb).Id;
				}
				else
				{
					flag3 = _ibt is IBoxTreeBox && (int)((IBoxTreeBox)/*isinst with value type is only supported in some contexts*/).CallType == 129 && ((INWLItem)_ibt).Id == ((INWLItem)ibtb).Id;
				}
				if (!_bInLadder)
				{
					cellSet2 = new CellSet();
					cellSet2.iStartIndex = _containerCell.Cells.Count;
					cellSet2.yConnect = _CurrentLocation.Y + _iHeight2 - 2;
				}
				int[] array5 = new int[inputItemList.Length];
				int[] array6 = new int[inputItemList.Length];
				NWLCalculatedOnlineValue nWLCalculatedOnlineValue = null;
				if (_bInOnlineView && !_bOutCommented)
				{
					nWLCalculatedOnlineValue = new NWLCalculatedOnlineValue(inputItemList.Length, "OR", ((INWLItem)ibtb).Id, _ovTable, _bFlowControlEnabled);
				}
				FormationOR formationOR = new FormationOR();
				_bInsideOrBrace = true;
				_ = _inLeftSideCell;
				_ = _inRightSideCell;
				_inCellLeftOrBrace = nWLBraceConnectorCell;
				int yOutLevel = -1;
				for (int num5 = 0; num5 < inputItemList.Length; num5++)
				{
					_onlinePredecessor = iNWLOnlineValue;
					array5[num5] = _sni.Alignments.Left.Count;
					bool bNoBoxDrop = _bNoBoxDrop;
					_bInLadder = true;
					_bNoBoxDrop = _bNoBoxDrop || !_bFirstAnd;
					array2[num5] = _containerCell.Cells.Count;
					_bTopLevel = false;
					bool flag4 = false;
					if (inputItemList[num5].IsOperand())
					{
						IBoxTree obj4 = inputItemList[num5];
						IOperand operand = ((IBoxTreeOperand)((obj4 is IBoxTreeOperand) ? obj4 : null)).Operand;
						flag4 = (int)_dm == 0 && (operand.Type == "BOOL" || operand.Type == "SAFEBOOL");
					}
					_inCellLeftOrBrace = nWLBraceConnectorCell;
					_inLeftSideCell = nWLBraceConnectorCell;
					_inRightSideCell = nWLBraceConnectorCell2;
					if (num5 == 0)
					{
						_bFirstParallelBranch = true;
						_sni._yOutLevel = -1;
					}
					else
					{
						_bFirstParallelBranch = false;
					}
					_bCreateLocalPowerRail = flag4 && !_bInitialSubnetwork && num == -1 && _bFirstAnd && !_bInParallelBranch;
					_bAdjustYCoordinate = (num5 > 0 && !(inputItemList[num5] is IBoxTreeOperand)) || num5 > 0;
					inputItemList[num5].Visit((IBoxTreeVisitor)(object)this);
					_bAdjustYCoordinate = false;
					Common.BranchHelper.Value.SetConnectedToSourceDemuxMayBeIndirect(((INWLItem)ibtb).Id, _bConnectedToSourceDemux);
					if (_onlinePredecessor != null && nWLCalculatedOnlineValue != null)
					{
						_onlinePredecessor.WiredOr = nWLCalculatedOnlineValue;
						nWLCalculatedOnlineValue.SetInput(num5, _onlinePredecessor);
					}
					array3[num5] = _containerCell.Cells.Count;
					_bNoBoxDrop = bNoBoxDrop;
					array6[num5] = _sni.Alignments.Left.Count;
					formationOR.AddElement(_formationLast);
					array[num5] = new NWLConnectionCell();
					array[num5].Location = new Point(111, _CurrentLocation.Y + _iHeight2 - 2);
					array[num5].Height = 0;
					array[num5].Attributes = Attrs.Connector;
					array[num5].Online = nWLCalculatedOnlineValue;
					_CurrentLocation.Y += _rect.Height;
					array4[num5] = _rect.Width;
					rectangle2 = ((!rectangle2.IsEmpty) ? Rectangle.Union(rectangle2, _rect) : _rect);
					if (num5 == 0)
					{
						yOutLevel = _sni._yOutLevel;
					}
					if (num5 == 0)
					{
						nWLBraceConnectorCell2.LeftCell = _inRightSideCell as GfxCell;
					}
					_inRightSideCell.RightCell = nWLBraceConnectorCell2;
				}
				_bInsideOrBrace = false;
				_inLeftSideCell = nWLBraceConnectorCell;
				_inRightSideCell = nWLBraceConnectorCell2;
				_sni._yOutLevel = yOutLevel;
				Formation parentFormation = (Formation)(formationOR.Auxiliary = new Formation());
				Formation formation3 = (Formation)(formationOR.Strings = new Formation());
				for (int num6 = 0; num6 < inputItemList.Length; num6++)
				{
					int num7 = rectangle2.Width - array4[num6];
					array[num6].Width = num7;
					array[num6].Location = new Point(rectangle2.Right - num7, array[num6].Location.Y);
					if (num7 > 0)
					{
						for (int num8 = array2[num6]; num8 < array3[num6]; num8++)
						{
							GfxCell gfxCell3 = _containerCell.Cells[num8];
							gfxCell3.Location = new Point(gfxCell3.Location.X - num7, gfxCell3.Location.Y);
						}
						for (int num9 = array5[num6]; num9 < array6[num6]; num9++)
						{
							CellSet cellSet3 = _sni.Alignments.Left[num9];
							Debug.Assert(cellSet3 != null);
							cellSet3.r.Offset(array4[num6] - rectangle2.Width, 0);
						}
						AddCell(array[num6], _containerCell, formation3);
					}
					else
					{
						formation3.AddElement(null);
					}
				}
				_bConnectedToSourceDemux = Common.BranchHelper.Value.ConnectedToSourceDemuxMayBeIndirect(((INWLItem)ibtb).Id);
				nWLBraceConnectorCell.Tag = NWLElementPosition.Combine(((INWLItem)ibtb).Id, 140737488355328L);
				nWLBraceConnectorCell.Location = new Point(currentLocation2.X - rectangle2.Width - _iConnectorWidth / 2, currentLocation2.Y + _iHeight2 - 2 + _iMainBoxOutputConnectionOffset);
				nWLBraceConnectorCell.Width = _iConnectorWidth;
				nWLBraceConnectorCell.Height = _CurrentLocation.Y - _rect.Height - currentLocation2.Y;
				nWLBraceConnectorCell.Attributes = Attrs.Connector;
				nWLBraceConnectorCell.Online = iNWLOnlineValue;
				AddCell(nWLBraceConnectorCell, _containerCell, parentFormation);
				nWLBraceConnectorCell2.Tag = NWLElementPosition.Combine(((INWLItem)ibtb).Id, 158329674399744L);
				nWLBraceConnectorCell2.Location = new Point(currentLocation2.X - _iConnectorWidth / 2, currentLocation2.Y + _iHeight2 - 2 + _iMainBoxOutputConnectionOffset);
				nWLBraceConnectorCell2.Width = _iConnectorWidth;
				nWLBraceConnectorCell2.Height = _CurrentLocation.Y - _rect.Height - currentLocation2.Y;
				nWLBraceConnectorCell2.Attributes = Attrs.Connector;
				nWLBraceConnectorCell2.Online = nWLCalculatedOnlineValue;
				AddCell(nWLBraceConnectorCell2, _containerCell, parentFormation);
				if (!_bInsideOrBrace)
				{
					nWLBraceConnectorCell2.Accepts = Accepts.Box | Accepts.Branch;
				}
				if (flag3)
				{
					nWLBraceConnectorCell2.AcceptsAssignment = true;
					if (_containerCell is NWLNetworkCell && (_containerCell as NWLNetworkCell).NavigationLastCell == null)
					{
						(_containerCell as NWLNetworkCell).NavigationLastCell = nWLBraceConnectorCell2;
					}
				}
				_sni.CellConnectedToOutBranch = nWLBraceConnectorCell2;
				formationOR.InvalidateBounds();
				formationOR.Online = nWLCalculatedOnlineValue;
				_onlinePredecessor = nWLCalculatedOnlineValue;
				_CurrentLocation = currentLocation2;
				rectangle2.Height += _iVariableOperandHeight;
				_rect = rectangle2;
				formationOR.Input = formationOR.Elements[0].Input;
				formationOR.Output = new Point(rectangle2.Width, formationOR.Elements[0].Output.Y);
				_formationLast = formationOR;
				if (cellSet2 != null)
				{
					cellSet2.iEndIndex = _containerCell.Cells.Count;
					cellSet2.r = rectangle2;
					_sni.Alignments.Left.Add(cellSet2);
					_bLeftAlignSetPacked = true;
				}
			}
			_bBoolean = true;
		}
		else
		{
			bool enByPropertyOrParam = Common.GetEnByPropertyOrParam(ibtb);
			bool enoByPropertyOrParam = Common.GetEnoByPropertyOrParam(ibtb);
			bool flag5 = _adapter.PaintBoxSafe(ibtb);
			BoxPinGroups boxPinGroups;
			PrimaryPinGroup primaryPinGroup;
			if (_pinGroupsOfObject != null)
			{
				boxPinGroups = _pinGroupsOfObject[((INWLItem)ibtb).Id];
				primaryPinGroup = boxPinGroups.PrimaryPinGroup;
			}
			else
			{
				primaryPinGroup = Common.CreateMainPinGroup(ibtb);
				boxPinGroups = new BoxPinGroups(primaryPinGroup);
			}
			bool flag6 = ibtb.Instance != null && ibtb.Instance.OperandExpr != null;
			BoxTypeTextCellContext boxTypeTextCellContext = null;
			BoxInstanceTextCellContext boxInstanceTextCellContext = null;
			if (_contexts != null)
			{
				boxTypeTextCellContext = _contexts.Create(ContextType.BoxType) as BoxTypeTextCellContext;
				boxTypeTextCellContext.FunctionBlockOnly = flag6 && ibtb.Instance.OperandExpr != "???";
				boxInstanceTextCellContext = _contexts.Create(ContextType.BoxInstance) as BoxInstanceTextCellContext;
				if (flag6)
				{
					IScanner val5 = ((ILanguageModelManager21)APEnvironment.LanguageModelMgr).CreateScanner(ibtb.BoxType, false, false, false, false);
					ICompiledType filteredBoxType = ((ILanguageModelManager21)APEnvironment.LanguageModelMgr).CreateParser(val5).ParseTypeDeclaration();
					boxInstanceTextCellContext.FilteredBoxType = filteredBoxType;
				}
			}
			NWLMonitoringTextCell nWLMonitoringTextCell = null;
			Point currentLocation3 = _CurrentLocation;
			NWLBoxCell nWLBoxCell = new NWLBoxCell(((INWLItem)ibtb).Id);
			nWLBoxCell.Tag = NWLElementPosition.Combine(((INWLItem)ibtb).Id, 105553116266496L);
			if (flag5)
			{
				nWLBoxCell.Attributes = Attrs.SafeBox;
			}
			else
			{
				nWLBoxCell.Attributes = Attrs.Box;
			}
			if (Options.Singleton.ShowBoxIcon && ibtb is IBoxTreeBox3)
			{
				nWLBoxCell.Image = ((IBoxTreeBox3)((ibtb is IBoxTreeBox3) ? ibtb : null)).Image;
			}
			if (_bInOnlineView && !_bOutCommented)
			{
				nWLBoxCell.Online = new NWLConstantOnlineValue(1u);
			}
			if (_ehHelper.DoubleClickHandler != null)
			{
				nWLBoxCell.DoubleClick += _ehHelper.DoubleClickHandler;
			}
			Atom atom = new Atom();
			AddCell(nWLBoxCell, _containerCell, atom, (INWLItem)(object)ibtb);
			Cluster cluster = new Cluster();
			cluster.Main = atom;
			Formation clusterStrings = (Formation)(cluster.Strings = new Formation());
			int extensible;
			switch (ibtb.BoxType.ToUpperInvariant().Trim())
			{
			default:
				extensible = (_adapter.ContainsExtensibleInputs(ibtb) ? 1 : 0);
				break;
			case "AND":
			case "&":
			case "OR":
			case "|":
			case "XOR":
			case "AND_THEN":
			case "OR_ELSE":
			case "ADD":
			case "+":
			case "MUL":
			case "*":
			case "MIN":
			case "MAX":
			case "MUX":
				extensible = 1;
				break;
			}
			nWLBoxCell.Extensible = (byte)extensible != 0;
			IModification2 val6 = (IModification2)(object)((ibtb is IModification2) ? ibtb : null);
			if (((IModification)val6).Added)
			{
				nWLBoxCell.Added = true;
			}
			else if (((IModification)val6).Deleted)
			{
				nWLBoxCell.Deleted = true;
			}
			else if (((IModification)val6).Changed)
			{
				nWLBoxCell.Changed = true;
			}
			else if (((IModification)val6).Accepted)
			{
				nWLBoxCell.Accepted = true;
			}
			nWLBoxCell.Changed = ((IModification)val6).Changed;
			nWLBoxCell.Inserted = val6.Inserted;
			nWLBoxCell.AllowParallelBranch = true;
			for (int num10 = 1; num10 < inputItemList.Length; num10++)
			{
				if (!inputItemList[num10].IsOperand())
				{
					nWLBoxCell.AllowParallelBranch = false;
				}
			}
			if (!flag2)
			{
				nWLBoxCell.CanUpdate = true;
			}
			NWLTextCell nWLTextCell = new NWLTextCell();
			if (boxTypeTextCellContext != null)
			{
				nWLTextCell.SetContext(boxTypeTextCellContext);
			}
			nWLTextCell.Text = ibtb.BoxType;
			nWLTextCell.Bounds = new Rectangle(2, 2, _iNetworkLabelWidth, _iHeight - 2);
			nWLTextCell.Editable = !_bInOnlineView && !_bReadOnly;
			nWLTextCell.TextChanged += _ehHelper.TextChangedHandler;
			nWLTextCell.Tag = NWLElementPosition.Combine(((INWLItem)ibtb).Id, 0L);
			nWLTextCell.Attributes = Attrs.BoxType;
			AddCell(nWLTextCell, nWLBoxCell, null);
			GfxCell gfxCell4 = null;
			bool flag7 = false;
			if (flag6)
			{
				gfxCell4 = CreateOperandCell(ibtb.Instance, StringAlignment.Center, bNegation: false, null, null, bInOut: false, boxInstanceTextCellContext, atom, bSourceIsSafe: false, out var _, out var _);
			}
			else if (_inLeftSideCell is NWLTextCell && ((NWLTextCell)_inLeftSideCell).IsInstanceTextCell)
			{
				flag7 = true;
			}
			if (!flag7)
			{
				SetMutualVerticalNeighborLinks(nWLTextCell, _inLeftSideCell);
			}
			SetMutualVerticalNeighborLinks(nWLBoxCell, nWLTextCell);
			foreach (IPinGroup allPinGroup in boxPinGroups.AllPinGroups)
			{
				CreateGroupCells(allPinGroup, ibtb, atom);
			}
			int totalHeight = primaryPinGroup.TotalHeight;
			int num11 = _metrics.StandardHeight;
			int num12 = _iNetworkLabelWidth;
			int num13 = (totalHeight - 1) * _iVariableOperandHeight + 2 * _iHeight;
			if (gfxCell4 != null)
			{
				num12 = Math.Max(num12, gfxCell4.Width + _iHeight);
			}
			if (nWLBoxCell.Image != null)
			{
				num11 = (_metrics.StandardHeight - _metrics.StandardHeight / 9) * 2;
				num12 = Math.Max(num12, Math.Max(primaryPinGroup.InputNameCellsWidth, primaryPinGroup.OutputNameCellsWidth) * 2 + num11);
				num13 = Math.Max(num13, num11 + _metrics.StandardHeight);
				int x = num12 / 2 - num11 / 2;
				nWLBoxCell.ImageLocation = new Rectangle(x, _iHeight, num11, num11);
			}
			int num14 = primaryPinGroup.OutputItemsCellsWidth;
			int num15 = 0;
			int num16 = 0;
			foreach (IPinGroup namedPinGroup2 in boxPinGroups.NamedPinGroups)
			{
				int val7 = 0;
				int num17 = 0;
				NamedPinGroup namedPinGroup = namedPinGroup2 as NamedPinGroup;
				Debug.Assert(namedPinGroup != null);
				if (namedPinGroup2.State == GroupState.Expanded)
				{
					val7 = namedPinGroup.InputNameCellsWidth + namedPinGroup.OutputNameCellsWidth + _iHeight2;
					val7 = Math.Max(val7, namedPinGroup.PinGroupCell.GroupNameTextCell.Width + _iHeight2);
					num17 = (namedPinGroup2.TotalHeight - 1) * _iVariableOperandHeight + 2 * _iHeight;
					num14 = Math.Max(num14, namedPinGroup.OutputItemsCellsWidth);
				}
				else if (namedPinGroup2.State == GroupState.Collapsed)
				{
					val7 = namedPinGroup.PinGroupCell.GroupNameTextCell.Width + _iHeight2;
					num17 = _iHeight;
				}
				num15 = Math.Max(num15, val7);
				num16 += num17;
			}
			num12 = Math.Max(num12, primaryPinGroup.InputNameCellsWidth + primaryPinGroup.OutputNameCellsWidth + num11);
			num12 = Math.Max(num12, _metrics.GetSize(nWLTextCell).Width + num11);
			num12 = Math.Max(num12, num15);
			num13 += num16;
			num13 = Math.Max(2 * _iHeight, num13);
			int num18 = num14;
			num18 += _iConnectorWidth;
			int num19 = 0;
			string text = null;
			if (_bInOnlineView && !_bOutCommented && !enByPropertyOrParam && ((flag2 && (int)ibtb.CallType != 153) || (int)ibtb.CallType == 87))
			{
				text = GetBoxSnippet(ibtb);
				nWLMonitoringTextCell = GetMonitoringTextCell(text, StringAlignment.Near, bNegation: false, bContactOrCoil: false, bPreparable: false, ((INWLItem)ibtb).Id);
				if (nWLMonitoringTextCell != null && nWLMonitoringTextCell.Online != null)
				{
					if (nWLMonitoringTextCell.Online.Type != 0)
					{
						AddCell(nWLMonitoringTextCell, _containerCell, atom);
						num19 = nWLMonitoringTextCell.Width;
						nWLMonitoringTextCell.Location = new Point(_CurrentLocation.X - nWLMonitoringTextCell.Width, _CurrentLocation.Y);
					}
					nWLMonitoringTextCell.Register(_monitor);
				}
			}
			num18 += num19;
			_CurrentLocation.X -= num18;
			NWLSTSnippetCell nWLSTSnippetCell = null;
			if (_adapter.IsIBoxTreeBox8(ibtb) && _adapter.ProvidesSTSnippet(ibtb))
			{
				nWLSTSnippetCell = new NWLSTSnippetCell(_guidObject, ((IBoxTreeBox7)ibtb).STSnippet.Snippet, (((IEmbeddedObject)_implObj).OwnerObject != null) ? ((IEmbeddedObject)_implObj).OwnerObject.UniqueIdGenerator : null);
				nWLSTSnippetCell.Location = new Point(2, 35);
				nWLSTSnippetCell.Text = ((((IBoxTreeBox7)ibtb).STSnippet != null && string.IsNullOrEmpty(((IBoxTreeBox7)ibtb).STSnippet.Snippet.TextDocument.Text)) ? Strings.NWLStSnippetCellDefaultText : ((IBoxTreeBox7)ibtb).STSnippet.Snippet.TextDocument.Text);
				nWLSTSnippetCell.Attributes = Attrs.STSnippet;
				nWLSTSnippetCell.Tag = ((INWLItem)((IBoxTreeBox7)ibtb).STSnippet).Id;
				nWLSTSnippetCell.Editable = true;
				nWLSTSnippetCell.TextChanged += _ehHelper.TextChangedHandler;
				Size size = (nWLSTSnippetCell.Size = nWLSTSnippetCell.GetPreferredSize(nWLBoxCell.Control.CreateGraphics()));
				num13 += size.Height + 20;
				if (size.Width > num12)
				{
					num12 += size.Width + 3 - num12;
				}
				else
				{
					nWLSTSnippetCell.Size = new Size(num12 - 3, size.Height);
				}
				AddCell(nWLSTSnippetCell, nWLBoxCell, null);
			}
			nWLBoxCell.Location = new Point(_CurrentLocation.X - num12, _CurrentLocation.Y - _iHeight);
			nWLBoxCell.Size = new Size(num12, num13);
			if (gfxCell4 != null)
			{
				gfxCell4.Location = new Point((nWLBoxCell.Bounds.Left + nWLBoxCell.Bounds.Right - gfxCell4.Width) / 2, nWLBoxCell.Bounds.Top - gfxCell4.Height - 3);
			}
			nWLTextCell.Width = nWLBoxCell.Width - 3;
			int num20 = 0;
			int num21 = 0;
			PaintPinGroup(primaryPinGroup, ibtb, enByPropertyOrParam, enoByPropertyOrParam, flag2, nWLBoxCell, nWLMonitoringTextCell, cluster, atom, clusterStrings, gfxCell4, bTopLevel, Common.BranchHelper.Value.ConnectedToSourceDemuxMayBeIndirect(((INWLItem)ibtb).Id), nWLTextCell, iNWLOnlineValue, flag5, num18, num20, currentLocation3);
			num20 += primaryPinGroup.BoundingBoxOverall.Height + _iHeight2;
			num21 = _iMainBoxOutputConnectionOffset;
			nWLBoxCell.Height = primaryPinGroup.BoundingBoxOverall.Height + _iHeight + _iHeight2;
			if (nWLSTSnippetCell != null)
			{
				nWLBoxCell.Height += nWLSTSnippetCell.Height;
			}
			foreach (IPinGroup namedPinGroup3 in boxPinGroups.NamedPinGroups)
			{
				PaintPinGroup(namedPinGroup3, ibtb, enByPropertyOrParam, enoByPropertyOrParam, flag2, nWLBoxCell, nWLMonitoringTextCell, cluster, atom, clusterStrings, gfxCell4, bTopLevel, Common.BranchHelper.Value.ConnectedToSourceDemuxMayBeIndirect(((INWLItem)ibtb).Id), nWLTextCell, iNWLOnlineValue, flag5, num18, num20, currentLocation3);
				Rectangle boundingBoxOverall = namedPinGroup3.BoundingBoxOverall;
				nWLBoxCell.Height += boundingBoxOverall.Height;
				num20 += boundingBoxOverall.Height;
				num21 = Math.Max(num21, _iMainBoxOutputConnectionOffset);
				int num22 = _rect.Height - 2 * boundingBoxOverall.Height;
				if (num22 > 0)
				{
					_CurrentLocation.Offset(0, num22);
				}
			}
			_iMainBoxOutputConnectionOffset = num21;
			if (enoByPropertyOrParam)
			{
				val = SetENMonitor(ibtb, primaryPinGroup.InputPins[0].NameCell);
				if (val != null)
				{
					_monitor.AddMonitorEnVariable(val, primaryPinGroup.InputPins[0].NameCell);
				}
			}
			if (_rect.Height < nWLBoxCell.Height)
			{
				_rect = Rectangle.Union(_rect, nWLBoxCell.Bounds);
				if (Options.Singleton.DisplayStraightConnections)
				{
					_rect.Height -= _iHeight;
				}
				else if (cluster.BoundingBox.Height < nWLBoxCell.Bounds.Height)
				{
					_rect.Height += _iHeight;
				}
				else
				{
					_rect.Height += ((!Options.Singleton.FixedSizeOperand) ? (Common.AreCommentsVisible ? _iVariableOperandHeight : _iHeight) : 0);
				}
			}
			SetVerticalNeighborLinksForBoxConnectors(boxPinGroups);
			OutputPin mainOutput = boxPinGroups.MainOutput;
			if (mainOutput != null)
			{
				_inRightSideCell = mainOutput.ConnectorCell;
			}
			_formationLast = cluster;
			_CurrentLocation = currentLocation3;
			if (_ibt == ibtb && ibtb.InputItemList.Count() == 0 && _bFlowControlEnabled && (int)ibtb.CallType == 60)
			{
				try
				{
					IVarRef varRef = GetVarRef(_onlineState, _adapter.GetNeutralString(ibtb, ibtb.BoxType), ((INWLItem)ibtb).Id);
					if (varRef != null)
					{
						IOnlineVarRef onlineVarRef = GetOnlineVarRef(varRef);
						NWLMonitoringTextCell nWLMonitoringTextCell2 = new NWLMonitoringTextCell(new NWLVarRefOnlineValue(varRef, onlineVarRef));
						nWLMonitoringTextCell2.Bounds = Rectangle.Empty;
						nWLMonitoringTextCell2.LocalVisible = false;
						nWLMonitoringTextCell2.Register(_monitor);
						AddCell(nWLMonitoringTextCell2, _containerCell, null);
					}
				}
				catch
				{
				}
			}
		}
		_bFirstAnd = bFirstAnd;
		_bInsideOrBrace = bInsideOrBrace;
		_bInLadder = bInLadder;
	}

	private void CreateGroupCells(IPinGroup pinGroup, IBoxTreeBox ibtb, Atom atomBox)
	{
		//IL_00df: Unknown result type (might be due to invalid IL or missing references)
		//IL_033a: Unknown result type (might be due to invalid IL or missing references)
		//IL_0340: Invalid comparison between Unknown and I4
		if (pinGroup.AllPins == null)
		{
			return;
		}
		if (pinGroup.State == GroupState.Expanded)
		{
			AbstractPin[] allPins = pinGroup.AllPins;
			foreach (AbstractPin abstractPin in allPins)
			{
				bool input = abstractPin.Input;
				int index = abstractPin.Index;
				AbstractNWLTextCell abstractNWLTextCell = new NWLUnselectableTextCell();
				abstractNWLTextCell.Attributes = Attrs.Operand;
				if (Common.IsSafeType(abstractPin.Type))
				{
					abstractNWLTextCell.Attributes = Attrs.SafeOperand;
				}
				abstractNWLTextCell.Text = abstractPin.Name;
				abstractNWLTextCell.Tag = abstractPin.Hint;
				Size size = _metrics.GetSize(abstractNWLTextCell);
				size.Height = Math.Max(size.Height, _iHeight - 3);
				abstractNWLTextCell.Size = size;
				abstractNWLTextCell.Editable = false;
				abstractNWLTextCell.Alignment = ((!input) ? StringAlignment.Far : StringAlignment.Near);
				abstractPin.NameCell = abstractNWLTextCell;
				if (input && ibtb is IBoxTreeBox6 && _adapter.FlagExtensible((IFlags)(object)((IBoxTreeBox6)ibtb).InputFlags[index]))
				{
					((NWLUnselectableTextCell)abstractNWLTextCell).Extensible = true;
				}
				NWLBoxConnectorCell nWLBoxConnectorCell = new NWLBoxConnectorCell(((INWLItem)ibtb).Id, input, index);
				nWLBoxConnectorCell.Width = _iConnectorWidth;
				nWLBoxConnectorCell.Height = _iConnectorHeight;
				abstractPin.ConnectorCell = nWLBoxConnectorCell;
				if (!(abstractPin is OutputPin { OutputOperand: var val } outputPin))
				{
					continue;
				}
				if (val != null || (_bTopLevel && _bInOnlineView))
				{
					if (val == null && _bTopLevel)
					{
						val = APEnvironment.CreateOperand();
						val.OperandExpr = "";
						((INWLItem)val).Id = ((INWLItem)ibtb).Id;
					}
					if (FindByName(val.OperandExpr) != null)
					{
						outputPin.OutputCell = null;
					}
					else
					{
						VariableTextCellContext context = null;
						if (_contexts != null)
						{
							context = _contexts.Create(ContextType.Variable) as VariableTextCellContext;
						}
						string boxComponent = GetBoxComponent(ibtb, abstractPin.Name);
						bool flag = false;
						flag = ((val != null) ? Common.IsNegated(val.Flags) : (Common.IsNegated(((IBoxTree)ibtb).Flags) && _bNewSemantics));
						bool bSourceIsSafe = Common.IsSafeType(outputPin.Type);
						outputPin.OutputCell = CreateOperandCell(val, StringAlignment.Near, flag, null, boxComponent, bInOut: true, context, atomBox, bSourceIsSafe, out var _, out var _, NWLElementPosition.Combine(((INWLItem)val).Id, 246290604621824L));
						if (outputPin.OutputCell != null)
						{
							SetMutualHorizontalNeighborLinks(nWLBoxConnectorCell, _inLeftSideCell);
						}
					}
				}
				if (val != null)
				{
					nWLBoxConnectorCell.Tag = NWLElementPosition.Combine(((INWLItem)val).Id, 52776558133248L);
				}
				else
				{
					nWLBoxConnectorCell.Tag = NWLElementPosition.Combine(((INWLItem)ibtb).Id, 35184372088832L);
				}
				if (val != null && _adapter.GetItemSafe((INWLItem)(object)val))
				{
					nWLBoxConnectorCell.Attributes = Attrs.SafeConnector;
				}
				else
				{
					nWLBoxConnectorCell.Attributes = Attrs.Connector;
				}
				if (val != null && !string.IsNullOrEmpty(val.OperandExpr))
				{
					if (Common.IsBoolean(val))
					{
						nWLBoxConnectorCell.Boolean = true;
					}
					continue;
				}
				if (outputPin.Type.Equals("BOOL", StringComparison.OrdinalIgnoreCase))
				{
					nWLBoxConnectorCell.Boolean = true;
				}
				if (ibtb.BoxType == "???" && (int)_dm == 1)
				{
					nWLBoxConnectorCell.Boolean = false;
				}
			}
		}
		if (pinGroup is NamedPinGroup)
		{
			NWLPinGroupNameTextCell nWLPinGroupNameTextCell = new NWLPinGroupNameTextCell(pinGroup.Name, pinGroup.State);
			nWLPinGroupNameTextCell.Editable = false;
			nWLPinGroupNameTextCell.Attributes = Attrs.PinGroupName;
			nWLPinGroupNameTextCell.Alignment = StringAlignment.Center;
			nWLPinGroupNameTextCell.Size = nWLPinGroupNameTextCell.GetPreferredSize(_metrics.Graphics);
			NWLPinGroupCell nWLPinGroupCell = new NWLPinGroupCell(pinGroup);
			nWLPinGroupCell.GroupNameTextCell = nWLPinGroupNameTextCell;
			(pinGroup as NamedPinGroup).PinGroupCell = nWLPinGroupCell;
		}
	}

	private void PaintPinGroup(IPinGroup pinGroup, IBoxTreeBox ibtb, bool bEn, bool bEno, bool bIsOperatorBox, NWLBoxCell boxCell, NWLMonitoringTextCell boxOutputMonitoringCell, Cluster cluster, Atom atomBox, Formation clusterStrings, GfxCell cellInstance, bool bTopLevel, bool bConnectedToSourceDemuxMayBeIndirect, NWLTextCell textBoxType, INWLOnlineValue onlinePredecessor, bool bPaintBoxSafe, int pxOverallOutputsWidth, int pxVerticalGroupOffset, Point pBoxLocation)
	{
		//IL_040e: Unknown result type (might be due to invalid IL or missing references)
		//IL_043a: Unknown result type (might be due to invalid IL or missing references)
		//IL_0440: Invalid comparison between Unknown and I4
		//IL_0851: Unknown result type (might be due to invalid IL or missing references)
		//IL_0858: Invalid comparison between Unknown and I4
		//IL_1282: Unknown result type (might be due to invalid IL or missing references)
		//IL_1288: Invalid comparison between Unknown and I4
		//IL_097c: Unknown result type (might be due to invalid IL or missing references)
		//IL_12c5: Unknown result type (might be due to invalid IL or missing references)
		//IL_18b4: Unknown result type (might be due to invalid IL or missing references)
		//IL_18c2: Unknown result type (might be due to invalid IL or missing references)
		//IL_18db: Unknown result type (might be due to invalid IL or missing references)
		//IL_14ea: Unknown result type (might be due to invalid IL or missing references)
		//IL_14f0: Invalid comparison between Unknown and I4
		//IL_0ba8: Unknown result type (might be due to invalid IL or missing references)
		//IL_0bae: Invalid comparison between Unknown and I4
		//IL_0c26: Unknown result type (might be due to invalid IL or missing references)
		//IL_0c2c: Invalid comparison between Unknown and I4
		//IL_1652: Unknown result type (might be due to invalid IL or missing references)
		//IL_1658: Invalid comparison between Unknown and I4
		InputPin[] inputPins = pinGroup.InputPins;
		OutputPin[] outputPins = pinGroup.OutputPins;
		IBoxTree[] inputItemList = ibtb.InputItemList;
		_ = ibtb.Outputs.List;
		Point currentLocation = _CurrentLocation;
		NWLPinGroupCell nWLPinGroupCell = null;
		GfxCell container = boxCell;
		int num = pxVerticalGroupOffset;
		if (!(pinGroup is PrimaryPinGroup) && pinGroup is NamedPinGroup)
		{
			NamedPinGroup namedPinGroup = pinGroup as NamedPinGroup;
			nWLPinGroupCell = namedPinGroup.PinGroupCell;
			container = nWLPinGroupCell;
			namedPinGroup.PinGroupCell.GroupNameTextCell.Location = new Point(2, 0);
			namedPinGroup.PinGroupCell.GroupNameTextCell.Width = boxCell.Width - 4;
			AddCell(namedPinGroup.PinGroupCell.GroupNameTextCell, nWLPinGroupCell, null);
			num += _iHeight;
		}
		if (pinGroup.State == GroupState.Expanded)
		{
			AbstractNWLConnectorCell abstractNWLConnectorCell = null;
			NWLConnectionCell nWLConnectionCell = null;
			NWLVarRefOnlineValue onlineBoxOutput = null;
			INWLOnlineValue onlineEn = null;
			_bBoolean = false;
			int iMainBoxOutputConnectionOffset = 0;
			bool bMayBeConnectedToParallelBranch = _bMayBeConnectedToParallelBranch;
			NWLConnectionCell[] array = new NWLConnectionCell[inputPins.Length];
			IFormation[] array2 = new IFormation[inputPins.Length];
			Point[] array3 = new Point[inputPins.Length];
			bool flag = false;
			if (inputPins.Length != 0)
			{
				InputPin[] array4 = inputPins;
				for (int i = 0; i < array4.Length; i++)
				{
					IBoxTree inputTree = array4[i].InputTree;
					if (!(inputTree is IBoxTreeOperand) || !string.IsNullOrEmpty(((IBoxTreeOperand)((inputTree is IBoxTreeOperand) ? inputTree : null)).Operand.OperandExpr))
					{
						flag = false;
						break;
					}
					flag = true;
				}
			}
			else
			{
				flag = true;
			}
			_sni._margins.X = (flag ? _metrics.StandardHeight : 0);
			_ = new GfxCell[inputPins.Length];
			int num2 = 0;
			int y = _CurrentLocation.Y;
			for (int j = 0; j < outputPins.Length; j++)
			{
				OutputPin outputPin = outputPins[j];
				NWLBoxConnectorCell connectorCell = outputPin.ConnectorCell;
				AbstractNWLTextCell nameCell = outputPin.NameCell;
				IOperand outputOperand = outputPin.OutputOperand;
				bool flag2 = outputPin.Type == "SAFEBOOL";
				int num3 = ((j > 0 && outputPin.OutputCell != null && outputPin.OutputCell.Height > _iVariableOperandHeight) ? (outputPin.OutputCell.Height - _iVariableOperandHeight + 3) : 0);
				num2 += num3;
				connectorCell.Location = new Point(_CurrentLocation.X, y + j * _iVariableOperandHeight + num2 + num);
				if (nameCell != null)
				{
					AddCell(nameCell, container, null);
					int num4 = ((!outputPin.Eno) ? 2 : 0);
					outputPin.NameCell.Location = new Point(boxCell.Width - nameCell.Size.Width - num4, j * _iVariableOperandHeight + num2 + _iHeight);
				}
				if (_bNewSemantics && outputPin.MainOutputPin)
				{
					connectorCell.Negation = Common.IsNegated(((IBoxTree)ibtb).Flags);
					if (((IBoxTree)ibtb).Flags.Ftrig || ((IBoxTree)ibtb).Flags.Rtrig)
					{
						ApplyFlags(connectorCell, ((IBoxTree)ibtb).Flags);
					}
				}
				if (outputOperand != null)
				{
					connectorCell.DeletedBefore = ((IModification)((outputOperand is IModification2) ? outputOperand : null)).DeletedBefore;
					connectorCell.DeletedAfter = ((IModification)((outputOperand is IModification2) ? outputOperand : null)).DeletedAfter;
					if (outputPin.OutputCell == null)
					{
						LegacyBranchCellsInfo legacyBranchCellsInfo = FindByName(outputOperand.OperandExpr);
						NWLConnectionCell nWLConnectionCell2 = new NWLConnectionCell();
						nWLConnectionCell2.Location = new Point(_CurrentLocation.X + _iConnectorWidth, _CurrentLocation.Y + j * _iVariableOperandHeight - _iHeight2 - 2);
						nWLConnectionCell2.Height = 0;
						if (flag2)
						{
							nWLConnectionCell2.Attributes = Attrs.SafeConnector;
						}
						else
						{
							nWLConnectionCell2.Attributes = Attrs.Connector;
						}
						AddCell(nWLConnectionCell2, _containerCell, atomBox);
						if (legacyBranchCellsInfo != null)
						{
							legacyBranchCellsInfo._bSafe = flag2;
							legacyBranchCellsInfo._cellFrom = nWLConnectionCell2;
						}
					}
					connectorCell.Negation = outputOperand.Flags.Negation;
					connectorCell.Set = outputOperand.Flags.Set;
					connectorCell.Accepts = Accepts.Operand;
				}
				else
				{
					connectorCell.Accepts = Accepts.Contact | Accepts.Box;
					if ((connectorCell.Boolean.HasValue && connectorCell.Boolean.Value) || (int)_dm == 0)
					{
						connectorCell.Accepts |= Accepts.Coil;
					}
					else
					{
						connectorCell.Accepts |= Accepts.Assign;
					}
					if ((int)_dm == 1)
					{
						connectorCell.Accepts |= Accepts.Assign;
					}
					if (!_bInsideOrBrace)
					{
						connectorCell.Accepts |= Accepts.Jump | Accepts.Return;
					}
					connectorCell.AllowSetOutput = false;
					connectorCell.Deleted = ((IModification)((ibtb is IModification2) ? ibtb : null)).Deleted;
				}
				AddCell(connectorCell, _containerCell, atomBox);
				boxCell.AddConnector(connectorCell);
				((NWLNetworkCell)_containerCell).HiddenInsertion = Pos.None;
				if (outputPin.MainOutputPin)
				{
					NWLConnectionCell nWLConnectionCell3 = new NWLConnectionCell();
					nWLConnectionCell = nWLConnectionCell3;
					nWLConnectionCell3.Bounds = new Rectangle(_CurrentLocation.X, (connectorCell.Bottom + connectorCell.Top) / 2, pxOverallOutputsWidth, 0);
					iMainBoxOutputConnectionOffset = j * _iVariableOperandHeight + num;
					nWLConnectionCell3.VerticalLinePos = pxOverallOutputsWidth;
					nWLConnectionCell3.Attributes = Attrs.Connector;
					AddCell(nWLConnectionCell3, _containerCell, atomBox);
					abstractNWLConnectorCell = connectorCell;
					cluster.Output = new Point(connectorCell.Right + pxOverallOutputsWidth - _iConnectorWidth, (connectorCell.Top + connectorCell.Bottom) / 2);
				}
				if ((outputOperand != null || (_bTopLevel && _bInOnlineView)) && outputPin.OutputCell != null)
				{
					outputPin.OutputCell.Location = new Point(_CurrentLocation.X + _iConnectorWidth, _CurrentLocation.Y + j * _iVariableOperandHeight - _iVariableOperandHeight + _iHeight + num);
				}
				if (j == 0 && pinGroup is PrimaryPinGroup)
				{
					boxCell.RightCell = connectorCell;
					if (cellInstance != null && cellInstance.Cells.Count > 0 && cellInstance.Cells[cellInstance.Cells.Count - 1] is INeighborCells)
					{
						(cellInstance.Cells[cellInstance.Cells.Count - 1] as INeighborCells).RightCell = connectorCell;
					}
					((INeighborCells)textBoxType).RightCell = connectorCell;
				}
				connectorCell.LeftCell = boxCell;
				_CurrentLocation.Y += num3;
			}
			_CurrentLocation.Y = y;
			if (outputPins.Length == 0)
			{
				if (_bTopLevel)
				{
					((NWLNetworkCell)_containerCell).HiddenInsertion = Pos.End;
					NWLNetworkCell obj = _containerCell as NWLNetworkCell;
					GfxCell navigationFirstCell = ((_containerCell as NWLNetworkCell).NavigationLastCell = boxCell);
					obj.NavigationFirstCell = navigationFirstCell;
				}
				else
				{
					cluster.Output = new Point(_CurrentLocation.X + pxOverallOutputsWidth, _CurrentLocation.Y + num);
				}
			}
			if (_sni._yOutLevel == -1 && abstractNWLConnectorCell != null)
			{
				_sni._yOutLevel = abstractNWLConnectorCell.Location.Y + _iConnectorHeight / 2;
				_sni.CellConnectedToOutBranch = abstractNWLConnectorCell;
			}
			foreach (InputPin inputPin in inputPins)
			{
				AbstractNWLTextCell nameCell2 = inputPin.NameCell;
				if (nameCell2 != null)
				{
					nameCell2.Tag = inputPin.Hint;
					AddCell(nameCell2, container, null);
				}
			}
			_bTopLevel = false;
			int num5 = 0;
			int num6 = 0;
			int num7 = 0;
			int num8 = 0;
			INeighborCells inLeftSideCell = null;
			if (((IModification)((ibtb is IModification) ? ibtb : null)).DeletedAfter)
			{
				AbstractNWLConnectorCell abstractNWLConnectorCell2 = new NWLCommonConnectorCell();
				abstractNWLConnectorCell2.Location = new Point(_CurrentLocation.X, _CurrentLocation.Y);
				abstractNWLConnectorCell2.Width = _iConnectorHeight;
				abstractNWLConnectorCell2.Height = _iConnectorHeight;
				abstractNWLConnectorCell2.Attributes = Attrs.Connector;
				abstractNWLConnectorCell2.Deleted = true;
				AddCell(abstractNWLConnectorCell2, _containerCell, atomBox);
			}
			_ = _sni.Alignments.Left.Count;
			_CurrentLocation.X -= boxCell.Width + _iConnectorWidth;
			if (boxOutputMonitoringCell != null && boxOutputMonitoringCell.Online != null && boxOutputMonitoringCell.Online.Type == NWLOnlineValueType.typeBool && abstractNWLConnectorCell != null)
			{
				if (bIsOperatorBox)
				{
					onlineBoxOutput = SetBoxOutputMonitor(ibtb, abstractNWLConnectorCell);
				}
				else if ((int)ibtb.CallType == 87 && !bEno && outputPins.Length >= 1)
				{
					onlineBoxOutput = SetBoxOutputMonitor(ibtb, abstractNWLConnectorCell);
				}
			}
			bool flag3 = true;
			if (bEn)
			{
				InputPin[] array4 = inputPins;
				foreach (InputPin inputPin2 in array4)
				{
					if (!inputPin2.En && (inputPin2.InputTree is IBoxTreeBox || inputPin2.InputTree is IBoxTreeAssign))
					{
						flag3 = false;
						break;
					}
				}
			}
			Point currentLocation2 = _CurrentLocation;
			_CurrentLocation.Y += num;
			if ((_bStraightConnections && !bEn) || !flag3)
			{
				for (int l = 0; l < inputPins.Length; l++)
				{
					InputPin inputPin3 = inputPins[l];
					IBoxTree inputTree2 = inputPin3.InputTree;
					NWLBoxConnectorCell connectorCell2 = inputPin3.ConnectorCell;
					LegacyBranchCellsInfo legacyBranchCellsInfo2 = null;
					bool flag4 = false;
					bool flag5 = false;
					bool flag6 = false;
					bool flag7 = false;
					bool flag8 = false;
					if (inputTree2 is IBoxTreeTerminator)
					{
						flag4 = true;
					}
					else if (inputTree2 is IBoxTreeAssign)
					{
						flag7 = true;
					}
					else if (inputTree2 is IBoxTreeParallel)
					{
						flag5 = true;
					}
					if (inputTree2.IsOperand())
					{
						IOperand operand = ((IBoxTreeOperand)((inputTree2 is IBoxTreeOperand) ? inputTree2 : null)).Operand;
						flag8 = string.IsNullOrEmpty(operand.OperandExpr);
						legacyBranchCellsInfo2 = FindByName(operand.OperandExpr);
						flag6 = (int)_dm == 0 && (operand.Type == "BOOL" || operand.Type == "SAFEBOOL") && !flag8;
						if (flag8 && !string.IsNullOrEmpty(inputPin3.Name))
						{
							_stMonitoringComponent = GetBoxComponent(ibtb, inputPin3.Name);
						}
					}
					if (num6 != 0)
					{
						int num9 = ((!_bBelowWiredOr || !Options.Singleton.FixedSizeOperand) ? _iVariableOperandHeight : 0);
						if (inputTree2.IsOperand() || (flag4 && l > 0 && !inputPins[l - 1].ConnectedToBranch))
						{
							if (inputTree2.IsOperand())
							{
								int nDeltaAutoSizeHeight = 0;
								DryCreateOperandCell(((IBoxTreeOperand)((inputTree2 is IBoxTreeOperand) ? inputTree2 : null)).Operand, StringAlignment.Center, out nDeltaAutoSizeHeight);
								num9 += nDeltaAutoSizeHeight;
							}
							if (legacyBranchCellsInfo2 == null)
							{
								num6 += num9 - _iHeight;
								_CurrentLocation.Y += num9 - _iHeight;
								if (flag6)
								{
									_CurrentLocation.Y += 2 * _iHeight;
									num6 += 2 * _iHeight;
								}
							}
						}
						else
						{
							num6 += num9 + _iHeight;
							_CurrentLocation.Y += num9 + _iHeight;
						}
					}
					_bCreateLocalPowerRail = (flag6 || flag7 || flag4 || flag5) && !_bInitialSubnetwork && !inputPin3.ConnectedToBranch && !_bInParallelBranch;
					_bMayBeConnectedToParallelBranch = (bMayBeConnectedToParallelBranch || _bInParallelBranch) && l == 0 && pinGroup is PrimaryPinGroup;
					_bPreventContact = _bInParallelBranch && !_bMayBeConnectedToParallelBranch;
					bool flag9 = Common.IsSafeType(inputPin3.Type);
					_bSafeFeedback = flag9 || (bIsOperatorBox && bPaintBoxSafe);
					bool bSafeFeedback = _bSafeFeedback;
					if (flag8)
					{
						_CurrentLocation.X += _iHeight2;
					}
					_iMainBoxOutputConnectionOffset = 0;
					_onlinePredecessor = onlinePredecessor;
					_bInLadder = false;
					_bAdjustYCoordinate = inputTree2 is IBoxTreeOperand && l == 0 && (int)_dm > 0;
					inputTree2.Visit((IBoxTreeVisitor)(object)this);
					_bAdjustYCoordinate = false;
					Common.BranchHelper.Value.SetConnectedToSourceDemuxMayBeIndirect(((INWLItem)ibtb).Id, _bConnectedToSourceDemux);
					_CurrentLocation.X = currentLocation2.X;
					_bPreventContact = false;
					_bSafeFeedback = bSafeFeedback;
					bSafeFeedback = true;
					bool itemSafe = _adapter.GetItemSafe((INWLItem)(object)inputTree2);
					_bCreateLocalPowerRail = false;
					if (inputTree2.IsOperand() && (int)_dm == 1)
					{
						_formationLast.CanBeSkipped = true;
						array2[l] = _formationLast;
						atomBox.AddElement(_formationLast);
					}
					else
					{
						array2[l] = _formationLast;
					}
					if (inputPin3.Type.IndexOf("[REF]") >= 0)
					{
						connectorCell2.Reference = true;
					}
					if (inputPin3.Type == "BOOL")
					{
						connectorCell2.Boolean = true;
					}
					connectorCell2.Location = new Point(_CurrentLocation.X, _CurrentLocation.Y + _iMainBoxOutputConnectionOffset);
					connectorCell2.Width = _iConnectorWidth;
					connectorCell2.Height = _iConnectorHeight;
					connectorCell2.Tag = NWLElementPosition.Combine(((INWLItem)inputTree2).Id, 17592186044416L);
					connectorCell2.Online = _onlinePredecessor;
					connectorCell2.AllowInputBefore = CanInsertInput(ibtb, l);
					connectorCell2.Attributes = Attrs.Connector;
					connectorCell2.DeletedBefore = ((IModification)((inputTree2 is IModification2) ? inputTree2 : null)).DeletedBefore;
					connectorCell2.DeletedAfter = ((IModification)((inputTree2 is IModification2) ? inputTree2 : null)).DeletedAfter;
					if (_bNewSemantics)
					{
						ApplyFlags(connectorCell2, (IFlags)(object)inputPin3.InputFlag);
					}
					else if (!flag6)
					{
						IFlags flags = inputTree2.Flags;
						connectorCell2.Negation = ((IFlags2)((flags is IFlags2) ? flags : null)).Negation2;
						connectorCell2.Rtrig = inputTree2.Flags.Rtrig;
						connectorCell2.Ftrig = inputTree2.Flags.Ftrig;
					}
					SetMutualHorizontalNeighborLinks(_inRightSideCell, connectorCell2);
					if (l == 0)
					{
						boxCell.LeftCell = inputPins[0].ConnectorCell;
						if (cellInstance != null && cellInstance.Cells.Count > 0 && cellInstance.Cells[cellInstance.Cells.Count - 1] is INeighborCells)
						{
							(cellInstance.Cells[cellInstance.Cells.Count - 1] as INeighborCells).LeftCell = inputPins[0].ConnectorCell;
						}
						((INeighborCells)textBoxType).LeftCell = inputPins[0].ConnectorCell;
						inLeftSideCell = _inLeftSideCell;
					}
					connectorCell2.RightCell = boxCell;
					NWLConnectionCell nWLConnectionCell4 = new NWLConnectionCell();
					nWLConnectionCell4.Location = new Point(_CurrentLocation.X, (connectorCell2.Bounds.Top + connectorCell2.Bounds.Bottom) / 2);
					nWLConnectionCell4.Width = 0;
					nWLConnectionCell4.Height = 0;
					nWLConnectionCell4.VerticalLinePos = 0;
					nWLConnectionCell4.Attributes = (_bSafe ? Attrs.SafeConnector : Attrs.Connector);
					nWLConnectionCell4.Online = _onlinePredecessor;
					AddCell(nWLConnectionCell4, _containerCell, null);
					array[l] = nWLConnectionCell4;
					AddCell(connectorCell2, _containerCell, atomBox);
					boxCell.AddConnector(connectorCell2);
					if (_bLeftAlignSetPacked)
					{
						_bLeftAlignSetPacked = false;
						_sni.Alignments.Left[_sni.Alignments.Left.Count - 1].ConnectionCell = nWLConnectionCell4;
					}
					if (inputPin3.ConnectedToBranch)
					{
						_sni._iInBranchConnectionCell = _containerCell.Cells.Count - 2;
						_sni.CellConnectedToInBranch = connectorCell2;
					}
					if (itemSafe && bSafeFeedback)
					{
						connectorCell2.Attributes = Attrs.SafeConnector;
						nWLConnectionCell4.Attributes = Attrs.SafeConnector;
					}
					if (flag9 && !itemSafe && ((inputTree2.IsOperand() && ((IBoxTreeOperand)((inputTree2 is IBoxTreeOperand) ? inputTree2 : null)).Operand.OperandExpr != NWLOptions.EmptyOperand) || !inputTree2.IsOperand()))
					{
						inputPin3.NameCell.Attributes = Attrs.SafeOperandIncorrect;
					}
					inputPin3.NameCell.Location = new Point(1, _CurrentLocation.Y - boxCell.Top - num + _iMainBoxOutputConnectionOffset);
					if (inputTree2.IsOperand() || inputPin3.ConnectedToBranch || flag4)
					{
						num6 += _iHeight;
						_CurrentLocation.Y += _iHeight;
						_bBelowWiredOr = false;
					}
					else
					{
						int num10 = 0;
						if (_implObj.DefaultViewMode.ToLower() == "ld" && inputTree2 is IBoxTreeBox && ((IBoxTreeBox)((inputTree2 is IBoxTreeBox) ? inputTree2 : null)).BoxType == "OR")
						{
							num10 += _iVariableOperandHeight + _iHeight;
							_bBelowWiredOr = true;
						}
						else
						{
							_bBelowWiredOr = false;
						}
						if (!_bInParallelBranch)
						{
							num6 += _rect.Height - num10;
							_CurrentLocation.Y += _rect.Height - num10;
						}
						else
						{
							num6 = _formationLast.BoundingBox.Bottom + (Options.Singleton.FixedSizeOperand ? num10 : 0);
							_CurrentLocation.Y = _formationLast.BoundingBox.Bottom + (Options.Singleton.FixedSizeOperand ? num10 : 0);
						}
					}
					if (num5 < _rect.Width)
					{
						num5 = _rect.Width;
					}
				}
				_bConnectedToSourceDemux = Common.BranchHelper.Value.ConnectedToSourceDemuxMayBeIndirect(((INWLItem)ibtb).Id);
			}
			else
			{
				for (int m = 0; m < inputPins.Length; m++)
				{
					InputPin inputPin4 = inputPins[m];
					IBoxTree inputTree3 = inputPin4.InputTree;
					NWLBoxConnectorCell connectorCell3 = inputPin4.ConnectorCell;
					if (inputPin4.Type.IndexOf("[REF]") >= 0)
					{
						connectorCell3.Reference = true;
					}
					connectorCell3.Width = _iConnectorWidth;
					connectorCell3.Height = _iConnectorHeight;
					connectorCell3.Tag = NWLElementPosition.Combine(((INWLItem)inputTree3).Id, 17592186044416L);
					connectorCell3.Attributes = Attrs.Connector;
					connectorCell3.AllowInputBefore = CanInsertInput(ibtb, m);
					connectorCell3.DeletedBefore = ((IModification)((inputTree3 is IModification2) ? inputTree3 : null)).DeletedBefore;
					connectorCell3.DeletedAfter = ((IModification)((inputTree3 is IModification2) ? inputTree3 : null)).DeletedAfter;
					if (_bNewSemantics)
					{
						ApplyFlags(connectorCell3, (IFlags)(object)inputPin4.InputFlag);
					}
					else
					{
						IFlags flags2 = inputTree3.Flags;
						IFlags2 val = (IFlags2)(object)((flags2 is IFlags2) ? flags2 : null);
						Debug.Assert(val != null);
						if ((int)_dm > 0 || bEn || !inputTree3.IsOperand())
						{
							connectorCell3.Negation = val.Negation2;
							connectorCell3.Rtrig = ((IFlags)val).Rtrig;
							connectorCell3.Ftrig = ((IFlags)val).Ftrig;
						}
						else
						{
							IOperand operand2 = ((IBoxTreeOperand)inputTree3).Operand;
							connectorCell3.Boolean = Common.IsBoolean(operand2);
							connectorCell3.Negation = val.Negation2;
							connectorCell3.Rtrig = inputTree3.Flags.Rtrig;
							connectorCell3.Ftrig = inputTree3.Flags.Ftrig;
						}
					}
					if (bEn && !inputPin4.En)
					{
						connectorCell3.Accepts = Accepts.Operand;
					}
					AddCell(connectorCell3, _containerCell, atomBox);
					boxCell.AddConnector(connectorCell3);
					LegacyBranchCellsInfo legacyBranchCellsInfo2 = null;
					if (inputTree3.IsOperand())
					{
						legacyBranchCellsInfo2 = FindByName(((IBoxTreeOperand)((inputTree3 is IBoxTreeOperand) ? inputTree3 : null)).Operand.OperandExpr);
					}
					if (inputTree3.IsOperand() && legacyBranchCellsInfo2 == null)
					{
						if (((IModification)((inputTree3 is IModification) ? inputTree3 : null)).DeletedAfter)
						{
							AbstractNWLConnectorCell abstractNWLConnectorCell3 = new NWLCommonConnectorCell();
							abstractNWLConnectorCell3.Location = new Point(_CurrentLocation.X - _iConnectorHeight, _CurrentLocation.Y);
							abstractNWLConnectorCell3.Width = _iConnectorHeight;
							abstractNWLConnectorCell3.Height = _iConnectorHeight;
							abstractNWLConnectorCell3.Attributes = Attrs.Connector;
							abstractNWLConnectorCell3.Deleted = true;
							AddCell(abstractNWLConnectorCell3, _containerCell, atomBox);
							_CurrentLocation.X -= _iConnectorHeight;
						}
						bool flag10 = Common.IsSafeType(inputPin4.Type);
						_bSafeFeedback = flag10 || (bIsOperatorBox && bPaintBoxSafe);
						bool bSafeFeedback = _bSafeFeedback;
						bool flag11 = false;
						if (string.IsNullOrEmpty(((IBoxTreeOperand)((inputTree3 is IBoxTreeOperand) ? inputTree3 : null)).Operand.OperandExpr))
						{
							_CurrentLocation.X += _iConnectorWidth;
							if (!string.IsNullOrEmpty(inputPins[m].Name))
							{
								_stMonitoringComponent = GetBoxComponent(ibtb, inputPins[m].Name);
							}
							flag11 = true;
						}
						_onlinePredecessor = onlinePredecessor;
						_bMayBeConnectedToParallelBranch = bMayBeConnectedToParallelBranch && m == 0 && pinGroup is PrimaryPinGroup;
						bool bStraightConnections = _bStraightConnections;
						if (!inputPin4.En)
						{
							_bStraightConnections = false;
						}
						_bInLadder = false;
						_bAdjustYCoordinate = inputTree3 is IBoxTreeOperand && m == 0 && (int)_dm > 0;
						inputTree3.Visit((IBoxTreeVisitor)(object)this);
						_bAdjustYCoordinate = false;
						connectorCell3.Location = new Point(flag11 ? (_CurrentLocation.X - _iConnectorWidth) : _CurrentLocation.X, _CurrentLocation.Y);
						Common.BranchHelper.Value.SetConnectedToSourceDemuxMayBeIndirect(((INWLItem)ibtb).Id, _bConnectedToSourceDemux);
						_stMonitoringComponent = null;
						_bStraightConnections = bStraightConnections;
						_CurrentLocation.X = currentLocation2.X;
						SetMutualHorizontalNeighborLinks(_inRightSideCell, connectorCell3);
						_bSafeFeedback = bSafeFeedback;
						bool itemSafe2 = _adapter.GetItemSafe((INWLItem)(object)inputTree3);
						bSafeFeedback = true;
						if (_onlinePredecessor != null && inputPin4.InputFlag != null && inputPin4.InputFlag.Negation2)
						{
							_onlinePredecessor = new NWLNegatedOnlineValue(_onlinePredecessor);
						}
						connectorCell3.Online = _onlinePredecessor;
						if (itemSafe2 && bSafeFeedback)
						{
							connectorCell3.Attributes = Attrs.SafeConnector;
						}
						if (flag10 && !itemSafe2 && ((IBoxTreeOperand)((inputTree3 is IBoxTreeOperand) ? inputTree3 : null)).Operand.OperandExpr != NWLOptions.EmptyOperand)
						{
							inputPin4.NameCell.Attributes = Attrs.SafeOperandIncorrect;
						}
						if (num8 < _rect.Width)
						{
							num8 = _rect.Width;
						}
						if (inputTree3.IsOperand() && (int)_dm == 1)
						{
							_formationLast.CanBeSkipped = true;
							array2[m] = _formationLast;
							atomBox.AddElement(_formationLast);
						}
						else
						{
							array2[m] = _formationLast;
						}
					}
					else
					{
						connectorCell3.Location = new Point(_CurrentLocation.X, _CurrentLocation.Y);
						num7 += _iHeight;
					}
					inputPin4.NameCell.Location = new Point(1, _CurrentLocation.Y - boxCell.Top - num);
					_CurrentLocation.Y += _iVariableOperandHeight;
					if (inputTree3.IsOperand())
					{
						NWLConnectionCell nWLConnectionCell5 = new NWLConnectionCell();
						nWLConnectionCell5.Location = new Point(_CurrentLocation.X, (connectorCell3.Bounds.Top + connectorCell3.Bounds.Bottom) / 2);
						nWLConnectionCell5.Width = 0;
						nWLConnectionCell5.Height = 0;
						nWLConnectionCell5.VerticalLinePos = 0;
						nWLConnectionCell5.Attributes = (_bSafe ? Attrs.SafeConnector : Attrs.Connector);
						nWLConnectionCell5.Online = _onlinePredecessor;
						AddCell(nWLConnectionCell5, _containerCell, null);
						array[m] = nWLConnectionCell5;
					}
					if (_bLeftAlignSetPacked)
					{
						_bLeftAlignSetPacked = false;
						_sni.Alignments.Left[_sni.Alignments.Left.Count - 1].ConnectionCell = array[m];
					}
				}
				_CurrentLocation.Y = currentLocation.Y;
				_CurrentLocation.X -= _iHeight2 + num8 + num7;
				int num11 = 0;
				bool flag12 = false;
				for (int n = 0; n < inputPins.Length; n++)
				{
					InputPin inputPin5 = inputPins[n];
					IBoxTree inputTree4 = inputPin5.InputTree;
					NWLBoxConnectorCell connectorCell4 = inputPin5.ConnectorCell;
					LegacyBranchCellsInfo legacyBranchCellsInfo2 = null;
					if (inputTree4.IsOperand())
					{
						legacyBranchCellsInfo2 = FindByName(((IBoxTreeOperand)((inputTree4 is IBoxTreeOperand) ? inputTree4 : null)).Operand.OperandExpr);
					}
					if (!inputTree4.IsOperand() || legacyBranchCellsInfo2 != null)
					{
						NWLConnectionCell nWLConnectionCell6 = new NWLConnectionCell();
						if (legacyBranchCellsInfo2 == null && !inputPin5.ConnectedToBranch && num6 != 0)
						{
							int nDeltaAutoSizeHeight2 = 0;
							if (Common.AreCommentsVisible && inputTree4 is IBoxTreeBox && ((IBoxTreeBox)inputTree4).Instance != null && !string.IsNullOrEmpty(((IBoxTreeBox)inputTree4).Instance.OperandExpr))
							{
								DryCreateOperandCell(((IBoxTreeBox)inputTree4).Instance, StringAlignment.Center, out nDeltaAutoSizeHeight2);
							}
							if (Common.BranchHelper.Value.ConnectedToSourceDemuxMayBeIndirect(((INWLItem)ibtb).Id))
							{
								nDeltaAutoSizeHeight2 += _iHeight;
								int num12 = (Common.AreCommentsVisible ? 1 : n);
								num6 += num12 * _iVariableOperandHeight + nDeltaAutoSizeHeight2;
								_CurrentLocation.Y += num12 * _iVariableOperandHeight + nDeltaAutoSizeHeight2;
							}
							else
							{
								num6 += nDeltaAutoSizeHeight2;
								_CurrentLocation.Y += nDeltaAutoSizeHeight2;
							}
						}
						nWLConnectionCell6.Location = new Point(_CurrentLocation.X, _CurrentLocation.Y + (_iHeight - 4) / 2);
						nWLConnectionCell6.Width = num8 + num7 + _iHeight2 - 1;
						nWLConnectionCell6.Attributes = Attrs.Connector;
						connectorCell4.Attributes = Attrs.Connector;
						num11 += _iHeight;
						if (((IModification)((inputTree4 is IModification) ? inputTree4 : null)).DeletedAfter)
						{
							AbstractNWLConnectorCell abstractNWLConnectorCell4 = new NWLCommonConnectorCell();
							abstractNWLConnectorCell4.Location = new Point(_CurrentLocation.X - _iConnectorHeight, _CurrentLocation.Y);
							abstractNWLConnectorCell4.Width = _iConnectorHeight;
							abstractNWLConnectorCell4.Height = _iConnectorHeight;
							abstractNWLConnectorCell4.Attributes = Attrs.Connector;
							abstractNWLConnectorCell4.Deleted = true;
							AddCell(abstractNWLConnectorCell4, _containerCell, atomBox);
							_CurrentLocation.X -= _iConnectorHeight;
						}
						if (legacyBranchCellsInfo2 == null || flag12)
						{
							flag12 = true;
						}
						bool flag13 = Common.IsSafeType(inputPin5.Type);
						_bSafeFeedback = flag13 || (bIsOperatorBox && bPaintBoxSafe);
						bool bSafeFeedback = _bSafeFeedback;
						int x = _CurrentLocation.X;
						_iMainBoxOutputConnectionOffset = 0;
						_bMayBeConnectedToParallelBranch = bMayBeConnectedToParallelBranch && n == 0 && pinGroup is PrimaryPinGroup;
						_onlinePredecessor = onlinePredecessor;
						inputTree4.Visit((IBoxTreeVisitor)(object)this);
						Common.BranchHelper.Value.SetConnectedToSourceDemuxMayBeIndirect(((INWLItem)ibtb).Id, _bConnectedToSourceDemux);
						nWLConnectionCell6.Height = (connectorCell4.Bounds.Top + connectorCell4.Bounds.Bottom) / 2 - (_CurrentLocation.Y + (_iHeight - 4) / 2);
						nWLConnectionCell6.VerticalLinePos = num11;
						if (_iMainBoxOutputConnectionOffset != 0)
						{
							nWLConnectionCell6.Location = new Point(nWLConnectionCell6.Location.X, nWLConnectionCell6.Location.Y + _iMainBoxOutputConnectionOffset);
							nWLConnectionCell6.Height -= _iMainBoxOutputConnectionOffset;
						}
						_CurrentLocation.X = x;
						nWLConnectionCell6.Online = _onlinePredecessor;
						if (_onlinePredecessor != null && inputPin5.InputFlag != null && inputPin5.InputFlag.Negation2)
						{
							_onlinePredecessor = new NWLNegatedOnlineValue(_onlinePredecessor);
						}
						connectorCell4.Online = _onlinePredecessor;
						_bSafeFeedback = bSafeFeedback;
						bool itemSafe3 = _adapter.GetItemSafe((INWLItem)(object)inputTree4);
						bSafeFeedback = true;
						if (itemSafe3 && bSafeFeedback)
						{
							connectorCell4.Attributes = Attrs.SafeConnector;
							nWLConnectionCell6.Attributes = Attrs.SafeConnector;
						}
						else if (inputPin5.Type == "SAFEBOOL")
						{
							inputPin5.NameCell.Attributes = Attrs.SafeOperandIncorrect;
						}
						if (legacyBranchCellsInfo2 != null || inputPin5.ConnectedToBranch)
						{
							num6 += _iHeight;
							_CurrentLocation.Y += _iHeight;
						}
						else
						{
							num6 += _rect.Height;
							_CurrentLocation.Y += _rect.Height;
						}
						if (num5 < _rect.Width)
						{
							num5 = _rect.Width;
						}
						array2[n] = _formationLast;
						AddCell(nWLConnectionCell6, _containerCell, null);
						array[n] = nWLConnectionCell6;
						SetMutualHorizontalNeighborLinks(_inRightSideCell, connectorCell4);
						if (inputPin5.ConnectedToBranch)
						{
							_sni._iInBranchConnectionCell = _containerCell.Cells.Count - 1;
							_sni.CellConnectedToInBranch = connectorCell4;
						}
						if (_bLeftAlignSetPacked)
						{
							_bLeftAlignSetPacked = false;
							_sni.Alignments.Left[_sni.Alignments.Left.Count - 1].ConnectionCell = nWLConnectionCell6;
						}
					}
					if (n == 0)
					{
						inLeftSideCell = _inLeftSideCell;
					}
				}
			}
			_CurrentLocation = currentLocation2;
			string[] stInputTypes = null;
			string[] stOutputTypes = null;
			if (bIsOperatorBox)
			{
				Common.GetBoxTypes(ibtb, Guid.Empty, out stInputTypes, out stOutputTypes);
			}
			for (int num13 = 0; num13 < inputPins.Length; num13++)
			{
				InputPin inputPin6 = inputPins[num13];
				_ = inputPin6.InputTree;
				NWLBoxConnectorCell connectorCell5 = inputPin6.ConnectorCell;
				if (bEn)
				{
					if (inputPin6.En)
					{
						connectorCell5.Accepts = Accepts.Contact | Accepts.Box | Accepts.Coil;
						connectorCell5.Boolean = true;
						connectorCell5.CanDelete = false;
					}
					else
					{
						connectorCell5.Accepts = Accepts.Operand;
						connectorCell5.CanDelete = inputItemList.Length > ((IBoxTreeBox2)((ibtb is IBoxTreeBox2) ? ibtb : null)).MinInputPinCount;
					}
				}
				else
				{
					if (bIsOperatorBox)
					{
						if (num13 < stInputTypes.Length && stInputTypes[num13] == "BOOL")
						{
							connectorCell5.Accepts = Accepts.Contact | Accepts.Box | Accepts.Coil;
						}
						else
						{
							connectorCell5.Accepts = Accepts.Operand | Accepts.Box | Accepts.Assign;
						}
					}
					else if (inputPin6.Type == "BOOL")
					{
						connectorCell5.Accepts = Accepts.Contact | Accepts.Box | Accepts.Coil;
					}
					else
					{
						connectorCell5.Accepts = Accepts.Operand | Accepts.Box | Accepts.Assign;
					}
					connectorCell5.CanDelete = inputItemList.Length >= ((IBoxTreeBox2)((ibtb is IBoxTreeBox2) ? ibtb : null)).MinInputPinCount;
				}
				connectorCell5.AcceptsBranchStart = num13 == 0;
				connectorCell5.AcceptsBranchEnd = num13 == 0 && _bAllowBranchEnd;
				if (inputPin6.En)
				{
					continue;
				}
				if (stInputTypes != null && stInputTypes.Length > num13)
				{
					if (stInputTypes[num13] == "BOOL")
					{
						connectorCell5.Boolean = true;
					}
				}
				else if (inputPin6.Type == "BOOL")
				{
					connectorCell5.Boolean = true;
				}
				else if (inputPin6.Type == Strings.AnyType)
				{
					connectorCell5.Boolean = true;
				}
			}
			for (int num14 = 0; num14 < outputPins.Length; num14++)
			{
				OutputPin outputPin2 = outputPins[num14];
				NWLBoxConnectorCell connectorCell6 = outputPin2.ConnectorCell;
				if (bIsOperatorBox)
				{
					if (!outputPin2.ConnectorCell.Boolean.HasValue && stOutputTypes != null && stOutputTypes.Length > num14 && stOutputTypes[num14] == "BOOL")
					{
						connectorCell6.Boolean = true;
					}
				}
				else if (bEno)
				{
					if (outputPin2.Eno)
					{
						connectorCell6.CanDelete = false;
						continue;
					}
					connectorCell6.CanDelete = !bIsOperatorBox;
					connectorCell6.AllowSetOutput = false;
				}
				else
				{
					connectorCell6.CanDelete = !bIsOperatorBox;
					if (!outputPin2.MainOutputPin && !FbContainsDataFlowAttribut(ibtb, _guidObject))
					{
						connectorCell6.AllowSetOutput = true;
					}
				}
			}
			for (int num15 = 0; num15 < inputPins.Length; num15++)
			{
				Debug.Assert(array2[num15] != null, "no input formation");
				cluster.AddElement(array2[num15]);
				clusterStrings.AddElement(new Particle(array[num15]));
				array3[num15] = new Point(clusterStrings.Elements[num15].BoundingBox.Right, clusterStrings.Elements[num15].BoundingBox.Bottom);
			}
			Rectangle boundingBox = cluster.Main.BoundingBox;
			cluster.Main.Output = Point.Subtract(cluster.Output, new Size(cluster.Main.BoundingBox.Location));
			cluster.Output = Point.Subtract(cluster.Output, new Size(cluster.BoundingBox.Location));
			for (int num16 = 0; num16 < inputPins.Length; num16++)
			{
				array3[num16] = Point.Subtract(array3[num16], new Size(boundingBox.Location));
			}
			cluster.Inputs = array3;
			if (array3.Length != 0)
			{
				cluster.Input = cluster.Elements[0].Input;
			}
			_CurrentLocation = currentLocation;
			int outputItemsCellsWidth = (pinGroup as AbstractPinGroup).OutputItemsCellsWidth;
			if (num7 > 0)
			{
				_rect.X = pBoxLocation.X - (outputItemsCellsWidth + boxCell.Width + 3 * _iHeight2 + num8 + num5 + num7);
			}
			else
			{
				_rect.X = pBoxLocation.X - (outputItemsCellsWidth + boxCell.Width + 2 * _iHeight2 + num8 + num5 + num7);
			}
			_rect.Y = pBoxLocation.Y;
			_rect.Width = pBoxLocation.X - _rect.X;
			int num17 = boxCell.Height;
			if (cellInstance != null)
			{
				num17 += cellInstance.Height;
			}
			_rect.Height = Math.Max(num17, num6);
			if (_bStraightConnections)
			{
				_rect.Height += _iVariableOperandHeight;
			}
			if (_adapter.GetItemSafe((INWLItem)(object)ibtb))
			{
				if (abstractNWLConnectorCell != null)
				{
					abstractNWLConnectorCell.Attributes = Attrs.SafeConnector;
				}
				if (nWLConnectionCell != null)
				{
					nWLConnectionCell.Attributes = Attrs.SafeConnector;
				}
				boxCell.Attributes = Attrs.SafeBox;
			}
			if (abstractNWLConnectorCell != null)
			{
				_iMainBoxOutputConnectionOffset = iMainBoxOutputConnectionOffset;
			}
			if (_bInOnlineView && !_bOutCommented)
			{
				if (inputPins.Length != 0 && inputPins[0].En)
				{
					onlineEn = inputPins[0].ConnectorCell.Online;
				}
				SetOnlineValues(ibtb, pinGroup, onlineEn, abstractNWLConnectorCell, cellInstance != null, bIsOperatorBox, onlineBoxOutput, boxCell);
			}
			_inRightSideCell = abstractNWLConnectorCell;
			_inLeftSideCell = inLeftSideCell;
			if (bTopLevel && _containerCell is NWLNetworkCell && (_containerCell as NWLNetworkCell).NavigationLastCell == null)
			{
				(_containerCell as NWLNetworkCell).NavigationLastCell = abstractNWLConnectorCell;
				if (nWLConnectionCell != null)
				{
					abstractNWLConnectorCell.Width = nWLConnectionCell.Width;
				}
			}
			_bConnectedToSourceDemux = Common.BranchHelper.Value.ConnectedToSourceDemuxMayBeIndirect(((INWLItem)ibtb).Id);
			if (abstractNWLConnectorCell != null)
			{
				abstractNWLConnectorCell.AcceptsBranch = !_bInsideOrBrace && (_bConnectedToSourceDemux || _bInitialSubnetwork) && !_bInParallelBranch;
				abstractNWLConnectorCell.AcceptsBranchStart = true;
				abstractNWLConnectorCell.AcceptsBranchEnd = _bAllowBranchEnd;
			}
			if (abstractNWLConnectorCell != null)
			{
				if (_sni._yOutLevel == -1)
				{
					_sni._yOutLevel = abstractNWLConnectorCell.Location.Y + _iConnectorHeight / 2;
				}
				_sni.CellConnectedToOutBranch = abstractNWLConnectorCell;
			}
			if (bEno && (outputPins.Length == 0 || outputPins[0].OutputOperand == null) && outputPins.Length != 0 && outputPins[0].ConnectorCell != null)
			{
				INWLOnlineValue online = outputPins[0].ConnectorCell.Online;
				if (Common.IsNegated(((IBoxTree)ibtb).Flags) && online != null)
				{
					_onlinePredecessor = new NWLNegatedOnlineValue(online);
				}
				else
				{
					_onlinePredecessor = online;
				}
				if (abstractNWLConnectorCell != null)
				{
					abstractNWLConnectorCell.Online = _onlinePredecessor;
				}
				if (nWLConnectionCell != null)
				{
					nWLConnectionCell.Online = _onlinePredecessor;
				}
				_bBoolean = true;
			}
			else if (abstractNWLConnectorCell != null)
			{
				_onlinePredecessor = abstractNWLConnectorCell.Online;
				if (nWLConnectionCell != null)
				{
					nWLConnectionCell.Online = _onlinePredecessor;
				}
				cluster.Online = _onlinePredecessor;
				_bBoolean = abstractNWLConnectorCell.Boolean.HasValue;
			}
			else
			{
				_onlinePredecessor = null;
			}
		}
		Rectangle boundingBoxNames = pinGroup.BoundingBoxNames;
		if (nWLPinGroupCell != null)
		{
			Point location = boxCell.Location;
			nWLPinGroupCell.Location = Point.Add(location, new Size(0, pxVerticalGroupOffset + _iHeight));
			Size size = boundingBoxNames.Size;
			size.Width = boxCell.Width;
			if (pinGroup.State == GroupState.Expanded)
			{
				size.Height += _iHeight2;
			}
			nWLPinGroupCell.Size = size;
			AddCell(nWLPinGroupCell, _containerCell, atomBox);
		}
	}

	private void SetOnlineValues(IBoxTreeBox ibtb, IPinGroup pinGroup, INWLOnlineValue onlineEn, AbstractNWLConnectorCell connectorOutputMain, bool bInstantiable, bool bIsOperatorBox, NWLVarRefOnlineValue onlineBoxOutput, NWLBoxCell boxCell)
	{
		//IL_02e8: Unknown result type (might be due to invalid IL or missing references)
		//IL_02ef: Invalid comparison between Unknown and I4
		//IL_00eb: Unknown result type (might be due to invalid IL or missing references)
		//IL_0061: Unknown result type (might be due to invalid IL or missing references)
		bool enByPropertyOrParam = Common.GetEnByPropertyOrParam(ibtb);
		bool enoByPropertyOrParam = Common.GetEnoByPropertyOrParam(ibtb);
		if (bInstantiable)
		{
			OutputPin[] outputPins = pinGroup.OutputPins;
			foreach (OutputPin outputPin in outputPins)
			{
				NWLBoxConnectorCell connectorCell = outputPin.ConnectorCell;
				if (outputPin.Eno)
				{
					continue;
				}
				IOnlineVarRef val = null;
				INWLOnlineValue iNWLOnlineValue = null;
				if (outputPin.MainOutputPin)
				{
					string boxComponent = GetBoxComponent(ibtb, outputPin.Name);
					IVarRef varRef = GetVarRef(_onlineState, boxComponent, ((INWLItem)ibtb.Instance).Id);
					if (varRef != null && !varRef.GetFlag((VarRefFlag)4) && varRef.AddressInfo != null)
					{
						val = GetOnlineVarRef(varRef);
						if (val != null)
						{
							iNWLOnlineValue = new NWLVarRefOnlineValue(varRef, val);
							if (Common.IsNegated(((IBoxTree)ibtb).Flags) && _bNewSemantics)
							{
								iNWLOnlineValue = new NWLNegatedOnlineValue(iNWLOnlineValue);
							}
						}
					}
				}
				else
				{
					string boxComponent2 = GetBoxComponent(ibtb, outputPin.Name);
					IVarRef varRef2 = GetVarRef(_onlineState, boxComponent2, -1L);
					if (varRef2 != null && !varRef2.GetFlag((VarRefFlag)4) && varRef2.AddressInfo != null)
					{
						val = GetOnlineVarRef(varRef2);
						if (val != null)
						{
							iNWLOnlineValue = new NWLVarRefOnlineValue(varRef2, val);
							if (Common.IsNegated(outputPin.OutputOperand.Flags))
							{
								iNWLOnlineValue = new NWLNegatedOnlineValue(iNWLOnlineValue);
							}
						}
					}
				}
				if (iNWLOnlineValue != null)
				{
					connectorCell.Online = iNWLOnlineValue;
					if (val != null)
					{
						_monitor.AddMonitorVariable(val, connectorCell);
					}
				}
			}
		}
		else if (bIsOperatorBox)
		{
			string text = ibtb.BoxType.ToUpperInvariant();
			if (enByPropertyOrParam)
			{
				if (onlineEn != null)
				{
					if (enoByPropertyOrParam)
					{
						connectorOutputMain.Online = onlineEn;
					}
					if (text == "AND" || text == "OR")
					{
						NWLCalculatedOnlineValue nWLCalculatedOnlineValue = null;
						if (pinGroup.InputPins != null && pinGroup.InputPins.Count() >= 1)
						{
							nWLCalculatedOnlineValue = new NWLCalculatedOnlineValue(pinGroup.InputPins.Count() - 1, text, -1L, _ovTable, _bFlowControlEnabled);
							for (int j = 1; j < pinGroup.InputPins.Count(); j++)
							{
								nWLCalculatedOnlineValue.SetInput(j - 1, pinGroup.InputPins[j].ConnectorCell.Online);
							}
						}
						else
						{
							nWLCalculatedOnlineValue = new NWLCalculatedOnlineValue(2, text, -1L, _ovTable, _bFlowControlEnabled);
							nWLCalculatedOnlineValue.SetInput(0, boxCell.Online);
							nWLCalculatedOnlineValue.SetInput(1, onlineBoxOutput);
						}
						pinGroup.OutputPins[enoByPropertyOrParam ? 1 : 0].ConnectorCell.Online = nWLCalculatedOnlineValue;
					}
					else
					{
						try
						{
							string boxSnippet = GetBoxSnippet(ibtb);
							INWLOnlineValue online = null;
							GetOnlineVarRef(boxSnippet, ((INWLItem)ibtb).Id, out var varRef3, out var onlineVarRef);
							if (onlineVarRef != null)
							{
								online = new NWLVarRefOnlineValue(varRef3, onlineVarRef);
							}
							pinGroup.OutputPins[enoByPropertyOrParam ? 1 : 0].ConnectorCell.Online = online;
						}
						catch
						{
						}
					}
				}
			}
			else if (connectorOutputMain != null && onlineBoxOutput != null)
			{
				connectorOutputMain.Online = onlineBoxOutput;
			}
		}
		else if ((int)ibtb.CallType == 87 && connectorOutputMain != null && onlineBoxOutput != null)
		{
			connectorOutputMain.Online = onlineBoxOutput;
		}
		if (pinGroup is PrimaryPinGroup && onlineEn != null && enoByPropertyOrParam && connectorOutputMain != null)
		{
			connectorOutputMain.Online = onlineEn;
		}
	}
}
