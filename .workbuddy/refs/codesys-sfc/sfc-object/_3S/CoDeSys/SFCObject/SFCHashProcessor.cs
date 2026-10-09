namespace _3S.CoDeSys.SFCObject;

internal class SFCHashProcessor : ISFCElementVisitor
{
	private SFCImplementationObject _sfcimplobj;

	private bool _bRemove;

	public SFCHashProcessor(SFCImplementationObject sfcimplobj, bool bRemove)
	{
		_sfcimplobj = sfcimplobj;
		_bRemove = bRemove;
	}

	private void Process(ISFCItem item)
	{
		if (_bRemove)
		{
			_sfcimplobj.RemoveItem(item.Id);
		}
		else
		{
			_sfcimplobj.AddItem(item);
		}
	}

	private void Process(ISFCAttribute[] attributes)
	{
		if (attributes != null)
		{
			foreach (ISFCAttribute item in attributes)
			{
				Process((ISFCItem)(object)item);
			}
		}
	}

	public void VisitBranch(ISFCBranch sfcbranch)
	{
		Process((ISFCItem)(object)sfcbranch);
		Process(((ISFCAttributeContainer)sfcbranch).Attributes);
		for (int i = 0; i < sfcbranch.SegmentCount; i++)
		{
			((ISFCElement)sfcbranch.GetSegment(i)).Accept((ISFCElementVisitor)(object)this);
		}
	}

	public void VisitTransition(ISFCTransition sfctrans)
	{
		Process((ISFCItem)(object)sfctrans);
		Process(((ISFCAttributeContainer)sfctrans).Attributes);
	}

	public void VisitSegment(ISFCSegment sfcsegment)
	{
		Process((ISFCItem)(object)sfcsegment);
		Process(((ISFCAttributeContainer)sfcsegment).Attributes);
		for (int i = 0; i < sfcsegment.ElementCount; i++)
		{
			((ISFCElement)sfcsegment.GetElement(i)).Accept((ISFCElementVisitor)(object)this);
		}
	}

	public void VisitStep(ISFCStep sfcstep)
	{
		Process((ISFCItem)(object)sfcstep);
		Process(((ISFCAttributeContainer)sfcstep).Attributes);
		for (int i = 0; i < sfcstep.ActionCount; i++)
		{
			((ISFCElement)sfcstep.GetActionAssociation(i)).Accept((ISFCElementVisitor)(object)this);
		}
	}

	public void VisitActionAssociation(ISFCActionAssociation sfcaa)
	{
		Process((ISFCItem)(object)sfcaa);
		Process(((ISFCAttributeContainer)sfcaa).Attributes);
	}

	public void VisitJump(ISFCJump sfcjump)
	{
		Process((ISFCItem)(object)sfcjump);
		Process(((ISFCAttributeContainer)sfcjump).Attributes);
	}

	public void VisitMacro(ISFCMacro sfcmacro)
	{
		Process((ISFCItem)(object)sfcmacro);
		Process(((ISFCAttributeContainer)sfcmacro).Attributes);
		((ISFCElement)sfcmacro.GetSegment()).Accept((ISFCElementVisitor)(object)this);
	}
}
