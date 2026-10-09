#define DEBUG
using System.Diagnostics;
using _3S.CoDeSys.Utilities;

namespace _3S.CoDeSys.SFCObject;

internal class SFCTransitionReferencesSetter : ISFCElementVisitor
{
	private LDictionary<long, ISFCItem> _idToItemOfOtherObject;

	public SFCTransitionReferencesSetter(LDictionary<long, ISFCItem> idToItemOfOtherObject)
	{
		_idToItemOfOtherObject = idToItemOfOtherObject;
	}

	public void VisitBranch(ISFCBranch sfcbranch)
	{
		for (int i = 0; i < sfcbranch.SegmentCount; i++)
		{
			((ISFCElement)sfcbranch.GetSegment(i)).Accept((ISFCElementVisitor)(object)this);
		}
	}

	public void VisitTransition(ISFCTransition sfctrans)
	{
		ISFCItem value = null;
		_idToItemOfOtherObject.TryGetValue(((ISFCItem)sfctrans).Id, out value);
		ISFCTransition val = (ISFCTransition)(object)((value is ISFCTransition) ? value : null);
		Debug.Assert(val != null);
		((SFCTransition)(object)sfctrans).SetSpareTransition(val);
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
		for (int i = 0; i < sfcstep.ActionCount; i++)
		{
			((ISFCElement)sfcstep.GetActionAssociation(i)).Accept((ISFCElementVisitor)(object)this);
		}
	}

	public void VisitActionAssociation(ISFCActionAssociation sfcaa)
	{
	}

	public void VisitJump(ISFCJump sfcjump)
	{
	}

	public void VisitMacro(ISFCMacro sfcmacro)
	{
		((ISFCElement)sfcmacro.GetSegment()).Accept((ISFCElementVisitor)(object)this);
	}
}
