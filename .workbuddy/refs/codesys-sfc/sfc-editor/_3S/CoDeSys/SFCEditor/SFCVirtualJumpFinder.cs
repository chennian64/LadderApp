using _3S.CoDeSys.SFCObject;

namespace _3S.CoDeSys.SFCEditor;

internal class SFCVirtualJumpFinder : ISFCElementVisitor
{
	private bool _bJump = true;

	public bool IsJump => _bJump;

	public void VisitSegment(ISFCSegment sfcsegment)
	{
		if (((ISFCContainer)sfcsegment).Count > 0)
		{
			((ISFCContainer)sfcsegment).Get(((ISFCContainer)sfcsegment).Count - 1).Accept((ISFCElementVisitor)(object)this);
		}
		else
		{
			_bJump = false;
		}
	}

	public void VisitTransition(ISFCTransition sfctrans)
	{
		_bJump = false;
	}

	public void VisitStep(ISFCStep sfcstep)
	{
		_bJump = false;
	}

	public void VisitBranch(ISFCBranch sfcbranch)
	{
		for (int i = 0; i < sfcbranch.SegmentCount; i++)
		{
			((ISFCElement)sfcbranch.GetSegment(i)).Accept((ISFCElementVisitor)(object)this);
		}
	}

	public void VisitJump(ISFCJump sfcjump)
	{
	}

	public void VisitMacro(ISFCMacro sfcmacro)
	{
		_bJump = false;
	}

	public void VisitActionAssociation(ISFCActionAssociation sfcaa)
	{
		_bJump = false;
	}
}
