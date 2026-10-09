namespace _3S.CoDeSys.SFCObject;

internal class SFCStepLabelCollector : ISFCElementVisitor
{
	private LDictionaryCI<string> _labels;

	private string _stObjectName;

	public SFCStepLabelCollector(string stObjectName, LDictionaryCI<string> labels)
	{
		_labels = labels;
		_stObjectName = stObjectName;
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
		string identifier = Common.GetIdentifier(((ISFCElement)sfcstep).Name);
		if (!_labels.ContainsKey(identifier))
		{
			_labels.Add(identifier, _stObjectName);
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
