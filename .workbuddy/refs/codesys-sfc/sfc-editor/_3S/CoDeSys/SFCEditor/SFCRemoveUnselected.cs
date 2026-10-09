using _3S.CoDeSys.Controls.Controls;
using _3S.CoDeSys.SFCObject;

namespace _3S.CoDeSys.SFCEditor;

internal class SFCRemoveUnselected : ISFCElementVisitor
{
	private SFCGfxAdapter _adapter;

	private ISFCContainer _parent;

	public SFCRemoveUnselected(SFCGfxAdapter adapter)
	{
		_adapter = adapter;
	}

	public void VisitSegment(ISFCSegment sfcsegment)
	{
		ISFCContainer parent = _parent;
		_parent = (ISFCContainer)(object)sfcsegment;
		for (int num = sfcsegment.ElementCount - 1; num >= 0; num--)
		{
			((ISFCElement)sfcsegment.GetElement(num)).Accept((ISFCElementVisitor)(object)this);
		}
		_parent = parent;
	}

	public void VisitBranch(ISFCBranch sfcbranch)
	{
		ISFCContainer parent = _parent;
		_parent = (ISFCContainer)(object)sfcbranch;
		GfxCell cell = _adapter.GetCell(((ISFCItem)sfcbranch).Id);
		if (cell == null || !cell.Selected)
		{
			for (int num = sfcbranch.SegmentCount - 1; num >= 0; num--)
			{
				((ISFCElement)sfcbranch.GetSegment(num)).Accept((ISFCElementVisitor)(object)this);
			}
		}
		_parent = parent;
	}

	public void VisitTransition(ISFCTransition sfctrans)
	{
		GfxCell cell = _adapter.GetCell(((ISFCItem)sfctrans).Id);
		if ((cell == null || !cell.Selected) && _parent != null)
		{
			_parent.Remove((ISFCElement)(object)sfctrans);
		}
	}

	public void VisitJump(ISFCJump sfcjump)
	{
		GfxCell cell = _adapter.GetCell(((ISFCItem)sfcjump).Id);
		if ((cell == null || !cell.Selected) && _parent != null)
		{
			_parent.Remove((ISFCElement)(object)sfcjump);
		}
	}

	public void VisitStep(ISFCStep sfcstep)
	{
		GfxCell cell = _adapter.GetCell(((ISFCItem)sfcstep).Id);
		if (cell == null || !cell.Selected)
		{
			if (_parent != null)
			{
				_parent.Remove((ISFCElement)(object)sfcstep);
			}
			return;
		}
		ISFCContainer parent = _parent;
		_parent = (ISFCContainer)(object)sfcstep;
		for (int num = sfcstep.ActionCount - 1; num >= 0; num--)
		{
			((ISFCElement)sfcstep.GetActionAssociation(num)).Accept((ISFCElementVisitor)(object)this);
		}
		_parent = parent;
	}

	public void VisitActionAssociation(ISFCActionAssociation sfcaa)
	{
		GfxCell cell = _adapter.GetCell(((ISFCItem)sfcaa).Id);
		if ((cell == null || !cell.Selected) && _parent != null)
		{
			_parent.Remove((ISFCElement)(object)sfcaa);
		}
	}

	public void VisitMacro(ISFCMacro sfcmacro)
	{
		GfxCell cell = _adapter.GetCell(((ISFCItem)sfcmacro).Id);
		if ((cell == null || !cell.Selected) && _parent != null)
		{
			_parent.Remove((ISFCElement)(object)sfcmacro);
		}
	}
}
