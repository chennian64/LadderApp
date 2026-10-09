namespace _3S.CoDeSys.SFCObject;

internal class SFCFinalElementFinder : ISFCElementVisitor
{
	private ISFCElement _element;

	public ISFCElement LastElement => _element;

	private void Process(ISFCElement element)
	{
		_element = element;
	}

	public void VisitBranch(ISFCBranch sfcbranch)
	{
		Process((ISFCElement)(object)sfcbranch);
	}

	public void VisitTransition(ISFCTransition sfctrans)
	{
		Process((ISFCElement)(object)sfctrans);
	}

	public void VisitSegment(ISFCSegment sfcsegment)
	{
		SFCFinalElementFinder sFCFinalElementFinder = new SFCFinalElementFinder();
		if (((ISFCContainer)sfcsegment).Count > 0)
		{
			((ISFCElement)sfcsegment.GetElement(((ISFCContainer)sfcsegment).Count - 1)).Accept((ISFCElementVisitor)(object)sFCFinalElementFinder);
		}
		_element = sFCFinalElementFinder.LastElement;
	}

	public void VisitStep(ISFCStep sfcstep)
	{
		Process((ISFCElement)(object)sfcstep);
	}

	public void VisitActionAssociation(ISFCActionAssociation sfcaa)
	{
	}

	public void VisitJump(ISFCJump sfcjump)
	{
		Process((ISFCElement)(object)sfcjump);
	}

	public void VisitMacro(ISFCMacro sfcmacro)
	{
		_element = null;
		((ISFCElement)sfcmacro.GetSegment()).Accept((ISFCElementVisitor)(object)this);
		if (_element == null)
		{
			Process((ISFCElement)(object)sfcmacro);
		}
	}
}
