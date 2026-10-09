namespace _3S.CoDeSys.SFCObject;

internal abstract class AbstractSFCItemProcessor : ISFCElementVisitor
{
	protected bool _bModified;

	public void VisitSegment(ISFCSegment sfcsegment)
	{
		Process(sfcsegment);
		for (int i = 0; i < sfcsegment.ElementCount; i++)
		{
			((ISFCElement)sfcsegment.GetElement(i)).Accept((ISFCElementVisitor)(object)this);
		}
	}

	public void VisitTransition(ISFCTransition sfctrans)
	{
		Process(sfctrans);
	}

	public void VisitStep(ISFCStep sfcstep)
	{
		Process(sfcstep);
		for (int i = 0; i < sfcstep.ActionCount; i++)
		{
			((ISFCElement)sfcstep.GetActionAssociation(i)).Accept((ISFCElementVisitor)(object)this);
		}
	}

	public void VisitBranch(ISFCBranch sfcbranch)
	{
		Process(sfcbranch);
		for (int i = 0; i < sfcbranch.SegmentCount; i++)
		{
			((ISFCElement)sfcbranch.GetSegment(i)).Accept((ISFCElementVisitor)(object)this);
		}
	}

	public void VisitJump(ISFCJump sfcjump)
	{
		Process(sfcjump);
	}

	public void VisitMacro(ISFCMacro sfcmacro)
	{
		Process(sfcmacro);
		((ISFCElement)sfcmacro.GetSegment()).Accept((ISFCElementVisitor)(object)this);
	}

	public void VisitActionAssociation(ISFCActionAssociation sfcaa)
	{
		Process(sfcaa);
	}

	protected virtual void Process(ISFCSegment sfcsegment)
	{
	}

	protected virtual void Process(ISFCTransition sfctrans)
	{
	}

	protected virtual void Process(ISFCStep sfcstep)
	{
	}

	protected virtual void Process(ISFCBranch sfcbranch)
	{
	}

	protected virtual void Process(ISFCJump sfcjump)
	{
	}

	protected virtual void Process(ISFCMacro sfcmacro)
	{
	}

	protected virtual void Process(ISFCActionAssociation sfcaa)
	{
	}
}
