using _3S.CoDeSys.SFCObject;
using _3S.CoDeSys.Utilities;

namespace _3S.CoDeSys.SFCEditor;

internal class SFCIdCollector : ISFCElementVisitor
{
	private LList<long> _alIds = new LList<long>();

	private bool _bWithAttributes;

	private bool _bElementsOnly;

	public LList<long> Ids => _alIds;

	public SFCIdCollector(bool bElementsOnly, bool bWithAttributes)
	{
		_bWithAttributes = bWithAttributes;
		_bElementsOnly = bElementsOnly;
	}

	private void Process(ISFCItem sfcitem)
	{
		_alIds.Add(sfcitem.Id);
	}

	private void Process(ISFCAttribute[] attributes)
	{
		if (_bWithAttributes && attributes != null)
		{
			foreach (ISFCAttribute sfcitem in attributes)
			{
				Process((ISFCItem)(object)sfcitem);
			}
		}
	}

	public void VisitBranch(ISFCBranch sfcbranch)
	{
		Process((ISFCItem)(object)sfcbranch);
		if (!_bElementsOnly)
		{
			Process(((ISFCAttributeContainer)sfcbranch).Attributes);
		}
		for (int i = 0; i < sfcbranch.SegmentCount; i++)
		{
			((ISFCElement)sfcbranch.GetSegment(i)).Accept((ISFCElementVisitor)(object)this);
		}
	}

	public void VisitTransition(ISFCTransition sfctrans)
	{
		Process((ISFCItem)(object)sfctrans);
		if (!_bElementsOnly)
		{
			Process(((ISFCAttributeContainer)sfctrans).Attributes);
		}
	}

	public void VisitSegment(ISFCSegment sfcsegment)
	{
		Process((ISFCItem)(object)sfcsegment);
		if (!_bElementsOnly)
		{
			Process(((ISFCAttributeContainer)sfcsegment).Attributes);
		}
		for (int i = 0; i < sfcsegment.ElementCount; i++)
		{
			((ISFCElement)sfcsegment.GetElement(i)).Accept((ISFCElementVisitor)(object)this);
		}
	}

	public void VisitStep(ISFCStep sfcstep)
	{
		Process((ISFCItem)(object)sfcstep);
		if (!_bElementsOnly)
		{
			Process(((ISFCAttributeContainer)sfcstep).Attributes);
		}
		for (int i = 0; i < sfcstep.ActionCount; i++)
		{
			((ISFCElement)sfcstep.GetActionAssociation(i)).Accept((ISFCElementVisitor)(object)this);
		}
	}

	public void VisitActionAssociation(ISFCActionAssociation sfcaa)
	{
		Process((ISFCItem)(object)sfcaa);
		if (!_bElementsOnly)
		{
			Process(((ISFCAttributeContainer)sfcaa).Attributes);
		}
	}

	public void VisitJump(ISFCJump sfcjump)
	{
		Process((ISFCItem)(object)sfcjump);
		if (!_bElementsOnly)
		{
			Process(((ISFCAttributeContainer)sfcjump).Attributes);
		}
	}

	public void VisitMacro(ISFCMacro sfcmacro)
	{
		Process((ISFCItem)(object)sfcmacro);
		if (!_bElementsOnly)
		{
			Process(((ISFCAttributeContainer)sfcmacro).Attributes);
		}
	}
}
