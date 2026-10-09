#define DEBUG
using System;
using System.Diagnostics;
using System.Drawing;
using _3S.CoDeSys.CommonUtility.GenericValue;
using _3S.CoDeSys.Core.LanguageModel;
using _3S.CoDeSys.Core.Objects;
using _3S.CoDeSys.Core.Online;
using _3S.CoDeSys.Core.Printing;
using _3S.CoDeSys.OnlineUI;
using _3S.CoDeSys.PropertyObject;
using _3S.CoDeSys.SFCObject;
using _3S.CoDeSys.TransitionObject;
using _3S.CoDeSys.Utilities;

namespace _3S.CoDeSys.SFCEditor;

internal class SFCCellLayouter : ISFCElementVisitor
{
	private const int TEXTOFFSET = 4;

	private const int TEXTOFFSET_Y = 2;

	private Rectangle _rect;

	private Point _curPos;

	private bool _bFirstStep = true;

	private bool _bToplevel;

	private bool _bCalcActiveTransOnly;

	private OnlineVarRefEventHandler _ehVarRef;

	protected SFCGfxAdapter _adapter;

	private int _nProjectHandle;

	private Guid _objGuid;

	private OnlineState _onlineState;

	private bool _bReadOnly;

	private int _nPageWidth = -1;

	private int _nPageHeight = -1;

	private int _nPageYOffset = -1;

	private int _yLowestCurPos;

	private LList<ISFCMacro> _macros;

	private bool _bExpandMacro;

	private int StepSizeWidth => _adapter.StepWidth * _adapter.GridSize;

	private int StepSizeHeight => _adapter.StepHeight * _adapter.GridSize + 8 + InternalActionSize;

	private int ActionSizeWidth => _adapter.ActionWidth * _adapter.GridSize;

	private int ActionSizeHeight => _adapter.GridSize + 4;

	private int ActionTotalWidth => ActionSizeWidth + QualifierSizeWidth;

	private int BranchSizeWidth => StepSizeWidth;

	private int BranchSizeHeight => _adapter.GridSize;

	private int QualifierSizeWidth => _adapter.QualifierWidth * _adapter.GridSize;

	private int PropertySizeWidth => _adapter.PropertyWidth * _adapter.GridSize;

	private int PropertySizeHeight => _adapter.GridSize;

	private int PropertyCellsOffset => _adapter.GridSize;

	private int ActionPinLen => _adapter.GridSize;

	private int InternalActionSize => _adapter.GridSize + 2;

	private int TopPinXOffset => StepSizeWidth / 2;

	private int SegmentPaintOffset => _adapter.GridSize;

	private int GridSize => _adapter.GridSize / 2;

	public HeightInfo HeightInformation
	{
		get
		{
			return new HeightInfo(_rect, _curPos);
		}
		set
		{
			_rect.Height = value.Rectangle.Height;
			_curPos.Y = value.Point.Y;
		}
	}

	public ISFCMacro[] Macros
	{
		get
		{
			if (_macros == null)
			{
				return null;
			}
			return _macros.ToArray();
		}
	}

	public SFCCellLayouter(int nProjectHandle, Guid objGuid, SFCGfxAdapter adapter, OnlineState onlineState, bool bToplevel, bool bCalcActiveTransOnly, bool bReadOnly)
	{
		//IL_0038: Unknown result type (might be due to invalid IL or missing references)
		//IL_003a: Unknown result type (might be due to invalid IL or missing references)
		_adapter = adapter;
		_nProjectHandle = nProjectHandle;
		_objGuid = objGuid;
		_onlineState = onlineState;
		_curPos = new Point(SegmentPaintOffset, SegmentPaintOffset);
		_bToplevel = bToplevel;
		_ehVarRef = _adapter.OnlineVarRefChanged;
		_bCalcActiveTransOnly = bCalcActiveTransOnly;
		_bReadOnly = bReadOnly;
	}

	public SFCCellLayouter(int nProjectHandle, Guid objGuid, SFCGfxAdapter adapter, IPrintContext ctx, bool bReadOnly)
	{
		//IL_002f: Unknown result type (might be due to invalid IL or missing references)
		_adapter = adapter;
		_onlineState = default(OnlineState);
		_curPos = new Point(2, 0);
		_bToplevel = true;
		_ehVarRef = null;
		_bReadOnly = bReadOnly;
		int num = ctx.FullPageRect.Width;
		int num2 = ctx.FullPageRect.Height;
		_nPageYOffset = ctx.FullPageRect.Height - ctx.ThisPageRect.Height;
		if (num < Math.Max(StepSizeWidth, ActionTotalWidth))
		{
			num = -1;
		}
		if (num2 < StepSizeHeight + 2 * GridSize)
		{
			num2 = -1;
		}
		_nPageWidth = num;
		_nPageHeight = num2;
	}

	protected void LayoutPropertyCell(ISFCElement element, SFCPropertyTextCell cell)
	{
		ISFCAttribute attribute = ((ISFCAttributeContainer)element).GetAttribute(cell.AttributeGuid);
		string text;
		if (attribute.Value is IEnumValue)
		{
			IGenericValue value = attribute.Value;
			IGenericValue obj = ((value is IEnumValue) ? value : null);
			text = ((IEnumValueBase)obj).GetDisplayIdentifier(((IEnumValue)obj).LongValue);
		}
		else
		{
			text = attribute.Value.SymbolicValue;
		}
		cell.Text = text;
		if (text.Length > 0)
		{
			int num = PropertySizeHeight;
			ISFCAttributeDescription attributeDescription = _adapter.Implementation.GetAttributeDescription(attribute.AttributeId);
			ISFCAttributeDescription3 val = (ISFCAttributeDescription3)(object)((attributeDescription is ISFCAttributeDescription3) ? attributeDescription : null);
			if (val != null && val.MultiLineEdit)
			{
				num = cell.GetPreferredHeight(PropertySizeWidth);
				num = (num + PropertySizeHeight - 1) / PropertySizeHeight * PropertySizeHeight;
			}
			AdaptCurrentXPos(PropertySizeWidth);
			AdaptCurrentYPos(num);
			cell.LocalVisible = true;
			cell.Location = new Point(_curPos.X, _curPos.Y);
			cell.Size = new Size(PropertySizeWidth, num);
			_rect = new Rectangle(_curPos, cell.Size);
		}
		else
		{
			cell.LocalVisible = false;
			cell.Location = new Point(0, 0);
			cell.Size = new Size(0, 0);
			_rect = new Rectangle(_curPos, new Size(0, 0));
		}
	}

	protected void LayoutMonitoringCell(SFCMonitoringTextCell cell)
	{
		if (_onlineState.InstancePath != null)
		{
			string text = _onlineState.InstancePath + "." + cell.Expression;
			IVarRef varReference = ((ILanguageModelManager)APEnvironment.LanguageModelMgr).GetVarReference(text);
			if (varReference.AddressInfo != null && !varReference.GetFlag((VarRefFlag)2))
			{
				IOnlineVarRef obj = APEnvironment.OnlineMgr.CreateWatch(varReference);
				IOnlineVarRef2 val = (IOnlineVarRef2)(object)((obj is IOnlineVarRef2) ? obj : null);
				if (val != null)
				{
					val.Tag = cell;
					cell.OnlineVarRef = (IOnlineVarRef)(object)val;
					if (_ehVarRef != null)
					{
						((IOnlineVarRef)val).Changed += _ehVarRef;
					}
				}
			}
			cell.LocalVisible = true;
			cell.Location = new Point(_curPos.X, _curPos.Y);
			cell.Size = new Size(PropertySizeWidth, PropertySizeHeight);
			_rect = new Rectangle(_curPos, cell.Size);
		}
		else
		{
			cell.LocalVisible = false;
			cell.Location = new Point(0, 0);
			cell.Size = new Size(0, 0);
			_rect = new Rectangle(_curPos, new Size(0, 0));
		}
	}

	private void AdaptCurrentXPos(int nWidth)
	{
		if (_nPageWidth > 0)
		{
			int num = _curPos.X / _nPageWidth;
			if (num != (_curPos.X + nWidth) / _nPageWidth)
			{
				_curPos.X = (num + 1) * _nPageWidth + SegmentPaintOffset;
			}
		}
	}

	private void AdaptCurrentYPos(int nHeight)
	{
		if (_nPageHeight > 0)
		{
			int num = (_nPageYOffset + _curPos.Y) / _nPageHeight;
			if (num != (_curPos.Y + _nPageYOffset + nHeight) / _nPageHeight)
			{
				_curPos.Y = (num + 1) * _nPageHeight + 1 - _nPageYOffset;
			}
		}
	}

	private void AddMonitoring(SFCMonitoringCell cell, string stVariable)
	{
		if (_onlineState.InstancePath == null)
		{
			return;
		}
		string text = _onlineState.InstancePath + "." + stVariable;
		IVarRef varReference = ((ILanguageModelManager)APEnvironment.LanguageModelMgr).GetVarReference(text);
		if (varReference.AddressInfo == null || varReference.GetFlag((VarRefFlag)2))
		{
			return;
		}
		IOnlineVarRef obj = APEnvironment.OnlineMgr.CreateWatch(varReference);
		IOnlineVarRef2 val = (IOnlineVarRef2)(object)((obj is IOnlineVarRef2) ? obj : null);
		if (val != null)
		{
			val.Tag = cell;
			cell.OnlineVarRef = (IOnlineVarRef)(object)val;
			if (_ehVarRef != null)
			{
				((IOnlineVarRef)val).Changed += _ehVarRef;
			}
		}
	}

	private void AddValidatedMonitoring(SFCValidatedMonitoringCell cell, string stVariableValid)
	{
		if (_onlineState.InstancePath == null || stVariableValid == null || stVariableValid.Length <= 0)
		{
			return;
		}
		string text = _onlineState.InstancePath + "." + stVariableValid;
		IVarRef varReference = ((ILanguageModelManager)APEnvironment.LanguageModelMgr).GetVarReference(text);
		if (varReference.AddressInfo == null || varReference.GetFlag((VarRefFlag)2))
		{
			return;
		}
		IOnlineVarRef obj = APEnvironment.OnlineMgr.CreateWatch(varReference);
		IOnlineVarRef2 val = (IOnlineVarRef2)(object)((obj is IOnlineVarRef2) ? obj : null);
		if (val != null)
		{
			val.Tag = cell;
			cell.OnlineVarRefValid = (IOnlineVarRef)(object)val;
			if (_ehVarRef != null)
			{
				((IOnlineVarRef)val).Changed += _ehVarRef;
			}
		}
	}

	public void VisitSegment(ISFCSegment sfcsegment)
	{
		Rectangle rect = new Rectangle(_curPos, new Size(0, 0));
		Point curPos = _curPos;
		for (int i = 0; i < sfcsegment.ElementCount; i++)
		{
			((ISFCElement)sfcsegment.GetElement(i)).Accept((ISFCElementVisitor)(object)this);
			rect.Height += _rect.Height;
			_curPos.Y += _rect.Height;
			if (rect.Width < _rect.Width)
			{
				rect.Width = _rect.Width;
			}
		}
		if (rect.Width < StepSizeWidth)
		{
			rect.Width = StepSizeWidth;
		}
		_curPos.Y = curPos.Y;
		_rect = rect;
	}

	public void VisitBranch(ISFCBranch sfcbranch)
	{
		_bToplevel = false;
		SFCBranchCell sFCBranchCell = _adapter.GetCell(((ISFCItem)sfcbranch).Id) as SFCBranchCell;
		Debug.Assert(sFCBranchCell != null);
		Rectangle rect = new Rectangle(_curPos, new Size(0, 0));
		Point curPos = _curPos;
		AdaptCurrentXPos(BranchSizeWidth);
		AdaptCurrentYPos(BranchSizeHeight);
		int num = _curPos.Y - curPos.Y;
		int num2 = _curPos.X - curPos.X;
		sFCBranchCell.ClearSegmentInfo();
		int num3 = BranchSizeHeight / 2;
		int num4 = num3;
		int topPinXOffset = TopPinXOffset;
		int y = _curPos.Y;
		_curPos.Y += BranchSizeHeight;
		int x = _curPos.X;
		int x2 = _curPos.X;
		for (int i = 0; i < sfcbranch.SegmentCount; i++)
		{
			int x3 = _curPos.X;
			int num5 = 0;
			int num6 = 0;
			if (i == sfcbranch.SegmentCount - 1)
			{
				int x4 = _curPos.X;
				int y2 = _curPos.Y;
				_curPos.X = _curPos.X - curPos.X + PropertyCellsOffset;
				_curPos.Y = 0;
				foreach (SFCCell cell2 in sFCBranchCell.Cells)
				{
					if (cell2 is SFCPropertyTextCell cell)
					{
						LayoutPropertyCell((ISFCElement)(object)sfcbranch, cell);
						num6 += _rect.Height;
						_curPos.Y += _rect.Height;
						if (num5 < _rect.Width)
						{
							num5 = _rect.Width;
						}
					}
				}
				if (num5 > 0)
				{
					num5 += PropertyCellsOffset + _curPos.X - x4;
				}
				_curPos.X = x4;
				if (num6 > 0)
				{
					_curPos.Y = y + num6;
					num4 += num6 - BranchSizeHeight;
				}
				else
				{
					_curPos.Y = y2;
				}
			}
			ISFCSegment segment = sfcbranch.GetSegment(i);
			((ISFCElement)segment).Accept((ISFCElementVisitor)(object)this);
			rect.Width += _rect.Width + _curPos.X - x3 + num5;
			if (i > 0)
			{
				rect.Width += SegmentPaintOffset;
			}
			x = _curPos.X;
			int nPos = 0;
			if (segment.ElementCount > 0)
			{
				SFCVirtualJumpFinder sFCVirtualJumpFinder = new SFCVirtualJumpFinder();
				((ISFCElement)segment).Accept((ISFCElementVisitor)(object)sFCVirtualJumpFinder);
				if (!sFCVirtualJumpFinder.IsJump)
				{
					x2 = _curPos.X;
					nPos = _curPos.Y - curPos.Y - num + _rect.Height;
				}
			}
			sFCBranchCell.AddSegmentPosition(_curPos.X - curPos.X + topPinXOffset - num2);
			sFCBranchCell.AddSegmentHeight(nPos);
			_curPos.X += _rect.Width + SegmentPaintOffset;
			int num7 = _rect.Height;
			if (num6 > 0)
			{
				num7 += num6 - BranchSizeHeight;
			}
			if (rect.Height < num7)
			{
				rect.Height = num7;
			}
		}
		_curPos = curPos;
		x -= _curPos.X + num2;
		x2 -= _curPos.X + num2;
		rect.Height += 2 * BranchSizeHeight;
		rect.Height += num;
		rect.Width += num2;
		_rect = rect;
		_curPos = curPos;
		sFCBranchCell.Parallel = sfcbranch.Parallel;
		sFCBranchCell.YOffsetTop = num;
		sFCBranchCell.PinLen = num3;
		sFCBranchCell.PinLenLast = num4;
		sFCBranchCell.XOffset = topPinXOffset;
		sFCBranchCell.XEndUpper = x + topPinXOffset;
		sFCBranchCell.XEndLower = x2 + topPinXOffset;
		sFCBranchCell.Location = new Point(_curPos.X + topPinXOffset + num2, _curPos.Y + num);
		sFCBranchCell.LayoutHeight = rect.Height;
		sFCBranchCell.LayoutWidth = rect.Width;
		sFCBranchCell.Size = new Size(x + 1, BranchSizeHeight);
		SFCTextCell sFCTextCell = _adapter.GetCell(((ISFCItem)((ISFCElement)sfcbranch).Name).Id) as SFCTextCell;
		Debug.Assert(sFCTextCell != null);
		sFCTextCell.Text = ((ISFCElement)sfcbranch).Name.Value.Value;
		sFCTextCell.ReadOnly = IsOnline() || _bReadOnly;
		sFCTextCell.Location = new Point(4 - topPinXOffset, sFCBranchCell.YOffsetTop + num3 - _adapter.GridSize / 2);
		sFCTextCell.Attributes = (Common.CheckInvalidChars(((ISFCElement)sfcbranch).Name.Value.Value) ? _adapter.OperandTextAttrs : _adapter.ErrorTextAttrs);
		if (sFCBranchCell.Parallel)
		{
			sFCTextCell.LocalEnabled = true;
			sFCTextCell.LocalVisible = true;
			sFCTextCell.Editable = true;
		}
		else
		{
			sFCTextCell.LocalEnabled = false;
			sFCTextCell.LocalVisible = false;
			sFCTextCell.Editable = false;
		}
		sFCTextCell.Editable = !_bReadOnly;
		sFCTextCell.Size = new Size(topPinXOffset - 8, _adapter.GridSize);
		SFCBranchPostCell obj = _adapter.GetCell(((ISFCItem)sfcbranch).Id, 1) as SFCBranchPostCell;
		Debug.Assert(obj != null);
		Rectangle absoluteBounds = sFCBranchCell.AbsoluteBounds;
		obj.Location = new Point(y: absoluteBounds.Top + sFCBranchCell.LayoutHeight - sFCBranchCell.YOffsetTop - sFCBranchCell.PinLen - _adapter.GridSize / 2, x: absoluteBounds.Left);
		obj.Size = sFCBranchCell.Size;
	}

	public void VisitTransition(ISFCTransition sfctrans)
	{
		bool @object = false;
		bool flag = false;
		string stName = ((ISFCElement)sfctrans).Name.Value.Value.Trim();
		IMetaObjectStub transitionSubObjectByName = Common.GetTransitionSubObjectByName(_nProjectHandle, _objGuid, stName, bForceLoadLibraries: false);
		if (transitionSubObjectByName != null && (typeof(ITransitionObject).IsAssignableFrom(transitionSubObjectByName.ObjectType) || typeof(IPropertyObject).IsAssignableFrom(transitionSubObjectByName.ObjectType)))
		{
			@object = true;
			if (Common.IsTransitionObjectEmbedded(transitionSubObjectByName))
			{
				flag = true;
			}
		}
		SFCTransitionCell sFCTransitionCell = _adapter.GetCell(((ISFCItem)sfctrans).Id) as SFCTransitionCell;
		Debug.Assert(sFCTransitionCell != null);
		int y = _curPos.Y;
		int num = 2 * GridSize;
		AdaptCurrentXPos(StepSizeWidth);
		AdaptCurrentYPos(num);
		int num2 = _curPos.Y - y;
		sFCTransitionCell.YOffset = GridSize + num2;
		int num3 = TopPinXOffset - _adapter.GridSize / 2;
		sFCTransitionCell.Location = new Point(_curPos.X + num3, y);
		sFCTransitionCell.Size = new Size(_adapter.GridSize, num + num2);
		sFCTransitionCell.TopPinXOffset = TopPinXOffset - num3;
		sFCTransitionCell.Object = @object;
		AddMonitoring(sFCTransitionCell, _adapter.GetNeutralString((ISFCItem)(object)sfctrans, ((ISFCElement)sfctrans).VariableName));
		if (_bCalcActiveTransOnly)
		{
			AddValidatedMonitoring(sFCTransitionCell, _adapter.GetNeutralString((ISFCItem)(object)sfctrans, ((ISFCElement)sfctrans).VariableName) + "__");
		}
		SFCTextCell sFCTextCell = _adapter.GetCell(((ISFCItem)((ISFCElement)sfctrans).Name).Id) as SFCTextCell;
		Debug.Assert(sFCTextCell != null);
		sFCTextCell.Text = ((ISFCElement)sfctrans).Name.Value.Value;
		sFCTextCell.ReadOnly = IsOnline() || _bReadOnly || flag;
		sFCTextCell.Editable = !_bReadOnly;
		sFCTextCell.Location = new Point(sFCTransitionCell.Size.Width + 2, sFCTransitionCell.YOffset - _adapter.GridSize / 2);
		string text = ((ISFCElement)sfctrans).Name.Value.Value.ToUpperInvariant().Trim();
		if (text == "FALSE" || text == "TRUE")
		{
			sFCTextCell.Attributes = _adapter.BooleanLiteral;
		}
		else if (!Common.CheckInvalidChars(text))
		{
			sFCTextCell.Attributes = _adapter.ErrorTextAttrs;
		}
		else
		{
			sFCTextCell.Attributes = _adapter.OperandTextAttrs;
		}
		AdaptOperatorCellSize(sFCTextCell, _adapter);
		int num4 = 0;
		int num5 = 0;
		int x = _curPos.X;
		_curPos.X = sFCTransitionCell.LayoutRectangle.Width + PropertyCellsOffset;
		_curPos.Y = sFCTransitionCell.YOffset - _adapter.GridSize / 2;
		int x2 = _curPos.X;
		foreach (SFCCell cell2 in sFCTransitionCell.Cells)
		{
			if (cell2 is SFCPropertyTextCell cell)
			{
				LayoutPropertyCell((ISFCElement)(object)sfctrans, cell);
				num4 += _rect.Height;
				_curPos.Y += _rect.Height;
				if (num5 < _rect.Width)
				{
					num5 = _rect.Width;
				}
			}
		}
		if (num5 > 0)
		{
			num5 += _curPos.X - x2 + PropertyCellsOffset;
		}
		int num6 = sFCTransitionCell.LayoutRectangle.Height;
		if (num4 + sFCTransitionCell.YOffset - _adapter.GridSize / 2 > num6)
		{
			num6 = num4 + sFCTransitionCell.YOffset - _adapter.GridSize / 2;
		}
		_curPos.Y = y;
		_curPos.X = x;
		sFCTransitionCell.Size = new Size(sFCTransitionCell.Size.Width, num6);
		_rect = new Rectangle(_curPos, new Size(num3 + sFCTransitionCell.LayoutRectangle.Width + num5, num6));
		if (_rect.Bottom < _yLowestCurPos)
		{
			sFCTransitionCell.PinExtension = _yLowestCurPos - _rect.Bottom;
		}
		_bToplevel = false;
	}

	public void VisitJump(ISFCJump sfcjump)
	{
		SFCJumpCell sFCJumpCell = _adapter.GetCell(((ISFCItem)sfcjump).Id) as SFCJumpCell;
		Debug.Assert(sFCJumpCell != null);
		int y = _curPos.Y;
		int num = 3 * GridSize;
		AdaptCurrentXPos(StepSizeWidth);
		AdaptCurrentYPos(num);
		int num2 = _curPos.Y - y;
		sFCJumpCell.YOffset = 2 * GridSize + num2;
		int num3 = TopPinXOffset - _adapter.GridSize / 2;
		sFCJumpCell.Location = new Point(_curPos.X + num3, y);
		sFCJumpCell.Size = new Size(_adapter.GridSize, num + num2);
		sFCJumpCell.TopPinXOffset = TopPinXOffset - num3;
		SFCTextCell obj = _adapter.GetCell(((ISFCItem)((ISFCElement)sfcjump).Name).Id) as SFCTextCell;
		Debug.Assert(obj != null);
		obj.Text = ((ISFCElement)sfcjump).Name.Value.Value;
		obj.ReadOnly = IsOnline() || _bReadOnly;
		obj.Editable = !_bReadOnly;
		obj.Location = new Point(sFCJumpCell.Size.Width + 2, sFCJumpCell.YOffset - _adapter.GridSize / 2);
		obj.Attributes = (Common.CheckInvalidChars(((ISFCElement)sfcjump).Name.Value.Value) ? _adapter.OperandTextAttrs : _adapter.ErrorTextAttrs);
		AdaptOperatorCellSize(obj, _adapter);
		int num4 = 0;
		int num5 = 0;
		int x = _curPos.X;
		_curPos.X = sFCJumpCell.LayoutRectangle.Width + PropertyCellsOffset;
		_curPos.Y = sFCJumpCell.YOffset - _adapter.GridSize / 2;
		int x2 = _curPos.X;
		foreach (SFCCell cell2 in sFCJumpCell.Cells)
		{
			if (cell2 is SFCPropertyTextCell cell)
			{
				LayoutPropertyCell((ISFCElement)(object)sfcjump, cell);
				num4 += _rect.Height;
				_curPos.Y += _rect.Height;
				if (num5 < _rect.Width)
				{
					num5 = _rect.Width;
				}
			}
		}
		if (num5 > 0)
		{
			num5 += _curPos.X - x2 + PropertyCellsOffset;
		}
		int num6 = sFCJumpCell.LayoutRectangle.Height;
		if (num4 + sFCJumpCell.YOffset - _adapter.GridSize / 2 > num6)
		{
			num6 = num4 + sFCJumpCell.YOffset - _adapter.GridSize / 2;
		}
		_curPos.Y = y;
		_curPos.X = x;
		sFCJumpCell.Size = new Size(sFCJumpCell.Size.Width, num6);
		_rect = new Rectangle(_curPos, new Size(num3 + sFCJumpCell.LayoutRectangle.Width + num5, num6));
		_curPos.Y = y;
		_bToplevel = false;
	}

	public void VisitStep(ISFCStep sfcstep)
	{
		SFCStepCell sFCStepCell = _adapter.GetCell(((ISFCItem)sfcstep).Id) as SFCStepCell;
		Debug.Assert(sFCStepCell != null);
		AdaptCurrentXPos(StepSizeWidth);
		Point curPos = _curPos;
		AdaptCurrentYPos(StepSizeHeight + 2 * GridSize);
		int num2 = (sFCStepCell.YOffset = _curPos.Y - curPos.Y);
		if (!_bFirstStep || !_bToplevel)
		{
			sFCStepCell.YOffset += GridSize;
		}
		_bFirstStep = false;
		Common.GetActionSubObject(_nProjectHandle, _objGuid, sfcstep.MainAction);
		Common.GetActionSubObject(_nProjectHandle, _objGuid, sfcstep.EntryAction);
		Common.GetActionSubObject(_nProjectHandle, _objGuid, sfcstep.ExitAction);
		Rectangle rect = new Rectangle(curPos, new Size(0, 0));
		sFCStepCell.Location = new Point(_curPos.X, curPos.Y + sFCStepCell.YOffset);
		sFCStepCell.MainAction = Common.GetIdentifier(sfcstep.MainAction).Length > 0;
		sFCStepCell.Size = new Size(StepSizeWidth, StepSizeHeight);
		sFCStepCell.InitStep = sfcstep.InitStep;
		sFCStepCell.LowerPinHeight = GridSize;
		sFCStepCell.ActionPinLength = 0;
		sFCStepCell.ActionPinOffset = ActionSizeHeight / 2;
		sFCStepCell.TopPinXOffset = TopPinXOffset;
		if (sfcstep.ActionCount > 0)
		{
			sFCStepCell.ActionPinLength = ActionPinLen;
		}
		AddMonitoring(sFCStepCell, _adapter.GetNeutralString((ISFCItem)(object)sfcstep, ((ISFCElement)sfcstep).VariableName) + "._x");
		SFCTextCell obj = _adapter.GetCell(((ISFCItem)((ISFCElement)sfcstep).Name).Id) as SFCTextCell;
		Debug.Assert(obj != null);
		obj.Text = ((ISFCElement)sfcstep).Name.Value.Value;
		obj.ReadOnly = IsOnline() || _bReadOnly;
		obj.Editable = !_bReadOnly;
		obj.Location = new Point(4, 4);
		obj.Size = new Size(sFCStepCell.Size.Width - 8, _adapter.GridSize);
		obj.Attributes = (Common.CheckInvalidChars(((ISFCElement)sfcstep).Name.Value.Value) ? _adapter.StepTextAttrs : _adapter.ErrorTextAttrs);
		SFCInternalActionCell obj2 = _adapter.GetCell(((ISFCItem)sfcstep.EntryAction).Id) as SFCInternalActionCell;
		Debug.Assert(obj2 != null);
		obj2.Location = new Point(0, sFCStepCell.Size.Height - InternalActionSize);
		obj2.LocalVisible = Common.GetIdentifier(sfcstep.EntryAction).Length > 0;
		obj2.LocalEnabled = obj2.LocalVisible;
		obj2.Size = new Size(InternalActionSize, InternalActionSize);
		SFCInternalActionCell obj3 = _adapter.GetCell(((ISFCItem)sfcstep.ExitAction).Id) as SFCInternalActionCell;
		Debug.Assert(obj3 != null);
		obj3.Location = new Point(sFCStepCell.Size.Width - InternalActionSize, sFCStepCell.Size.Height - InternalActionSize);
		obj3.LocalVisible = Common.GetIdentifier(sfcstep.ExitAction).Length > 0;
		obj3.LocalEnabled = obj3.LocalVisible;
		obj3.Size = new Size(InternalActionSize, InternalActionSize);
		_curPos.Y = curPos.Y + sFCStepCell.YOffset;
		_curPos.X = sFCStepCell.AbsoluteBounds.Left + sFCStepCell.LayoutRectangle.Width;
		int x = _curPos.X;
		_curPos.X = sFCStepCell.Size.Width + PropertyCellsOffset;
		int x2 = _curPos.X;
		_curPos.Y = ((sfcstep.ActionCount > 0) ? ActionSizeHeight : 0);
		int num3 = 0;
		if (sfcstep.ActionCount > 0)
		{
			num3 = ActionSizeHeight;
		}
		int num4 = 0;
		foreach (SFCCell cell3 in sFCStepCell.Cells)
		{
			if (cell3 is SFCPropertyTextCell cell)
			{
				LayoutPropertyCell((ISFCElement)(object)sfcstep, cell);
				num3 += _rect.Height;
				_curPos.Y += _rect.Height;
				if (num4 < _rect.Width)
				{
					num4 = _rect.Width;
				}
			}
			else if (cell3 is SFCMonitoringTextCell cell2)
			{
				LayoutMonitoringCell(cell2);
				num3 += _rect.Height;
				_curPos.Y += _rect.Height;
				if (num4 < _rect.Width)
				{
					num4 = _rect.Width;
				}
			}
		}
		if (num4 > 0)
		{
			num4 += _curPos.X - x2;
		}
		_curPos.X = x;
		if (num4 > 0)
		{
			_curPos.X += num4 + PropertyCellsOffset;
		}
		_curPos.Y = curPos.Y + sFCStepCell.YOffset;
		int num5 = 0;
		int num6 = 0;
		for (int i = 0; i < sfcstep.ActionCount; i++)
		{
			((ISFCElement)sfcstep.GetActionAssociation(i)).Accept((ISFCElementVisitor)(object)this);
			num5 += _rect.Height;
			_curPos.Y += _rect.Height;
			if (num6 < _rect.Width)
			{
				num6 = _rect.Width;
			}
		}
		if (num6 > 0)
		{
			sFCStepCell.ActionPinLength += _curPos.X - x;
		}
		else
		{
			num6 = _curPos.X - x;
			if (num4 > 0)
			{
				_curPos.X -= PropertyCellsOffset;
			}
		}
		rect.Width = sFCStepCell.LayoutRectangle.Width + num6;
		rect.Height = Math.Max(Math.Max(num5, num3), sFCStepCell.Size.Height);
		rect.Height += sFCStepCell.YOffset + GridSize - num2;
		if (rect.Height < sFCStepCell.LayoutRectangle.Height)
		{
			rect.Height = sFCStepCell.LayoutRectangle.Height;
		}
		if (rect.Width < sFCStepCell.LayoutRectangle.Width)
		{
			rect.Width = sFCStepCell.LayoutRectangle.Width;
		}
		if (rect.Height > sFCStepCell.LayoutRectangle.Height)
		{
			sFCStepCell.LowerPinHeight = rect.Height - sFCStepCell.Size.Height - sFCStepCell.YOffset;
		}
		_curPos = curPos;
		_rect = rect;
		_bToplevel = false;
	}

	public void VisitActionAssociation(ISFCActionAssociation sfcaa)
	{
		SFCActionCell sFCActionCell = _adapter.GetCell(((ISFCItem)sfcaa).Id) as SFCActionCell;
		Debug.Assert(sFCActionCell != null);
		AdaptCurrentXPos(ActionTotalWidth);
		Point curPos = _curPos;
		AdaptCurrentYPos(ActionSizeHeight);
		int y = 2;
		int num = 4;
		sFCActionCell.XOffset = QualifierSizeWidth;
		sFCActionCell.Location = new Point(_curPos.X, _curPos.Y);
		sFCActionCell.Size = new Size(ActionTotalWidth, ActionSizeHeight);
		AddMonitoring(sFCActionCell, _adapter.GetNeutralString((ISFCItem)(object)sfcaa, ((ISFCElement)sfcaa).VariableName) + ".x");
		SFCTextCell obj = _adapter.GetCell(((ISFCItem)sfcaa.Qualifier).Id) as SFCTextCell;
		Debug.Assert(obj != null);
		obj.Text = sfcaa.Qualifier.Value.Value;
		obj.ReadOnly = IsOnline() || _bReadOnly;
		obj.Editable = !_bReadOnly;
		obj.Location = new Point(num, y);
		obj.Size = new Size(sFCActionCell.XOffset - 2 * num, _adapter.GridSize);
		obj.Attributes = (Common.CheckInvalidChars(sfcaa.Qualifier.Value.Value) ? _adapter.OperandTextAttrs : _adapter.ErrorTextAttrs);
		SFCTextCell obj2 = _adapter.GetCell(((ISFCItem)((ISFCElement)sfcaa).Name).Id) as SFCTextCell;
		Debug.Assert(obj2 != null);
		obj2.Text = ((ISFCElement)sfcaa).Name.Value.Value;
		obj2.ReadOnly = IsOnline() || _bReadOnly;
		obj2.Editable = !_bReadOnly;
		obj2.Location = new Point(sFCActionCell.XOffset + num, y);
		obj2.Size = new Size(ActionSizeWidth - 2 * num, _adapter.GridSize);
		obj2.Attributes = (Common.CheckInvalidChars(((ISFCElement)sfcaa).Name.Value.Value) ? _adapter.OperandTextAttrs : _adapter.ErrorTextAttrs);
		_curPos.X = sFCActionCell.LayoutRectangle.Width + PropertyCellsOffset;
		_curPos.Y = 0;
		int x = _curPos.X;
		int num2 = 0;
		int num3 = 0;
		foreach (SFCCell cell2 in sFCActionCell.Cells)
		{
			if (cell2 is SFCPropertyTextCell cell)
			{
				LayoutPropertyCell((ISFCElement)(object)sfcaa, cell);
				num2 += _rect.Height;
				_curPos.Y += _rect.Height;
				if (num3 < _rect.Width)
				{
					num3 = _rect.Width;
				}
			}
		}
		if (num3 > 0)
		{
			num3 += _curPos.X - x + PropertyCellsOffset;
		}
		int width = sFCActionCell.LayoutRectangle.Width + num3;
		int num4 = sFCActionCell.LayoutRectangle.Height;
		if (num4 < num2)
		{
			num4 = num2;
			sFCActionCell.Size = new Size(sFCActionCell.Size.Width, num4);
		}
		_curPos = curPos;
		_rect = new Rectangle(_curPos, new Size(width, num4));
	}

	public void VisitMacro(ISFCMacro sfcmacro)
	{
		if (_adapter.PrintMode && _bExpandMacro)
		{
			_bFirstStep = false;
			_bExpandMacro = false;
			((ISFCElement)sfcmacro.GetSegment()).Accept((ISFCElementVisitor)(object)this);
		}
		else
		{
			SFCMacroCell sFCMacroCell = _adapter.GetCell(((ISFCItem)sfcmacro).Id) as SFCMacroCell;
			Debug.Assert(sFCMacroCell != null);
			AdaptCurrentXPos(StepSizeWidth);
			Point curPos = _curPos;
			AdaptCurrentYPos(StepSizeHeight + 2 * GridSize);
			int num2 = (sFCMacroCell.YOffset = _curPos.Y - curPos.Y);
			if (!_bFirstStep || !_bToplevel)
			{
				sFCMacroCell.YOffset += GridSize;
			}
			_bFirstStep = false;
			sFCMacroCell.Location = new Point(_curPos.X, curPos.Y + sFCMacroCell.YOffset);
			sFCMacroCell.Size = new Size(StepSizeWidth, StepSizeHeight);
			sFCMacroCell.LowerPinHeight = GridSize;
			sFCMacroCell.TopPinXOffset = TopPinXOffset;
			SFCTextCell obj = _adapter.GetCell(((ISFCItem)((ISFCElement)sfcmacro).Name).Id) as SFCTextCell;
			Debug.Assert(obj != null);
			obj.Text = ((ISFCElement)sfcmacro).Name.Value.Value;
			obj.ReadOnly = IsOnline() || _bReadOnly;
			obj.Editable = !_bReadOnly;
			obj.Location = new Point(4, 4);
			obj.Attributes = (Common.CheckInvalidChars(((ISFCElement)sfcmacro).Name.Value.Value) ? _adapter.StepTextAttrs : _adapter.ErrorTextAttrs);
			obj.Size = new Size(sFCMacroCell.Size.Width - 8, _adapter.GridSize);
			_curPos.X = sFCMacroCell.LayoutRectangle.Width + PropertyCellsOffset;
			_curPos.Y = 0;
			int x = _curPos.X;
			int num3 = 0;
			int num4 = 0;
			foreach (SFCCell cell2 in sFCMacroCell.Cells)
			{
				if (cell2 is SFCPropertyTextCell cell)
				{
					LayoutPropertyCell((ISFCElement)(object)sfcmacro, cell);
					num3 += _rect.Height;
					_curPos.Y += _rect.Height;
					if (num4 < _rect.Width)
					{
						num4 = _rect.Width;
					}
				}
			}
			if (num4 > 0)
			{
				num4 += _curPos.X - x + PropertyCellsOffset;
			}
			int width = sFCMacroCell.LayoutRectangle.Width + num4;
			int num5 = sFCMacroCell.LayoutRectangle.Height;
			if (num5 < num2 + num3)
			{
				num5 = num2 + num3;
				sFCMacroCell.LowerPinHeight = num5 - sFCMacroCell.Size.Height - sFCMacroCell.YOffset;
			}
			if (_adapter.PrintMode)
			{
				if (_macros == null)
				{
					_macros = new LList<ISFCMacro>();
				}
				_macros.Add(sfcmacro);
			}
			sFCMacroCell.ClearOnlineVarRefs();
			if (_onlineState.InstancePath != null)
			{
				SFCMacroOnlineVarRefCollector sFCMacroOnlineVarRefCollector = new SFCMacroOnlineVarRefCollector(sFCMacroCell, _onlineState.InstancePath, _ehVarRef, _adapter);
				((ISFCElement)sfcmacro).Accept((ISFCElementVisitor)(object)sFCMacroOnlineVarRefCollector);
			}
			_curPos = curPos;
			_rect = new Rectangle(_curPos, new Size(width, num5));
		}
		_bToplevel = false;
	}

	public static void AdaptOperatorCellSize(SFCCell cell, SFCGfxAdapter adapter)
	{
		cell.Size = new Size(3 * adapter.GridSize, adapter.GridSize);
		if (cell.PreferredSize.Width > cell.Size.Width)
		{
			cell.Size = cell.PreferredSize;
		}
	}

	private bool IsOnline()
	{
		return _onlineState.OnlineApplication != Guid.Empty;
	}

	public void LowestPoint(int yAmount)
	{
		_yLowestCurPos = yAmount;
	}

	internal void ExpandMacro(ISFCMacro sfcmacro, SFCTextInfoCell textInfoCell)
	{
		int num = _nPageHeight - (_rect.Height + _nPageYOffset + _curPos.Y) % _nPageHeight;
		_curPos.Y += _rect.Height + num;
		_bExpandMacro = true;
		_macros = null;
		Debug.Assert(textInfoCell != null);
		textInfoCell.ReadOnly = true;
		textInfoCell.Editable = false;
		textInfoCell.Location = new Point(_curPos.X, _curPos.Y);
		AdaptOperatorCellSize(textInfoCell, _adapter);
		_curPos.Y += textInfoCell.Height + _adapter.GridSize;
		VisitMacro(sfcmacro);
	}
}
