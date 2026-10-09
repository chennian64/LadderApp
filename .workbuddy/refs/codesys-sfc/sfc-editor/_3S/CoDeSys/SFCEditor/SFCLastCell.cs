using _3S.CoDeSys.Controls.Controls;
using _3S.CoDeSys.SFCObject;

namespace _3S.CoDeSys.SFCEditor;

internal class SFCLastCell : ISFCElementVisitor
{
	private GfxCell _cell;

	private SFCGfxAdapter _adapter;

	public GfxCell Cell => _cell;

	public SFCLastCell(SFCGfxAdapter adapter)
	{
		_adapter = adapter;
	}

	private void Process(GfxCell cell)
	{
		if (cell != null && (_cell == null || cell.AbsoluteBounds.Bottom > _cell.AbsoluteBounds.Bottom))
		{
			_cell = cell;
		}
	}

	public void VisitBranch(ISFCBranch sfcbranch)
	{
		Process(_adapter.GetCell(((ISFCItem)sfcbranch).Id));
		for (int i = 0; i < sfcbranch.SegmentCount; i++)
		{
			((ISFCElement)sfcbranch.GetSegment(i)).Accept((ISFCElementVisitor)(object)this);
		}
	}

	public void VisitTransition(ISFCTransition sfctrans)
	{
		Process(_adapter.GetCell(((ISFCItem)sfctrans).Id));
	}

	public void VisitSegment(ISFCSegment sfcsegment)
	{
		for (int i = 0; i < sfcsegment.ElementCount; i++)
		{
			((ISFCElement)sfcsegment.GetElement(i)).Accept((ISFCElementVisitor)(object)this);
		}
	}

	public void VisitStep(ISFCStep sfcstep)
	{
		Process(_adapter.GetCell(((ISFCItem)sfcstep).Id));
		for (int i = 0; i < sfcstep.ActionCount; i++)
		{
			((ISFCElement)sfcstep.GetActionAssociation(i)).Accept((ISFCElementVisitor)(object)this);
		}
	}

	public void VisitActionAssociation(ISFCActionAssociation sfcaa)
	{
		Process(_adapter.GetCell(((ISFCItem)sfcaa).Id));
	}

	public void VisitJump(ISFCJump sfcjump)
	{
		Process(_adapter.GetCell(((ISFCItem)sfcjump).Id));
	}

	public void VisitMacro(ISFCMacro sfcmacro)
	{
		Process(_adapter.GetCell(((ISFCItem)sfcmacro).Id));
	}
}
