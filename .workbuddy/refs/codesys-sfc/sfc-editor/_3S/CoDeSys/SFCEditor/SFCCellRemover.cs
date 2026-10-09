using _3S.CoDeSys.SFCObject;

namespace _3S.CoDeSys.SFCEditor;

internal class SFCCellRemover : ISFCElementVisitor
{
	private SFCGfxAdapter _adapter;

	public SFCCellRemover(SFCGfxAdapter adapter)
	{
		_adapter = adapter;
	}

	public void VisitSegment(ISFCSegment sfcsegment)
	{
		for (int i = 0; i < sfcsegment.ElementCount; i++)
		{
			((ISFCElement)sfcsegment.GetElement(i)).Accept((ISFCElementVisitor)(object)this);
		}
	}

	public void VisitBranch(ISFCBranch sfcbranch)
	{
		SFCBranchCell sFCBranchCell = _adapter.GetCell(((ISFCItem)sfcbranch).Id) as SFCBranchCell;
		SFCBranchPostCell sFCBranchPostCell = _adapter.GetCell(((ISFCItem)sfcbranch).Id, 1) as SFCBranchPostCell;
		if (sFCBranchCell != null)
		{
			_adapter.RemoveCell(sFCBranchCell);
		}
		if (sFCBranchPostCell != null)
		{
			_adapter.RemoveCell(sFCBranchPostCell);
		}
		for (int i = 0; i < sfcbranch.SegmentCount; i++)
		{
			((ISFCElement)sfcbranch.GetSegment(i)).Accept((ISFCElementVisitor)(object)this);
		}
	}

	public void VisitTransition(ISFCTransition sfctrans)
	{
		if (_adapter.GetCell(((ISFCItem)sfctrans).Id) is SFCTransitionCell cell)
		{
			_adapter.RemoveCell(cell);
		}
	}

	public void VisitJump(ISFCJump sfcjump)
	{
		if (_adapter.GetCell(((ISFCItem)sfcjump).Id) is SFCJumpCell cell)
		{
			_adapter.RemoveCell(cell);
		}
	}

	public void VisitStep(ISFCStep sfcstep)
	{
		if (_adapter.GetCell(((ISFCItem)sfcstep).Id) is SFCStepCell cell)
		{
			_adapter.RemoveCell(cell);
		}
		for (int i = 0; i < sfcstep.ActionCount; i++)
		{
			((ISFCElement)sfcstep.GetActionAssociation(i)).Accept((ISFCElementVisitor)(object)this);
		}
	}

	public void VisitActionAssociation(ISFCActionAssociation sfcaa)
	{
		if (_adapter.GetCell(((ISFCItem)sfcaa).Id) is SFCActionCell cell)
		{
			_adapter.RemoveCell(cell);
		}
	}

	public void VisitMacro(ISFCMacro sfcmacro)
	{
		if (_adapter.GetCell(((ISFCItem)sfcmacro).Id) is SFCMacroCell cell)
		{
			_adapter.RemoveCell(cell);
		}
	}
}
