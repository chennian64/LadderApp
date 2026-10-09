using System.Collections;
using _3S.CoDeSys.Utilities;

namespace _3S.CoDeSys.SFCObject;

internal class SFCBranchLabelCollector : ISFCElementVisitor
{
	private bool _bParallel;

	private LList<string> _labels = new LList<string>();

	public IList Labels => _labels;

	public void VisitBranch(ISFCBranch sfcbranch)
	{
		for (int i = 0; i < sfcbranch.SegmentCount; i++)
		{
			_bParallel = true;
			((ISFCElement)sfcbranch.GetSegment(i)).Accept((ISFCElementVisitor)(object)this);
		}
		_bParallel = false;
	}

	public void VisitTransition(ISFCTransition sfctrans)
	{
	}

	public void VisitSegment(ISFCSegment sfcsegment)
	{
		for (int i = 0; i < sfcsegment.ElementCount; i++)
		{
			((ISFCElement)sfcsegment.GetElement(i)).Accept((ISFCElementVisitor)(object)this);
			if (!_bParallel)
			{
				break;
			}
		}
	}

	public void VisitStep(ISFCStep sfcstep)
	{
		_labels.Add(Common.GetIdentifier(((ISFCElement)sfcstep).Name));
		_bParallel = false;
	}

	public void VisitActionAssociation(ISFCActionAssociation sfcaa)
	{
	}

	public void VisitJump(ISFCJump sfcjump)
	{
		_labels.Add(Common.GetIdentifier(((ISFCElement)sfcjump).Name));
		_bParallel = false;
	}

	public void VisitMacro(ISFCMacro sfcmacro)
	{
		((ISFCElement)sfcmacro.GetSegment()).Accept((ISFCElementVisitor)(object)this);
	}
}
