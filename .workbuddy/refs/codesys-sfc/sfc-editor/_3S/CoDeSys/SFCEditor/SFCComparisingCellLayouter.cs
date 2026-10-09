#define DEBUG
using System;
using System.Diagnostics;
using System.Drawing;
using _3S.CoDeSys.OnlineUI;
using _3S.CoDeSys.ProjectCompare;
using _3S.CoDeSys.SFCObject;
using _3S.CoDeSys.Utilities;

namespace _3S.CoDeSys.SFCEditor;

internal class SFCComparisingCellLayouter : SFCCellLayouter, ISFCElementVisitor
{
	private SFCDiff _sfcDiff;

	private bool _bLeft;

	private LDictionary<int, HeightInfo> _heightInfos;

	private bool _bFirstPass;

	public LDictionary<int, HeightInfo> Heights => _heightInfos;

	public SFCComparisingCellLayouter(int nProjectHandle, Guid objGuid, SFCGfxAdapter adapter, OnlineState onlineState, bool bToplevel, bool bCalcActiveTransOnly, bool bReadOnly, SFCDiff sfcDiff, bool bLeft, LDictionary<int, HeightInfo> heightInfos)
		: base(nProjectHandle, objGuid, adapter, onlineState, bToplevel, bCalcActiveTransOnly, bReadOnly)
	{
		//IL_0004: Unknown result type (might be due to invalid IL or missing references)
		_sfcDiff = sfcDiff;
		_bLeft = bLeft;
		if (heightInfos == null)
		{
			_heightInfos = new LDictionary<int, HeightInfo>();
			_bFirstPass = true;
		}
		else
		{
			_heightInfos = heightInfos;
			_bFirstPass = false;
		}
	}

	private void PreProcessElement(ISFCElement sfcElement)
	{
		//IL_0009: Unknown result type (might be due to invalid IL or missing references)
		//IL_0020: Unknown result type (might be due to invalid IL or missing references)
		if (!_bFirstPass)
		{
			AcceptState acceptState = (AcceptState)0;
			_ = _sfcDiff.GetDiffItem(sfcElement, _bLeft, out acceptState, out var nIndex).DiffState;
			Debug.Assert(_adapter.GetCell(((ISFCItem)sfcElement).Id) is SFCCell);
			if (_heightInfos.TryGetValue(nIndex, out var value))
			{
				LowestPoint(value.Rectangle.Bottom);
			}
		}
		else
		{
			LowestPoint(0);
		}
	}

	private void PostProcessElement(ISFCElement sfcElement)
	{
		//IL_0001: Unknown result type (might be due to invalid IL or missing references)
		//IL_001a: Unknown result type (might be due to invalid IL or missing references)
		//IL_001f: Unknown result type (might be due to invalid IL or missing references)
		//IL_0150: Unknown result type (might be due to invalid IL or missing references)
		//IL_016a: Expected I4, but got Unknown
		//IL_007f: Unknown result type (might be due to invalid IL or missing references)
		//IL_0099: Expected I4, but got Unknown
		//IL_01de: Unknown result type (might be due to invalid IL or missing references)
		//IL_016f: Unknown result type (might be due to invalid IL or missing references)
		//IL_019a: Unknown result type (might be due to invalid IL or missing references)
		//IL_009e: Unknown result type (might be due to invalid IL or missing references)
		//IL_0117: Unknown result type (might be due to invalid IL or missing references)
		//IL_00d4: Unknown result type (might be due to invalid IL or missing references)
		//IL_01e1: Unknown result type (might be due to invalid IL or missing references)
		//IL_01e3: Invalid comparison between Unknown and I4
		//IL_0172: Unknown result type (might be due to invalid IL or missing references)
		//IL_0174: Invalid comparison between Unknown and I4
		//IL_019d: Unknown result type (might be due to invalid IL or missing references)
		//IL_019f: Invalid comparison between Unknown and I4
		//IL_00a1: Unknown result type (might be due to invalid IL or missing references)
		//IL_00a3: Invalid comparison between Unknown and I4
		//IL_011a: Unknown result type (might be due to invalid IL or missing references)
		//IL_011c: Invalid comparison between Unknown and I4
		//IL_00d7: Unknown result type (might be due to invalid IL or missing references)
		//IL_00d9: Invalid comparison between Unknown and I4
		AcceptState acceptState = (AcceptState)0;
		int nIndex;
		IDiffItem diffItem = _sfcDiff.GetDiffItem(sfcElement, _bLeft, out acceptState, out nIndex);
		DiffState diffState = diffItem.DiffState;
		SFCCell sFCCell = _adapter.GetCell(((ISFCItem)sfcElement).Id) as SFCCell;
		Debug.Assert(sFCCell != null);
		if (_heightInfos == null)
		{
			_heightInfos = new LDictionary<int, HeightInfo>();
		}
		if (_bFirstPass)
		{
			_heightInfos.Add(nIndex, base.HeightInformation);
			return;
		}
		SFCCell sFCCell2 = null;
		if (_bLeft)
		{
			switch ((int)diffState)
			{
			case 1:
				if ((int)acceptState != 0)
				{
					if ((int)acceptState != 1)
					{
						Debug.Fail("Unexpected accept-state");
						return;
					}
					sFCCell2 = ReplaceCellByVirtualCell(sFCCell);
					sFCCell2.Accepted = true;
				}
				else
				{
					sFCCell.Added = true;
				}
				break;
			case 4:
				if ((int)acceptState != 0)
				{
					if ((int)acceptState != 1)
					{
						Debug.Fail("Unexpected accept-state");
						return;
					}
					sFCCell.Accepted = true;
				}
				else if (diffItem.LeftItem == null)
				{
					sFCCell2 = ReplaceCellByVirtualCell(sFCCell);
				}
				else
				{
					sFCCell.Changed = true;
				}
				break;
			case 2:
				if ((int)acceptState != 0)
				{
					if ((int)acceptState != 1)
					{
						Debug.Fail("Unexpected accept-state");
						return;
					}
					sFCCell.Accepted = true;
				}
				else
				{
					sFCCell2 = ReplaceCellByVirtualCell(sFCCell);
				}
				break;
			default:
				throw new ApplicationException("Unexpected diff state for left item");
			case 0:
				break;
			}
		}
		else
		{
			switch ((int)diffState)
			{
			case 2:
				if ((int)acceptState != 0)
				{
					if ((int)acceptState != 1)
					{
						Debug.Fail("Unexpected accept-state");
						return;
					}
					sFCCell.Accepted = true;
				}
				else
				{
					sFCCell.Deleted = true;
				}
				break;
			case 4:
				if ((int)acceptState != 0)
				{
					if ((int)acceptState != 1)
					{
						Debug.Fail("Unexpected accept-state");
						return;
					}
					sFCCell.Accepted = true;
				}
				else if (diffItem.RightItem == null)
				{
					sFCCell2 = ReplaceCellByVirtualCell(sFCCell);
				}
				else
				{
					sFCCell.Changed = true;
				}
				break;
			case 1:
				sFCCell2 = ReplaceCellByVirtualCell(sFCCell);
				if ((int)acceptState != 0)
				{
					if ((int)acceptState != 1)
					{
						Debug.Fail("Unexpected accept-state");
						return;
					}
					sFCCell2.Accepted = true;
				}
				break;
			default:
				throw new ApplicationException("Unexpected diff state for right item");
			case 0:
				break;
			}
		}
		if (!_bFirstPass && _heightInfos.TryGetValue(nIndex, out var value))
		{
			base.HeightInformation = value;
		}
	}

	private SFCCell ReplaceCellByVirtualCell(SFCCell sfcCell)
	{
		if (!_bFirstPass)
		{
			object tag = sfcCell.Tag;
			Rectangle boundingBoxElement = sfcCell.BoundingBoxElement;
			Rectangle boundingBoxWithSubelements = sfcCell.BoundingBoxWithSubelements;
			int lineX = sfcCell.LineX;
			int lineY = sfcCell.LineY;
			int lineHeight = sfcCell.LineHeight;
			_adapter.RemoveCell(sfcCell);
			SFCVirtualCell sFCVirtualCell = new SFCVirtualCell(_adapter);
			sFCVirtualCell.ConnectionLine(lineX, lineY, lineHeight);
			sFCVirtualCell.SetSelectionRectangle(boundingBoxWithSubelements);
			sFCVirtualCell.Bounds = boundingBoxElement;
			sFCVirtualCell.Size = boundingBoxElement.Size;
			sFCVirtualCell.Tag = tag;
			_adapter.AddCell(sFCVirtualCell);
			return sFCVirtualCell;
		}
		return sfcCell;
	}

	void ISFCElementVisitor.VisitSegment(ISFCSegment sfcsegment)
	{
		VisitSegment(sfcsegment);
	}

	void ISFCElementVisitor.VisitTransition(ISFCTransition sfctrans)
	{
		PreProcessElement((ISFCElement)(object)sfctrans);
		VisitTransition(sfctrans);
		PostProcessElement((ISFCElement)(object)sfctrans);
	}

	void ISFCElementVisitor.VisitStep(ISFCStep sfcstep)
	{
		PreProcessElement((ISFCElement)(object)sfcstep);
		VisitStep(sfcstep);
		PostProcessElement((ISFCElement)(object)sfcstep);
	}

	void ISFCElementVisitor.VisitBranch(ISFCBranch sfcbranch)
	{
		PreProcessElement((ISFCElement)(object)sfcbranch);
		VisitBranch(sfcbranch);
		PostProcessElement((ISFCElement)(object)sfcbranch);
	}

	void ISFCElementVisitor.VisitJump(ISFCJump sfcjump)
	{
		PreProcessElement((ISFCElement)(object)sfcjump);
		VisitJump(sfcjump);
		PostProcessElement((ISFCElement)(object)sfcjump);
	}

	void ISFCElementVisitor.VisitMacro(ISFCMacro sfcmacro)
	{
		PreProcessElement((ISFCElement)(object)sfcmacro);
		VisitMacro(sfcmacro);
		PostProcessElement((ISFCElement)(object)sfcmacro);
	}

	void ISFCElementVisitor.VisitActionAssociation(ISFCActionAssociation sfcaa)
	{
		PreProcessElement((ISFCElement)(object)sfcaa);
		VisitActionAssociation(sfcaa);
		PostProcessElement((ISFCElement)(object)sfcaa);
	}
}
