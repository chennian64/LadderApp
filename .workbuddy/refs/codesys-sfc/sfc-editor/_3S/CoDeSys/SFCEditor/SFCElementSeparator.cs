using _3S.CoDeSys.SFCObject;
using _3S.CoDeSys.Utilities;

namespace _3S.CoDeSys.SFCEditor;

public class SFCElementSeparator : ISFCElementVisitor
{
	private ISFCSegment _sfcSegment;

	private LList<ISFCElement> _list;

	public LList<ISFCElement> Elements => _list;

	public SFCElementSeparator(ISFCSegment sfcSegment)
	{
		_sfcSegment = sfcSegment;
		_list = new LList<ISFCElement>();
	}

	internal void Process(ISFCElement sfcelement)
	{
		_list.Add(sfcelement);
	}

	public void VisitSegment(ISFCSegment sfcsegment)
	{
		for (int i = 0; i < sfcsegment.ElementCount; i++)
		{
			((ISFCElement)sfcsegment.GetElement(i)).Accept((ISFCElementVisitor)(object)this);
		}
	}

	public void VisitTransition(ISFCTransition sfctrans)
	{
		Process((ISFCElement)(object)sfctrans);
	}

	public void VisitStep(ISFCStep sfcstep)
	{
		Process((ISFCElement)(object)sfcstep);
		for (int i = 0; i < sfcstep.ActionCount; i++)
		{
			((ISFCElement)sfcstep.GetActionAssociation(i)).Accept((ISFCElementVisitor)(object)this);
		}
	}

	public void VisitBranch(ISFCBranch sfcbranch)
	{
		Process((ISFCElement)(object)sfcbranch);
	}

	public void VisitJump(ISFCJump sfcjump)
	{
		Process((ISFCElement)(object)sfcjump);
	}

	public void VisitMacro(ISFCMacro sfcmacro)
	{
		Process((ISFCElement)(object)sfcmacro);
	}

	public void VisitActionAssociation(ISFCActionAssociation sfcaa)
	{
		Process((ISFCElement)(object)sfcaa);
	}
}
